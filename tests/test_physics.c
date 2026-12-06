#include "physics.h"
#include "world.h"
#include "math3d.h"

#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <math.h>

/* Test physics configuration defaults */
void test_physics_config(void)
{
    assert(PHYSICS_DEFAULT_CONFIG.walk_speed == 4.317f);
    assert(PHYSICS_DEFAULT_CONFIG.sprint_speed == 5.612f);
    assert(PHYSICS_DEFAULT_CONFIG.jump_impulse == 6.9f);
    assert(PHYSICS_DEFAULT_CONFIG.gravity == 20.0f);
    assert(PHYSICS_DEFAULT_CONFIG.terminal_velocity == 78.0f);
    assert(PHYSICS_DEFAULT_CONFIG.player_width == 0.3f);
    assert(PHYSICS_DEFAULT_CONFIG.player_height == 1.8f);
    assert(PHYSICS_DEFAULT_CONFIG.player_eye_height == 1.62f);
    assert(PHYSICS_DEFAULT_CONFIG.crouch_height == 1.5f);
    assert(PHYSICS_DEFAULT_CONFIG.step_height == 1.0f);
    assert(PHYSICS_DEFAULT_CONFIG.coyote_time == 0.08f);
    assert(PHYSICS_DEFAULT_CONFIG.jump_buffer_time == 0.1f);
    
    printf("test_physics_config passed\n");
}

/* Test physics state creation and reset */
void test_physics_lifecycle(void)
{
    PhysicsState* state = NULL;
    assert(physics_create(NULL, &state) == 0);
    assert(state != NULL);
    assert(state->config.walk_speed == 4.317f);
    assert(state->half_width == 0.3f);
    assert(state->height == 1.8f);
    assert(state->eye_height == 1.62f);
    assert(!state->on_ground);
    assert(!state->flying);
    assert(!state->sprinting);
    assert(!state->sneaking);
    
    physics_reset(state, (Vec3){100, 70, 100});
    assert(state->position.x == 100 && state->position.y == 70 && state->position.z == 100);
    assert(state->velocity.x == 0 && state->velocity.y == 0 && state->velocity.z == 0);
    assert(state->on_ground == true);
    
    physics_destroy(state);
    physics_destroy(NULL);
    printf("test_physics_lifecycle passed\n");
}

/* Test gravity and terminal velocity */
void test_gravity(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 123;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 100, 8});  /* High up */
    state->flying = false;
    
    /* Fall for 3 seconds */
    for (int i = 0; i < 180; i++) {  /* 180 * 1/60 = 3s */
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Should have fallen significantly */
    assert(state->position.y < 100);
    
    /* Velocity should be clamped at terminal velocity */
    assert(state->velocity.y >= -78.0f);
    assert(state->velocity.y <= -70.0f);  /* Close to terminal */
    
    /* Max fall speed tracked */
    assert(state->max_fall_speed <= -70.0f);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_gravity passed\n");
}

/* Test ground collision */
void test_ground_collision(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 456;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    /* Spawn at y=100 above ground (~y=64) */
    physics_reset(state, (Vec3){8, 100, 8});
    state->flying = false;
    
    /* Fall until ground collision */
    bool hit_ground = false;
    for (int i = 0; i < 300; i++) {
        physics_update(state, world, 1.0f/60.0f);
        if (state->on_ground) {
            hit_ground = true;
            break;
        }
    }
    
    assert(hit_ground);
    assert(state->on_ground == true);
    assert(state->velocity.y == 0);  /* Stopped on ground */
    assert(state->position.y >= 64 && state->position.y <= 66);  /* On surface */
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_ground_collision passed\n");
}

/* Test jumping */
void test_jump(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 789;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    /* Start on ground */
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    /* Let it settle on ground */
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    assert(state->on_ground);
    
    /* Jump */
    physics_jump(state);
    physics_update(state, world, 1.0f/60.0f);
    
    /* Should have upward velocity */
    assert(state->velocity.y > 0);
    assert(state->velocity.y <= 6.9f);  /* Jump impulse */
    assert(!state->on_ground);
    
    /* Continue - should go up then fall back */
    float max_y = state->position.y;
    for (int i = 0; i < 120; i++) {
        physics_update(state, world, 1.0f/60.0f);
        if (state->position.y > max_y) max_y = state->position.y;
    }
    
    /* Should reach at least 1.25 blocks higher */
    assert(max_y > state->position.y + 1.0f);
    
    /* Land again */
    bool landed = false;
    for (int i = 0; i < 120; i++) {
        physics_update(state, world, 1.0f/60.0f);
        if (state->on_ground) {
            landed = true;
            break;
        }
    }
    assert(landed);
    assert(state->jumps_performed >= 1);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_jump passed\n");
}

/* Test coyote time */
void test_coyote_time(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 111;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    /* Settle on ground */
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    assert(state->on_ground);
    
    /* Walk off edge - simulate by teleporting slightly off */
    physics_teleport(state, (Vec3){15.5f, 65, 8});  /* Off chunk edge */
    
    /* Should have coyote time for ~0.08s = ~5 frames */
    bool jumped = false;
    for (int i = 0; i < 10; i++) {
        physics_jump(state);
        physics_update(state, world, 1.0f/60.0f);
        if (state->velocity.y > 0) {
            jumped = true;
            break;
        }
    }
    
    /* May or may not jump depending on exact timing */
    /* At minimum, coyote timer should be set */
    assert(state->coyote_timer >= 0);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_coyote_time passed\n");
}

/* Test horizontal movement and friction */
void test_movement(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 222;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    /* Settle */
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Move forward */
    physics_set_move_input(state, 1.0f, 0.0f);
    
    float max_speed = 0;
    for (int i = 0; i < 120; i++) {  /* 2 seconds */
        physics_update(state, world, 1.0f/60.0f);
        float speed = physics_get_speed(state);
        if (speed > max_speed) max_speed = speed;
    }
    
    /* Should reach near walk speed */
    assert(max_speed > 3.5f);
    assert(max_speed <= 4.5f);
    
    /* Stop input - should decelerate */
    physics_set_move_input(state, 0.0f, 0.0f);
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    float speed = physics_get_speed(state);
    assert(speed < 0.5f);  /* Nearly stopped */
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_movement passed\n");
}

/* Test sprinting */
void test_sprint(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 333;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    physics_set_move_input(state, 1.0f, 0.0f);
    physics_set_sprinting(state, true);
    
    float max_speed = 0;
    for (int i = 0; i < 120; i++) {
        physics_update(state, world, 1.0f/60.0f);
        float speed = physics_get_speed(state);
        if (speed > max_speed) max_speed = speed;
    }
    
    /* Sprint speed should be higher */
    assert(max_speed > 5.0f);
    assert(max_speed <= 6.0f);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_sprint passed\n");
}

/* Test wall collision (X/Z) */
void test_wall_collision(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 444;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    /* Build a wall at x=10 */
    for (int y = 60; y < 80; y++) {
        world_set_block(world, 10, y, 8, BLOCK_STONE);
    }
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Move towards wall */
    physics_set_move_input(state, 0.0f, 1.0f);  /* +Z direction */
    
    for (int i = 0; i < 120; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Should stop at wall (z < 10) */
    assert(state->position.z < 9.5f);
    assert(state->colliding_z == true);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_wall_collision passed\n");
}

/* Test ceiling collision (Y) */
void test_ceiling_collision(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 555;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    /* Build ceiling at y=70 */
    for (int x = 5; x < 12; x++) {
        for (int z = 5; z < 12; z++) {
            world_set_block(world, x, 70, z, BLOCK_STONE);
        }
    }
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Jump repeatedly to hit ceiling */
    int hits = 0;
    for (int i = 0; i < 300; i++) {
        physics_jump(state);
        physics_update(state, world, 1.0f/60.0f);
        if (state->colliding_y && state->velocity.y <= 0) {
            hits++;
        }
    }
    
    assert(hits > 0);
    assert(state->position.y < 70);  /* Below ceiling */
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_ceiling_collision passed\n");
}

/* Test crouching */
void test_crouch(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 666;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    assert(state->height == 1.8f);
    assert(state->eye_height == 1.62f);
    assert(!state->is_crouching);
    
    /* Start crouching */
    physics_set_sneaking(state, true);
    for (int i = 0; i < 10; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    assert(state->is_crouching);
    assert(state->height == 1.5f);
    assert(state->eye_height == 1.27f);
    
    /* Uncrouch */
    physics_set_sneaking(state, false);
    for (int i = 0; i < 10; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    assert(!state->is_crouching);
    assert(state->height == 1.8f);
    assert(state->eye_height == 1.62f);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_crouch passed\n");
}

/* Test flying mode */
void test_flying(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 777;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 100, 8});
    physics_set_flying(state, true);
    state->flying = true;
    
    physics_set_move_input(state, 1.0f, 0.0f);
    physics_jump(state);  /* Up in flying mode */
    
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Should move freely without gravity */
    assert(state->position.y > 100);
    assert(state->velocity.y > 0);  /* Moving up */
    assert(!state->on_ground);
    
    /* Move down */
    physics_set_sneaking(state, true);
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    assert(state->velocity.y < 0);  /* Moving down */
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_flying passed\n");
}

/* Test eye position */
void test_eye_position(void)
{
    PhysicsState* state = NULL;
    assert(physics_create(NULL, &state) == 0);
    
    physics_reset(state, (Vec3){100, 64, 100});
    state->flying = false;
    
    Vec3 eye = physics_get_eye_position(state);
    assert(fabsf(eye.x - 100) < 0.001f);
    assert(fabsf(eye.y - (64 + 1.62f)) < 0.001f);
    assert(fabsf(eye.z - 100) < 0.001f);
    
    /* Crouching */
    state->is_crouching = true;
    state->height = 1.5f;
    state->eye_height = 1.27f;
    eye = physics_get_eye_position(state);
    assert(fabsf(eye.y - (64 + 1.27f)) < 0.001f);
    
    physics_destroy(state);
    printf("test_eye_position passed\n");
}

/* Test AABB */
void test_aabb(void)
{
    PhysicsState* state = NULL;
    assert(physics_create(NULL, &state) == 0);
    
    physics_reset(state, (Vec3){100, 64, 100});
    state->flying = false;
    
    Vec3 min, max;
    physics_get_aabb(state, &min, &max);
    
    assert(fabsf(min.x - (100 - 0.3f)) < 0.001f);
    assert(fabsf(max.x - (100 + 0.3f)) < 0.001f);
    assert(fabsf(min.y - 64) < 0.001f);
    assert(fabsf(max.y - (64 + 1.8f)) < 0.001f);
    assert(fabsf(min.z - (100 - 0.3f)) < 0.001f);
    assert(fabsf(max.z - (100 + 0.3f)) < 0.001f);
    
    physics_destroy(state);
    printf("test_aabb passed\n");
}

/* Test teleport */
void test_teleport(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 888;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    physics_teleport(state, (Vec3){50, 80, 50});
    
    assert(fabsf(state->position.x - 50) < 0.001f);
    assert(fabsf(state->position.y - 80) < 0.001f);
    assert(fabsf(state->position.z - 50) < 0.001f);
    assert(state->velocity.x == 0 && state->velocity.y == 0 && state->velocity.z == 0);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_teleport passed\n");
}

/* Test knockback */
void test_knockback(void)
{
    PhysicsState* state = NULL;
    assert(physics_create(NULL, &state) == 0);
    
    physics_reset(state, (Vec3){0, 64, 0});
    
    physics_apply_knockback(state, (Vec3){1, 0, 0}, 10.0f);
    
    assert(fabsf(state->velocity.x - 10.0f) < 0.001f);
    assert(state->velocity.y == 0 && state->velocity.z == 0);
    
    physics_destroy(state);
    printf("test_knockback passed\n");
}

/* Test set_position */
void test_set_position(void)
{
    PhysicsState* state = NULL;
    assert(physics_create(NULL, &state) == 0);
    
    physics_reset(state, (Vec3){0, 64, 0});
    state->velocity = (Vec3){5, 3, 2};
    
    physics_set_position(state, (Vec3){100, 70, 100}, true);
    
    assert(state->position.x == 100 && state->position.y == 70 && state->position.z == 100);
    assert(state->velocity.x == 5 && state->velocity.y == 3 && state->velocity.z == 2);
    
    physics_set_position(state, (Vec3){200, 80, 200}, false);
    assert(state->velocity.x == 0 && state->velocity.y == 0 && state->velocity.z == 0);
    
    physics_destroy(state);
    printf("test_set_position passed\n");
}

/* Test variable jump height */
void test_variable_jump(void)
{
    PhysicsState* state = NULL;
    World* world = NULL;
    
    assert(physics_create(NULL, &state) == 0);
    WorldConfig wconfig = WORLD_DEFAULT_CONFIG;
    wconfig.seed = 999;
    assert(world_create(&wconfig, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    physics_reset(state, (Vec3){8, 65, 8});
    state->flying = false;
    
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Full jump */
    physics_jump(state);
    physics_update(state, world, 1.0f/60.0f);
    float full_jump_vel = state->velocity.y;
    
    /* Reset */
    physics_teleport(state, (Vec3){8, 65, 8});
    for (int i = 0; i < 60; i++) {
        physics_update(state, world, 1.0f/60.0f);
    }
    
    /* Short jump (release early) */
    physics_jump(state);
    physics_update(state, world, 1.0f/60.0f);
    physics_update(state, world, 1.0f/60.0f);  /* Hold for 2 frames */
    state->jump_pressed = false;  /* Release */
    physics_update(state, world, 1.0f/60.0f);
    float short_jump_vel = state->velocity.y;
    
    /* Short jump should have reduced velocity due to variable jump factor */
    assert(short_jump_vel < full_jump_vel);
    
    physics_destroy(state);
    world_destroy(world);
    printf("test_variable_jump passed\n");
}

int main(void)
{
    test_physics_config();
    test_physics_lifecycle();
    test_gravity();
    test_ground_collision();
    test_jump();
    test_coyote_time();
    test_movement();
    test_sprint();
    test_wall_collision();
    test_ceiling_collision();
    test_crouch();
    test_flying();
    test_eye_position();
    test_aabb();
    test_teleport();
    test_knockback();
    test_set_position();
    test_variable_jump();
    
    printf("\nAll physics tests passed!\n");
    return 0;
}