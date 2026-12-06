#include "interaction.h"

#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

/* GLFW key codes for input handling */
#define GLFW_KEY_LEFT_CONTROL  341
#define GLFW_KEY_RIGHT_CONTROL 345
#define GLFW_KEY_F             70

/* Default configuration */
const InteractionConfig INTERACTION_DEFAULT_CONFIG = {
    .reach_distance = 5.0f,         /* 5 blocks reach */
    .dig_speed = 1.0f,
    .place_cooldown = 0.1f,         /* 100ms between placements */
    .position_update_interval = 0.05f, /* 20 Hz */
    .auto_swing = true
};

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static void interaction_raycast(InteractionContext* ctx)
{
    RaycastConfig rcfg = RAYCAST_DEFAULT_CONFIG;
    rcfg.max_distance = ctx->config.reach_distance;
    rcfg.include_liquids = false;
    rcfg.include_replaceable = false;

    int result = raycast_from_camera(ctx->world, ctx->camera, &rcfg, &ctx->current_target);
    if (result == 0 && ctx->current_target.hit) {
        ctx->has_target = true;
    } else {
        ctx->has_target = false;
    }
}

static int interaction_send_dig_packet(InteractionContext* ctx, int32_t status)
{
    if (!ctx->has_target) return -1;

    int result = protocol_write_player_digging(
        ctx->protocol,
        status,
        ctx->current_target.block_x,
        ctx->current_target.block_y,
        ctx->current_target.block_z,
        ctx->current_target.face
    );

    if (result == 0 && ctx->config.auto_swing) {
        interaction_swing_arm(ctx, 0);  /* Main hand */
    }

    return result;
}

static int interaction_send_place_packet(InteractionContext* ctx)
{
    if (!ctx->has_target) return -1;

    /* Calculate cursor position on face (simplified: center of face) */
    float cursor_x = 0.5f;
    float cursor_y = 0.5f;
    float cursor_z = 0.5f;

    /* Adjust based on face hit */
    switch (ctx->current_target.face) {
        case 0: cursor_y = 0.0f; break; /* DOWN */
        case 1: cursor_y = 1.0f; break; /* UP */
        case 2: cursor_z = 0.0f; break; /* NORTH */
        case 3: cursor_z = 1.0f; break; /* SOUTH */
        case 4: cursor_x = 0.0f; break; /* WEST */
        case 5: cursor_x = 1.0f; break; /* EAST */
    }

    int result = protocol_write_player_block_placement(
        ctx->protocol,
        0,  /* Main hand */
        ctx->current_target.block_x,
        ctx->current_target.block_y,
        ctx->current_target.block_z,
        ctx->current_target.face,
        cursor_x, cursor_y, cursor_z
    );

    if (result == 0 && ctx->config.auto_swing) {
        interaction_swing_arm(ctx, 0);
    }

    /* Apply block locally for immediate feedback */
    if (result == 0) {
        /* Calculate the block position where the new block should be placed */
        int32_t place_x = ctx->current_target.block_x;
        int32_t place_y = ctx->current_target.block_y;
        int32_t place_z = ctx->current_target.block_z;

        switch (ctx->current_target.face) {
            case 0: place_y -= 1; break; /* DOWN */
            case 1: place_y += 1; break; /* UP */
            case 2: place_z -= 1; break; /* NORTH */
            case 3: place_z += 1; break; /* SOUTH */
            case 4: place_x -= 1; break; /* WEST */
            case 5: place_x += 1; break; /* EAST */
        }

        /* Assume holding stone for now - TODO: get from inventory */
        world_set_block(ctx->world, place_x, place_y, place_z, BLOCK_STONE);
    }

    return result;
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

int interaction_create(World* world, ProtocolContext* protocol, Camera* camera,
                       PlatformContext* platform, const InteractionConfig* config,
                       InteractionContext** out_interaction)
{
    if (!world || !protocol || !camera || !platform || !out_interaction) return -1;

    InteractionContext* ctx = calloc(1, sizeof(InteractionContext));
    if (!ctx) return -1;

    ctx->config = config ? *config : INTERACTION_DEFAULT_CONFIG;
    ctx->world = world;
    ctx->protocol = protocol;
    ctx->camera = camera;
    ctx->platform = platform;

    ctx->place_cooldown_timer = 0.0f;
    ctx->position_update_timer = 0.0f;
    ctx->last_sent_position = (Vec3){0, 0, 0};
    ctx->last_sent_yaw = 0.0f;
    ctx->last_sent_pitch = 0.0f;
    ctx->last_sent_on_ground = false;
    ctx->has_target = false;

    *out_interaction = ctx;
    return 0;
}

void interaction_destroy(InteractionContext* ctx)
{
    if (!ctx) return;
    free(ctx);
}

void interaction_update(InteractionContext* ctx, float delta_time)
{
    if (!ctx) return;

    /* Update raycast target */
    interaction_raycast(ctx);

    /* Update cooldowns */
    if (ctx->place_cooldown_timer > 0.0f) {
        ctx->place_cooldown_timer -= delta_time;
        if (ctx->place_cooldown_timer < 0.0f) ctx->place_cooldown_timer = 0.0f;
    }

    /* Update position update timer */
    ctx->position_update_timer += delta_time;
    if (ctx->position_update_timer >= ctx->config.position_update_interval) {
        interaction_send_position(ctx);
        ctx->position_update_timer = 0.0f;
    }

    /* Handle dig input */
    bool dig_pressed = ctx->platform && platform_is_key_pressed(ctx->platform, GLFW_KEY_LEFT_CONTROL);  /* Example: LCTRL for dig */
    bool place_pressed = ctx->platform && platform_is_key_pressed(ctx->platform, GLFW_KEY_RIGHT_CONTROL);  /* Example: RCTRL for place */

    if (dig_pressed) {
        if (!ctx->digging) {
            interaction_start_digging(ctx);
        }
    } else if (ctx->digging) {
        interaction_finish_digging(ctx, true);
    }

    /* Handle place input */
    if (place_pressed && interaction_can_place(ctx)) {
        interaction_place_block(ctx);
        ctx->place_cooldown_timer = ctx->config.place_cooldown;
    }

    /* Handle swing input */
    bool swing_pressed = ctx->platform && platform_is_key_pressed(ctx->platform, GLFW_KEY_F);
    if (swing_pressed) {
        interaction_swing_arm(ctx, 0);
    }
}

int interaction_start_digging(InteractionContext* ctx)
{
    if (!ctx || !ctx->has_target) return -1;

    ctx->digging = true;
    ctx->dig_block_x = ctx->current_target.block_x;
    ctx->dig_block_y = ctx->current_target.block_y;
    ctx->dig_block_z = ctx->current_target.block_z;
    ctx->dig_face = ctx->current_target.face;
    ctx->dig_progress = 0.0f;
    ctx->dig_start_time = 0.0f;  /* Would use actual time */

    return interaction_send_dig_packet(ctx, 0);  /* 0 = Started Digging */
}

int interaction_finish_digging(InteractionContext* ctx, bool finished)
{
    if (!ctx || !ctx->digging) return -1;

    int status = finished ? 2 : 1;  /* 2 = Finished, 1 = Cancelled */
    int result = protocol_write_player_digging(
        ctx->protocol,
        status,
        ctx->dig_block_x,
        ctx->dig_block_y,
        ctx->dig_block_z,
        ctx->dig_face
    );

    if (result == 0 && finished && ctx->config.auto_swing) {
        interaction_swing_arm(ctx, 0);
    }

    /* Apply block break locally */
    if (finished && result == 0) {
        world_set_block(ctx->world, ctx->dig_block_x, ctx->dig_block_y, ctx->dig_block_z, BLOCK_AIR);
        ctx->blocks_broken++;
    }

    ctx->digging = false;
    return result;
}

int interaction_place_block(InteractionContext* ctx)
{
    if (!ctx || !ctx->has_target) return -1;
    if (!interaction_can_place(ctx)) return -1;

    int result = interaction_send_place_packet(ctx);
    return result;
}

int interaction_send_position(InteractionContext* ctx)
{
    if (!ctx || !ctx->protocol) return -1;

    Vec3 pos = camera_get_position(ctx->camera);
    float yaw = ctx->camera->yaw;
    float pitch = ctx->camera->pitch;

    /* Check if position/rotation changed significantly */
    float dx = pos.x - ctx->last_sent_position.x;
    float dy = pos.y - ctx->last_sent_position.y;
    float dz = pos.z - ctx->last_sent_position.z;
    float dist_sq = dx*dx + dy*dy + dz*dz;
    float yaw_diff = fabsf(yaw - ctx->last_sent_yaw);
    float pitch_diff = fabsf(pitch - ctx->last_sent_pitch);

    if (dist_sq < 0.0001f && yaw_diff < 0.1f && pitch_diff < 0.1f) {
        return 0;  /* No significant change */
    }

    int result = protocol_write_player_position_and_rotation(
        ctx->protocol,
        pos.x, pos.y, pos.z,
        yaw, pitch,
        ctx->camera->on_ground
    );

    if (result == 0) {
        ctx->last_sent_position = pos;
        ctx->last_sent_yaw = yaw;
        ctx->last_sent_pitch = pitch;
        ctx->last_sent_on_ground = ctx->camera->on_ground;
        ctx->position_updates_sent++;
    }

    return result;
}

int interaction_send_position_only(InteractionContext* ctx)
{
    if (!ctx || !ctx->protocol) return -1;

    Vec3 pos = camera_get_position(ctx->camera);

    int result = protocol_write_player_position(
        ctx->protocol,
        pos.x, pos.y, pos.z,
        ctx->camera->on_ground
    );

    if (result == 0) {
        ctx->last_sent_position = pos;
        ctx->position_updates_sent++;
    }

    return result;
}

int interaction_swing_arm(InteractionContext* ctx, int hand)
{
    if (!ctx || !ctx->protocol) return -1;

    /* Packet ID: 0x1C - Swing Arm */
    /* For now, just return success - would need packet implementation */
    (void)hand;
    return 0;
}

bool interaction_get_target(const InteractionContext* ctx, RaycastHit* out_hit)
{
    if (!ctx || !ctx->has_target || !out_hit) return false;
    *out_hit = ctx->current_target;
    return true;
}
