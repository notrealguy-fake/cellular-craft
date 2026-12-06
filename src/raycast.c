#include "raycast.h"

#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

/* Default configuration */
const RaycastConfig RAYCAST_DEFAULT_CONFIG = {
    .max_distance = 6.0f,        /* Default reach distance */
    .include_liquids = false,
    .include_replaceable = false,
    .stop_at_solid = true
};

/* Face directions */
static const int FACE_DX[6] = {0, 0, 0, 0, -1, 1};
static const int FACE_DY[6] = {-1, 1, 0, 0, 0, 0};
static const int FACE_DZ[6] = {0, 0, -1, 1, 0, 0};

static const Vec3 FACE_NORMALS[6] = {
    {0, -1, 0},   /* DOWN */
    {0, 1, 0},    /* UP */
    {0, 0, -1},   /* NORTH */
    {0, 0, 1},    /* SOUTH */
    {-1, 0, 0},   /* WEST */
    {1, 0, 0}     /* EAST */
};

/* Block solidity check */
static bool is_solid_block(const World* world, int32_t x, int32_t y, int32_t z)
{
    if (!world) return true;
    if (y < 0 || y >= (int32_t)world->config.build_height) return true;
    
    BlockID bid = world_get_block(world, x, y, z);
    if (bid == BLOCK_AIR) return false;
    
    /* Non-solid blocks */
    if (bid == BLOCK_WATER || bid == BLOCK_LAVA ||
        bid == BLOCK_GLASS || bid == BLOCK_LEAVES ||
        bid == BLOCK_FLOWER || bid == BLOCK_TALL_GRASS ||
        bid == BLOCK_TORCH || bid == BLOCK_REDSTONE_TORCH ||
        bid == BLOCK_LADDER || bid == BLOCK_VINE ||
        bid == BLOCK_SUGAR_CANE || bid == BLOCK_CACTUS ||
        bid == BLOCK_DEAD_BUSH || bid == BLOCK_SNOW_LAYER ||
        bid == BLOCK_SAPLING) {
        return false;
    }
    
    return true;
}

static bool is_liquid_block(const World* world, int32_t x, int32_t y, int32_t z)
{
    if (!world) return false;
    if (y < 0 || y >= (int32_t)world->config.build_height) return false;
    BlockID bid = world_get_block(world, x, y, z);
    return bid == BLOCK_WATER || bid == BLOCK_LAVA;
}

static bool is_replaceable_block(const World* world, int32_t x, int32_t y, int32_t z)
{
    if (!world) return false;
    if (y < 0 || y >= (int32_t)world->config.build_height) return false;
    BlockID bid = world_get_block(world, x, y, z);
    /* Replaceable: air, flowers, grass, snow, etc. */
    return bid == BLOCK_AIR || bid == BLOCK_FLOWER || bid == BLOCK_TALL_GRASS ||
           bid == BLOCK_DEAD_BUSH || bid == BLOCK_SNOW_LAYER ||
           bid == BLOCK_SAPLING || bid == BLOCK_REDSTONE_WIRE;
}

/* AABB-Ray intersection test */
bool raycast_aabb_intersect(Vec3 origin, Vec3 dir, Vec3 min, Vec3 max,
                             float* t_min, float* t_max)
{
    float t1 = (min.x - origin.x) / dir.x;
    float t2 = (max.x - origin.x) / dir.x;
    float t3 = (min.y - origin.y) / dir.y;
    float t4 = (max.y - origin.y) / dir.y;
    float t5 = (min.z - origin.z) / dir.z;
    float t6 = (max.z - origin.z) / dir.z;
    
    float tmin = fmaxf(fmaxf(fminf(t1, t2), fminf(t3, t4)), fminf(t5, t6));
    float tmax = fminf(fminf(fmaxf(t1, t2), fmaxf(t3, t4)), fmaxf(t5, t6));
    
    if (tmax < 0 || tmin > tmax) return false;
    
    if (t_min) *t_min = tmin;
    if (t_max) *t_max = tmax;
    return true;
}

/* DDA voxel traversal */
int raycast_voxel(const World* world, Vec3 origin, Vec3 direction,
                   const RaycastConfig* config, RaycastHit* out_hit)
{
    if (!world || !out_hit) return -1;
    
    RaycastConfig cfg = config ? *config : RAYCAST_DEFAULT_CONFIG;
    
    /* Normalize direction */
    float dir_len = sqrtf(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    if (dir_len == 0) return -1;
    direction.x /= dir_len;
    direction.y /= dir_len;
    direction.z /= dir_len;
    
    /* Initialize output */
    *out_hit = (RaycastHit){0};
    
    /* Current voxel coordinates */
    int32_t x = (int32_t)floorf(origin.x);
    int32_t y = (int32_t)floorf(origin.y);
    int32_t z = (int32_t)floorf(origin.z);
    
    /* Step direction */
    int32_t step_x = (direction.x > 0) ? 1 : (direction.x < 0) ? -1 : 0;
    int32_t step_y = (direction.y > 0) ? 1 : (direction.y < 0) ? -1 : 0;
    int32_t step_z = (direction.z > 0) ? 1 : (direction.z < 0) ? -1 : 0;
    
    /* tMax values - distance to next voxel boundary */
    float t_max_x, t_max_y, t_max_z;
    
    if (step_x > 0) {
        t_max_x = ((x + 1) - origin.x) / direction.x;
    } else if (step_x < 0) {
        t_max_x = (origin.x - x) / -direction.x;
    } else {
        t_max_x = INFINITY;
    }
    
    if (step_y > 0) {
        t_max_y = ((y + 1) - origin.y) / direction.y;
    } else if (step_y < 0) {
        t_max_y = (origin.y - y) / -direction.y;
    } else {
        t_max_y = INFINITY;
    }
    
    if (step_z > 0) {
        t_max_z = ((z + 1) - origin.z) / direction.z;
    } else if (step_z < 0) {
        t_max_z = (origin.z - z) / -direction.z;
    } else {
        t_max_z = INFINITY;
    }
    
    /* tDelta - distance between voxel boundaries along ray */
    float t_delta_x = fabsf(step_x != 0 ? 1.0f / direction.x : INFINITY);
    float t_delta_y = fabsf(step_y != 0 ? 1.0f / direction.y : INFINITY);
    float t_delta_z = fabsf(step_z != 0 ? 1.0f / direction.z : INFINITY);
    
    float distance = 0;
    int face_hit = -1;
    
    /* Traverse voxels */
    while (distance < cfg.max_distance) {
        /* Check current voxel */
        BlockID bid = world_get_block(world, x, y, z);
        
        bool hit = false;
        if (bid != BLOCK_AIR) {
            if (is_solid_block(world, x, y, z)) {
                hit = true;
            } else if (cfg.include_liquids && is_liquid_block(world, x, y, z)) {
                hit = true;
            } else if (cfg.include_replaceable && is_replaceable_block(world, x, y, z)) {
                hit = true;
            }
        }
        
        if (hit) {
            out_hit->hit = true;
            out_hit->block_x = x;
            out_hit->block_y = y;
            out_hit->block_z = z;
            out_hit->block_id = bid;
            out_hit->distance = distance;
            
            /* Determine which face was hit */
            /* Check which t_max was smallest to determine entry face */
            if (t_max_x < t_max_y && t_max_x < t_max_z) {
                face_hit = (step_x > 0) ? 4 : 5;  /* WEST or EAST */
            } else if (t_max_y < t_max_x && t_max_y < t_max_z) {
                face_hit = (step_y > 0) ? 1 : 0;  /* UP or DOWN */
            } else {
                face_hit = (step_z > 0) ? 3 : 2;  /* SOUTH or NORTH */
            }
            out_hit->face = face_hit;
            
            /* Calculate exact hit position */
            out_hit->hit_pos.x = origin.x + direction.x * distance;
            out_hit->hit_pos.y = origin.y + direction.y * distance;
            out_hit->hit_pos.z = origin.z + direction.z * distance;
            
            out_hit->hit_normal = FACE_NORMALS[face_hit];
            
            return 0;
        }
        
        /* Step to next voxel */
        if (t_max_x < t_max_y) {
            if (t_max_x < t_max_z) {
                distance = t_max_x;
                x += step_x;
                t_max_x += t_delta_x;
                face_hit = (step_x > 0) ? 4 : 5;
            } else {
                distance = t_max_z;
                z += step_z;
                t_max_z += t_delta_z;
                face_hit = (step_z > 0) ? 3 : 2;
            }
        } else {
            if (t_max_y < t_max_z) {
                distance = t_max_y;
                y += step_y;
                t_max_y += t_delta_y;
                face_hit = (step_y > 0) ? 1 : 0;
            } else {
                distance = t_max_z;
                z += step_z;
                t_max_z += t_delta_z;
                face_hit = (step_z > 0) ? 3 : 2;
            }
        }
    }
    
    /* No hit within max distance */
    out_hit->hit = false;
    return 0;
}

int raycast_from_camera(const World* world, const Camera* camera,
                         const RaycastConfig* config, RaycastHit* out_hit)
{
    if (!world || !camera || !out_hit) return -1;
    
    Vec3 origin = camera_get_position(camera);
    Vec3 direction = camera_get_forward(camera);
    
    return raycast_voxel(world, origin, direction, config, out_hit);
}
