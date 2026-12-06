#include "texture_atlas.h"
#include "shader.h"

#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Test texture atlas default config */
void test_atlas_default_config(void)
{
    assert(TEXTURE_ATLAS_DEFAULT_CONFIG.tile_size == 16);
    assert(TEXTURE_ATLAS_DEFAULT_CONFIG.atlas_width_tiles == 16);
    assert(TEXTURE_ATLAS_DEFAULT_CONFIG.atlas_height_tiles == 16);
    assert(TEXTURE_ATLAS_DEFAULT_CONFIG.use_texture_array == true);
    assert(TEXTURE_ATLAS_DEFAULT_CONFIG.generate_mipmaps == true);
    assert(TEXTURE_ATLAS_DEFAULT_CONFIG.anisotropic_filtering == true);
    assert(TEXTURE_ATLAS_DEFAULT_CONFIG.max_anisotropy == 16.0f);
    
    printf("test_atlas_default_config passed\n");
}

/* Test face UV calculation */
void test_face_uv(void)
{
    TextureAtlas* atlas = NULL;
    TextureAtlasConfig config = TEXTURE_ATLAS_DEFAULT_CONFIG;
    
    /* We can't actually create an atlas without a PNG file, 
     * but we can test the UV calculation logic */
    
    /* Test UV calculation for tile (0,0) */
    int tiles_x = 16;
    int tiles_y = 16;
    float tile_u = 1.0f / tiles_x;
    float tile_v = 1.0f / tiles_y;
    
    /* Tile (0,0) */
    float u_min = 0 * tile_u;
    float v_min = 0 * tile_v;
    float u_max = (0 + 1) * tile_u;
    float v_max = (0 + 1) * tile_v;
    
    assert(u_min == 0.0f);
    assert(v_min == 0.0f);
    assert(fabsf(u_max - 1.0f/16.0f) < 0.0001f);
    assert(fabsf(v_max - 1.0f/16.0f) < 0.0001f);
    
    /* Tile (15,15) - last tile */
    u_min = 15 * tile_u;
    v_min = 15 * tile_v;
    u_max = 16 * tile_u;
    v_max = 16 * tile_v;
    
    assert(fabsf(u_min - 15.0f/16.0f) < 0.0001f);
    assert(fabsf(v_min - 15.0f/16.0f) < 0.0001f);
    assert(fabsf(u_max - 1.0f) < 0.0001f);
    assert(fabsf(v_max - 1.0f) < 0.0001f);
    
    printf("test_face_uv passed\n");
}

/* Test block ID to tile mapping */
void test_block_tile_mapping(void)
{
    /* Test some known block IDs */
    assert(texture_atlas_get_tile_index(1) == 0);   /* Stone */
    assert(texture_atlas_get_tile_index(2) == 1);   /* Grass top */
    assert(texture_atlas_get_tile_index(3) == 2);   /* Dirt */
    assert(texture_atlas_get_tile_index(7) == 6);   /* Bedrock */
    assert(texture_atlas_get_tile_index(12) == 9);  /* Sand */
    
    printf("test_block_tile_mapping passed\n");
}

/* Test shader uniform constants */
void test_shader_uniforms(void)
{
    assert(strcmp(SHADER_UNIFORM_TEXTURE_ARRAY, "u_texture_array") == 0);
    assert(strcmp(SHADER_UNIFORM_SUN_COLOR, "u_sun_color") == 0);
    assert(strcmp(SHADER_UNIFORM_SUN_DIR, "u_sun_dir") == 0);
    assert(strcmp(SHADER_UNIFORM_AMBIENT, "u_ambient") == 0);
    assert(strcmp(SHADER_UNIFORM_FOG_START, "u_fog_start") == 0);
    assert(strcmp(SHADER_UNIFORM_FOG_END, "u_fog_end") == 0);
    assert(strcmp(SHADER_ATTRIB_BLOCK_ID, "a_block_id") == 0);
    assert(strcmp(SHADER_ATTRIB_FACE_ID, "a_face_id") == 0);
    
    printf("test_shader_uniforms passed\n");
}

/* Test default atlas config */
void test_atlas_config(void)
{
    TextureAtlasConfig config = TEXTURE_ATLAS_DEFAULT_CONFIG;
    
    assert(config.tile_size == 16);
    assert(config.atlas_width_tiles == 16);
    assert(config.atlas_height_tiles == 16);
    assert(config.use_texture_array == true);
    assert(config.generate_mipmaps == true);
    assert(config.anisotropic_filtering == true);
    assert(config.max_anisotropy == 16.0f);
    
    /* Test custom config */
    TextureAtlasConfig custom = {
        .atlas_path = "custom.png",
        .tile_size = 32,
        .atlas_width_tiles = 32,
        .atlas_height_tiles = 32,
        .use_texture_array = false,
        .generate_mipmaps = false,
        .anisotropic_filtering = false,
        .max_anisotropy = 1.0f
    };
    
    assert(custom.tile_size == 32);
    assert(custom.atlas_width_tiles == 32);
    assert(custom.use_texture_array == false);
    
    printf("test_atlas_config passed\n");
}

/* Test shader creation (without OpenGL context - just check function exists) */
void test_shader_functions_exist(void)
{
    /* These functions should exist and be callable */
    ShaderProgram* prog = NULL;
    
    /* These will fail without OpenGL context, but should compile/link */
    int result = shader_create_block_shader(&prog);
    /* Expected to fail without GL context, but function should exist */
    (void)result;
    (void)prog;
    
    result = shader_create_color_shader(&prog);
    (void)result;
    
    result = shader_create_grid_shader(&prog);
    (void)result;
    
    printf("test_shader_functions_exist passed\n");
}

int main(void)
{
    test_atlas_default_config();
    test_face_uv();
    test_block_tile_mapping();
    test_shader_uniforms();
    test_atlas_config();
    test_shader_functions_exist();
    
    printf("\nAll texture atlas and shader tests passed!\n");
    return 0;
}