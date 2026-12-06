#ifndef CELLULAR_CRAFT_INTERACTION_H
#define CELLULAR_CRAFT_INTERACTION_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "world.h"
#include "protocol.h"
#include "raycast.h"
#include "camera.h"
#include "platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file interaction.h
 * @brief Client-side block interaction and player position synchronization.
 *
 * Handles:
 * - Voxel raycasting from camera for block targeting
 * - Block digging (break) with proper status sequence
 * - Block placement with cursor position
 * - Periodic player position/rotation updates to server
 * - Swing animation trigger
 *
 * Ownership model:
 * - InteractionContext created by interaction_create() and owned by caller.
 * - All functions take explicit InteractionContext*; no global state.
 */

/* Interaction configuration */
typedef struct InteractionConfig {
    float reach_distance;         /* Maximum reach for block interaction (default: 5.0 blocks) */
    float dig_speed;              /* Digging speed multiplier (default: 1.0) */
    float place_cooldown;         /* Minimum time between placements (default: 0.1s) */
    float position_update_interval; /* Position update interval (default: 0.05s = 20Hz) */
    bool auto_swing;              /* Automatically send swing animation on dig/place */
} InteractionConfig;

extern const InteractionConfig INTERACTION_DEFAULT_CONFIG;

/* Interaction state */
typedef struct InteractionContext {
    /* Configuration (immutable after create) */
    InteractionConfig config;

    /* World and protocol references (not owned) */
    World* world;
    ProtocolContext* protocol;
    Camera* camera;
    PlatformContext* platform;

    /* Digging state */
    bool digging;                 /* Currently digging a block */
    int32_t dig_block_x;          /* Target block coordinates */
    int32_t dig_block_y;
    int32_t dig_block_z;
    int32_t dig_face;             /* Face being dug */
    float dig_progress;           /* Dig progress (0.0 to 1.0) */
    float dig_start_time;         /* When digging started */

    /* Placement state */
    float place_cooldown_timer;   /* Cooldown between placements */

    /* Position update */
    float position_update_timer;  /* Timer for position updates */
    Vec3 last_sent_position;      /* Last position sent to server */
    float last_sent_yaw;          /* Last yaw sent */
    float last_sent_pitch;        /* Last pitch sent */
    bool last_sent_on_ground;     /* Last on_ground sent */

    /* Current target */
    RaycastHit current_target;    /* Current raycast hit */
    bool has_target;              /* Whether we have a valid target */

    /* Stats */
    uint32_t blocks_broken;
    uint32_t blocks_placed;
    uint32_t position_updates_sent;
} InteractionContext;

/**
 * @brief Create interaction context.
 *
 * @param world World context.
 * @param protocol Protocol context.
 * @param camera Camera for raycasting.
 * @param platform Platform context for input.
 * @param config Interaction configuration (may be NULL for defaults).
 * @param out_interaction Pointer to receive created context.
 * @return 0 on success, non-zero on failure.
 */
int interaction_create(World* world, ProtocolContext* protocol, Camera* camera,
                       PlatformContext* platform, const InteractionConfig* config,
                       InteractionContext** out_interaction);

/**
 * @brief Destroy interaction context.
 *
 * @param ctx Interaction context to destroy (may be NULL).
 */
void interaction_destroy(InteractionContext* ctx);

/**
 * @brief Update interaction state (call once per frame).
 *
 * Processes input, updates raycast, sends packets.
 *
 * @param ctx Interaction context.
 * @param delta_time Time since last frame (seconds).
 */
void interaction_update(InteractionContext* ctx, float delta_time);

/**
 * @brief Start digging the currently targeted block.
 *
 * Sends "Start Digging" packet. Call repeatedly while holding dig button.
 *
 * @param ctx Interaction context.
 * @return 0 on success, non-zero if no target or error.
 */
int interaction_start_digging(InteractionContext* ctx);

/**
 * @brief Continue/finish digging the targeted block.
 *
 * Sends "Finished Digging" or "Cancel Digging" packet.
 *
 * @param ctx Interaction context.
 * @param finished true to finish digging, false to cancel.
 * @return 0 on success, non-zero on error.
 */
int interaction_finish_digging(InteractionContext* ctx, bool finished);

/**
 * @brief Place a block at the targeted location.
 *
 * Uses the currently held item (main hand).
 *
 * @param ctx Interaction context.
 * @return 0 on success, non-zero if no valid target or error.
 */
int interaction_place_block(InteractionContext* ctx);

/**
 * @brief Send player position and rotation to server.
 *
 * Called automatically by interaction_update at configured interval.
 *
 * @param ctx Interaction context.
 * @return 0 on success, non-zero on error.
 */
int interaction_send_position(InteractionContext* ctx);

/**
 * @brief Send player position only (no rotation).
 *
 * @param ctx Interaction context.
 * @return 0 on success, non-zero on error.
 */
int interaction_send_position_only(InteractionContext* ctx);

/**
 * @brief Send swing animation (arm swing) packet.
 *
 * @param ctx Interaction context.
 * @param hand Hand: 0=main hand, 1=off hand.
 * @return 0 on success, non-zero on error.
 */
int interaction_swing_arm(InteractionContext* ctx, int hand);

/**
 * @brief Get current raycast target block.
 *
 * @param ctx Interaction context.
 * @param out_hit Pointer to receive hit result.
 * @return true if has valid target, false otherwise.
 */
bool interaction_get_target(const InteractionContext* ctx, RaycastHit* out_hit);

/**
 * @brief Check if currently digging.
 */
static inline bool interaction_is_digging(const InteractionContext* ctx)
{
    return ctx && ctx->digging;
}

/**
 * @brief Check if place cooldown is active.
 */
static inline bool interaction_can_place(const InteractionContext* ctx)
{
    return ctx && ctx->place_cooldown_timer <= 0.0f;
}

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_INTERACTION_H */
