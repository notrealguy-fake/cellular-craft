#include "mesh.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

/* Platform-specific OpenGL includes */
#if defined(_WIN32)
    #include <windows.h>
    #include <glad/gl.h>
#else
    #include <glad/gl.h>
#endif

/* ------------------------------------------------------------------------- */
/* Internal Constants                                                        */
/* ------------------------------------------------------------------------- */

#define MESH_DEFAULT_VERTEX_CAPACITY 65536
#define MESH_DEFAULT_INDEX_CAPACITY  65536

/* Face normal vectors (unit cube at origin) */
const Vec3 FACE_NORMALS[FACE_COUNT] = {
    { 0.0f, -1.0f,  0.0f},  /* DOWN  (-Y) */
    { 0.0f,  1.0f,  0.0f},  /* UP    (+Y) */
    { 0.0f,  0.0f, -1.0f},  /* NORTH (-Z) */
    { 0.0f,  0.0f,  1.0f},  /* SOUTH (+Z) */
    {-1.0f,  0.0f,  0.0f},  /* WEST  (-X) */
    { 1.0f,  0.0f,  0.0f}   /* EAST  (+X) */
};

/* Face UV coordinates (0-1 for each corner, CCW) */
/* Each face: [u0,v0, u1,v1, u2,v2, u3,v3] */
const float FACE_UV[FACE_COUNT][8] = {
    /* DOWN  -Y */ {0,1, 1,1, 1,0, 0,0},
    /* UP    +Y */ {0,0, 1,0, 1,1, 0,1},
    /* NORTH -Z */ {1,0, 0,0, 0,1, 1,1},
    /* SOUTH +Z */ {0,0, 1,0, 1,1, 0,1},
    /* WEST  -X */ {1,0, 1,1, 0,1, 0,0},
    /* EAST  +X */ {0,0, 0,1, 1,1, 1,0},
};

/* Face vertex offsets for unit cube at origin (0,0,0) to (1,1,1) */
/* CCW order when viewed from outside */
const Vec3 FACE_VERTS[FACE_COUNT][4] = {
    /* DOWN  (-Y) */
    {{0,0,0}, {1,0,0}, {1,0,1}, {0,0,1}},
    /* UP    (+Y) */
    {{0,1,0}, {0,1,1}, {1,1,1}, {1,1,0}},
    /* NORTH (-Z) */
    {{1,0,0}, {0,0,0}, {0,1,0}, {1,1,0}},
    /* SOUTH (+Z) */
    {{0,0,1}, {1,0,1}, {1,1,1}, {0,1,1}},
    /* WEST  (-X) */
    {{0,0,1}, {0,0,0}, {0,1,0}, {0,1,1}},
    /* EAST  (+X) */
    {{1,0,0}, {1,0,1}, {1,1,1}, {1,1,0}},
};

/* Face AO corners for each vertex of each face */
/* Each vertex checks 3 neighboring voxels: side1, side2, corner */
/* Each of the 3 voxels has 3 coordinates (dx, dy, dz) = 9 ints per vertex */
const int FACE_AO_CORNERS[FACE_COUNT][4][9] = {
    /* DOWN (-Y) - vertex order: (0,0,0), (1,0,0), (1,0,1), (0,0,1) */
    {{0,-1,0,  -1,-1,0,  -1,-1,0},  /* v0: sideX, sideZ, corner */
     {1,-1,0,  0,-1,0,  0,-1,0},   /* v1: sideX, sideZ, corner */
     {1,-1,1,  0,-1,0,  0,-1,1},   /* v2: sideX, sideZ, corner */
     {0,-1,1,  -1,-1,0,  -1,-1,1}}, /* v3: sideX, sideZ, corner */
    
    /* UP (+Y) - vertex order: (0,1,0), (0,1,1), (1,1,1), (1,1,0) */
    {{0,1,0,  -1,1,0,  -1,1,0},  /* v0 */
     {0,1,1,  -1,1,0,  -1,1,1},  /* v1 */
     {1,1,1,  0,1,0,  0,1,1},    /* v2 */
     {1,1,0,  0,1,0,  0,1,0}},   /* v3 */
    
    /* NORTH (-Z) - vertex order: (1,0,0), (0,0,0), (0,1,0), (1,1,0) */
    {{1,0,0,  0,0,-1,  1,0,-1},  /* v0 */
     {0,0,0,  -1,0,0,  -1,0,-1}, /* v1 */
     {0,1,0,  -1,0,0,  -1,1,-1}, /* v2 */
     {1,1,0,  0,0,-1,  1,1,-1}}, /* v3 */
    
    /* SOUTH (+Z) - vertex order: (0,0,1), (1,0,1), (1,1,1), (0,1,1) */
    {{0,0,1,  -1,0,0,  -1,0,1},  /* v0 */
     {1,0,1,  0,0,-1,  1,0,1},   /* v1 */
     {1,1,1,  0,0,-1,  1,1,1},   /* v2 */
     {0,1,1,  -1,0,0,  -1,1,1}}, /* v3 */
    
    /* WEST (-X) - vertex order: (0,0,1), (0,0,0), (0,1,0), (0,1,1) */
    {{0,0,1,  0,0,-1,  0,0,1},  /* v0 */
     {0,0,0,  0,-1,0,  0,-1,0}, /* v1 */
     {0,1,0,  0,-1,0,  0,1,-1}, /* v2 */
     {0,1,1,  0,0,-1,  0,1,1}}, /* v3 */
    
    /* EAST (+X) - vertex order: (1,0,0), (1,0,1), (1,1,1), (1,1,0) */
    {{1,0,0,  0,0,-1,  1,0,-1},  /* v0 */
     {1,0,1,  0,0,0,  1,0,1},    /* v1 */
     {1,1,1,  0,0,0,  1,1,1},    /* v2 */
     {1,1,0,  0,0,-1,  1,1,-1}}, /* v3 */
};

/* Default configuration */
const MeshConfig MESH_DEFAULT_CONFIG = {
    .greedy_meshing = true,
    .ao_enabled = true,
    .smooth_lighting = false,
    .max_vertices = 0
};

/* ------------------------------------------------------------------------- */
/* Mesh Data Management                                                      */
/* ------------------------------------------------------------------------- */

int mesh_data_create(const MeshConfig* config, MeshData** out_mesh)
{
    if (!out_mesh) return -1;
    
    MeshData* mesh = calloc(1, sizeof(MeshData));
    if (!mesh) return -1;
    
    mesh->vertex_capacity = MESH_DEFAULT_VERTEX_CAPACITY;
    mesh->index_capacity = MESH_DEFAULT_INDEX_CAPACITY;
    
    mesh->vertices = malloc(mesh->vertex_capacity * sizeof(MeshVertex));
    mesh->indices = malloc(mesh->index_capacity * sizeof(uint32_t));
    
    if (!mesh->vertices || !mesh->indices) {
        free(mesh->vertices);
        free(mesh->indices);
        free(mesh);
        return -1;
    }
    
    *out_mesh = mesh;
    return 0;
}

void mesh_data_destroy(MeshData* mesh)
{
    if (!mesh) return;
    free(mesh->vertices);
    free(mesh->indices);
    free(mesh);
}

int mesh_data_reserve(MeshData* mesh, size_t vertex_count, size_t index_count)
{
    if (!mesh) return -1;
    
    if (vertex_count > mesh->vertex_capacity) {
        size_t new_cap = mesh->vertex_capacity * 2;
        while (new_cap < vertex_count) new_cap *= 2;
        
        MeshVertex* new_verts = realloc(mesh->vertices, new_cap * sizeof(MeshVertex));
        if (!new_verts) return -1;
        mesh->vertices = new_verts;
        mesh->vertex_capacity = new_cap;
    }
    
    if (index_count > mesh->index_capacity) {
        size_t new_cap = mesh->index_capacity * 2;
        while (new_cap < index_count) new_cap *= 2;
        
        uint32_t* new_idx = realloc(mesh->indices, new_cap * sizeof(uint32_t));
        if (!new_idx) return -1;
        mesh->indices = new_idx;
        mesh->index_capacity = new_cap;
    }
    
    return 0;
}

int mesh_data_add_quad(MeshData* mesh,
                        const MeshVertex* v0, const MeshVertex* v1,
                        const MeshVertex* v2, const MeshVertex* v3)
{
    if (!mesh || !v0 || !v1 || !v2 || !v3) return -1;
    
    size_t vcount = mesh->vertex_count;
    size_t icount = mesh->index_count;
    
    if (mesh_data_reserve(mesh, vcount + 4, icount + 6) != 0) {
        return -1;
    }
    
    mesh->vertices[vcount + 0] = *v0;
    mesh->vertices[vcount + 1] = *v1;
    mesh->vertices[vcount + 2] = *v2;
    mesh->vertices[vcount + 3] = *v3;
    
    mesh->indices[icount + 0] = (uint32_t)vcount;
    mesh->indices[icount + 1] = (uint32_t)vcount + 1;
    mesh->indices[icount + 2] = (uint32_t)vcount + 2;
    mesh->indices[icount + 3] = (uint32_t)vcount;
    mesh->indices[icount + 4] = (uint32_t)vcount + 2;
    mesh->indices[icount + 5] = (uint32_t)vcount + 3;
    
    mesh->vertex_count += 4;
    mesh->index_count += 6;
    
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Block Face Queries                                                        */
/* ------------------------------------------------------------------------- */

bool block_is_opaque(const World* world, int32_t x, int32_t y, int32_t z)
{
    if (!world) return true;
    if (y < 0 || y >= (int32_t)world->config.build_height) return true;
    
    BlockID bid = world_get_block(world, x, y, z);
    if (bid == BLOCK_AIR) return false;
    
    /* Transparent blocks */
    if (bid == BLOCK_WATER || bid == BLOCK_LAVA ||
        bid == BLOCK_GLASS || bid == BLOCK_LEAVES ||
        bid == BLOCK_FLOWER || bid == BLOCK_TALL_GRASS ||
        bid == BLOCK_TORCH || bid == BLOCK_REDSTONE_TORCH ||
        bid == BLOCK_LADDER || bid == BLOCK_VINE ||
        bid == BLOCK_SUGAR_CANE || bid == BLOCK_CACTUS ||
        bid == BLOCK_DEAD_BUSH || bid == BLOCK_SNOW_LAYER) {
        return false;
    }
    
    return true;
}

bool block_is_transparent(const World* world, int32_t x, int32_t y, int32_t z)
{
    if (!world) return false;
    if (y < 0 || y >= (int32_t)world->config.build_height) return false;
    
    BlockID bid = world_get_block(world, x, y, z);
    if (bid == BLOCK_AIR) return true;
    
    return !block_is_opaque(world, x, y, z);
}

int block_get_uv(BlockID block_id, BlockFace face,
                  float* out_u_min, float* out_v_min,
                  float* out_u_max, float* out_v_max)
{
    /* Simple texture atlas: 16x16 grid, each block gets one tile per face */
    /* For now, use a simple mapping */
    
    /* Atlas: 16 columns x 16 rows = 256 textures */
    /* Each texture: 1/16 = 0.0625 UV space */
    const float tile = 1.0f / 16.0f;
    
    /* Simple block ID mapping (expand as needed) */
    int col = 0, row = 0;
    
    switch (block_id) {
        case BLOCK_STONE: col = 1; row = 0; break;
        case BLOCK_GRASS_BLOCK:
            if (face == FACE_UP) { col = 0; row = 0; }
            else if (face == FACE_DOWN) { col = 2; row = 0; }
            else { col = 3; row = 0; }
            break;
        case BLOCK_DIRT: col = 2; row = 0; break;
        case BLOCK_COBBLESTONE: col = 0; row = 1; break;
        case BLOCK_PLANKS: col = 4; row = 0; break;
        case BLOCK_SAPLING: col = 6; row = 0; break;
        case BLOCK_BEDROCK: col = 1; row = 1; break;
        case BLOCK_WATER: col = 13; row = 1; break;
        case BLOCK_LAVA: col = 14; row = 1; break;
        case BLOCK_SAND: col = 2; row = 1; break;
        case BLOCK_GRAVEL: col = 3; row = 1; break;
        case BLOCK_GOLD_ORE: col = 4; row = 1; break;
        case BLOCK_IRON_ORE: col = 5; row = 1; break;
        case BLOCK_COAL_ORE: col = 6; row = 1; break;
        case BLOCK_LOG:
            if (face == FACE_UP || face == FACE_DOWN) { col = 4; row = 1; }
            else { col = 5; row = 1; }
            break;
        case BLOCK_LEAVES: col = 7; row = 1; break;
        case BLOCK_SPONGE: col = 0; row = 2; break;
        case BLOCK_GLASS: col = 1; row = 2; break;
        case BLOCK_LAPIS_ORE: col = 2; row = 2; break;
        case BLOCK_LAPIS_BLOCK: col = 3; row = 2; break;
        case BLOCK_SANDSTONE: col = 0; row = 3; break;
        case BLOCK_WOOL: col = 1; row = 3; break;
        case BLOCK_GOLD_BLOCK: col = 2; row = 3; break;
        case BLOCK_IRON_BLOCK: col = 3; row = 3; break;
        case BLOCK_DIAMOND_ORE: col = 4; row = 2; break;
        case BLOCK_DIAMOND_BLOCK: col = 5; row = 3; break;
        case BLOCK_CRAFTING_TABLE: col = 6; row = 3; break;
        case BLOCK_FURNACE:
            if (face == FACE_NORTH) { col = 7; row = 2; }
            else { col = 6; row = 2; }
            break;
        case BLOCK_OBSIDIAN: col = 7; row = 3; break;
        case BLOCK_TORCH: col = 0; row = 4; break;
        case BLOCK_CHEST: col = 1; row = 4; break;
        case BLOCK_BOOKSHELF: col = 6; row = 4; break;
        case BLOCK_MOSSY_COBBLESTONE: col = 7; row = 4; break;
        default: col = 0; row = 0; break;
    }
    
    float u_min = col * tile;
    float v_min = row * tile;
    float u_max = u_min + tile;
    float v_max = v_min + tile;
    
    if (out_u_min) *out_u_min = u_min;
    if (out_v_min) *out_v_min = v_min;
    if (out_u_max) *out_u_max = u_max;
    if (out_v_max) *out_v_max = v_max;
    
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Ambient Occlusion                                                         */
/* ------------------------------------------------------------------------- */

int vertex_ao(const World* world, BlockFace face, int32_t x, int32_t y, int32_t z)
{
    if (!world || !world->config.ao_enabled) return 3;  /* Fully lit */
    
    int ao = 0;
    const int (*corners)[3] = FACE_AO_CORNERS[face];
    
    for (int i = 0; i < 4; i++) {
        int side1 = 0, side2 = 0, corner = 0;
        
        int32_t sx = x + corners[i][0];
        int32_t sy = y + corners[i][1];
        int32_t sz = z + corners[i][2];
        
        /* Check side1 (first two coords) */
        int32_t s1x = x + corners[i][0] / 2;
        int32_t s1y = y + corners[i][1] / 2;
        int32_t s1z = z + corners[i][2] / 2;
        if (!corners[i][0] && !corners[i][2]) { /* X and Z zero -> Y only */
            s1x = x; s1z = z; s1y = y + corners[i][1];
        } else if (!corners[i][0] && !corners[i][1]) { /* Y and Z zero -> X only */
            s1x = x + corners[i][0]; s1y = y; s1z = z;
        } else if (!corners[i][1] && !corners[i][2]) { /* X and Y zero -> Z only */
            s1x = x; s1y = y; s1z = z + corners[i][2];
        } else {
            /* General case: side1 is along first non-zero axis */
            if (corners[i][0] != 0) {
                s1x = x + (corners[i][0] > 0 ? 1 : -1);
                s1y = y; s1z = z;
            } else if (corners[i][1] != 0) {
                s1x = x; s1y = y + (corners[i][1] > 0 ? 1 : -1);
                s1z = z;
            } else {
                s1x = x; s1y = y; s1z = z + (corners[i][2] > 0 ? 1 : -1);
            }
        }
        
        if (block_is_opaque(world, s1x, s1y, s1z)) side1 = 1;
        
        /* Check side2 (second non-zero axis) */
        int32_t s2x = x, s2y = y, s2z = z;
        if (corners[i][0] != 0 && corners[i][1] != 0) {
            s2x = x; s2y = y + (corners[i][1] > 0 ? 1 : -1); s2z = z;
        } else if (corners[i][0] != 0 && corners[i][2] != 0) {
            s2x = x; s2y = y; s2z = z + (corners[i][2] > 0 ? 1 : -1);
        } else if (corners[i][1] != 0 && corners[i][2] != 0) {
            s2x = x + (corners[i][0] > 0 ? 1 : -1); s2y = y; s2z = z;
        }
        
        if (block_is_opaque(world, s2x, s2y, s2z)) side2 = 1;
        
        /* Check corner */
        int32_t cx = x + (corners[i][0] > 0 ? 1 : -1);
        int32_t cy = y + (corners[i][1] > 0 ? 1 : -1);
        int32_t cz = z + (corners[i][2] > 0 ? 1 : -1);
        
        if (block_is_opaque(world, cx, cy, cz)) corner = 1;
        
        /* AO = 3 - (side1 + side2 + corner) */
        int vertex_ao = 3 - side1 - side2 - corner;
        if (vertex_ao < 0) vertex_ao = 0;
        if (vertex_ao > 3) vertex_ao = 3;
        
        /* Pack AO into vertex (we'll combine all 4 vertices later) */
        /* For simplicity, return average AO for the face */
        ao += vertex_ao;
    }
    
    return ao / 4;  /* Average AO for face */
}

/* ------------------------------------------------------------------------- */
/* Mesh Generation                                                           */
/* ------------------------------------------------------------------------- */

static int build_face_vertices(const World* world, const Chunk* chunk,
                                BlockFace face, int32_t lx, int32_t ly, int32_t lz,
                                BlockID block_id, MeshVertex vertices[4])
{
    int32_t wx = chunk->pos.x * CHUNK_SIZE_X + lx;
    int32_t wy = ly;
    int32_t wz = chunk->pos.z * CHUNK_SIZE_Z + lz;
    
    /* Get UV for this block/face */
    float u_min, v_min, u_max, v_max;
    block_get_uv(block_id, face, &u_min, &v_min, &u_max, &v_max);
    
    /* Get light levels */
    LightLevel block_light = chunk->block_light[chunk_block_index(lx, ly, lz)];
    LightLevel sky_light = chunk->sky_light[chunk_block_index(lx, ly, lz)];
    
    /* Calculate AO for each vertex */
    int ao_values[4];
    int32_t vx[4], vy[4], vz[4];
    
    for (int i = 0; i < 4; i++) {
        vx[i] = wx + (int32_t)FACE_VERTS[face][i].x;
        vy[i] = wy + (int32_t)FACE_VERTS[face][i].y;
        vz[i] = wz + (int32_t)FACE_VERTS[face][i].z;
        ao_values[i] = vertex_ao(world, face, vx[i], vy[i], vz[i]);
    }
    
    /* Pack light and AO: block_light(4) | sky_light(4) | ao(24) */
    uint32_t light_ao = (block_light & 0xF) | ((sky_light & 0xF) << 4);
    light_ao |= ((ao_values[0] & 0x3) << 8) | ((ao_values[1] & 0x3) << 10) |
                ((ao_values[2] & 0x3) << 12) | ((ao_values[3] & 0x3) << 14);
    
    /* Build vertices */
    for (int i = 0; i < 4; i++) {
        const Vec3* vert = &FACE_VERTS[face][i];
        const float* uv = &FACE_UV[face][i * 2];
        
        vertices[i] = (MeshVertex){
            .x = wx + vert->x,
            .y = wy + vert->y,
            .z = wz + vert->z,
            .nx = FACE_NORMALS[face].x,
            .ny = FACE_NORMALS[face].y,
            .nz = FACE_NORMALS[face].z,
            .u = (i % 2 == 0) ? u_min : u_max,
            .v = (i < 2) ? v_min : v_max,
            .light_ao = light_ao,
            .block_id = block_id
        };
    }
    
    return 0;
}

int chunk_mesh_build(const World* world, const Chunk* chunk,
                      const MeshConfig* config, MeshData** out_mesh_data)
{
    if (!world || !chunk || !out_mesh_data) return -1;
    if (!chunk->generated) return -1;
    
    MeshConfig cfg = config ? *config : MESH_DEFAULT_CONFIG;
    
    MeshData* mesh = NULL;
    int result = mesh_data_create(&cfg, &mesh);
    if (result != 0) return result;
    
    /* Estimate capacity: up to 6 faces per block, 4 verts, 6 indices */
    size_t max_blocks = CHUNK_VOLUME;
    size_t est_verts = max_blocks * 6 * 4;  /* Upper bound */
    size_t est_idx = max_blocks * 6 * 6;
    mesh_data_reserve(mesh, est_verts, est_idx);
    
    MeshVertex verts[4];
    
    for (int32_t ly = 0; ly < CHUNK_SIZE_Y; ly++) {
        for (int32_t lz = 0; lz < CHUNK_SIZE_Z; lz++) {
            for (int32_t lx = 0; lx < CHUNK_SIZE_X; lx++) {
                size_t idx = chunk_block_index(lx, ly, lz);
                BlockID block_id = chunk->blocks[idx];
                
                if (block_id == BLOCK_AIR) continue;
                
                /* Check all 6 faces */
                for (BlockFace face = 0; face < FACE_COUNT; face++) {
                    int32_t nx = lx + (int32_t)FACE_NORMALS[face].x;
                    int32_t ny = ly + (int32_t)FACE_NORMALS[face].y;
                    int32_t nz = lz + (int32_t)FACE_NORMALS[face].z;
                    
                    bool neighbor_opaque = false;
                    
                    if (nx >= 0 && nx < CHUNK_SIZE_X &&
                        ny >= 0 && ny < CHUNK_SIZE_Y &&
                        nz >= 0 && nz < CHUNK_SIZE_Z) {
                        /* Neighbor in same chunk */
                        BlockID neighbor_id = chunk->blocks[chunk_block_index(nx, ny, nz)];
                        neighbor_opaque = (neighbor_id != BLOCK_AIR && 
                                          (neighbor_id != BLOCK_WATER && neighbor_id != BLOCK_LAVA &&
                                           neighbor_id != BLOCK_GLASS && neighbor_id != BLOCK_LEAVES));
                    } else {
                        /* Neighbor in adjacent chunk - query world */
                        int32_t wx = chunk->pos.x * CHUNK_SIZE_X + lx;
                        int32_t wy = ly;
                        int32_t wz = chunk->pos.z * CHUNK_SIZE_Z + lz;
                        int32_t nwx = wx + (int32_t)FACE_NORMALS[face].x;
                        int32_t nwy = wy + (int32_t)FACE_NORMALS[face].y;
                        int32_t nwz = wz + (int32_t)FACE_NORMALS[face].z;
                        neighbor_opaque = block_is_opaque(world, nwx, nwy, nwz);
                    }
                    
                    /* Also check for transparent neighbors (water, glass, leaves) */
                    if (!neighbor_opaque) {
                        /* Face is visible - build it */
                        result = build_face_vertices(world, chunk, face, lx, ly, lz, block_id, verts);
                        if (result != 0) {
                            mesh_data_destroy(mesh);
                            return result;
                        }
                        result = mesh_data_add_quad(mesh, &verts[0], &verts[1], &verts[2], &verts[3]);
                        if (result != 0) {
                            mesh_data_destroy(mesh);
                            return result;
                        }
                    }
                }
            }
        }
    }
    
    *out_mesh_data = mesh;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* GPU Mesh Upload                                                           */
/* ------------------------------------------------------------------------- */

int chunk_mesh_upload(const MeshData* mesh_data, const ChunkPos* chunk_pos,
                       ChunkMesh** out_mesh)
{
    if (!mesh_data || !chunk_pos || !out_mesh) return -1;
    if (mesh_data->vertex_count == 0 || mesh_data->index_count == 0) {
        /* Empty mesh - create empty handle */
        ChunkMesh* mesh = calloc(1, sizeof(ChunkMesh));
        if (!mesh) return -1;
        mesh->chunk_pos = *chunk_pos;
        mesh->index_count = 0;
        mesh->uploaded = true;
        *out_mesh = mesh;
        return 0;
    }
    
    ChunkMesh* mesh = calloc(1, sizeof(ChunkMesh));
    if (!mesh) return -1;
    
    mesh->chunk_pos = *chunk_pos;
    mesh->index_count = mesh_data->index_count;
    mesh->uploaded = true;
    mesh->dirty = false;
    
    glGenVertexArrays(1, &mesh->vao);
    glGenBuffers(1, &mesh->vbo);
    glGenBuffers(1, &mesh->ebo);
    
    glBindVertexArray(mesh->vao);
    
    glBindBuffer(GL_ARRAY_BUFFER, mesh->vbo);
    glBufferData(GL_ARRAY_BUFFER, 
                 mesh_data->vertex_count * sizeof(MeshVertex),
                 mesh_data->vertices, GL_STATIC_DRAW);
    
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 mesh_data->index_count * sizeof(uint32_t),
                 mesh_data->indices, GL_STATIC_DRAW);
    
    /* Vertex attributes */
    /* Location 0: Position (vec3) */
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, x));
    
    /* Location 1: Normal (vec3) */
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, nx));
    
    /* Location 2: UV (vec2) */
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, u));
    
    /* Location 3: Light/AO (packed uvec4) */
    glEnableVertexAttribArray(3);
    glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, sizeof(MeshVertex), (void*)offsetof(MeshVertex, light_ao));
    
    /* Location 4: Block ID (uint) */
    glEnableVertexAttribArray(4);
    glVertexAttribIPointer(4, 1, GL_UNSIGNED_INT, sizeof(MeshVertex), (void*)offsetof(MeshVertex, block_id));
    
    glBindVertexArray(0);
    
    *out_mesh = mesh;
    return 0;
}

int chunk_mesh_update(ChunkMesh* mesh, const MeshData* mesh_data)
{
    if (!mesh || !mesh_data || !mesh->uploaded) return -1;
    
    glBindVertexArray(mesh->vao);
    
    glBindBuffer(GL_ARRAY_BUFFER, mesh->vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 mesh_data->vertex_count * sizeof(MeshVertex),
                 mesh_data->vertices, GL_STATIC_DRAW);
    
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 mesh_data->index_count * sizeof(uint32_t),
                 mesh_data->indices, GL_STATIC_DRAW);
    
    mesh->index_count = mesh_data->index_count;
    mesh->dirty = false;
    
    glBindVertexArray(0);
    return 0;
}

int chunk_mesh_bind(const ChunkMesh* mesh)
{
    if (!mesh || !mesh->uploaded) return -1;
    glBindVertexArray(mesh->vao);
    return 0;
}

int chunk_mesh_unbind(void)
{
    glBindVertexArray(0);
    return 0;
}

int chunk_mesh_free(ChunkMesh* mesh)
{
    if (!mesh) return 0;
    
    if (mesh->vao) {
        glDeleteVertexArrays(1, &mesh->vao);
        mesh->vao = 0;
    }
    if (mesh->vbo) {
        glDeleteBuffers(1, &mesh->vbo);
        mesh->vbo = 0;
    }
    if (mesh->ebo) {
        glDeleteBuffers(1, &mesh->ebo);
        mesh->ebo = 0;
    }
    
    mesh->uploaded = false;
    mesh->index_count = 0;
    
    return 0;
}

void chunk_mesh_destroy(ChunkMesh* mesh)
{
    if (!mesh) return;
    chunk_mesh_free(mesh);
    free(mesh);
}

/* ------------------------------------------------------------------------- */
/* Greedy Meshing (Optional Enhancement)                                     */
/* ------------------------------------------------------------------------- */

/* TODO: Implement greedy meshing to merge coplanar quads of same block type */
/* This would significantly reduce vertex count for large flat surfaces */

int chunk_mesh_build_greedy(const World* world, const Chunk* chunk,
                             const MeshConfig* config, MeshData** out_mesh_data)
{
    /* Placeholder for greedy meshing implementation */
    /* For now, fall back to simple face culling */
    return chunk_mesh_build(world, chunk, config, out_mesh_data);
}
