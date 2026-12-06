#include "world.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <time.h>

/* ------------------------------------------------------------------------- */
/* Internal Constants and Structures                                         */
/* ------------------------------------------------------------------------- */

#define WORLD_MAX_CHUNKS 4096
#define CHUNK_HASH_SIZE 8192  /* Power of 2 for fast modulo */

typedef struct ChunkHashEntry {
    ChunkPos pos;
    Chunk* chunk;
    bool occupied;
} ChunkHashEntry;

struct World {
    WorldConfig config;
    ChunkHashEntry chunk_hash[CHUNK_HASH_SIZE];
    uint32_t loaded_chunks;
    uint64_t access_counter;
    
    /* Stats */
    uint64_t total_blocks_set;
    uint64_t cache_hits;
    uint64_t cache_misses;
    
    /* Noise state (simplified) */
    uint32_t noise_seed;
};

/* Default configuration */
const WorldConfig WORLD_DEFAULT_CONFIG = {
    .build_height = CHUNK_SIZE_Y,
    .sea_level = 63,
    .seed = 0,
    .chunk_cache_size = 1024,
    .generate_structures = true,
    .biome_scale = 1.0f / 200.0f,
    .terrain_scale = 1.0f / 80.0f
};

/* ------------------------------------------------------------------------- */
/* Hash Function for ChunkPos                                                */
/* ------------------------------------------------------------------------- */

static uint32_t chunk_hash_func(int32_t x, int32_t z)
{
    /* Knuth's multiplicative hash */
    uint32_t h = (uint32_t)(x * 0x9E3779B1 + z * 0xBB67AE85);
    return h & (CHUNK_HASH_SIZE - 1);
}

/* ------------------------------------------------------------------------- */
/* Fast Noise (Simplified Perlin-like)                                       */
/* ------------------------------------------------------------------------- */

static int32_t noise_seed = 0;

static void noise_set_seed(int32_t seed)
{
    noise_seed = (uint32_t)seed;
}

static float noise_hash(float x, float y, float z)
{
    uint32_t n = (uint32_t)(x * 12.9898 + y * 78.233 + z * 37.719 + noise_seed);
    n = (n ^ (n >> 13)) * 0x5BD1E995;
    n = (n ^ (n >> 15)) * 0x5BD1E995;
    n = n ^ (n >> 15);
    return (float)n / (float)UINT32_MAX;
}

static float noise_lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

static float noise_fade(float t)
{
    return t * t * t * (t * (t * 6 - 15) + 10);
}

static float noise_grad(int hash, float x, float y, float z)
{
    int h = hash & 15;
    float u = h < 8 ? x : y;
    float v = h < 4 ? y : (h == 12 || h == 14 ? x : z);
    return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

static float noise_perlin(float x, float y, float z)
{
    int X = (int)floorf(x) & 255;
    int Y = (int)floorf(y) & 255;
    int Z = (int)floorf(z) & 255;
    
    x -= floorf(x);
    y -= floorf(y);
    z -= floorf(z);
    
    float u = noise_fade(x);
    float v = noise_fade(y);
    float w = noise_fade(z);
    
    uint32_t A = (X + Y) & 255;
    uint32_t B = (X + Y + 1) & 255;
    uint32_t AA = (A + Z) & 255;
    uint32_t AB = (A + Z + 1) & 255;
    uint32_t BA = (B + Z) & 255;
    uint32_t BB = (B + Z + 1) & 255;
    
    float n000 = noise_grad(A, x, y, z);
    float n001 = noise_grad(A, x, y, z - 1);
    float n010 = noise_grad(A, x, y - 1, z);
    float n011 = noise_grad(A, x, y - 1, z - 1);
    float n100 = noise_grad(B, x - 1, y, z);
    float n101 = noise_grad(B, x - 1, y, z - 1);
    float n110 = noise_grad(B, x - 1, y - 1, z);
    float n111 = noise_grad(B, x - 1, y - 1, z - 1);
    
    float x1 = noise_lerp(n000, n100, u);
    float x2 = noise_lerp(n010, n110, u);
    float y1 = noise_lerp(x1, x2, v);
    
    x1 = noise_lerp(n001, n101, u);
    x2 = noise_lerp(n011, n111, u);
    float y2 = noise_lerp(x1, x2, v);
    
    return noise_lerp(y1, y2, w);
}

static float noise_octaves(float x, float y, float z, int octaves, float persistence)
{
    float total = 0;
    float frequency = 1;
    float amplitude = 1;
    float max_value = 0;
    
    for (int i = 0; i < octaves; i++) {
        total += noise_perlin(x * frequency, y * frequency, z * frequency) * amplitude;
        max_value += amplitude;
        amplitude *= persistence;
        frequency *= 2;
    }
    return total / max_value;
}

/* ------------------------------------------------------------------------- */
/* Chunk Management                                                          */
/* ------------------------------------------------------------------------- */

static Chunk* chunk_create(const ChunkPos* pos)
{
    Chunk* chunk = calloc(1, sizeof(Chunk));
    if (!chunk) return NULL;
    
    chunk->pos = *pos;
    chunk->dirty = false;
    chunk->generated = false;
    chunk->version = 1;
    chunk->last_access = 0;
    
    return chunk;
}

static void chunk_destroy(Chunk* chunk)
{
    if (!chunk) return;
    free(chunk);
}

static Chunk* world_find_chunk(World* world, int32_t x, int32_t z)
{
    uint32_t hash = chunk_hash_func(x, z);
    
    for (uint32_t i = 0; i < CHUNK_HASH_SIZE; i++) {
        uint32_t idx = (hash + i) & (CHUNK_HASH_SIZE - 1);
        ChunkHashEntry* entry = &world->chunk_hash[idx];
        
        if (!entry->occupied) return NULL;
        
        if (entry->pos.x == x && entry->pos.z == z) {
            world->cache_hits++;
            entry->chunk->last_access = world->access_counter++;
            return entry->chunk;
        }
    }
    return NULL;
}

static Chunk* world_insert_chunk(World* world, Chunk* chunk)
{
    uint32_t hash = chunk_hash_func(chunk->pos.x, chunk->pos.z);
    
    for (uint32_t i = 0; i < CHUNK_HASH_SIZE; i++) {
        uint32_t idx = (hash + i) & (CHUNK_HASH_SIZE - 1);
        ChunkHashEntry* entry = &world->chunk_hash[idx];
        
        if (!entry->occupied) {
            entry->pos = chunk->pos;
            entry->chunk = chunk;
            entry->occupied = true;
            world->loaded_chunks++;
            chunk->last_access = world->access_counter++;
            return chunk;
        }
        
        if (entry->pos.x == chunk->pos.x && entry->pos.z == chunk->pos.z) {
            /* Already exists - replace */
            chunk_destroy(entry->chunk);
            entry->chunk = chunk;
            chunk->last_access = world->access_counter++;
            return chunk;
        }
    }
    
    /* Hash table full - should not happen with proper sizing */
    return NULL;
}

static void world_remove_chunk(World* world, int32_t x, int32_t z)
{
    uint32_t hash = chunk_hash_func(x, z);
    
    for (uint32_t i = 0; i < CHUNK_HASH_SIZE; i++) {
        uint32_t idx = (hash + i) & (CHUNK_HASH_SIZE - 1);
        ChunkHashEntry* entry = &world->chunk_hash[idx];
        
        if (!entry->occupied) return;
        
        if (entry->pos.x == x && entry->pos.z == z) {
            chunk_destroy(entry->chunk);
            entry->occupied = false;
            world->loaded_chunks--;
            return;
        }
    }
}

/* ------------------------------------------------------------------------- */
/* World Creation/Destruction                                                */
/* ------------------------------------------------------------------------- */

int world_create(const WorldConfig* config, World** out_world)
{
    if (!out_world) return -1;
    
    World* world = calloc(1, sizeof(World));
    if (!world) return -1;
    
    world->config = config ? *config : WORLD_DEFAULT_CONFIG;
    
    if (world->config.seed == 0) {
        world->config.seed = (int32_t)time(NULL);
    }
    
    noise_set_seed(world->config.seed);
    world->noise_seed = (uint32_t)world->config.seed;
    world->access_counter = 1;
    
    *out_world = world;
    return 0;
}

void world_destroy(World* world)
{
    if (!world) return;
    
    /* Destroy all loaded chunks */
    for (uint32_t i = 0; i < CHUNK_HASH_SIZE; i++) {
        ChunkHashEntry* entry = &world->chunk_hash[i];
        if (entry->occupied) {
            chunk_destroy(entry->chunk);
            entry->occupied = false;
        }
    }
    
    free(world);
}

/* ------------------------------------------------------------------------- */
/* Block Access                                                              */
/* ------------------------------------------------------------------------- */

BlockID world_get_block(const World* world, int32_t x, int32_t y, int32_t z)
{
    if (!world) return BLOCK_AIR;
    if (!world_in_bounds(&world->config, x, y, z)) return BLOCK_AIR;
    
    ChunkPos cp = world_to_chunk_pos(x, z);
    Chunk* chunk = world_find_chunk((World*)world, cp.x, cp.z);
    
    if (!chunk) return BLOCK_AIR;
    
    int32_t lx, ly, lz;
    world_to_local(x, y, z, &lx, &ly, &lz);
    
    if (ly < 0 || ly >= CHUNK_SIZE_Y) return BLOCK_AIR;
    
    size_t idx = chunk_block_index(lx, ly, lz);
    return chunk->blocks[idx];
}

BlockID world_get_block_pos(const World* world, const BlockPos* pos)
{
    return world_get_block(world, pos->x, pos->y, pos->z);
}

int world_set_block(World* world, int32_t x, int32_t y, int32_t z, BlockID block)
{
    if (!world) return -1;
    if (!world_in_bounds(&world->config, x, y, z)) return -1;
    
    ChunkPos cp = world_to_chunk_pos(x, z);
    Chunk* chunk = world_find_chunk(world, cp.x, cp.z);
    
    if (!chunk) {
        /* Create chunk if not loaded */
        chunk = chunk_create(&cp);
        if (!chunk) return -1;
        
        if (!world_insert_chunk(world, chunk)) {
            chunk_destroy(chunk);
            return -1;
        }
    }
    
    int32_t lx, ly, lz;
    world_to_local(x, y, z, &lx, &ly, &lz);
    
    if (ly < 0 || ly >= CHUNK_SIZE_Y) return -1;
    
    size_t idx = chunk_block_index(lx, ly, lz);
    chunk->blocks[idx] = block;
    chunk->dirty = true;
    chunk->version++;
    world->total_blocks_set++;
    
    return 0;
}

int world_set_block_pos(World* world, const BlockPos* pos, BlockID block)
{
    return world_set_block(world, pos->x, pos->y, pos->z, block);
}

int32_t world_get_build_height(const World* world)
{
    if (!world) return CHUNK_SIZE_Y;
    return world->config.build_height;
}

/* ------------------------------------------------------------------------- */
/* Light Access                                                              */
/* ------------------------------------------------------------------------- */

int world_get_light(const World* world, int32_t x, int32_t y, int32_t z,
                    LightLevel* out_block_light, LightLevel* out_sky_light)
{
    if (!world) return -1;
    if (!world_in_bounds(&world->config, x, y, z)) return -1;
    
    ChunkPos cp = world_to_chunk_pos(x, z);
    Chunk* chunk = world_find_chunk((World*)world, cp.x, cp.z);
    
    if (!chunk) return -1;
    
    int32_t lx, ly, lz;
    world_to_local(x, y, z, &lx, &ly, &lz);
    
    if (ly < 0 || ly >= CHUNK_SIZE_Y) return -1;
    
    size_t idx = chunk_block_index(lx, ly, lz);
    
    if (out_block_light) *out_block_light = chunk->block_light[idx];
    if (out_sky_light) *out_sky_light = chunk->sky_light[idx];
    
    return 0;
}

int world_set_light(World* world, int32_t x, int32_t y, int32_t z,
                    LightLevel block_light, LightLevel sky_light)
{
    if (!world) return -1;
    if (!world_in_bounds(&world->config, x, y, z)) return -1;
    
    ChunkPos cp = world_to_chunk_pos(x, z);
    Chunk* chunk = world_find_chunk(world, cp.x, cp.z);
    
    if (!chunk) return -1;
    
    int32_t lx, ly, lz;
    world_to_local(x, y, z, &lx, &ly, &lz);
    
    if (ly < 0 || ly >= CHUNK_SIZE_Y) return -1;
    
    size_t idx = chunk_block_index(lx, ly, lz);
    chunk->block_light[idx] = block_light;
    chunk->sky_light[idx] = sky_light;
    chunk->dirty = true;
    
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Chunk Access                                                              */
/* ------------------------------------------------------------------------- */

int world_get_chunk(World* world, int32_t chunk_x, int32_t chunk_z, Chunk** out_chunk)
{
    if (!world || !out_chunk) return -1;
    
    Chunk* chunk = world_find_chunk(world, chunk_x, chunk_z);
    
    if (!chunk) {
        /* Create new chunk */
        ChunkPos cp = {chunk_x, chunk_z};
        chunk = chunk_create(&cp);
        if (!chunk) return -1;
        
        if (!world_insert_chunk(world, chunk)) {
            chunk_destroy(chunk);
            return -1;
        }
    }
    
    *out_chunk = chunk;
    return 0;
}

int world_get_chunk_pos(World* world, const ChunkPos* pos, Chunk** out_chunk)
{
    return world_get_chunk(world, pos->x, pos->z, out_chunk);
}

int world_unload_chunk(World* world, int32_t chunk_x, int32_t chunk_z)
{
    if (!world) return -1;
    
    Chunk* chunk = world_find_chunk(world, chunk_x, chunk_z);
    if (!chunk) return -1;
    
    if (chunk->dirty) {
        /* TODO: Save to disk */
    }
    
    world_remove_chunk(world, chunk_x, chunk_z);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Procedural Generation                                                     */
/* ------------------------------------------------------------------------- */

int world_get_biome(const World* world, int32_t x, int32_t z)
{
    float scale = world->config.biome_scale;
    float n = noise_octaves(x * scale, 0, z * scale, 2, 0.5f);
    
    if (n < -0.3f) return 0;  /* Plains */
    if (n < 0.0f) return 1;   /* Forest */
    if (n < 0.3f) return 2;   /* Hills */
    return 3;                 /* Mountains */
}

static float terrain_height_at(World* world, int32_t x, int32_t z)
{
    float scale = world->config.terrain_scale;
    int32_t sea = world->config.sea_level;
    
    /* Base terrain */
    float continental = noise_octaves(x * scale * 0.5f, 0, z * scale * 0.5f, 4, 0.5f);
    float detail = noise_octaves(x * scale * 2.0f, 0, z * scale * 2.0f, 4, 0.5f);
    float erosion = noise_octaves(x * scale * 0.25f, 0, z * scale * 0.25f, 2, 0.5f);
    
    float height = continental * 40 + detail * 10 + erosion * 20;
    
    /* River carving */
    float river = noise_octaves(x * scale * 4.0f, 0, z * scale * 4.0f, 2, 0.5f);
    if (river < -0.85f) {
        height = fminf(height, sea + 2);
    }
    
    /* Ocean floor */
    float ocean = noise_octaves(x * scale * 0.1f, 0, z * scale * 0.1f, 2, 0.5f);
    if (ocean < -0.5f) {
        height = fminf(height, sea - 10 - ocean * 20);
    }
    
    return height + sea;
}

int world_generate_chunk(World* world, Chunk* chunk)
{
    if (!world || !chunk || chunk->generated) return -1;
    
    int32_t cx = chunk->pos.x * CHUNK_SIZE_X;
    int32_t cz = chunk->pos.z * CHUNK_SIZE_Z;
    int32_t sea = world->config.sea_level;
    
    for (int32_t lx = 0; lx < CHUNK_SIZE_X; lx++) {
        for (int32_t lz = 0; lz < CHUNK_SIZE_Z; lz++) {
            int32_t wx = cx + lx;
            int32_t wz = cz + lz;
            
            float height = terrain_height_at(world, wx, wz);
            int32_t top_y = (int32_t)floorf(height);
            
            for (int32_t ly = 0; ly < CHUNK_SIZE_Y; ly++) {
                size_t idx = chunk_block_index(lx, ly, lz);
                
                if (ly > top_y) {
                    /* Air above terrain */
                    if (ly <= sea) {
                        chunk->blocks[idx] = BLOCK_WATER;
                        chunk->sky_light[idx] = 15;
                    } else {
                        chunk->blocks[idx] = BLOCK_AIR;
                        chunk->sky_light[idx] = 15;
                    }
                } else if (ly == top_y) {
                    /* Surface block */
                    if (top_y >= sea) {
                        chunk->blocks[idx] = BLOCK_GRASS_BLOCK;
                    } else {
                        chunk->blocks[idx] = BLOCK_SAND;
                    }
                    chunk->sky_light[idx] = 15;
                } else if (ly >= top_y - 3) {
                    /* Subsurface */
                    if (top_y >= sea) {
                        chunk->blocks[idx] = BLOCK_DIRT;
                    } else {
                        chunk->blocks[idx] = BLOCK_SAND;
                    }
                    chunk->sky_light[idx] = (LightLevel)fmaxf(0, 15 - (top_y - ly) * 2);
                } else if (ly > 0) {
                    /* Stone layers */
                    float depth = top_y - ly;
                    
                    if (depth < 10) {
                        chunk->blocks[idx] = BLOCK_STONE;
                    } else if (depth < 20) {
                        /* Ore veins */
                        float ore_noise = noise_perlin(lx * 0.1f, ly * 0.1f, lz * 0.1f);
                        if (ore_noise > 0.9f) {
                            chunk->blocks[idx] = BLOCK_COAL_ORE;
                        } else if (ore_noise > 0.95f && ly < 30) {
                            chunk->blocks[idx] = BLOCK_IRON_ORE;
                        } else if (ore_noise > 0.98f && ly < 20) {
                            chunk->blocks[idx] = BLOCK_GOLD_ORE;
                        } else if (ore_noise > 0.99f && ly < 16) {
                            chunk->blocks[idx] = BLOCK_DIAMOND_ORE;
                        } else {
                            chunk->blocks[idx] = BLOCK_STONE;
                        }
                    } else {
                        chunk->blocks[idx] = BLOCK_BEDROCK;
                    }
                    
                    chunk->sky_light[idx] = (LightLevel)fmaxf(0, 15 - (top_y - ly));
                } else {
                    /* Bedrock at y=0 */
                    chunk->blocks[idx] = BLOCK_BEDROCK;
                    chunk->sky_light[idx] = 0;
                }
                
                /* Initialize block light */
                chunk->block_light[idx] = 0;
                
                /* Set state flags */
                BlockID bid = chunk->blocks[idx];
                if (bid != BLOCK_AIR) {
                    chunk->states[idx] |= BLOCK_FLAG_SOLID;
                    if (bid == BLOCK_WATER || bid == BLOCK_LAVA) {
                        chunk->states[idx] |= BLOCK_FLAG_LIQUID | BLOCK_FLAG_TRANSPARENT;
                    } else if (bid == BLOCK_GLASS || bid == BLOCK_LEAVES) {
                        chunk->states[idx] |= BLOCK_FLAG_TRANSPARENT;
                    }
                }
            }
        }
    }
    
    chunk->generated = true;
    chunk->dirty = true;
    return 0;
}

int world_generate_structures(World* world, Chunk* chunk)
{
    if (!world || !chunk || !world->config.generate_structures) return 0;
    
    int32_t cx = chunk->pos.x * CHUNK_SIZE_X;
    int32_t cz = chunk->pos.z * CHUNK_SIZE_Z;
    
    /* Simple tree generation */
    for (int32_t lx = 2; lx < CHUNK_SIZE_X - 2; lx++) {
        for (int32_t lz = 2; lz < CHUNK_SIZE_Z - 2; lz++) {
            int32_t wx = cx + lx;
            int32_t wz = cz + lz;
            
            /* Tree chance based on biome/noise */
            float tree_noise = noise_perlin(wx * 0.05f, 0, wz * 0.05f);
            if (tree_noise > 0.92f) {
                /* Find surface */
                for (int32_t ly = CHUNK_SIZE_Y - 1; ly > 0; ly--) {
                    size_t idx = chunk_block_index(lx, ly, lz);
                    if (chunk->blocks[idx] == BLOCK_GRASS_BLOCK) {
                        /* Generate tree trunk */
                        for (int h = 1; h <= 5; h++) {
                            if (ly + h < CHUNK_SIZE_Y) {
                                size_t t_idx = chunk_block_index(lx, ly + h, lz);
                                chunk->blocks[t_idx] = BLOCK_LOG;
                                chunk->states[t_idx] |= BLOCK_FLAG_SOLID;
                            }
                        }
                        /* Generate leaves */
                        for (int dy = 3; dy <= 5; dy++) {
                            for (int dx = -2; dx <= 2; dx++) {
                                for (int dz = -2; dz <= 2; dz++) {
                                    if (dx*dx + dz*dz <= 4) {
                                        int32_t lx2 = lx + dx;
                                        int32_t lz2 = lz + dz;
                                        int32_t ly2 = ly + dy;
                                        if (lx2 >= 0 && lx2 < CHUNK_SIZE_X &&
                                            lz2 >= 0 && lz2 < CHUNK_SIZE_Z &&
                                            ly2 < CHUNK_SIZE_Y) {
                                            size_t l_idx = chunk_block_index(lx2, ly2, lz2);
                                            if (chunk->blocks[l_idx] == BLOCK_AIR) {
                                                chunk->blocks[l_idx] = BLOCK_LEAVES;
                                                chunk->states[l_idx] |= BLOCK_FLAG_TRANSPARENT | BLOCK_FLAG_REPLACEABLE;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            }
        }
    }
    
    return 0;
}

int world_recalc_sky_light(World* world, int32_t chunk_x, int32_t chunk_z)
{
    if (!world) return -1;
    
    Chunk* chunk;
    int result = world_get_chunk(world, chunk_x, chunk_z, &chunk);
    if (result != 0) return result;
    
    /* Simple sky light propagation from top down */
    for (int32_t lx = 0; lx < CHUNK_SIZE_X; lx++) {
        for (int32_t lz = 0; lz < CHUNK_SIZE_Z; lz++) {
            LightLevel light = 15;
            
            for (int32_t ly = CHUNK_SIZE_Y - 1; ly >= 0; ly--) {
                size_t idx = chunk_block_index(lx, ly, lz);
                BlockID bid = chunk->blocks[idx];
                
                if (bid != BLOCK_AIR) {
                    if (!(chunk->states[idx] & BLOCK_FLAG_TRANSPARENT)) {
                        light = 0;  /* Opaque block blocks light */
                    } else {
                        light = (LightLevel)fmaxf(0, light - 1);  /* Transparent reduces slightly */
                    }
                }
                
                chunk->sky_light[idx] = light;
            }
        }
    }
    
    chunk->dirty = true;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* World Save/Load (Stub)                                                    */
/* ------------------------------------------------------------------------- */

int world_save(World* world, const char* path)
{
    (void)world;
    (void)path;
    /* TODO: Implement chunk serialization */
    return 0;
}

int world_load(World* world, const char* path)
{
    (void)world;
    (void)path;
    /* TODO: Implement chunk deserialization */
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Statistics and Iteration                                                  */
/* ------------------------------------------------------------------------- */

void world_get_stats(const World* world, WorldStats* out_stats)
{
    if (!world || !out_stats) return;
    
    out_stats->chunks_loaded = world->loaded_chunks;
    out_stats->chunks_dirty = 0;  /* TODO: Count dirty */
    out_stats->total_blocks_set = world->total_blocks_set;
    out_stats->cache_hits = world->cache_hits;
    out_stats->cache_misses = world->cache_misses;
}

int world_iterate_chunks(World* world, int (*callback)(Chunk*, void*), void* user_data)
{
    if (!world || !callback) return -1;
    
    for (uint32_t i = 0; i < CHUNK_HASH_SIZE; i++) {
        ChunkHashEntry* entry = &world->chunk_hash[i];
        if (entry->occupied) {
            int result = callback(entry->chunk, user_data);
            if (result != 0) return result;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Network Integration - Apply packets to World                              */
/* ------------------------------------------------------------------------- */

int world_mark_chunk_dirty(World* world, int32_t chunk_x, int32_t chunk_z, int flags)
{
    if (!world) return -1;
    
    Chunk* chunk = world_find_chunk(world, chunk_x, chunk_z);
    if (!chunk) return -1;
    
    /* Add dirty flags - we'll store them in the chunk's version field for now */
    /* In a real implementation, add a dirty_flags field to Chunk struct */
    chunk->version |= (flags & 0xFFFF);
    chunk->dirty = true;
    return 0;
}

int world_get_chunk_dirty_flags(const World* world, int32_t chunk_x, int32_t chunk_z)
{
    if (!world) return 0;
    
    Chunk* chunk = world_find_chunk((World*)world, chunk_x, chunk_z);
    if (!chunk) return 0;
    
    return chunk->version & 0xFFFF;
}

int world_clear_chunk_dirty(World* world, int32_t chunk_x, int32_t chunk_z, int flags)
{
    if (!world) return -1;
    
    Chunk* chunk = world_find_chunk(world, chunk_x, chunk_z);
    if (!chunk) return -1;
    
    chunk->version &= ~(flags & 0xFFFF);
    return 0;
}

int world_apply_chunk_sections(World* world, Chunk* chunk, const ChunkDataPacket* packet)
{
    if (!world || !chunk || !packet) return -1;
    
    for (int s = 0; s < packet->section_count; s++) {
        const ChunkSectionData* section = &packet->sections[s];
        
        /* Only process sections that belong to this chunk Y range */
        /* Section Y is the chunk section Y coordinate (-4 to 19 for 256 height) */
        /* Our chunks are full height, so all sections apply */
        
        if (!section->non_air_blocks_present) {
            /* Empty section - clear all blocks */
            for (int i = 0; i < CHUNK_VOLUME; i++) {
                chunk->blocks[i] = BLOCK_AIR;
                chunk->block_light[i] = 0;
                chunk->sky_light[i] = 15;
                chunk->states[i] = 0;
            }
            continue;
        }
        
        /* Decode bit-packed data into block array */
        BlockID* decoded_blocks = malloc(CHUNK_VOLUME * sizeof(BlockID));
        if (!decoded_blocks) return -1;
        
        decode_bitpacked_section(section->data, section->data_len,
                                  section->bits_per_block, CHUNK_VOLUME,
                                  section->palette, section->palette_size,
                                  decoded_blocks);
        
        /* Copy decoded blocks to chunk */
        for (int i = 0; i < CHUNK_VOLUME; i++) {
            chunk->blocks[i] = decoded_blocks[i];
            
            /* Set basic state flags */
            if (decoded_blocks[i] != BLOCK_AIR) {
                chunk->states[i] |= BLOCK_FLAG_SOLID;
                if (decoded_blocks[i] == BLOCK_WATER || decoded_blocks[i] == BLOCK_LAVA) {
                    chunk->states[i] |= BLOCK_FLAG_LIQUID | BLOCK_FLAG_TRANSPARENT;
                } else if (decoded_blocks[i] == BLOCK_GLASS || decoded_blocks[i] == BLOCK_LEAVES) {
                    chunk->states[i] |= BLOCK_FLAG_TRANSPARENT;
                }
            } else {
                chunk->states[i] = 0;
            }
        }
        
        free(decoded_blocks);
    }
    
    chunk->generated = true;
    chunk->dirty = true;
    chunk->version++;
    
    return 0;
}

int world_apply_chunk_data(World* world, const ChunkDataPacket* packet, int dirty_flags)
{
    if (!world || !packet) return -1;
    if (dirty_flags == 0) dirty_flags = CHUNK_DIRTY_ALL;
    
    /* Get or create the chunk */
    Chunk* chunk = NULL;
    int result = world_get_chunk(world, packet->chunk_x, packet->chunk_z, &chunk);
    if (result != 0) return result;
    
    /* Apply sections */
    result = world_apply_chunk_sections(world, chunk, packet);
    if (result != 0) return result;
    
    /* Mark dirty */
    world_mark_chunk_dirty(world, packet->chunk_x, packet->chunk_z, dirty_flags);
    
    return 0;
}

int world_apply_block_update(World* world, int32_t x, int32_t y, int32_t z,
                              int32_t block_id, int dirty_flags)
{
    if (!world) return -1;
    if (dirty_flags == 0) dirty_flags = CHUNK_DIRTY_ALL;
    
    int result = world_set_block(world, x, y, z, block_id);
    if (result != 0) return result;
    
    ChunkPos cp = world_to_chunk_pos(x, z);
    world_mark_chunk_dirty(world, cp.x, cp.z, dirty_flags);
    
    return 0;
}

int world_apply_multi_block_change(World* world, int32_t chunk_x, int32_t chunk_z,
                                    const MultiBlockChangeRecord* records,
                                    int32_t record_count, int dirty_flags)
{
    if (!world || !records || record_count <= 0) return -1;
    if (dirty_flags == 0) dirty_flags = CHUNK_DIRTY_ALL;
    
    int result = 0;
    for (int i = 0; i < record_count; i++) {
        const MultiBlockChangeRecord* rec = &records[i];
        result = world_set_block(world, rec->x, rec->y, rec->z, rec->block_id);
        if (result != 0) return result;
    }
    
    world_mark_chunk_dirty(world, chunk_x, chunk_z, dirty_flags);
    
    return 0;
}