#ifndef CELLULAR_CRAFT_RAYCAST_H
#define CELLULAR_CRAFT_RAYCAST_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "world.h"
#include "math3d.h"
#include "camera.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file raycast.h
 * @brief Voxel DDA raycasting for block targeting and interaction.
 *
 * Implements Amanatides & Woo voxel traversal algorithm (DDA)
 * for fast ray-box intersection in a voxel grid.
 *
 * Ownership model:
 * - All functions are stateless; no allocation.
 * - World is read-only during raycast.
 */

/* Raycast hit result */
typedef struct RaycastHit {
    bool hit;                    /* Whether ray hit a solid block */
    int32_t block_x;             /* Hit block X coordinate */
    int32_t block_y;             /* Hit block Y coordinate */
    int32_t block_z;             /* Hit block Z coordinate */
    int32_t face;                /* Face hit (0-5: DOWN, UP, NORTH, SOUTH, WEST, EAST) */
    BlockID block_id;            /* Block ID that was hit */
    float distance;              /* Distance from ray origin to hit point */
    Vec3 hit_pos;                /* Exact hit position (world coordinates) */
    Vec3 hit_normal;             /* Normal of hit face */
} RaycastHit;

/* Raycast configuration */
typedef struct RaycastConfig {
    float max_distance;          /* Maximum ray distance (default: 6.0 blocks) */
    bool include_liquids;        /* Whether to hit liquids (water/lava) */
    bool include_replaceable;    /* Whether to hit replaceable blocks (grass, flowers) */
    bool stop_at_solid;          /* Stop at first solid block (default: true) */
} RaycastConfig;

extern const RaycastConfig RAYCAST_DEFAULT_CONFIG;

/**
 * @brief Perform voxel DDA raycast from origin in direction.
 *
 * Uses Amanatides & Woo algorithm for voxel grid traversal.
 * Returns first solid block hit within max_distance.
 *
 * @param world World context for block queries.
 * @param origin Ray origin (world coordinates).
 * @param direction Ray direction (normalized).
 * @param config Raycast configuration (may be NULL for defaults).
 * @param out_hit Pointer to receive hit result.
 * @return 0 on success (hit or miss), non-zero on error.
 */
int raycast_voxel(const World* world, Vec3 origin, Vec3 direction,
                   const RaycastConfig* config, RaycastHit* out_hit);

/**
 * @brief Perform raycast from camera position and direction.
 *
 * Convenience function that uses camera position and forward vector.
 *
 * @param world World context.
 * @param camera Camera to raycast from.
 * @param config Raycast configuration (may be NULL).
 * @param out_hit Pointer to receive hit result.
 * @return 0 on success, non-zero on error.
 */
int raycast_from_camera(const World* world, const Camera* camera,
                         const RaycastConfig* config, RaycastHit* out_hit);

/**
 * @brief Get the block face opposite to the given face.
 */
static inline int raycast_opposite_face(int face)
{
    static const int opposite[6] = {1, 0, 3, 2, 5, 4};  /* DOWN<->UP, NORTH<->SOUTH, WEST<->EAST */
    return (face >= 0 && face < 6) ? opposite[face] : -1;
}

/**
 * @brief Get the adjacent block position in the direction of a face.
 */
static inline void raycast_adjacent_block(int face, int32_t x, int32_t y, int32_t z,
                                           int32_t* out_x, int32_t* out_y, int32_t* out_z)
{
    static const int dx[6] = {0, 0, 0, 0, -1, 1};
    static const int dy[6] = {-1, 1, 0, 0, 0, 0};
    static const int dz[6] = {0, 0, -1, 1, 0, 0};
    *out_x = x + dx[face];
    *out_y = y + dy[face];
    *out_z = z + dz[face];
}

/**
 * @brief Check if a ray intersects a block's AABB.
 *
 * @param origin Ray origin.
 * @param dir Ray direction (normalized).
 * @param min Block minimum corner.
 * @param max Block maximum corner.
 * @param t_min Minimum intersection distance (updated).
 * @param t_max Maximum intersection distance (updated).
 * @return true if intersects, false otherwise.
 */
bool raycast_aabb_intersect(Vec3 origin, Vec3 dir, Vec3 min, Vec3 max,
                             float* t_min, float* t_max);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_RAYCAST_H */
