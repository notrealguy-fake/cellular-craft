#ifndef CELLULAR_CRAFT_TEXTURE_ATLAS_H
#define CELLULAR_CRAFT_TEXTURE_ATLAS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file texture_atlas.h
 * @brief Block texture atlas system with stb_image loading and OpenGL texture array support.
 *
 * Features:
 * - Load PNG texture atlas using stb_image
 * - Generate OpenGL 2D texture array (preferred) or 2D atlas fallback
 * - Per-face UV mapping for block rendering
 * - Mipmap generation with anisotropic filtering
 * - Block ID to texture layer mapping
 *
 * Ownership model:
 * - TextureAtlas created by texture_atlas_create() and owned by caller.
 * - All functions take explicit TextureAtlas*; no global state.
 */

/* Texture atlas configuration */
typedef struct TextureAtlasConfig {
    const char* atlas_path;       /* Path to PNG atlas file */
    int tile_size;                /* Size of each tile in pixels (default: 16) */
    int atlas_width_tiles;        /* Number of tiles horizontally in atlas */
    int atlas_height_tiles;       /* Number of tiles vertically in atlas */
    bool use_texture_array;       /* Use GL_TEXTURE_2D_ARRAY (default: true) */
    bool generate_mipmaps;        /* Generate mipmaps (default: true) */
    bool anisotropic_filtering;   /* Enable anisotropic filtering (default: true) */
    float max_anisotropy;         /* Max anisotropy level (default: 16.0) */
} TextureAtlasConfig;

extern const TextureAtlasConfig TEXTURE_ATLAS_DEFAULT_CONFIG;

/* Texture atlas handle */
typedef struct TextureAtlas TextureAtlas;

/**
 * @brief Create a texture atlas from PNG file.
 *
 * Loads the PNG atlas using stb_image, creates OpenGL texture (array or 2D),
 * generates mipmaps, sets filtering parameters.
 *
 * @param config Atlas configuration (may be NULL for defaults).
 * @param out_atlas Pointer to receive created atlas.
 * @return 0 on success, non-zero on failure.
 */
int texture_atlas_create(const TextureAtlasConfig* config, TextureAtlas** out_atlas);

/**
 * @brief Destroy texture atlas and free GPU resources.
 *
 * @param atlas Texture atlas to destroy (may be NULL).
 */
void texture_atlas_destroy(TextureAtlas* atlas);

/**
 * @brief Bind texture atlas for rendering.
 *
 * Binds the texture array (or 2D texture) to texture unit 0.
 *
 * @param atlas Texture atlas to bind.
 * @return 0 on success, non-zero on failure.
 */
int texture_atlas_bind(const TextureAtlas* atlas);

/**
 * @brief Get texture array layer index for a block face.
 *
 * Maps block ID and face to the appropriate texture array layer.
 *
 * @param atlas Texture atlas.
 * @param block_id Block ID.
 * @param face Face index (0=DOWN, 1=UP, 2=NORTH, 3=SOUTH, 4=WEST, 5=EAST).
 * @return Texture array layer index, or -1 on error.
 */
int texture_atlas_get_layer(const TextureAtlas* atlas, uint16_t block_id, int face);

/**
 * @brief Get UV coordinates for a block face within its tile.
 *
 * Returns normalized UV coordinates (0-1) for the face within its tile.
 * Assumes each tile is a square in the atlas.
 *
 * @param atlas Texture atlas.
 * @param block_id Block ID.
 * @param face Face index.
 * @param out_u_min Output min U.
 * @param out_v_min Output min V.
 * @param out_u_max Output max U.
 * @param out_v_max Output max V.
 * @return 0 on success.
 */
int texture_atlas_get_face_uv(const TextureAtlas* atlas, uint16_t block_id, int face,
                               float* out_u_min, float* out_v_min,
                               float* out_u_max, float* out_v_max);

/**
 * @brief Get the OpenGL texture ID.
 *
 * @param atlas Texture atlas.
 * @return GLuint texture ID, or 0 if not created.
 */
uint32_t texture_atlas_get_id(const TextureAtlas* atlas);

/**
 * @brief Get atlas tile size in pixels.
 */
int texture_atlas_get_tile_size(const TextureAtlas* atlas);

/**
 * @brief Get atlas dimensions in tiles.
 */
void texture_atlas_get_dimensions(const TextureAtlas* atlas, int* out_width_tiles, int* out_height_tiles);

/**
 * @brief Check if texture array is being used.
 */
bool texture_atlas_is_array(const TextureAtlas* atlas);

/* ------------------------------------------------------------------------- */
/* Block face constants (matching mesh.h)                                    */
/* ------------------------------------------------------------------------- */

typedef enum BlockFace {
    FACE_DOWN  = 0,  /* -Y */
    FACE_UP    = 1,  /* +Y */
    FACE_NORTH = 2,  /* -Z */
    FACE_SOUTH = 3,  /* +Z */
    FACE_WEST  = 4,  /* -X */
    FACE_EAST  = 5,  /* +X */
    FACE_COUNT = 6
} BlockFace;

/* ------------------------------------------------------------------------- */
/* Default block texture mappings (16x16 atlas, 16x16 tiles)                 */
/* Override texture_atlas_get_layer for custom mappings                      */
/* ------------------------------------------------------------------------- */

/**
 * @brief Default texture layer mapping for standard blocks.
 * 
 * Assumes 16x16 tile atlas with standard Minecraft-like layout:
 * Row 0: Stone, Grass Top, Dirt, Cobblestone, Planks, Sapling, Bedrock, Water, Lava, Sand, Gravel, Gold Ore, Iron Ore, Coal Ore, Log, Leaves
 * Row 1: Sponge, Glass, Lapis Ore, Lapis Block, Dispenser, Sandstone, Note Block, Bed, Powered Rail, Detector Rail, Piston, Wool, Dandelion, Poppy, Brown Mushroom, Red Mushroom
 * Row 2: Gold Block, Iron Block, Double Stone Slab, Stone Slab, Brick Block, TNT, Bookshelf, Mossy Cobblestone, Obsidian, Torch, Fire, Spawner, Oak Stairs, Chest, Redstone Wire, Diamond Ore
 * Row 3: Diamond Block, Crafting Table, Farmland, Furnace, Ladder, Rail, Stone Stairs, Wall Sign, Lever, Stone Pressure Plate, Iron Door, Wooden Pressure Plate, Redstone Ore, Redstone Torch, Stone Button, Snow Layer
 * 
 * Override this function or texture_atlas_get_layer for custom mappings.
 */
int texture_atlas_default_get_layer(const TextureAtlas* atlas, uint16_t block_id, int face);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_TEXTURE_ATLAS_H */
