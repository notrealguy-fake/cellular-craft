/*
 * Texture Atlas Generator
 * Generates a 256x256 texture atlas from 16x16 tile PNGs
 * Output: assets/textures/atlas.png (256x256, 16x16 tiles of 16x16)
 */

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_image_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <math.h>

#define ATLAS_TILE_SIZE 16
#define ATLAS_TILES_X 16
#define ATLAS_TILES_Y 16
#define ATLAS_SIZE (ATLAS_TILE_SIZE * 16)  // 256
#define MAX_TEXTURES 2048

typedef struct {
    char name[256];
    int width, height, channels;
    unsigned char* data;
} Texture;

typedef struct {
    char name[64];
    int block_id;
    int tile_x, tile_y;
} TextureMapping;

/* Default Minecraft block texture mappings (block_id -> tile position) */
static const struct {
    const char* name;
    int tile_x, tile_y;
} DEFAULT_BLOCK_TEXTURES[] = {
    {"stone", 1, 0},
    {"grass_block_top", 0, 0},
    {"dirt", 2, 0},
    {"cobblestone", 3, 0},
    {"planks", 4, 0},
    {"sapling", 5, 0},
    {"bedrock", 6, 0},
    {"water_still", 13, 0},
    {"lava_still", 14, 0},
    {"sand", 12, 0},
    {"gravel", 13, 0},
    {"gold_ore", 14, 0},
    {"iron_ore", 15, 0},
    {"coal_ore", 16, 0},
    {"oak_log", 16, 1},
    {"oak_leaves", 17, 1},
    {"sponge", 18, 1},
    {"glass", 19, 1},
    {"lapis_ore", 20, 1},
    {"lapis_block", 21, 1},
    {"dispenser", 22, 1},
    {"sandstone", 23, 1},
    {"note_block", 23, 1},
    {"bed", 24, 1},
    {"golden_rail", 25, 1},
    {"detector_rail", 25, 1},
    {"sticky_piston", 26, 1},
    {"web", 27, 1},
    {"tall_grass", 28, 1},
    {"dead_bush", 29, 1},
    {"piston", 30, 1},
    {"piston_head", 31, 1},
    {"wool", 32, 1},
    {"piston_extension", 31, 1},
    {"yellow_flower", 33, 1},
    {"red_flower", 34, 1},
    {"brown_mushroom", 35, 1},
    {"red_mushroom", 36, 1},
    {"gold_block", 37, 1},
    {"iron_block", 38, 1},
    {"double_stone_slab", 39, 1},
    {"stone_slab", 40, 1},
    {"brick_block", 41, 1},
    {"tnt", 42, 1},
    {"bookshelf", 43, 1},
    {"mossy_cobblestone", 44, 1},
    {"obsidian", 44, 1},
    {"torch", 45, 1},
    {"fire", 46, 1},
    {"mob_spawner", 47, 1},
    {"oak_stairs", 48, 1},
    {"chest", 49, 1},
    {"redstone_wire", 50, 1},
    {"diamond_ore", 51, 1},
    {"diamond_block", 52, 1},
    {"crafting_table", 53, 1},
    {"farmland", 54, 1},
    {"furnace", 55, 1},
    {"ladder", 56, 1},
    {"rail", 56, 1},
    {"stone_stairs", 57, 1},
    {"wall_sign", 58, 1},
    {"lever", 59, 1},
    {"stone_pressure_plate", 60, 1},
    {"iron_door", 61, 1},
    {"wooden_pressure_plate", 62, 1},
    {"redstone_ore", 63, 1},
    {"redstone_torch", 64, 1},
    {NULL, 0, 0}
};

/* Simple hash map for block name -> tile position */
typedef struct {
    char name[64];
    int tile_x, tile_y;
} NameMapping;

#define MAX_MAPPINGS 1024
static NameMapping name_mappings[MAX_MAPPINGS];
static int mapping_count = 0;

static int add_mapping(const char* name, int tx, int ty) {
    if (mapping_count >= MAX_MAPPINGS) return -1;
    strncpy(name_mappings[mapping_count].name, name, 63);
    name_mappings[mapping_count].name[63] = '\0';
    name_mappings[mapping_count].tile_x = tx;
    name_mappings[mapping_count].tile_y = ty;
    mapping_count++;
    return 0;
}

static int find_mapping(const char* name) {
    for (int i = 0; i < mapping_count; i++) {
        if (strcmp(name_mappings[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static int get_tile_for_block(const char* filename) {
    /* Remove extension */
    char name[256];
    strncpy(name, filename, 255);
    name[255] = '\0';
    char* dot = strrchr(name, '.');
    if (dot) *dot = '\0';
    
    /* Check default mappings */
    for (int i = 0; DEFAULT_BLOCK_TEXTURES[i].name; i++) {
        if (strstr(name, DEFAULT_BLOCK_TEXTURES[i].name)) {
            return DEFAULT_BLOCK_TEXTURES[i].tile_y * 16 + DEFAULT_BLOCK_TEXTURES[i].tile_x;
        }
    }
    
    /* Check custom mappings */
    int idx = find_mapping(name);
    if (idx >= 0) {
        return name_mappings[idx].tile_y * 16 + name_mappings[idx].tile_x;
    }
    
    return -1;
}

/* Load PNG using stb_image */
static unsigned char* load_png(const char* path, int* w, int* h, int* channels) {
    return stbi_load(path, w, h, channels, 4);  /* Force RGBA */
}

/* Write atlas PNG */
static int write_atlas(const char* path, unsigned char* data, int w, int h) {
    return stbi_write_png(path, w, h, 4, data, 0);
}

int main(int argc, char** argv) {
    const char* block_dir = "assets/textures/block";
    const char* item_dir = "assets/textures/item";
    const char* output_path = "assets/textures/atlas.png";
    
    printf("=== Minecraft 26.3 Texture Atlas Generator ===\n");
    printf("Block dir: %s\n", block_dir);
    printf("Item dir: %s\n", item_dir);
    printf("Output: %s\n", output_path);
    
    /* Initialize default mappings */
    for (int i = 0; DEFAULT_BLOCK_TEXTURES[i].name; i++) {
        add_mapping(DEFAULT_BLOCK_TEXTURES[i].name, 
                    DEFAULT_BLOCK_TEXTURES[i].tile_x, 
                    DEFAULT_BLOCK_TEXTURES[i].tile_y);
    }
    
    /* Allocate atlas buffer (256x256 RGBA) */
    const int ATLAS_W = 256;
    const int ATLAS_H = 256;
    unsigned char* atlas = calloc(256 * 256 * 4, 1);
    if (!atlas) {
        fprintf(stderr, "Failed to allocate atlas buffer\n");
        return 1;
    }
    
    /* Fill with transparent black */
    memset(atlas, 0, 256 * 256 * 4);
    
    int loaded = 0, skipped = 0;
    
    /* Process block textures */
    DIR* block_dir = opendir("assets/textures/block");
    if (block_dir) {
        struct dirent* entry;
        while ((entry = readdir(block_dir)) != NULL) {
            if (strstr(entry->d_name, ".png")) {
                char path[512];
                snprintf(path, sizeof(path), "assets/textures/block/%s", entry->d_name);
                
                int w, h, ch;
                unsigned char* img = stbi_load(path, &w, &h, NULL, 4);
                if (!img) {
                    fprintf(stderr, "Failed to load %s\n", entry->d_name);
                    continue;
                }
                
                if (w != 16 || h != 16) {
                    fprintf(stderr, "Warning: %s is %dx%d, expected 16x16\n", entry->d_name, w, h);
                    stbi_image_free(img);
                    continue;
                }
                
                int tile_idx = get_tile_for_block(entry->d_name);
                if (tile_idx < 0) {
                    stbi_image_free(img);
                    skipped++;
                    continue;
                }
                
                int tx = tile_idx % 16;
                int ty = tile_idx / 16;
                
                /* Copy 16x16 tile into atlas */
                for (int y = 0; y < 16; y++) {
                    for (int x = 0; x < 16; x++) {
                        int src_idx = (y * 16 + x) * 4;
                        int dst_x = (tile_idx % 16) * 16 + x;
                        int dst_y = (tile_idx / 16) * 16 + y;
                        int dst_idx = (dst_y * 256 + dst_x) * 4;
                        
                        unsigned char* src = img + src_idx;
                        unsigned char* dst = atlas + dst_idx;
                        dst[0] = src[0];
                        dst[1] = src[1];
                        dst[2] = src[2];
                        dst[3] = src[3];
                    }
                }
                
                stbi_image_free(img);
                loaded++;
            }
        }
        closedir(block_dir);
    }
    
    /* Process item textures - map to available slots after blocks */
    DIR* item_dir = opendir("assets/textures/item");
    if (item_dir) {
        struct dirent* entry;
        int item_tile = 256;  /* Start after block textures */
        while ((entry = readdir(item_dir)) != NULL) {
            if (strstr(entry->d_name, ".png")) {
                char path[512];
                snprintf(path, sizeof(path), "assets/textures/item/%s", entry->d_name);
                
                int w, h, ch;
                unsigned char* img = stbi_load(entry->d_name, &w, &h, NULL, 4);
                if (!img || w != 16 || h != 16) {
                    if (img) stbi_image_free(img);
                    continue;
                }
                
                if (item_tile >= 256) {
                    stbi_image_free(img);
                    continue;
                }
                
                int tx = item_tile % 16;
                int ty = item_tile / 16;
                
                for (int y = 0; y < 16; y++) {
                    for (int x = 0; x < 16; x++) {
                        int src_idx = (y * 16 + x) * 4;
                        int dst_x = tx * 16 + x;
                        int dst_y = ty * 16 + y;
                        int dst_idx = (dst_y * 256 + dst_x) * 4;
                        
                        unsigned char* src = img + src_idx;
                        unsigned char* dst = atlas + dst_idx;
                        dst[0] = src[0];
                        dst[1] = src[1];
                        dst[2] = src[2];
                        dst[3] = src[3];
                    }
                }
                
                stbi_image_free(img);
                loaded++;
                item_tile++;
            }
        }
        closedir(item_dir);
    }
    
    /* Fill remaining empty tiles with magenta (missing texture indicator) */
    for (int tile = 0; tile < 256; tile++) {
        int tx = tile % 16;
        int ty = tile / 16;
        int tile_start = (ty * 256 + tx * 16) * 4;
        bool has_data = false;
        for (int y = 0; y < 16; y++) {
            for (int x = 0; x < 16; x++) {
                int idx = (ty * 256 + tx * 16 + y * 256 + tx * 16 + x) * 4;
                if (atlas[tile_start + y * 256 * 4 + x * 4 + 3] != 0) {
                    has_data = true;
                    break;
                }
            }
            if (!has_data) {
                for (int y = 0; y < 16; y++) {
                    for (int x = 0; x < 16; x++) {
                        int idx = (ty * 256 + tx * 16 + y * 256 + tx * 16 + x) * 4;
                        atlas[idx + 0] = 255;  /* R - Magenta */
                        atlas[idx + 1] = 0;    /* G */
                        atlas[idx + 2] = 255;  /* B - Magenta */
                        atlas[idx + 3] = 255;  /* A */
                    }
                }
            }
        }
    }
    
    /* Write atlas */
    if (stbi_write_png("assets/textures/atlas.png", 256, 256, 4, atlas, 256 * 4)) {
        printf("Successfully wrote atlas.png (256x256)\n");
    } else {
        fprintf(stderr, "Failed to write atlas.png\n");
        free(atlas);
        return 1;
    }
    
    /* Also create a simple item atlas if needed */
    unsigned char* item_atlas = calloc(256 * 256 * 4, 1);
    if (item_atlas) {
        memset(item_atlas, 0, 256 * 256 * 4);
        /* Could pack item textures separately if needed */
        stbi_write_png("assets/textures/item_atlas.png", 256, 256, 4, item_atlas, 256 * 4);
        free(item_atlas);
    }
    
    free(atlas);
    
    printf("\n=== Atlas Generation Complete ===\n");
    printf("Loaded: %d block/item textures\n", loaded);
    printf("Skipped: %d\n", skipped);
    printf("Atlas size: 256x256 (16x16 tiles of 16x16)\n");
    printf("Output: assets/textures/atlas.png\n");
    
    return 0;
}