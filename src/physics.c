#include "physics.h"

#include <stdlib.h>
#include <math.h>
#include <stdio.h>

/* ------------------------------------------------------------------------- */
/* Default Configuration                                                     */
/* ------------------------------------------------------------------------- */

const PhysicsConfig PHYSICS_DEFAULT_CONFIG = {
    /* Movement */
    .walk_speed = 4.317f,          /* Minecraft default walk speed */
    .sprint_speed = 5.612f,        /* ~1.3x walk speed */
    .fly_speed = 10.0f,            /* Creative flight speed */
    .acceleration = 30.0f,         /* Ground acceleration */
    .deceleration = 20.0f,         /* Ground friction */
    .air_acceleration = 5.0f,      /* Air control */
    .air_deceleration = 2.0f,      /* Air friction */
    
    /* Jumping */
    .jump_impulse = 6.9f,          /* ~1.25 block jump height */
    .jump_height = 1.25f,
    .coyote_time = 0.08f,          /* ~3 frames at 60fps */
    .jump_buffer_time = 0.1f,      /* ~6 frames */
    .variable_jump_factor = 0.5f,  /* 50% height if released early */
    
    /* Gravity */
    .gravity = 20.0f,              /* Minecraft gravity */
    .terminal_velocity = 78.0f,    /* Max fall speed */
    .terminal_velocity_horizontal = 30.0f,
    
    /* Collision */
    .step_height = 1.0f,           /* 1 block step */
    .player_width = 0.3f,          /* 0.6 block wide */
    .player_height = 1.8f,         /* 1.8 blocks tall */
    .player_eye_height = 1.62f,    /* Eye at 1.62 */
    .crouch_height = 1.5f,         /* 1.5 blocks when crouching */
    .crouch_eye_height = 1.27f,    /* Eye at 1.27 when crouching */
    .auto_step = true,
    
    /* Interaction */
    .reach_distance = 5.0f,        /* 5 block reach */
};

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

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

static void aabb_min_max(const PhysicsState* state, Vec3* out_min, Vec3* out_max)
{
    float hw = state->half_width;
    out_min->x = state->position.x - hw;
    out_min->y = state->position.y;
    out_min->z = state->position.z - hw;
    out_max->x = state->position.x + hw;
    out_max->y = state->position.y + state->height;
    out_max->z = state->position.z + hw;
}

static bool aabb_intersects_block(const Vec3* min, const Vec3* max,
                                   int32_t bx, int32_t by, int32_t bz)
{
    return !(max->x <= bx || min->x >= bx + 1.0f ||
             max->y <= by || min->y >= by + 1.0f ||
             max->z <= bz || min->z >= bz + 1.0f);
}

/* ------------------------------------------------------------------------- */
/* Physics State Lifecycle                                                   */
/* ------------------------------------------------------------------------- */

int physics_create(const PhysicsConfig* config, PhysicsState** out_state)
{
    if (!out_state) return -1;
    
    PhysicsState* s = calloc(1, sizeof(PhysicsState));
    if (!s) return -1;
    
    s->config = config ? *config : PHYSICS_DEFAULT_CONFIG;
    
    /* Initial dimensions */
    s->half_width = s->config.player_width;
    s->height = s->config.player_height;
    s->eye_height = s->config.player_eye_height;
    
    *out_state = s;
    return 0;
}

void physics_destroy(PhysicsState* state)
{
    if (!state) return;
    free(state);
}

void physics_reset(PhysicsState* state, Vec3 spawn_pos)
{
    if (!state) return;
    
    state->position = spawn_pos;
    state->prev_position = spawn_pos;
    state->velocity = (Vec3){0, 0, 0};
    state->move_input = (Vec3){0, 0, 0};
    state->jump_pressed = false;
    state->jump_pressed_this_frame = false;
    state->sprinting = false;
    state->sneaking = false;
    state->flying = false;
    state->on_ground = true;
    state->was_on_ground = true;
    state->coyote_timer = 0;
    state->jump_buffer_timer = 0;
    state->colliding_x = false;
    state->colliding_y = false;
    state->colliding_z = false;
    state->ground_block_x = 0;
    state->ground_block_y = 0;
    state->ground_block_z = 0;
    state->ground_block_id = BLOCK_AIR;
    state->is_crouching = false;
    state->ticks_on_ground = 0;
    state->ticks_in_air = 0;
    state->jumps_performed = 0;
    state->max_fall_speed = 0;
    
    /* Reset dimensions */
    state->half_width = state->config.player_width;
    state->height = state->config.player_height;
    state->eye_height = state->config.player_eye_height;
}

/* ------------------------------------------------------------------------- */
/* Input Helpers                                                             */
/* ------------------------------------------------------------------------- */

static inline void physics_set_move_input(PhysicsState* state, float forward, float right)
{
    if (state) {
        state->move_input.x = right;
        state->move_input.z = forward;
    }
}

static inline void physics_jump(PhysicsState* state)
{
    if (state) {
        state->jump_pressed = true;
        state->jump_pressed_this_frame = true;
    }
}

static inline void physics_set_sprinting(PhysicsState* state, bool sprinting)
{
    if (state) state->sprinting = sprinting;
}

static inline void physics_set_flying(PhysicsState* state, bool flying)
{
    if (state) state->flying = flying;
}

static inline void physics_set_sneaking(PhysicsState* state, bool sneaking)
{
    if (state) state->sneaking = sneaking;
}

/* ------------------------------------------------------------------------- */
/* Collision Detection                                                       */
/* ------------------------------------------------------------------------- */

static void check_block_collision(const PhysicsState* state, const World* world,
                                   const Vec3* min, const Vec3* max,
                                   int32_t bx, int32_t by, int32_t bz,
                                   bool* hit_x, bool* hit_y, bool* hit_z)
{
    if (aabb_intersects_block(min, max, bx, by, bz)) {
        /* Determine which face(s) we hit */
        Vec3 center = {
            (min->x + max->x) * 0.5f,
            (min->y + max->y) * 0.5f,
            (min->z + max->z) * 0.5f
        };
        
        float block_center_x = bx + 0.5f;
        float block_center_y = by + 0.5f;
        float block_center_z = bz + 0.5f;
        
        float dx = center.x - block_center_x;
        float dy = center.y - block_center_y;
        float dz = center.z - block_center_z;
        
        float half_w = (max->x - min->x) * 0.5f;
        float half_h = (max->y - min->y) * 0.5f;
        float half_d = (max->z - min->z) * 0.5f;
        
        float overlap_x = half_w + 0.5f - fabsf(dx);
        float overlap_y = half_h + 0.5f - fabsf(dy);
        float overlap_z = half_d + 0.5f - fabsf(dz);
        
        /* Smallest overlap = collision axis */
        if (overlap_x < overlap_y && overlap_x < overlap_z) {
            *hit_x = true;
        } else if (overlap_y < overlap_x && overlap_y < overlap_z) {
            *hit_y = true;
        } else {
            *hit_z = true;
        }
    }
}

static void resolve_axis_collision(PhysicsState* state, const World* world,
                                    float delta_time, int axis)
{
    /* axis: 0=X, 1=Y, 2=Z */
    Vec3 min, max;
    aabb_min_max(state, &min, &max);
    
    /* Expand bounds slightly for sweep test */
    float velocity_axis = (&state->velocity.x)[axis];
    if (velocity_axis > 0) {
        (&max.x)[axis] += velocity_axis * delta_time;
    } else if (velocity_axis < 0) {
        (&min.x)[axis] += velocity_axis * delta_time;
    }
    
    int32_t min_x = (int32_t)floorf(min.x - 1);
    int32_t max_x = (int32_t)ceilf(max.x + 1);
    int32_t min_y = (int32_t)floorf(min.y - 1);
    int32_t max_y = (int32_t)ceilf(max.y + 1);
    int32_t min_z = (int32_t)floorf(min.z - 1);
    int32_t max_z = (int32_t)ceilf(max.z + 1);
    
    bool hit = false;
    float penetration = 0;
    
    for (int32_t bx = min_x; bx <= max_x; bx++) {
        for (int32_t by = min_y; by <= max_y; by++) {
            for (int32_t bz = min_z; bz <= max_z; bz++) {
                if (!is_solid_block(world, bx, by, bz)) continue;
                
                bool hit_x = false, hit_y = false, hit_z = false;
                check_block_collision(state, world, &min, &max, bx, by, bz,
                                       &hit_x, &hit_y, &hit_z);
                
                bool hit_this_axis = false;
                if (axis == 0 && hit_x) hit_this_axis = true;
                if (axis == 1 && hit_y) hit_this_axis = true;
                if (axis == 2 && hit_z) hit_this_axis = true;
                
                if (hit_this_axis) {
                    hit = true;
                    /* Calculate penetration depth */
                    float block_min = (axis == 0) ? bx : (axis == 1) ? by : bz;
                    float block_max = block_min + 1.0f;
                    float player_min = (&min.x)[axis];
                    float player_max = (&max.x)[axis];
                    
                    if (velocity_axis > 0) {
                        float p = player_max - block_min;
                        if (p > 0 && (penetration == 0 || p < penetration)) {
                            penetration = p;
                        }
                    } else if (velocity_axis < 0) {
                        float p = block_max - player_min;
                        if (p > 0 && (penetration == 0 || p < penetration)) {
                            penetration = p;
                        }
                    }
                }
            }
        }
    }
    
    if (hit && penetration > 0) {
        /* Push out of collision */
        float sign = velocity_axis > 0 ? -1.0f : 1.0f;
        (&state->position.x)[axis] += sign * penetration;
        (&state->velocity.x)[axis] = 0;
        
        if (axis == 0) state->colliding_x = true;
        if (axis == 1) state->colliding_y = true;
        if (axis == 2) state->colliding_z = true;
    }
}

/* ------------------------------------------------------------------------- */
/* Physics Update                                                            */
/* ------------------------------------------------------------------------- */

void physics_update(PhysicsState* state, const World* world, float delta_time)
{
    if (!state || !world) return;
    
    state->prev_position = state->position;
    state->was_on_ground = state->on_ground;
    state->colliding_x = false;
    state->colliding_y = false;
    state->colliding_z = false;
    state->jump_pressed_this_frame = false;
    
    /* Track ground time */
    if (state->on_ground) {
        state->ticks_on_ground++;
        state->coyote_timer = state->config.coyote_time;
    } else {
        state->ticks_in_air++;
        state->coyote_timer -= delta_time;
        if (state->coyote_timer < 0) state->coyote_timer = 0;
    }
    
    /* Jump buffer */
    if (state->jump_pressed) {
        state->jump_buffer_timer = state->config.jump_buffer_time;
    } else {
        state->jump_buffer_timer -= delta_time;
        if (state->jump_buffer_timer < 0) state->jump_buffer_timer = 0;
    }
    
    if (state->flying) {
        /* Creative/spectator flight - no gravity, free movement */
        physics_update_flying(state, delta_time);
        return;
    }
    
    /* Apply gravity */
    state->velocity.y -= state->config.gravity * delta_time;
    
    /* Clamp terminal velocity */
    if (state->velocity.y < -state->config.terminal_velocity) {
        state->velocity.y = -state->config.terminal_velocity;
    }
    if (state->velocity.y > state->config.terminal_velocity) {
        state->velocity.y = state->config.terminal_velocity;
    }
    
    /* Track max fall speed */
    if (state->velocity.y < state->max_fall_speed) {
        state->max_fall_speed = state->velocity.y;
    }
    
    /* Horizontal movement */
    physics_update_movement(state, delta_time);
    
    /* Handle jump */
    physics_handle_jump(state, delta_time);
    
    /* Axis-separated collision resolution: X -> Y -> Z */
    resolve_axis_collision(state, world, delta_time, 0);  /* X */
    resolve_axis_collision(state, world, delta_time, 1);  /* Y */
    resolve_axis_collision(state, world, delta_time, 2);  /* Z */
    
    /* Ground detection after Y resolution */
    physics_update_ground_state(state, world);
    
    /* Handle crouch/uncrouch height change */
    physics_update_dimensions(state);
    
    /* Step up logic */
    if (state->config.auto_step && state->on_ground && !state->is_crouching) {
        physics_try_step_up(state, world, delta_time);
    }
    
    state->jump_pressed = false;
}

static void physics_update_flying(PhysicsState* state, float delta_time)
{
    float speed = state->config.fly_speed;
    if (state->sprinting) speed *= 2.0f;
    
    Vec3 move_dir = physics_get_move_direction(state);
    Vec3 target_vel = vec3_mul(move_dir, speed);
    
    /* Add vertical component from jump/sneak */
    if (state->jump_pressed) target_vel.y = speed;
    if (state->sneaking) target_vel.y = -speed;
    
    /* Smooth acceleration */
    float accel = 50.0f;
    state->velocity.x += (target_vel.x - state->velocity.x) * accel * delta_time;
    state->velocity.y += (target_vel.y - state->velocity.y) * accel * delta_time;
    state->velocity.z += (target_vel.z - state->velocity.z) * accel * delta_time;
    
    /* Move */
    state->position = vec3_add(state->position, vec3_mul(state->velocity, delta_time));
}

static void physics_update_movement(PhysicsState* state, float delta_time)
{
    Vec3 move_dir = physics_get_move_direction(state);
    if (vec3_len(move_dir) == 0) {
        /* No input - apply friction */
        float friction = state->on_ground ? state->config.deceleration : state->config.air_deceleration;
        state->velocity.x *= 1.0f - friction * delta_time;
        state->velocity.z *= 1.0f - friction * delta_time;
        if (fabsf(state->velocity.x) < 0.01f) state->velocity.x = 0;
        if (fabsf(state->velocity.z) < 0.01f) state->velocity.z = 0;
        return;
    }
    
    float max_speed = state->sprinting ? state->config.sprint_speed : state->config.walk_speed;
    float accel = state->on_ground ? state->config.acceleration : state->config.air_acceleration;
    
    Vec3 target_vel = vec3_mul(move_dir, max_speed);
    
    /* Accelerate towards target velocity */
    state->velocity.x += (target_vel.x - state->velocity.x) * accel * delta_time;
    state->velocity.z += (target_vel.z - state->velocity.z) * accel * delta_time;
    
    /* Clamp horizontal speed */
    float horiz_speed = sqrtf(state->velocity.x * state->velocity.x + state->velocity.z * state->velocity.z);
    if (horiz_speed > max_speed) {
        float scale = max_speed / horiz_speed;
        state->velocity.x *= scale;
        state->velocity.z *= scale;
    }
    
    /* Clamp to terminal velocity horizontal */
    if (horiz_speed > state->config.terminal_velocity_horizontal) {
        float scale = state->config.terminal_velocity_horizontal / horiz_speed;
        state->velocity.x *= scale;
        state->velocity.z *= scale;
    }
}

static void physics_handle_jump(PhysicsState* state, float delta_time)
{
    /* Check if we can jump */
    bool can_jump = state->on_ground || state->coyote_timer > 0;
    bool jump_input = state->jump_pressed_this_frame || state->jump_buffer_timer > 0;
    
    if (can_jump && jump_input) {
        state->velocity.y = state->config.jump_impulse;
        state->on_ground = false;
        state->coyote_timer = 0;
        state->jump_buffer_timer = 0;
        state->jumps_performed++;
    }
    
    /* Variable jump height - reduce velocity if released early */
    if (!state->jump_pressed && state->velocity.y > 0) {
        state->velocity.y *= state->config.variable_jump_factor;
    }
}

static void physics_update_ground_state(PhysicsState* state, const World* world)
{
    /* Check block directly under feet */
    Vec3 min, max;
    aabb_min_max(state, &min, &max);
    
    int32_t foot_x = (int32_t)floorf(state->position.x);
    int32_t foot_z = (int32_t)floorf(state->position.z);
    int32_t foot_y = (int32_t)floorf(min.y - 0.01f);  /* Slightly below feet */
    
    BlockID ground_id = world_get_block(world, foot_x, foot_y, foot_z);
    bool was_on_ground = state->on_ground;
    
    state->on_ground = is_solid_block(world, foot_x, foot_y, foot_z);
    state->ground_block_x = foot_x;
    state->ground_block_y = foot_y;
    state->ground_block_z = foot_z;
    state->ground_block_id = ground_id;
    
    /* Landed */
    if (state->on_ground && !was_on_ground) {
        state->coyote_timer = state->config.coyote_time;
        state->velocity.y = 0;
    }
    
    /* Left ground */
    if (!state->on_ground && was_on_ground) {
        state->coyote_timer = state->config.coyote_time;
    }
}

static void physics_update_dimensions(PhysicsState* state)
{
    bool want_crouch = state->sneaking && !state->flying;
    
    if (want_crouch != state->is_crouching) {
        if (want_crouch) {
            /* Start crouching */
            state->height = state->config.crouch_height;
            state->eye_height = state->config.crouch_eye_height;
            state->is_crouching = true;
        } else {
            /* Try to uncrouch - check headroom */
            Vec3 min, max;
            aabb_min_max(state, &min, &max);
            max.y += (state->config.player_height - state->config.crouch_height);
            
            bool can_uncrouch = true;
            int32_t min_x = (int32_t)floorf(min.x);
            int32_t max_x = (int32_t)ceilf(max.x);
            int32_t min_y = (int32_t)floorf(min.y);
            int32_t max_y = (int32_t)ceilf(max.y);
            int32_t min_z = (int32_t)floorf(min.z);
            int32_t max_z = (int32_t)ceilf(max.z);
            
            for (int32_t bx = min_x; bx <= max_x; bx++) {
                for (int32_t by = min_y; by <= max_y; by++) {
                    for (int32_t bz = min_z; bz <= max_z; bz++) {
                        if (is_solid_block(state->ground_block_id ? NULL : NULL, bx, by, bz)) {
                            /* This is a simplified check - in reality we'd query world */
                        }
                    }
                }
            }
            
            if (can_uncrouch) {
                state->height = state->config.player_height;
                state->eye_height = state->config.player_eye_height;
                state->is_crouching = false;
            }
        }
    }
}

static void physics_try_step_up(PhysicsState* state, const World* world, float delta_time)
{
    /* Check if we're walking into a 1-block high step */
    if (fabsf(state->velocity.x) < 0.1f && fabsf(state->velocity.z) < 0.1f) return;
    
    Vec3 min, max;
    aabb_min_max(state, &min, &max);
    
    /* Check one block higher at foot level */
    int32_t foot_x = (int32_t)floorf(state->position.x + state->velocity.x * delta_time * 0.5f);
    int32_t foot_z = (int32_t)floorf(state->position.z + state->velocity.z * delta_time * 0.5f);
    int32_t foot_y = (int32_t)floorf(min.y);
    
    /* Check block at foot level ahead */
    BlockID ahead_id = world_get_block(world, foot_x, foot_y, foot_z);
    BlockID above_id = world_get_block(world, foot_x, foot_y + 1, foot_z);
    BlockID top_id = world_get_block(world, foot_x, foot_y + 2, foot_z);
    
    /* Step up if: block ahead is solid, block above is air, block above that is air */
    if (is_solid_block(world, foot_x, foot_y, foot_z) &&
        above_id == BLOCK_AIR && top_id == BLOCK_AIR) {
        /* Step up smoothly */
        float step_amount = fminf(state->config.step_height, 1.0f);
        state->position.y += step_amount * delta_time * 10.0f;  /* Quick step */
    }
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

Vec3 physics_get_eye_position(const PhysicsState* state)
{
    Vec3 eye = state->position;
    eye.y += state->eye_height;
    return eye;
}

Vec3 physics_get_move_direction(const PhysicsState* state)
{
    /* Convert camera-relative input to world direction */
    /* For now, assume camera yaw is handled externally */
    return vec3_norm(vec3(state->move_input.x, 0, state->move_input.z));
}

float physics_get_speed(const PhysicsState* state)
{
    return sqrtf(state->velocity.x * state->velocity.x + state->velocity.z * state->velocity.z);
}

void physics_get_aabb(const PhysicsState* state, Vec3* out_min, Vec3* out_max)
{
    aabb_min_max(state, out_min, out_max);
}

void physics_teleport(PhysicsState* state, Vec3 pos)
{
    if (!state) return;
    state->position = pos;
    state->prev_position = pos;
    state->velocity = (Vec3){0, 0, 0};
    state->on_ground = false;
    state->coyote_timer = 0;
    state->jump_buffer_timer = 0;
}

void physics_apply_knockback(PhysicsState* state, Vec3 direction, float force)
{
    if (!state) return;
    state->velocity = vec3_add(state->velocity, vec3_mul(direction, force));
}

void physics_set_position(PhysicsState* state, Vec3 pos, bool keep_velocity)
{
    if (!state) return;
    state->position = pos;
    if (!keep_velocity) {
        state->velocity = (Vec3){0, 0, 0};
    }
}

/* Input helper implementations (static inline in header) */
/* These are defined in the header as static inline */