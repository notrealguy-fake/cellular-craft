#include "texture_atlas.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* Platform-specific OpenGL includes */
#if defined(_WIN32)
    #include <windows.h>
    #include <glad/gl.h>
#else
    #include <glad/gl.h>
#endif

/* Include stb_image for PNG loading */
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/* ------------------------------------------------------------------------- */
/* Internal Constants                                                        */
/* ------------------------------------------------------------------------- */

#define TEXTURE_ATLAS_MAX_LAYERS 4096

/* Default configuration */
const TextureAtlasConfig TEXTURE_ATLAS_DEFAULT_CONFIG = {
    .atlas_path = "assets/textures/atlas.png",
    .tile_size = 16,
    .atlas_width_tiles = 16,
    .atlas_height_tiles = 16,
    .use_texture_array = true,
    .generate_mipmaps = true,
    .anisotropic_filtering = true,
    .max_anisotropy = 16.0f
};

/* ------------------------------------------------------------------------- */
/* Internal Texture Atlas Structure                                          */
/* ------------------------------------------------------------------------- */

struct TextureAtlas {
    TextureAtlasConfig config;
    GLuint texture_id;
    bool is_array;
    int layers;
    int tile_size;
    int width_tiles;
    int height_tiles;
    int total_tiles;
};

/* ------------------------------------------------------------------------- */
/* Default Block Texture Mappings                                            */
/* ------------------------------------------------------------------------- */

/* Simple block ID to tile mapping for standard blocks */
/* Returns tile index (0 to width*height-1) or -1 if unknown */
static int texture_atlas_get_tile_index(uint16_t block_id)
{
    /* Standard Minecraft-like block texture mapping */
    /* Each block type maps to a specific tile in the atlas */
    switch (block_id) {
        case 0:   return -1;  /* Air - no texture */
        case 1:   return 0;   /* Stone */
        case 2:   return 1;   /* Grass Block (top) */
        case 3:   return 2;   /* Dirt */
        case 4:   return 3;   /* Cobblestone */
        case 5:   return 4;   /* Planks */
        case 6:   return 5;   /* Sapling */
        case 7:   return 6;   /* Bedrock */
        case 8:   return 7;   /* Water */
        case 9:   return 8;   /* Lava */
        case 12:  return 9;   /* Sand */
        case 13:  return 10;  /* Gravel */
        case 14:  return 11;  /* Gold Ore */
        case 15:  return 12;  /* Iron Ore */
        case 16:  return 13;  /* Coal Ore */
        case 17:  return 14;  /* Log (side) */
        case 18:  return 15;  /* Leaves */
        case 19:  return 16;  /* Sponge */
        case 20:  return 17;  /* Glass */
        case 21:  return 18;  /* Lapis Ore */
        case 22:  return 19;  /* Lapis Block */
        case 23:  return 20;  /* Dispenser */
        case 24:  return 21;  /* Sandstone */
        case 41:  return 22;  /* Gold Block */
        case 42:  return 23;  /* Iron Block */
        case 56:  return 24;  /* Diamond Ore */
        case 57:  return 25;  /* Diamond Block */
        case 58:  return 26;  /* Crafting Table */
        case 73:  return 27;  /* Redstone Ore */
        case 79:  return 28;  /* Ice */
        case 80:  return 29;  /* Snow */
        case 89:  return 30;  /* Glowstone */
        default:  return 0;   /* Default to stone */
    }
}

/* ------------------------------------------------------------------------- */
/* Texture Atlas Implementation                                              */
/* ------------------------------------------------------------------------- */

int texture_atlas_create(const TextureAtlasConfig* config, TextureAtlas** out_atlas)
{
    if (!out_atlas) return -1;

    TextureAtlasConfig cfg = config ? *config : TEXTURE_ATLAS_DEFAULT_CONFIG;

    /* Load PNG atlas using stb_image */
    int width, height, channels;
    stbi_set_flip_vertically_on_load(1);  /* OpenGL expects bottom-left origin */
    
    unsigned char* data = stbi_load(cfg.atlas_path, &width, &height, &channels, 4);  /* Force RGBA */
    if (!data) {
        fprintf(stderr, "Failed to load texture atlas: %s\n%s\n", cfg.atlas_path, stbi_failure_reason());
        return -1;
    }

    /* Verify atlas dimensions match expected tile grid */
    int expected_width = cfg.tile_size * cfg.atlas_width_tiles;
    int expected_height = cfg.tile_size * cfg.atlas_height_tiles;
    if (width != expected_width || height != expected_height) {
        fprintf(stderr, "Texture atlas dimensions mismatch: expected %dx%d, got %dx%d\n",
                expected_width, expected_height, width, height);
        stbi_image_free(data);
        return -1;
    }

    TextureAtlas* atlas = calloc(1, sizeof(TextureAtlas));
    if (!atlas) {
        stbi_image_free(data);
        return -1;
    }

    atlas->config = cfg;
    atlas->tile_size = cfg.tile_size;
    atlas->width_tiles = cfg.atlas_width_tiles;
    atlas->height_tiles = cfg.atlas_height_tiles;
    atlas->total_tiles = cfg.atlas_width_tiles * cfg.atlas_height_tiles;
    atlas->layers = atlas->total_tiles;
    atlas->is_array = cfg.use_texture_array;

    /* Create OpenGL texture */
    GLuint texture_id = 0;
    GLenum target = cfg.use_texture_array ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;
    
    glGenTextures(1, &texture_id);
    glBindTexture(target, texture_id);

    if (cfg.use_texture_array) {
        /* Create 2D texture array */
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8,
                     cfg.tile_size, cfg.tile_size, atlas->total_tiles,
                     0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

        /* Upload each tile as a layer */
        for (int ty = 0; ty < cfg.atlas_height_tiles; ty++) {
            for (int tx = 0; tx < cfg.atlas_width_tiles; tx++) {
                int layer = ty * cfg.atlas_width_tiles + tx;
                
                /* Calculate source pixel offset */
                int src_x = tx * cfg.tile_size;
                int src_y = ty * cfg.tile_size;
                int src_offset = (src_y * width + src_x) * 4;

                /* Upload this tile as a layer */
                glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0,
                                0, 0, layer,
                                cfg.tile_size, cfg.tile_size, 1,
                                GL_RGBA, GL_UNSIGNED_BYTE,
                                data + src_offset);
            }
        }
    } else {
        /* Create single 2D texture (fallback) */
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
                     width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    }

    /* Set texture parameters */
    glTexParameteri(target, GL_TEXTURE_MIN_FILTER, 
                    cfg.generate_mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(target, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(target, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (cfg.use_texture_array) {
        glTexParameteri(target, GL_TEXTURE_WRAP_R, GL_REPEAT);
    }

    /* Generate mipmaps if requested */
    if (cfg.generate_mipmaps) {
        glGenerateMipmap(target);
    }

    /* Anisotropic filtering */
    if (cfg.anisotropic_filtering) {
        GLfloat max_aniso = 0.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &max_aniso);
        float aniso = cfg.max_anisotropy < max_aniso ? cfg.max_anisotropy : max_aniso;
        glTexParameterf(target, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);
    }

    glBindTexture(target, 0);

    /* Free stb_image data */
    stbi_image_free(data);

    /* Check for OpenGL errors */
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        fprintf(stderr, "OpenGL error during texture creation: 0x%X\n", err);
        glDeleteTextures(1, &texture_id);
        free(atlas);
        return -1;
    }

    atlas->texture_id = texture_id;
    *out_atlas = atlas;
    return 0;
}

void texture_atlas_destroy(TextureAtlas* atlas)
{
    if (!atlas) return;
    
    if (atlas->texture_id) {
        glDeleteTextures(1, &atlas->texture_id);
        atlas->texture_id = 0;
    }
    
    free(atlas);
}

int texture_atlas_bind(const TextureAtlas* atlas)
{
    if (!atlas || !atlas->texture_id) return -1;
    
    GLenum target = atlas->is_array ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(target, atlas->texture_id);
    return 0;
}

int texture_atlas_get_layer(const TextureAtlas* atlas, uint16_t block_id, int face)
{
    if (!atlas) return -1;
    
    /* Get base tile index for this block */
    int tile_index = texture_atlas_get_tile_index(block_id);
    if (tile_index < 0) return -1;
    
    /* For texture array, each face of each block type gets its own layer */
    /* Simple mapping: layer = tile_index * 6 + face */
    /* This assumes each block has 6 faces in the atlas, or we use a single texture per block */
    
    /* For now, use a simple mapping: one layer per block type, face handled by UV */
    return tile_index;
}

int texture_atlas_get_face_uv(const TextureAtlas* atlas, uint16_t block_id, int face,
                               float* out_u_min, float* out_v_min,
                               float* out_u_max, float* out_v_max)
{
    if (!atlas || !out_u_min || !out_v_min || !out_u_max || !out_v_max) return -1;
    
    int tile_index = texture_atlas_get_tile_index(block_id);
    if (tile_index < 0) return -1;
    
    int tiles_x = atlas->width_tiles;
    int tiles_y = atlas->height_tiles;
    
    int tx = tile_index % tiles_x;
    int ty = tile_index / tiles_x;
    
    float tile_u = 1.0f / tiles_x;
    float tile_v = 1.0f / tiles_y;
    
    *out_u_min = tx * tile_u;
    *out_v_min = ty * tile_v;
    *out_u_max = (tx + 1) * tile_u;
    *out_v_max = (ty + 1) * tile_v;
    
    return 0;
}

int texture_atlas_default_get_layer(const TextureAtlas* atlas, uint16_t block_id, int face)
{
    (void)face;  /* Not used in simple mapping */
    return texture_atlas_get_layer(atlas, block_id, face);
}

uint32_t texture_atlas_get_id(const TextureAtlas* atlas)
{
    return atlas ? atlas->texture_id : 0;
}

int texture_atlas_get_tile_size(const TextureAtlas* atlas)
{
    return atlas ? atlas->tile_size : 0;
}

void texture_atlas_get_dimensions(const TextureAtlas* atlas, int* out_width_tiles, int* out_height_tiles)
{
    if (atlas) {
        if (out_width_tiles) *out_width_tiles = atlas->width_tiles;
        if (out_height_tiles) *out_height_tiles = atlas->height_tiles;
    }
}

bool texture_atlas_is_array(const TextureAtlas* atlas)
{
    return atlas ? atlas->is_array : false;
}
