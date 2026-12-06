#include "world.h"
#include "math3d.h"

#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Test world creation and configuration */
void test_world_create(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    assert(world != NULL);
    assert(world->config.build_height == CHUNK_SIZE_Y);
    assert(world->config.sea_level == 63);
    assert(world->config.chunk_cache_size == 1024);
    
    world_destroy(world);
    world_destroy(NULL);  /* Safe */
    printf("test_world_create passed\n");
}

/* Test world config */
void test_world_config(void)
{
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    config.build_height = 384;
    config.sea_level = 100;
    config.seed = 12345;
    config.chunk_cache_size = 2048;
    
    World* world = NULL;
    assert(world_create(&config, &world) == 0);
    assert(world->config.build_height == 384);
    assert(world->config.sea_level == 100);
    assert(world->config.seed == 12345);
    assert(world->config.chunk_cache_size == 2048);
    
    world_destroy(world);
    printf("test_world_config passed\n");
}

/* Test coordinate conversions */
void test_coord_conversions(void)
{
    /* World to chunk */
    ChunkPos cp = world_to_chunk_pos(0, 0);
    assert(cp.x == 0 && cp.z == 0);
    
    cp = world_to_chunk_pos(15, 15);
    assert(cp.x == 0 && cp.z == 0);
    
    cp = world_to_chunk_pos(16, 16);
    assert(cp.x == 1 && cp.z == 1);
    
    cp = world_to_chunk_pos(-1, -1);
    assert(cp.x == -1 && cp.z == -1);
    
    cp = world_to_chunk_pos(-16, -16);
    assert(cp.x == -1 && cp.z == -1);
    
    cp = world_to_chunk_pos(-17, -17);
    assert(cp.x == -2 && cp.z == -2);
    
    /* Chunk to world */
    BlockPos bp = chunk_pos_to_world(&(ChunkPos){0, 0});
    assert(bp.x == 0 && bp.z == 0);
    
    bp = chunk_pos_to_world(&(ChunkPos){1, -1});
    assert(bp.x == 16 && bp.z == -16);
    
    /* World to local */
    int32_t lx, ly, lz;
    world_to_local(0, 64, 0, &lx, &ly, &lz);
    assert(lx == 0 && ly == 64 && lz == 0);
    
    world_to_local(15, 100, 15, &lx, &ly, &lz);
    assert(lx == 15 && ly == 100 && lz == 15);
    
    world_to_local(16, 100, 16, &lx, &ly, &lz);
    assert(lx == 0 && ly == 100 && lz == 0);
    
    world_to_local(-1, 100, -1, &lx, &ly, &lz);
    assert(lx == 15 && ly == 100 && lz == 15);
    
    /* Chunk block index */
    size_t idx = chunk_block_index(0, 0, 0);
    assert(idx == 0);
    
    idx = chunk_block_index(15, 0, 0);
    assert(idx == 15);
    
    idx = chunk_block_index(0, 1, 0);
    assert(idx == CHUNK_SIZE_X * CHUNK_SIZE_Z);
    
    idx = chunk_block_index(0, 0, 1);
    assert(idx == CHUNK_SIZE_X);
    
    idx = chunk_block_index(15, 255, 15);
    assert(idx == CHUNK_VOLUME - 1);
    
    /* World bounds */
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    assert(world_in_bounds(&config, 0, 0, 0) == true);
    assert(world_in_bounds(&config, 0, 255, 0) == true);
    assert(world_in_bounds(&config, 0, 256, 0) == false);
    assert(world_in_bounds(&config, 0, -1, 0) == false);
    
    printf("test_coord_conversions passed\n");
}

/* Test block get/set */
void test_block_access(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    /* Set and get block */
    assert(world_set_block(world, 0, 64, 0, BLOCK_STONE) == 0);
    assert(world_get_block(world, 0, 64, 0) == BLOCK_STONE);
    
    assert(world_set_block(world, 100, 70, -50, BLOCK_DIRT) == 0);
    assert(world_get_block(world, 100, 70, -50) == BLOCK_DIRT);
    
    /* Overwrite block */
    assert(world_set_block(world, 0, 64, 0, BLOCK_GRASS_BLOCK) == 0);
    assert(world_get_block(world, 0, 64, 0) == BLOCK_GRASS_BLOCK);
    
    /* Out of bounds */
    assert(world_get_block(world, 0, 300, 0) == BLOCK_AIR);
    assert(world_set_block(world, 0, 300, 0, BLOCK_STONE) != 0);
    assert(world_get_block(world, 0, -1, 0) == BLOCK_AIR);
    assert(world_set_block(world, 0, -1, 0, BLOCK_STONE) != 0);
    
    /* BlockPos version */
    BlockPos pos = {10, 64, 20};
    assert(world_set_block_pos(world, &pos, BLOCK_COBBLESTONE) == 0);
    assert(world_get_block_pos(world, &pos) == BLOCK_COBBLESTONE);
    
    world_destroy(world);
    printf("test_block_access passed\n");
}

/* Test light access */
void test_light_access(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    /* Default light is 0 */
    LightLevel bl, sl;
    assert(world_get_light(world, 0, 64, 0, &bl, &sl) == 0);
    assert(bl == 0 && sl == 0);
    
    /* Set light */
    assert(world_set_light(world, 0, 64, 0, 10, 15) == 0);
    assert(world_get_light(world, 0, 64, 0, &bl, &sl) == 0);
    assert(bl == 10 && sl == 15);
    
    world_destroy(world);
    printf("test_light_access passed\n");
}

/* Test chunk access */
void test_chunk_access(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(chunk != NULL);
    assert(chunk->pos.x == 0 && chunk->pos.z == 0);
    assert(!chunk->generated);
    
    /* Get same chunk again */
    Chunk* chunk2 = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk2) == 0);
    assert(chunk2 == chunk);
    
    /* Get negative chunk */
    Chunk* chunk3 = NULL;
    assert(world_get_chunk(world, -1, 2, &chunk3) == 0);
    assert(chunk3->pos.x == -1 && chunk3->pos.z == 2);
    
    /* Unload chunk */
    assert(world_unload_chunk(world, 0, 0) == 0);
    Chunk* chunk4 = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk4) == 0);
    assert(chunk4 != chunk);  /* New chunk after unload */
    
    world_destroy(world);
    printf("test_chunk_access passed\n");
}

/* Test procedural generation */
void test_generation(void)
{
    World* world = NULL;
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    config.seed = 42;  /* Deterministic */
    assert(world_create(&config, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    
    /* Generate chunk */
    assert(world_generate_chunk(world, chunk) == 0);
    assert(chunk->generated);
    
    /* Check surface blocks */
    int32_t sea = world->config.sea_level;
    
    /* Find top block at (0, 0) in chunk */
    int32_t top_y = -1;
    for (int32_t ly = CHUNK_SIZE_Y - 1; ly >= 0; ly--) {
        size_t idx = chunk_block_index(0, ly, 0);
        if (chunk->blocks[idx] != BLOCK_AIR && chunk->blocks[idx] != BLOCK_WATER) {
            top_y = ly;
            break;
        }
    }
    
    assert(top_y >= 0);
    printf("  Top block at y=%d (sea=%d)\n", top_y, sea);
    
    /* Check surface block type */
    size_t idx = chunk_block_index(0, top_y, 0);
    if (top_y >= sea) {
        assert(chunk->blocks[idx] == BLOCK_GRASS_BLOCK);
    } else {
        assert(chunk->blocks[idx] == BLOCK_SAND);
    }
    
    /* Check subsurface */
    if (top_y > 0) {
        idx = chunk_block_index(0, top_y - 1, 0);
        assert(chunk->blocks[idx] == BLOCK_DIRT || chunk->blocks[idx] == BLOCK_SAND);
    }
    
    /* Check bedrock at bottom */
    idx = chunk_block_index(0, 0, 0);
    assert(chunk->blocks[idx] == BLOCK_BEDROCK);
    
    /* Check stone layers */
    bool found_stone = false;
    for (int32_t ly = top_y - 4; ly > 0; ly--) {
        idx = chunk_block_index(0, ly, 0);
        if (chunk->blocks[idx] == BLOCK_STONE) {
            found_stone = true;
            break;
        }
    }
    assert(found_stone);
    
    /* Sky light at surface should be 15 */
    assert(chunk->sky_light[chunk_block_index(0, top_y, 0)] == 15);
    
    world_destroy(world);
    printf("test_generation passed\n");
}

/* Test biome variation */
void test_biome(void)
{
    World* world = NULL;
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    config.seed = 123;
    assert(world_create(&config, &world) == 0);
    
    /* Sample biomes at different positions */
    int biome1 = world_get_biome(world, 0, 0);
    int biome2 = world_get_biome(world, 1000, 0);
    int biome3 = world_get_biome(world, 0, 1000);
    int biome4 = world_get_biome(world, -500, -500);
    
    assert(biome1 >= 0 && biome1 <= 3);
    assert(biome2 >= 0 && biome2 <= 3);
    assert(biome3 >= 0 && biome3 <= 3);
    assert(biome4 >= 0 && biome4 <= 3);
    
    printf("  Biomes: %d, %d, %d, %d\n", biome1, biome2, biome3, biome4);
    
    world_destroy(world);
    printf("test_biome passed\n");
}

/* Test structure generation */
void test_structures(void)
{
    World* world = NULL;
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    config.seed = 999;
    config.generate_structures = true;
    assert(world_create(&config, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    assert(world_generate_structures(world, chunk) == 0);
    
    /* Look for logs/leaves */
    bool found_log = false;
    bool found_leaves = false;
    for (int32_t ly = 0; ly < CHUNK_SIZE_Y; ly++) {
        for (int32_t lx = 0; lx < CHUNK_SIZE_X; lx++) {
            for (int32_t lz = 0; lz < CHUNK_SIZE_Z; lz++) {
                size_t idx = chunk_block_index(lx, ly, lz);
                if (chunk->blocks[idx] == BLOCK_LOG) found_log = true;
                if (chunk->blocks[idx] == BLOCK_LEAVES) found_leaves = true;
            }
        }
    }
    
    /* May or may not have trees depending on noise */
    printf("  Found log: %d, leaves: %d\n", found_log, found_leaves);
    
    world_destroy(world);
    printf("test_structures passed\n");
}

/* Test sky light recalculation */
void test_sky_light(void)
{
    World* world = NULL;
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    config.seed = 555;
    assert(world_create(&config, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    /* Recalculate sky light */
    assert(world_recalc_sky_light(world, 0, 0) == 0);
    
    /* Top surface should have sky light 15 */
    int32_t top_y = -1;
    for (int32_t ly = CHUNK_SIZE_Y - 1; ly >= 0; ly--) {
        size_t idx = chunk_block_index(0, ly, 0);
        if (chunk->blocks[idx] != BLOCK_AIR && chunk->blocks[idx] != BLOCK_WATER) {
            top_y = ly;
            break;
        }
    }
    
    size_t idx = chunk_block_index(0, top_y, 0);
    assert(chunk->sky_light[idx] == 15);
    
    /* Below surface should have reduced light */
    if (top_y > 0) {
        idx = chunk_block_index(0, top_y - 1, 0);
        assert(chunk->sky_light[idx] < 15);
    }
    
    world_destroy(world);
    printf("test_sky_light passed\n");
}

/* Test chunk iteration */
void test_chunk_iteration(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    /* Load several chunks */
    Chunk* chunks[5];
    for (int i = 0; i < 5; i++) {
        assert(world_get_chunk(world, i, 0, &chunks[i]) == 0);
    }
    
    int count = 0;
    int result = world_iterate_chunks(world, 
        [](Chunk* c, void* data) {
            int* cnt = (int*)data;
            (*cnt)++;
            return 0;
        }, &count);
    
    assert(result == 0);
    assert(count == 5);
    
    world_destroy(world);
    printf("test_chunk_iteration passed\n");
}

/* Test world stats */
void test_stats(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    WorldStats stats;
    world_get_stats(world, &stats);
    assert(stats.chunks_loaded == 0);
    assert(stats.total_blocks_set == 0);
    
    /* Set some blocks */
    world_set_block(world, 0, 64, 0, BLOCK_STONE);
    world_set_block(world, 10, 65, 10, BLOCK_DIRT);
    
    world_get_stats(world, &stats);
    assert(stats.total_blocks_set == 2);
    assert(stats.chunks_loaded >= 2);  /* At least 2 chunks loaded */
    
    world_destroy(world);
    printf("test_stats passed\n");
}

/* Test deterministic generation with same seed */
void test_deterministic(void)
{
    World* world1 = NULL;
    World* world2 = NULL;
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    config.seed = 4242;
    
    assert(world_create(&config, &world1) == 0);
    assert(world_create(&config, &world2) == 0);
    
    Chunk* chunk1 = NULL;
    Chunk* chunk2 = NULL;
    assert(world_get_chunk(world1, 5, -3, &chunk1) == 0);
    assert(world_get_chunk(world2, 5, -3, &chunk2) == 0);
    
    assert(world_generate_chunk(world1, chunk1) == 0);
    assert(world_generate_chunk(world2, chunk2) == 0);
    
    /* Compare blocks */
    for (int32_t ly = 0; ly < CHUNK_SIZE_Y; ly++) {
        for (int32_t lx = 0; lx < CHUNK_SIZE_X; lx++) {
            for (int32_t lz = 0; lz < CHUNK_SIZE_Z; lz++) {
                size_t idx = chunk_block_index(lx, ly, lz);
                assert(chunk1->blocks[idx] == chunk2->blocks[idx]);
            }
        }
    }
    
    world_destroy(world1);
    world_destroy(world2);
    printf("test_deterministic passed\n");
}

int main(void)
{
    test_world_create();
    test_world_config();
    test_coord_conversions();
    test_block_access();
    test_light_access();
    test_chunk_access();
    test_generation();
    test_biome();
    test_structures();
    test_sky_light();
    test_chunk_iteration();
    test_stats();
    test_deterministic();
    
    printf("\nAll world tests passed!\n");
    return 0;
}