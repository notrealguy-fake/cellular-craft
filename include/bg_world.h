#ifndef CELLULAR_CRAFT_BG_WORLD_H
#define CELLULAR_CRAFT_BG_WORLD_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <glad/gl.h>
#include "math3d.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file bg_world.h
 * @brief Title screen background world - live rotating 3D voxel scene.
 * 
 * Renders a scenic local voxel chunk scene (hills, trees/grass/water blocks, 
 * sky gradient/clouds) behind the UI on the title screen.
 * Falls back to a smooth 6-face cubemap panorama if no chunks are loaded.
 * 
 * Camera animation mimics vanilla Minecraft title screen:
 * - Continuous horizontal yaw rotation (~12-18 deg/sec)
 * - Subtle sinusoidal pitch bobbing (±4 degrees)
 * - Gentle forward drift or orbit around terrain
 * - Soft warm daylight lighting
 * - No mouse cursor lock
 */

#define BG_WORLD_CHUNK_SIZE 16
#define BG_WORLD_HEIGHT 64
#define BG_WORLD_CHUNKS_X 3
#define BG_WORLD_CHUNKS_Z 3
#define BG_WORLD_MAX_CHUNKS (BG_WORLD_CHUNKS_X * BG_WORLD_CHUNKS_Z)

/* Block types for background world */
typedef enum BgBlockType {
    BG_BLOCK_AIR = 0,
    BG_BLOCK_GRASS = 1,
    BG_BLOCK_DIRT = 2,
    BG_BLOCK_STONE = 3,
    BG_BLOCK_GRASS_TOP = 4,
    BG_BLOCK_SAND = 5,
    BG_BLOCK_WATER = 6,
    BG_BLOCK_LEAVES = 7,
    BG_BLOCK_LOG = 8,
    BG_BLOCK_SNOW = 9,
    BG_BLOCK_ICE = 10,
    BG_BLOCK_COAL_ORE = 11,
    BG_BLOCK_IRON_ORE = 12,
    BG_BLOCK_GOLD_ORE = 13,
    BG_BLOCK_DIAMOND_ORE = 14,
} BgBlockType;

/* Chunk data structure */
typedef struct BgChunk {
    int32_t chunk_x, chunk_z;
    uint8_t blocks[BG_WORLD_CHUNK_SIZE * BG_WORLD_HEIGHT * BG_WORLD_CHUNK_SIZE];
    uint8_t block_light[BG_WORLD_CHUNK_SIZE * BG_WORLD_HEIGHT * BG_WORLD_CHUNK_SIZE];
    uint8_t sky_light[BG_WORLD_CHUNK_SIZE * BG_WORLD_HEIGHT * BG_WORLD_CHUNK_SIZE];
    bool generated;
    bool dirty;
    GLuint mesh_vao;
    GLuint mesh_vbo;
    GLuint mesh_ebo;
    size_t index_count;
    bool mesh_dirty;
} BgChunk;

/* Background world context */
typedef struct BgWorld {
    BgChunk chunks[BG_WORLD_MAX_CHUNKS];
    int chunk_count;
    
    /* Camera state */
    Vec3 camera_pos;
    Vec3 camera_target;
    float yaw;          /* Horizontal rotation (radians) */
    float pitch;        /* Vertical rotation (radians) */
    float roll;         /* Roll (usually 0) */
    float fov;          /* Field of view */
    
    /* Animation parameters */
    float yaw_speed;        /* Radians per second */
    float pitch_amplitude;  /* Pitch oscillation amplitude (radians) */
    float pitch_frequency;  /* Pitch oscillation frequency (Hz) */
    float yaw_base;         /* Base yaw (radians) */
    float pitch_base;       /* Base pitch (radians) */
    float orbit_radius;     /* Orbit radius around center */
    float orbit_height;     /* Orbit height above ground */
    float orbit_speed;      /* Orbit speed (radians/sec) */
    float time;             /* Total elapsed time */
    
    /* Lighting */
    Vec3 sun_direction;
    Vec3 sun_color;
    Vec3 ambient_color;
    Vec3 fog_color;
    float fog_density;
    float fog_start;
    float fog_end;
    
    /* Sky */
    GLuint sky_vao;
    GLuint sky_vbo;
    GLuint cubemap_texture;
    bool use_cubemap_fallback;
    
    /* Clouds */
    GLuint cloud_vao;
    GLuint cloud_vbo;
    size_t cloud_vertex_count;
    float cloud_time;
    
    /* Water */
    float water_time;
} BgWorld;

/* Camera uniforms for shaders */
typedef struct BgCameraUniforms {
    Mat4 view;
    Mat4 projection;
    Mat4 view_proj;
    Vec3 camera_pos;
    Vec3 sun_direction;
    Vec3 sun_color;
    Vec3 ambient;
    Vec3 fog_color;
    float fog_density;
    float fog_start;
    float fog_end;
    float time;
} BgCameraUniforms;

/* ------------------------------------------------------------------------- */
/* API                                                                       */
/* ------------------------------------------------------------------------- */

/**
 * @brief Create background world with default scenic terrain.
 * 
 * Generates BG_WORLD_CHUNKS_X x BG_WORLD_CHUNKS_Z chunks around origin
 * with procedural hills, trees, water, grass, and trees.
 * 
 * @param out_world Pointer to receive created BgWorld.
 * @return 0 on success, non-zero on failure.
 */
int bg_world_create(BgWorld** out_world);

/**
 * @brief Destroy background world and free all GPU resources.
 * @param world Background world to destroy.
 */
void bg_world_destroy(BgWorld* world);

/**
 * @brief Update background world animation (call once per frame).
 * 
 * Advances camera animation: yaw rotation, pitch bobbing, orbit.
 * Updates chunk meshes if dirty.
 * 
 * @param world Background world.
 * @param dt Delta time in seconds.
 */
void bg_world_update(BgWorld* world, float dt);

/**
 * @brief Render background world (3D scene).
 * 
 * Sets up camera, binds shaders, renders chunks, sky, clouds, water.
 * Call after setting up OpenGL state for 3D rendering.
 * 
 * @param world Background world.
 * @param camera_uniforms Output camera uniforms for shader.
 */
void bg_world_render(const BgWorld* world, BgCameraUniforms* camera_uniforms);

/**
 * @brief Set camera animation parameters.
 * @param world Background world.
 * @param yaw_speed Radians per second for yaw rotation.
 * @param pitch_amplitude Pitch oscillation amplitude in radians.
 * @param pitch_frequency Pitch oscillation frequency in Hz.
 * @param orbit_radius Orbit radius around center.
 * @param orbit_speed Orbit speed in radians/sec.
 */
void bg_world_set_camera_params(BgWorld* world, float yaw_speed, float pitch_amplitude, 
                                 float pitch_frequency, float orbit_radius, float orbit_speed);

/**
 * @brief Enable/disable cubemap fallback mode.
 * @param world Background world.
 * @param use_cubemap True to use cubemap skybox instead of procedural sky.
 */
void bg_world_set_cubemap_fallback(BgWorld* world, bool use_cubemap);

/**
 * @brief Set cubemap texture for skybox fallback.
 * @param world Background world.
 * @param cubemap_texture OpenGL cubemap texture ID.
 */
void bg_world_set_cubemap(BgWorld* world, GLuint cubemap_texture);

/**
 * @brief Get camera uniforms for current frame.
 * @param world Background world.
 * @param out_uniforms Output camera uniforms.
 */
void bg_world_get_camera_uniforms(const BgWorld* world, BgCameraUniforms* out_uniforms);

/* ------------------------------------------------------------------------- */
/* Chunk Mesh Generation                                                     */
/* ------------------------------------------------------------------------- */

/**
 * @brief Generate mesh for a chunk (greedy meshing).
 * @param world Background world.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @return 0 on success, non-zero on failure.
 */
int bg_chunk_generate_mesh(BgWorld* world, int32_t chunk_x, int32_t chunk_z);

/**
 * @brief Mark chunk mesh as dirty (needs regeneration).
 * @param world Background world.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 */
void bg_chunk_mark_dirty(BgWorld* world, int32_t chunk_x, int32_t chunk_z);

/**
 * @brief Get chunk at coordinates (generates if not exists).
 * @param world Background world.
 * @param chunk_x Chunk X coordinate.
 * @param chunk_z Chunk Z coordinate.
 * @param out_chunk Output chunk pointer.
 * @return 0 on success, non-zero on failure.
 */
int bg_world_get_chunk(BgWorld* world, int32_t chunk_x, int32_t chunk_z, BgChunk** out_chunk);

/* ------------------------------------------------------------------------- */
/* Procedural Terrain Generation                                             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Generate terrain for a chunk.
 * 
 * Uses noise functions to create hills, valleys, water bodies,
 * and places trees, grass, flowers, etc.
 * 
 * @param world Background world.
 * @param chunk Chunk to generate.
 */
void bg_chunk_generate_terrain(BgWorld* world, BgChunk* chunk);

/**
 * @brief Get block at world coordinates.
 * @param world Background world.
 * @param x World X coordinate.
 * @param y World Y coordinate.
 * @param z World Z coordinate.
 * @return Block type at position.
 */
BgBlockType bg_world_get_block(const BgWorld* world, int32_t x, int32_t y, int32_t z);

/**
 * @brief Set block at world coordinates.
 * @param world Background world.
 * @param x World X coordinate.
 * @param y World Y coordinate.
 * @param z World Z coordinate.
 * @param block Block type to set.
 */
void bg_world_set_block(BgWorld* world, int32_t x, int32_t y, int32_t z, BgBlockType block);

/* ------------------------------------------------------------------------- */
/* Sky & Atmosphere                                                          */
/* ------------------------------------------------------------------------- */

/**
 * @brief Initialize sky rendering (procedural sky gradient + sun + moon).
 * @param world Background world.
 * @return 0 on success, non-zero on failure.
 */
int bg_sky_init(BgWorld* world);

/**
 * @brief Initialize cloud layer.
 * @param world Background world.
 * @return 0 on success, non-zero on failure.
 */
int bg_clouds_init(BgWorld* world);

/**
 * @brief Initialize water rendering.
 * @param world Background world.
 * @return 0 on success, non-zero on failure.
 */
int bg_water_init(BgWorld* world);

/**
 * @brief Render sky dome (gradient + sun + moon + stars).
 * @param world Background world.
 * @param camera_uniforms Camera uniforms.
 */
void bg_sky_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms);

/**
 * @brief Render cloud layer.
 * @param world Background world.
 * @param camera_uniforms Camera uniforms.
 */
void bg_clouds_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms);

/**
 * @brief Render water surfaces.
 * @param world Background world.
 * @param camera_uniforms Camera uniforms.
 */
void bg_water_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms);

/* ------------------------------------------------------------------------- */
/* Utility                                                                   */
/* ------------------------------------------------------------------------- */

/**
 * @brief Get current camera position.
 * @param world Background world.
 * @return Camera position.
 */
Vec3 bg_world_get_camera_pos(const BgWorld* world);

/**
 * @brief Get current camera direction.
 * @param world Background world.
 * @return Camera forward direction.
 */
Vec3 bg_world_get_camera_dir(const BgWorld* world);

/**
 * @brief Check if using cubemap fallback.
 * @param world Background world.
 * @return True if using cubemap fallback.
 */
bool bg_world_is_cubemap_fallback(const BgWorld* world);

/**
 * @brief Get world time.
 * @param world Background world.
 * @return Time in seconds.
 */
float bg_world_get_time(const BgWorld* world);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_BG_WORLD_H */
