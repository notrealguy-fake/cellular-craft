#ifndef CELLULAR_CRAFT_PHYSICS_H
#define CELLULAR_CRAFT_PHYSICS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "world.h"
#include "math3d.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file physics.h
 * @brief Player physics with AABB collision, gravity, and movement.
 *
 * Features:
 * - Axis-separated collision (X → Y → Z) for accurate sliding
 * - Gravity with terminal velocity
 * - Jump impulse with variable height
 * - Horizontal acceleration and friction
 * - Ground state detection (on_ground, coyote time)
 * - Step height for walking up 1-block steps
 * - Head collision detection (crouch/uncrouch)
 *
 * Ownership model:
 * - PhysicsState created by physics_create() and owned by caller.
 * - All functions take explicit PhysicsState*; no global state.
 */

/* Physics configuration */
typedef struct PhysicsConfig {
    /* Movement */
    float walk_speed;           /* Max walk speed (m/s) */
    float sprint_speed;         /* Max sprint speed (m/s) */
    float fly_speed;            /* Max fly speed (m/s) */
    float acceleration;         /* Horizontal acceleration (m/s²) */
    float deceleration;         /* Horizontal deceleration/friction (m/s²) */
    float air_acceleration;     /* Air control acceleration (m/s²) */
    float air_deceleration;     /* Air deceleration (m/s²) */
    
    /* Jumping */
    float jump_impulse;         /* Initial jump velocity (m/s) */
    float jump_height;          /* Target jump height (blocks) */
    float coyote_time;          /* Coyote time after leaving ground (s) */
    float jump_buffer_time;     /* Input buffer before landing (s) */
    float variable_jump_factor; /* Multiplier for early release (0-1) */
    
    /* Gravity */
    float gravity;              /* Gravity acceleration (m/s²) */
    float terminal_velocity;    /* Max fall speed (m/s) */
    float terminal_velocity_horizontal; /* Max horizontal speed from physics */
    
    /* Collision */
    float step_height;          /* Max step-up height (blocks) */
    float player_width;         /* Player AABB half-width (blocks) */
    float player_height;        /* Player AABB height (blocks) */
    float player_eye_height;    /* Eye height from feet (blocks) */
    float crouch_height;        /* Crouch AABB height (blocks) */
    float crouch_eye_height;    /* Crouch eye height (blocks) */
    bool auto_step;             /* Auto-step up 1 block */
    
    /* Interaction */
    float reach_distance;       /* Block reach distance (blocks) */
} PhysicsConfig;

extern const PhysicsConfig PHYSICS_DEFAULT_CONFIG;

/* Physics state */
typedef struct PhysicsState {
    /* Configuration (immutable after create) */
    PhysicsConfig config;
    
    /* Position and velocity */
    Vec3 position;              /* Feet position (world) */
    Vec3 velocity;              /* Current velocity (m/s) */
    Vec3 prev_position;         /* Previous frame position */
    
    /* Input state */
    Vec3 move_input;            /* Normalized move input (-1 to 1) */
    bool jump_pressed;          /* Jump key currently pressed */
    bool jump_pressed_this_frame; /* Jump pressed this frame */
    bool sprinting;             /* Sprint modifier held */
    bool sneaking;              /* Sneak/crouch held */
    bool flying;                /* Creative/spectator flying */
    
    /* Ground state */
    bool on_ground;             /* Currently on ground */
    bool was_on_ground;         /* Was on ground last frame */
    float coyote_timer;         /* Time since left ground */
    float jump_buffer_timer;    /* Time since jump input */
    
    /* Collision state */
    bool colliding_x;           /* Hit wall on X this frame */
    bool colliding_y;           /* Hit floor/ceiling on Y this frame */
    bool colliding_z;           /* Hit wall on Z this frame */
    int32_t ground_block_x;     /* Block under feet */
    int32_t ground_block_y;
    int32_t ground_block_z;
    BlockID ground_block_id;    /* Block type under feet */
    
    /* Player dimensions */
    float half_width;           /* Current half-width */
    float height;               /* Current height */
    float eye_height;           /* Current eye height */
    bool is_crouching;          /* Currently crouching */
    
    /* Stats */
    uint64_t ticks_on_ground;
    uint64_t ticks_in_air;
    uint32_t jumps_performed;
    float max_fall_speed;
} PhysicsState;

/**
 * @brief Create physics state with configuration.
 *
 * @param config Physics configuration (may be NULL for defaults).
 * @param out_state Pointer to receive created state.
 * @return 0 on success, non-zero on failure.
 */
int physics_create(const PhysicsConfig* config, PhysicsState** out_state);

/**
 * @brief Destroy physics state.
 *
 * @param state Physics state to destroy (may be NULL).
 */
void physics_destroy(PhysicsState* state);

/**
 * @brief Reset physics state to defaults (respawn).
 *
 * @param state Physics state to reset.
 * @param spawn_pos Spawn position (feet).
 */
void physics_reset(PhysicsState* state, Vec3 spawn_pos);

/**
 * @brief Update physics for one frame.
 *
 * Processes input, applies forces, resolves collisions.
 *
 * @param state Physics state.
 * @param world World context for collision queries.
 * @param delta_time Time since last frame (seconds).
 */
void physics_update(PhysicsState* state, const World* world, float delta_time);

/**
 * @brief Set move input for this frame.
 *
 * @param state Physics state.
 * @param forward Forward/backward (-1 to 1).
 * @param right Left/right (-1 to 1).
 */
static inline void physics_set_move_input(PhysicsState* state, float forward, float right)
{
    if (state) {
        state->move_input.x = right;
        state->move_input.z = forward;
    }
}

/**
 * @brief Set jump input (call when jump key pressed).
 *
 * @param state Physics state.
 */
static inline void physics_jump(PhysicsState* state)
{
    if (state) {
        state->jump_pressed = true;
        state->jump_pressed_this_frame = true;
    }
}

/**
 * @brief Set sprint state.
 */
static inline void physics_set_sprinting(PhysicsState* state, bool sprinting)
{
    if (state) state->sprinting = sprinting;
}

/**
 * @brief Set flying mode (creative/spectator).
 */
static inline void physics_set_flying(PhysicsState* state, bool flying)
{
    if (state) state->flying = flying;
}

/**
 * @brief Set crouch/sneak state.
 */
static inline void physics_set_sneaking(PhysicsState* state, bool sneaking)
{
    if (state) state->sneaking = sneaking;
}

/**
 * @brief Get current eye position (for camera).
 */
Vec3 physics_get_eye_position(const PhysicsState* state);

/**
 * @brief Get movement direction vector (horizontal, normalized).
 */
Vec3 physics_get_move_direction(const PhysicsState* state);

/**
 * @brief Get current speed (horizontal magnitude).
 */
float physics_get_speed(const PhysicsState* state);

/**
 * @brief Check if player is on ground.
 */
static inline bool physics_is_on_ground(const PhysicsState* state)
{
    return state ? state->on_ground : false;
}

/**
 * @brief Check if player is in air (not on ground).
 */
static inline bool physics_is_in_air(const PhysicsState* state)
{
    return state ? !state->on_ground : false;
}

/**
 * @brief Check if player is sprinting.
 */
static inline bool physics_is_sprinting(const PhysicsState* state)
{
    return state ? state->sprinting : false;
}

/**
 * @brief Check if player is flying.
 */
static inline bool physics_is_flying(const PhysicsState* state)
{
    return state ? state->flying : false;
}

/**
 * @brief Check if player is crouching.
 */
static inline bool physics_is_crouching(const PhysicsState* state)
{
    return state ? state->is_crouching : false;
}

/**
 * @brief Get player AABB (min corner, max corner).
 *
 * @param state Physics state.
 * @param out_min Output minimum corner.
 * @param out_max Output maximum corner.
 */
void physics_get_aabb(const PhysicsState* state, Vec3* out_min, Vec3* out_max);

/**
 * @brief Teleport player to position (resets velocity).
 *
 * @param state Physics state.
 * @param pos Target position (feet).
 */
void physics_teleport(PhysicsState* state, Vec3 pos);

/**
 * @brief Apply knockback (for damage, explosions).
 *
 * @param state Physics state.
 * @param direction Knockback direction (normalized).
 * @param force Knockback force (m/s).
 */
void physics_apply_knockback(PhysicsState* state, Vec3 direction, float force);

/**
 * @brief Set position directly (for vehicles, teleportation).
 *
 * @param state Physics state.
 * @param pos New position.
 * @param keep_velocity Whether to keep current velocity.
 */
void physics_set_position(PhysicsState* state, Vec3 pos, bool keep_velocity);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_PHYSICS_H */
