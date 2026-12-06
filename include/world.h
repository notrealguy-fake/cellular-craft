#ifndef CELLULAR_CRAFT_WORLD_H
#define CELLULAR_CRAFT_WORLD_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <glad/gl.h>
#include "math3d.h"
#include "protocol_26_3.h"  /* String255 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file world.h
 * @brief Voxel world with chunk-based storage and procedural generation.
 *
 * Features:
 * - 16x256x16 chunks (configurable height)
 * - Block IDs (uint16_t for 65535 block types)
 * - Light data (block light + sky light)
 * - Chunk coordinate hashing for O(1) lookup
 * - Thread-safe chunk access (external sync required)
 * - Procedural terrain generation (flat, hills, caves)
 *
 * Ownership model:
 * - World created by world_create() and owned by caller.
 * - Chunks managed internally, returned as pointers (valid until unload).
 * - All functions take explicit World*; no global state.
 */

/* Chunk dimensions */
#define CHUNK_SIZE_X 16
#define CHUNK_SIZE_Y 256  /* Build height */
#define CHUNK_SIZE_Z 16
#define CHUNK_VOLUME (CHUNK_SIZE_X * CHUNK_SIZE_Y * CHUNK_SIZE_Z)

/* Block ID type (0 = air) */
typedef uint16_t BlockID;

/* Light levels (0-15) */
typedef uint8_t LightLevel;

/* Special block IDs */
#define BLOCK_AIR 0
#define BLOCK_STONE 1
#define BLOCK_GRASS_BLOCK 2
#define BLOCK_DIRT 3
#define BLOCK_COBBLESTONE 4
#define BLOCK_PLANKS 5
#define BLOCK_SAPLING 6
#define BLOCK_BEDROCK 7
#define BLOCK_WATER 8
#define BLOCK_LAVA 9
#define BLOCK_SAND 12
#define BLOCK_GRAVEL 13
#define BLOCK_GOLD_ORE 14
#define BLOCK_IRON_ORE 15
#define BLOCK_COAL_ORE 16
#define BLOCK_LOG 17
#define BLOCK_LEAVES 18
#define BLOCK_SPONGE 19
#define BLOCK_GLASS 20
#define BLOCK_LAPIS_ORE 21
#define BLOCK_LAPIS_BLOCK 22
#define BLOCK_DISPENSER 23
#define BLOCK_SANDSTONE 24
#define BLOCK_NOTE_BLOCK 25
#define BLOCK_BED 26
#define BLOCK_POWERED_RAIL 27
#define BLOCK_DETECTOR_RAIL 28
#define BLOCK_PISTON 29
#define BLOCK_WOOL 35
#define BLOCK_DANDELION 37
#define BLOCK_POPPY 38
#define BLOCK_BROWN_MUSHROOM 39
#define BLOCK_RED_MUSHROOM 40
#define BLOCK_GOLD_BLOCK 41
#define BLOCK_IRON_BLOCK 42
#define BLOCK_DOUBLE_STONE_SLAB 43
#define BLOCK_STONE_SLAB 44
#define BLOCK_BRICK_BLOCK 45
#define BLOCK_TNT 46
#define BLOCK_BOOKSHELF 47
#define BLOCK_MOSSY_COBBLESTONE 48
#define BLOCK_OBSIDIAN 49
#define BLOCK_TORCH 50
#define BLOCK_FIRE 51
#define BLOCK_SPAWNER 52
#define BLOCK_OAK_STAIRS 53
#define BLOCK_CHEST 54
#define BLOCK_REDSTONE_WIRE 55
#define BLOCK_DIAMOND_ORE 56
#define BLOCK_DIAMOND_BLOCK 57
#define BLOCK_CRAFTING_TABLE 58
#define BLOCK_FARMLAND 60
#define BLOCK_FURNACE 61
#define BLOCK_LADDER 65
#define BLOCK_RAIL 66
#define BLOCK_STONE_STAIRS 67
#define BLOCK_WALL_SIGN 68
#define BLOCK_LEVER 69
#define BLOCK_STONE_PRESSURE_PLATE 70
#define BLOCK_IRON_DOOR 71
#define BLOCK_WOODEN_PRESSURE_PLATE 72
#define BLOCK_REDSTONE_ORE 73
#define BLOCK_REDSTONE_TORCH 75
#define BLOCK_STONE_BUTTON 77
#define BLOCK_SNOW_LAYER 78
#define BLOCK_ICE 79
#define BLOCK_SNOW 80
#define BLOCK_CACTUS 81
#define BLOCK_CLAY 82
#define BLOCK_SUGAR_CANE 83
#define BLOCK_JUKEBOX 84
#define BLOCK_FENCE 85
#define BLOCK_PUMPKIN 86
#define BLOCK_NETHERRACK 87
#define BLOCK_SOUL_SAND 88
#define BLOCK_GLOWSTONE 89
#define BLOCK_VINE 106
#define BLOCK_FLOWER 110
#define BLOCK_NETHER_PORTAL 90
#define BLOCK_JACK_O_LANTERN 91
#define BLOCK_CAKE 92
#define BLOCK_REPEATER 93
#define BLOCK_STAINED_GLASS 95
#define BLOCK_TRAPDOOR 96
#define BLOCK_MONSTER_SPAWNER 97
#define BLOCK_STONE_BRICKS 98
#define BLOCK_BROWN_MUSHROOM_BLOCK 99
#define BLOCK_RED_MUSHROOM_BLOCK 100
#define BLOCK_IRON_BARS 101
#define BLOCK_GLASS_PANE 102
#define BLOCK_MELON 103
#define BLOCK_FENCE_GATE 107
#define BLOCK_BRICK_STAIRS 108
#define BLOCK_STONE_BRICK_STAIRS 109
#define BLOCK_MYCELIUM 110
#define BLOCK_LILY_PAD 111
#define BLOCK_NETHER_BRICK 112
#define BLOCK_NETHER_BRICK_FENCE 113
#define BLOCK_NETHER_BRICK_STAIRS 114
#define BLOCK_ENCHANTING_TABLE 116
#define BLOCK_BREWING_STAND 117
#define BLOCK_CAULDRON 118
#define BLOCK_END_PORTAL 119
#define BLOCK_END_PORTAL_FRAME 120
#define BLOCK_END_STONE 121
#define BLOCK_DRAGON_EGG 122
#define BLOCK_REDSTONE_LAMP 123
#define BLOCK_DOUBLE_WOODEN_SLAB 124
#define BLOCK_WOODEN_SLAB 125
#define BLOCK_COCOA 127
#define BLOCK_SANDSTONE_STAIRS 128
#define BLOCK_EMERALD_ORE 129
#define BLOCK_ENDER_CHEST 130
#define BLOCK_TRIPWIRE_HOOK 131
#define BLOCK_TRIPWIRE 132
#define BLOCK_EMERALD_BLOCK 133
#define BLOCK_SPRUCE_STAIRS 134
#define BLOCK_BIRCH_STAIRS 135
#define BLOCK_JUNGLE_STAIRS 136
#define BLOCK_COMMAND_BLOCK 137
#define BLOCK_BEACON 138
#define BLOCK_COBBLESTONE_WALL 139
#define BLOCK_FLOWER_POT 140
#define BLOCK_CARROTS 141
#define BLOCK_POTATOES 142
#define BLOCK_WOODEN_BUTTON 143
#define BLOCK_SKULL 144
#define BLOCK_ANVIL 145
#define BLOCK_TRAPPED_CHEST 146
#define BLOCK_LIGHT_WEIGHTED_PRESSURE_PLATE 147
#define BLOCK_HEAVY_WEIGHTED_PRESSURE_PLATE 148
#define BLOCK_REDSTONE_COMPARATOR 149
#define BLOCK_DAYLIGHT_SENSOR 151
#define BLOCK_REDSTONE_BLOCK 152
#define BLOCK_QUARTZ_ORE 153
#define BLOCK_HOPPER 154
#define BLOCK_QUARTZ_BLOCK 155
#define BLOCK_QUARTZ_STAIRS 156
#define BLOCK_ACTIVATOR_RAIL 157
#define BLOCK_DROPPER 158
#define BLOCK_WHITE_TERRACOTTA 159
#define BLOCK_ORANGE_TERRACOTTA 160
#define BLOCK_MAGENTA_TERRACOTTA 161
#define BLOCK_LIGHT_BLUE_TERRACOTTA 162
#define BLOCK_YELLOW_TERRACOTTA 163
#define BLOCK_LIME_TERRACOTTA 164
#define BLOCK_PINK_TERRACOTTA 165
#define BLOCK_GRAY_TERRACOTTA 166
#define BLOCK_SILVER_TERRACOTTA 167
#define BLOCK_CYAN_TERRACOTTA 168
#define BLOCK_PURPLE_TERRACOTTA 169
#define BLOCK_BLUE_TERRACOTTA 170
#define BLOCK_BROWN_TERRACOTTA 171
#define BLOCK_GREEN_TERRACOTTA 172
#define BLOCK_RED_TERRACOTTA 173
#define BLOCK_BLACK_TERRACOTTA 174
#define BLOCK_BARRIER 175
#define BLOCK_IRON_TRAPDOOR 167
#define BLOCK_HAY_BLOCK 170
#define BLOCK_WHITE_CARPET 171
#define BLOCK_ORANGE_CARPET 172
#define BLOCK_MAGENTA_CARPET 173
#define BLOCK_LIGHT_BLUE_CARPET 174
#define BLOCK_YELLOW_CARPET 175
#define BLOCK_LIME_CARPET 176
#define BLOCK_PINK_CARPET 177
#define BLOCK_GRAY_CARPET 178
#define BLOCK_SILVER_CARPET 179
#define BLOCK_CYAN_CARPET 180
#define BLOCK_PURPLE_CARPET 181
#define BLOCK_BLUE_CARPET 182
#define BLOCK_BROWN_CARPET 183
#define BLOCK_GREEN_CARPET 184
#define BLOCK_RED_CARPET 185
#define BLOCK_BLACK_CARPET 186
#define BLOCK_SUNFLOWER 187
#define BLOCK_LILAC 188
#define BLOCK_ROSE_BUSH 189
#define BLOCK_PEONY 190
#define BLOCK_TALL_GRASS 191
#define BLOCK_DEAD_BUSH 192

/* Block state flags */
typedef uint8_t BlockStateFlags;
#define BLOCK_FLAG_SOLID       0x01  /* Blocks movement */
#define BLOCK_FLAG_TRANSPARENT 0x02  /* Transparent to light */
#define BLOCK_FLAG_LIQUID      0x04  /* Water/lava */
#define BLOCK_FLAG_FLAMMABLE   0x08  /* Can burn */
#define BLOCK_FLAG_CLIMBABLE   0x10  /* Ladder/vine */
#define BLOCK_FLAG_REPLACEABLE 0x20  /* Tall grass, flowers */

/* Chunk coordinates (chunk space) */
typedef struct ChunkPos {
    int32_t x, z;
} ChunkPos;

/* Block position (world space) */
typedef struct BlockPos {
    int32_t x, y, z;
} BlockPos;

/* Chunk data structure */
typedef struct Chunk {
    ChunkPos pos;                    /* Chunk coordinates */
    BlockID blocks[CHUNK_VOLUME];    /* Block IDs (0 = air) */
    LightLevel block_light[CHUNK_VOLUME];  /* Block light (0-15) */
    LightLevel sky_light[CHUNK_VOLUME];    /* Sky light (0-15) */
    BlockStateFlags states[CHUNK_VOLUME];  /* Block state flags */
    bool dirty;                      /* Needs save/mesh rebuild */
    bool generated;                  /* Terrain generated */
    uint32_t version;                /* Chunk version for networking */
    uint64_t last_access;            /* LRU timestamp */
} Chunk;

/* World configuration */
typedef struct WorldConfig {
    int32_t build_height;            /* World height in blocks (default: 256) */
    int32_t sea_level;               /* Sea level (default: 63) */
    int32_t seed;                    /* World seed (0 = random) */
    int32_t chunk_cache_size;        /* Max chunks in memory (default: 1024) */
    bool generate_structures;        /* Generate trees, villages, etc. */
    float biome_scale;               /* Biome noise scale */
    float terrain_scale;             /* Terrain noise scale */
} WorldConfig;

extern const WorldConfig WORLD_DEFAULT_CONFIG;

/* World handle */
typedef struct World World;

/**
 * @brief Create a new world with configuration.
 *
 * @param config World configuration (may be NULL for defaults).
 * @param out_world Pointer to receive created world.
 * @return 0 on success, non-zero on failure.
 */
int world_create(const WorldConfig* config, World** out_world);

/**
 * @brief Destroy world and free all chunks.
 *
 * @param world World to destroy (may be NULL).
 */
void world_destroy(World* world);

/**
 * @brief Get block at world position.
 *
 * @param world World context.
 * @param x World X coordinate.
 * @param y World Y coordinate.
 * @param z World Z coordinate.
 * @return Block ID (BLOCK_AIR if out of bounds or chunk not loaded).
 */
BlockID world_get_block(const World* world, int32_t x, int32_t y, int32_t z);

/**
 * @brief Get block at world position (BlockPos).
 */
BlockID world_get_block_pos(const World* world, const BlockPos* pos);

/**
 * @brief Set block at world position.
 *
 * Loads chunk if not loaded (within cache limits).
 *
 * @param world World context.
 * @param x World X coordinate.
 * @param y World Y coordinate.
 * @param z World Z coordinate.
 * @param block Block ID to set.
 * @return 0 on success, non-zero on failure (OOM, out of bounds).
 */
int world_set_block(World* world, int32_t x, int32_t y, int32_t z, BlockID block);

/**
 * @brief Set block at world position (BlockPos).
 */
int world_set_block_pos(World* world, const BlockPos* pos, BlockID block);

/**
 * @brief Get world build height.
 *
 * @param world World context.
 * @return Build height in blocks (default 256).
 */
int32_t world_get_build_height(const World* world);

/**
 * @brief Get light level at position.
 *
 * @param world World context.
 * @param x World X coordinate.
 * @param y World Y coordinate.
 * @param z World Z coordinate.
 * @param out_block_light Pointer to receive block light (may be NULL).
 * @param out_sky_light Pointer to receive sky light (may be NULL).
 * @return 0 on success, non-zero if chunk not loaded.
 */
int world_get_light(const World* world, int32_t x, int32_t y, int32_t z,
                    LightLevel* out_block_light, LightLevel* out_sky_light);

/**
 * @brief Set light level at position.
 *
 * @param world World context.
 * @param x World X coordinate.
 * @param y World Y coordinate.
 * @param z World Z coordinate.
 * @param block_light Block light level (0-15).
 * @param sky_light Sky light level (0-15).
 * @return 0 on success, non-zero on failure.
 */
int world_set_light(World* world, int32_t x, int32_t y, int32_t z,
                    LightLevel block_light, LightLevel sky_light);

/**
 * @brief Get chunk at chunk coordinates (loads if not loaded).
 *
 * @param world World context.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @param out_chunk Pointer to receive chunk pointer (valid until unload).
 * @return 0 on success, non-zero on failure.
 */
int world_get_chunk(World* world, int32_t chunk_x, int32_t chunk_z, Chunk** out_chunk);

/**
 * @brief Get chunk at chunk position.
 */
int world_get_chunk_pos(World* world, const ChunkPos* pos, Chunk** out_chunk);

/**
 * @brief Unload chunk at chunk coordinates.
 *
 * Saves if dirty, removes from cache.
 *
 * @param world World context.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @return 0 on success, non-zero if not loaded.
 */
int world_unload_chunk(World* world, int32_t chunk_x, int32_t chunk_z);

/**
 * @brief Convert world position to chunk position.
 */
static inline ChunkPos world_to_chunk_pos(int32_t x, int32_t z)
{
    ChunkPos p;
    p.x = x >= 0 ? x / CHUNK_SIZE_X : (x - CHUNK_SIZE_X + 1) / CHUNK_SIZE_X;
    p.z = z >= 0 ? z / CHUNK_SIZE_Z : (z - CHUNK_SIZE_Z + 1) / CHUNK_SIZE_Z;
    return p;
}

/**
 * @brief Convert chunk position to world position (min corner).
 */
static inline BlockPos chunk_pos_to_world(const ChunkPos* cp)
{
    BlockPos p;
    p.x = cp->x * CHUNK_SIZE_X;
    p.y = 0;
    p.z = cp->z * CHUNK_SIZE_Z;
    return p;
}

/**
 * @brief Convert world position to local chunk coordinates (0-15).
 */
static inline void world_to_local(int32_t x, int32_t y, int32_t z,
                                   int32_t* lx, int32_t* ly, int32_t* lz)
{
    if (lx) *lx = (x % CHUNK_SIZE_X + CHUNK_SIZE_X) % CHUNK_SIZE_X;
    if (ly) *ly = y;
    if (lz) *lz = (z % CHUNK_SIZE_Z + CHUNK_SIZE_Z) % CHUNK_SIZE_Z;
}

/**
 * @brief Get block index in chunk array from local coordinates.
 */
static inline size_t chunk_block_index(int32_t lx, int32_t ly, int32_t lz)
{
    return (size_t)ly * (CHUNK_SIZE_X * CHUNK_SIZE_Z) +
           (size_t)lz * CHUNK_SIZE_X + (size_t)lx;
}

/**
 * @brief Check if position is within world bounds.
 */
static inline bool world_in_bounds(const WorldConfig* config, int32_t x, int32_t y, int32_t z)
{
    return y >= 0 && y < config->build_height;
}

/**
 * @brief Get biome at position (for generation).
 *
 * @param world World context.
 * @param x World X coordinate.
 * @param z World Z coordinate.
 * @return Biome ID (0 = plains, 1 = forest, etc.).
 */
int world_get_biome(const World* world, int32_t x, int32_t z);

/**
 * @brief Generate terrain for a chunk (procedural).
 *
 * @param world World context.
 * @param chunk Chunk to generate (must have valid pos).
 * @return 0 on success, non-zero on failure.
 */
int world_generate_chunk(World* world, Chunk* chunk);

/**
 * @brief Generate structures in chunk (trees, etc.).
 *
 * @param world World context.
 * @param chunk Chunk to populate.
 * @return 0 on success.
 */
int world_generate_structures(World* world, Chunk* chunk);

/**
 * @brief Recalculate sky light for chunk column.
 *
 * @param world World context.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @return 0 on success.
 */
int world_recalc_sky_light(World* world, int32_t chunk_x, int32_t chunk_z);

/**
 * @brief Save all dirty chunks to disk.
 *
 * @param world World context.
 * @param path Directory path.
 * @return 0 on success.
 */
int world_save(World* world, const char* path);

/**
 * @brief Load world from disk.
 *
 * @param world World context.
 * @param path Directory path.
 * @return 0 on success.
 */
int world_load(World* world, const char* path);

/**
 * @brief Get world statistics.
 */
typedef struct WorldStats {
    uint32_t chunks_loaded;
    uint32_t chunks_dirty;
    uint64_t total_blocks_set;
    uint64_t cache_hits;
    uint64_t cache_misses;
} WorldStats;

void world_get_stats(const World* world, WorldStats* out_stats);

/**
 * @brief Iterate loaded chunks (for rendering/saving).
 *
 * @param world World context.
 * @param callback Called for each chunk (return non-zero to stop).
 * @param user_data User data.
 * @return 0 on success.
 */
int world_iterate_chunks(World* world, int (*callback)(Chunk*, void*), void* user_data);

/* ------------------------------------------------------------------------- */
/* Network Integration - Apply packets to World                              */
/* ------------------------------------------------------------------------- */

/* Chunk dirty flags for remeshing */
typedef enum ChunkDirtyFlags {
    CHUNK_DIRTY_NONE     = 0,
    CHUNK_DIRTY_BLOCKS   = 1 << 0,  /* Block data changed */
    CHUNK_DIRTY_LIGHT    = 1 << 1,  /* Light data changed */
    CHUNK_DIRTY_MESH     = 1 << 2,  /* Mesh needs rebuild */
    CHUNK_DIRTY_ALL      = CHUNK_DIRTY_BLOCKS | CHUNK_DIRTY_LIGHT | CHUNK_DIRTY_MESH
} ChunkDirtyFlags;

/**
 * @brief Apply parsed Chunk Data packet to world.
 *
 * Decodes paletted/bit-packed block sections and writes to world chunks.
 * Marks affected chunks as dirty for remeshing.
 *
 * @param world World context.
 * @param packet Parsed chunk data packet.
 * @param dirty_flags OR of ChunkDirtyFlags to apply (default: CHUNK_DIRTY_ALL).
 * @return 0 on success, non-zero on failure.
 */
int world_apply_chunk_data(World* world, const ChunkDataPacket* packet, int dirty_flags);

/**
 * @brief Apply Block Update packet to world.
 *
 * Sets a single block at the given position.
 * Marks the affected chunk as dirty for remeshing.
 *
 * @param world World context.
 * @param x Block X coordinate.
 * @param y Block Y coordinate.
 * @param z Block Z coordinate.
 * @param block_id Block state ID.
 * @param dirty_flags OR of ChunkDirtyFlags to apply.
 * @return 0 on success, non-zero on failure.
 */
int world_apply_block_update(World* world, int32_t x, int32_t y, int32_t z,
                              int32_t block_id, int dirty_flags);

/**
 * @brief Apply Multi-Block Change packet to world.
 *
 * Sets multiple blocks within a chunk.
 * Marks the affected chunk as dirty for remeshing.
 *
 * @param world World context.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @param records Array of block changes.
 * @param record_count Number of records.
 * @param dirty_flags OR of ChunkDirtyFlags to apply.
 * @return 0 on success, non-zero on failure.
 */
int world_apply_multi_block_change(World* world, int32_t chunk_x, int32_t chunk_z,
                                    const MultiBlockChangeRecord* records,
                                    int32_t record_count, int dirty_flags);

/**
 * @brief Mark a chunk as dirty for remeshing.
 *
 * @param world World context.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @param flags OR of ChunkDirtyFlags.
 * @return 0 on success, non-zero if chunk not loaded.
 */
int world_mark_chunk_dirty(World* world, int32_t chunk_x, int32_t chunk_z, int flags);

/**
 * @brief Check if a chunk is marked dirty.
 *
 * @param world World context.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @return Dirty flags, or 0 if not loaded/not dirty.
 */
int world_get_chunk_dirty_flags(const World* world, int32_t chunk_x, int32_t chunk_z);

/**
 * @brief Clear dirty flags for a chunk (after remeshing).
 *
 * @param world World context.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @param flags Flags to clear.
 * @return 0 on success.
 */
int world_clear_chunk_dirty(World* world, int32_t chunk_x, int32_t chunk_z, int flags);

/**
 * @brief Apply ChunkDataPacket sections to chunk, decoding bit-packed data.
 *
 * Internal helper used by world_apply_chunk_data.
 *
 * @param world World context.
 * @param chunk Target chunk.
 * @param packet Parsed chunk data packet.
 * @return 0 on success.
 */
int world_apply_chunk_sections(World* world, Chunk* chunk, const ChunkDataPacket* packet);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_WORLD_H */