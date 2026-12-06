#include "camera.h"

#include <GLFW/glfw3.h>

#include <stdlib.h>
#include <math.h>
#include <stdio.h>

/* Default configuration */
const CameraConfig CAMERA_DEFAULT_CONFIG = {
    .fov_y = 70.0f,
    .aspect = 16.0f / 9.0f,
    .near_plane = 0.1f,
    .far_plane = 1000.0f,
    .move_speed = 4.317f,      /* Minecraft default walk speed (blocks/sec) */
    .sprint_multiplier = 1.3f,
    .mouse_sensitivity = 0.15f,
    .pitch_limit = 89.0f,
    .invert_y = false
};

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static void camera_update_vectors(Camera* cam)
{
    float yaw_rad = DEG2RAD(cam->yaw);
    float pitch_rad = DEG2RAD(cam->pitch);

    /* Forward vector */
    cam->forward.x = cosf(pitch_rad) * sinf(yaw_rad);
    cam->forward.y = sinf(pitch_rad);
    cam->forward.z = cosf(pitch_rad) * cosf(yaw_rad);
    cam->forward = vec3_norm(cam->forward);

    /* Right vector */
    cam->right = vec3_norm(vec3_cross(cam->forward, VEC3_UP));

    /* Up vector */
    cam->up = vec3_norm(vec3_cross(cam->right, cam->forward));
}

static void camera_update_matrices(Camera* cam)
{
    /* View matrix: world -> camera */
    Vec3 center = vec3_add(cam->position, cam->forward);
    cam->view = mat4_look_at(cam->position, center, cam->up);

    /* Projection matrix */
    cam->projection = mat4_perspective(
        DEG2RAD(cam->config.fov_y),
        cam->config.aspect,
        cam->config.near_plane,
        cam->config.far_plane
    );

    /* Combined view-projection */
    cam->view_proj = mat4_mul(&cam->projection, &cam->view);

    /* Extract frustum planes from view-projection matrix */
    /* Planes in world space: [left, right, bottom, top, near, far] */
    float* m = cam->view_proj.m;

    /* Left plane */
    cam->frustum_planes[0] = vec4(
        m[3] + m[0], m[7] + m[4], m[11] + m[8], m[15] + m[12]
    );
    /* Right plane */
    cam->frustum_planes[1] = vec4(
        m[3] - m[0], m[7] - m[4], m[11] - m[8], m[15] - m[12]
    );
    /* Bottom plane */
    cam->frustum_planes[2] = vec4(
        m[3] + m[1], m[7] + m[5], m[11] + m[9], m[15] + m[13]
    );
    /* Top plane */
    cam->frustum_planes[3] = vec4(
        m[3] - m[1], m[7] - m[5], m[11] - m[9], m[15] - m[13]
    );
    /* Near plane */
    cam->frustum_planes[4] = vec4(
        m[3] + m[2], m[7] + m[6], m[11] + m[10], m[15] + m[14]
    );
    /* Far plane */
    cam->frustum_planes[5] = vec4(
        m[3] - m[2], m[7] - m[6], m[11] - m[10], m[15] - m[14]
    );

    /* Normalize planes */
    for (int i = 0; i < 6; i++) {
        Vec4 p = cam->frustum_planes[i];
        float len = sqrtf(p.x * p.x + p.y * p.y + p.z * p.z);
        if (len > 0) {
            cam->frustum_planes[i] = vec4(p.x / len, p.y / len, p.z / len, p.w / len);
        }
    }
}

static void camera_process_mouse(Camera* cam, PlatformContext* platform, float delta_time)
{
    if (!cam->cursor_locked) return;

    double dx, dy;
    platform_get_cursor_pos(platform, &dx, &dy);

    /* Get window center for recentering */
    int w, h;
    platform_get_window_size(platform, &w, &h);
    double center_x = w * 0.5;
    double center_y = h * 0.5;

    /* Calculate delta from center */
    float delta_yaw = (float)(center_x - dx) * cam->config.mouse_sensitivity;
    float delta_pitch = (float)(center_y - dy) * cam->config.mouse_sensitivity;

    if (cam->config.invert_y) {
        delta_pitch = -delta_pitch;
    }

    cam->yaw += delta_yaw;
    cam->pitch += delta_pitch;

    /* Clamp pitch */
    if (cam->pitch > cam->config.pitch_limit) cam->pitch = cam->config.pitch_limit;
    if (cam->pitch < -cam->config.pitch_limit) cam->pitch = -cam->config.pitch_limit;

    /* Normalize yaw to -180..180 */
    while (cam->yaw > 180.0f) cam->yaw -= 360.0f;
    while (cam->yaw < -180.0f) cam->yaw += 360.0f;

    /* Recenter cursor */
    platform_set_cursor_pos(platform, center_x, center_y);
}

static void camera_process_movement(Camera* cam, PlatformContext* platform, float delta_time)
{
    float speed = cam->config.move_speed;
    if (cam->sprinting) speed *= cam->config.sprint_multiplier;
    if (cam->flying) speed *= 2.0f;  /* Flying is faster */

    Vec3 move = VEC3_ZERO;

    /* Forward/Backward */
    if (platform_is_key_pressed(platform, GLFW_KEY_W)) {
        move = vec3_add(move, cam->forward);
    }
    if (platform_is_key_pressed(platform, GLFW_KEY_S)) {
        move = vec3_sub(move, cam->forward);
    }

    /* Left/Right */
    if (platform_is_key_pressed(platform, GLFW_KEY_A)) {
        move = vec3_sub(move, cam->right);
    }
    if (platform_is_key_pressed(platform, GLFW_KEY_D)) {
        move = vec3_add(move, cam->right);
    }

    /* Up/Down (flying or jump) */
    if (cam->flying) {
        if (platform_is_key_pressed(platform, GLFW_KEY_SPACE)) {
            move.y += 1.0f;
        }
        if (platform_is_key_pressed(platform, GLFW_KEY_LEFT_SHIFT)) {
            move.y -= 1.0f;
        }
    } else {
        /* Jump */
        if (platform_is_key_pressed(platform, GLFW_KEY_SPACE) && cam->on_ground) {
            move.y = 1.0f;  /* Impulse handled by physics, but we can add velocity */
            cam->velocity.y = 8.0f;  /* Jump velocity */
        }
    }

    /* Normalize horizontal movement */
    float horiz_len = sqrtf(move.x * move.x + move.z * move.z);
    if (horiz_len > 0) {
        move.x /= horiz_len;
        move.z /= horiz_len;
    }

    /* Apply movement */
    cam->position = vec3_add(cam->position, vec3_mul(move, speed * delta_time));

    /* Apply gravity if not flying */
    if (!cam->flying) {
        cam->velocity.y -= 20.0f * delta_time;  /* Gravity */
        cam->position.y += cam->velocity.y * delta_time;

        /* Simple ground check (would be replaced by physics) */
        if (cam->position.y <= 1.62f) {  /* Eye height */
            cam->position.y = 1.62f;
            cam->velocity.y = 0;
            cam->on_ground = true;
        } else {
            cam->on_ground = false;
        }
    } else {
        cam->velocity = VEC3_ZERO;
        cam->on_ground = true;
    }
}

static void camera_process_input(Camera* cam, PlatformContext* platform)
{
    /* Toggle cursor lock with ESC */
    if (platform_is_key_pressed(platform, GLFW_KEY_ESCAPE)) {
        camera_toggle_cursor_lock(cam, platform);
    }

    /* Sprint with Left Control */
    cam->sprinting = platform_is_key_pressed(platform, GLFW_KEY_LEFT_CONTROL);

    /* Toggle flying with F */
    static bool f_pressed = false;
    bool f_now = platform_is_key_pressed(platform, GLFW_KEY_F);
    if (f_now && !f_pressed) {
        camera_set_flying(cam, !cam->flying);
    }
    f_pressed = f_now;

    /* Toggle debug with F3 */
    static bool f3_pressed = false;
    bool f3_now = platform_is_key_pressed(platform, GLFW_KEY_F3);
    if (f3_now && !f3_pressed) {
        cam->show_debug = !cam->show_debug;
    }
    f3_pressed = f3_now;
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

int camera_create(const CameraConfig* config, Camera** out_camera)
{
    if (!out_camera) return -1;

    Camera* cam = calloc(1, sizeof(Camera));
    if (!cam) return -1;

    cam->config = config ? *config : CAMERA_DEFAULT_CONFIG;

    /* Initial state */
    cam->position = vec3(0, 64, 0);  /* Spawn at y=64 */
    cam->yaw = -90.0f;  /* Looking along -Z */
    cam->pitch = 0.0f;
    cam->up = VEC3_UP;
    cam->cursor_locked = false;
    cam->sprinting = false;
    cam->flying = false;
    cam->velocity = VEC3_ZERO;
    cam->on_ground = true;
    cam->was_on_ground = true;
    cam->yaw_smooth = cam->yaw;
    cam->pitch_smooth = cam->pitch;
    cam->smooth_factor = 0.0f;
    cam->show_debug = false;

    /* Initial update to compute vectors and matrices */
    camera_update_vectors(cam);
    camera_update_matrices(cam);

    *out_camera = cam;
    return 0;
}

void camera_destroy(Camera* cam)
{
    if (!cam) return;
    free(cam);
}

void camera_update(Camera* cam, PlatformContext* platform, float delta_time)
{
    if (!cam || !platform) return;

    camera_process_input(cam, platform);
    camera_process_mouse(cam, platform, delta_time);
    camera_process_movement(cam, platform, delta_time);

    camera_update_vectors(cam);
    camera_update_matrices(cam);
}

void camera_update_no_input(Camera* cam, float delta_time)
{
    if (!cam) return;

    /* Just update matrices with current state */
    camera_update_vectors(cam);
    camera_update_matrices(cam);
}

void camera_set_position(Camera* cam, Vec3 position)
{
    if (!cam) return;
    cam->position = position;
}

Vec3 camera_get_position(const Camera* cam)
{
    return cam ? cam->position : VEC3_ZERO;
}

void camera_set_rotation(Camera* cam, float yaw, float pitch)
{
    if (!cam) return;
    cam->yaw = yaw;
    cam->pitch = pitch;
    if (cam->pitch > cam->config.pitch_limit) cam->pitch = cam->config.pitch_limit;
    if (cam->pitch < -cam->config.pitch_limit) cam->pitch = -cam->config.pitch_limit;
}

float camera_get_yaw(const Camera* cam)
{
    return cam ? cam->yaw : 0.0f;
}

float camera_get_pitch(const Camera* cam)
{
    return cam ? cam->pitch : 0.0f;
}

Vec3 camera_get_forward(const Camera* cam)
{
    return cam ? cam->forward : VEC3_FORWARD;
}

Vec3 camera_get_right(const Camera* cam)
{
    return cam ? cam->right : VEC3_RIGHT;
}

const Mat4* camera_get_view(const Camera* cam)
{
    return cam ? &cam->view : NULL;
}

const Mat4* camera_get_projection(const Camera* cam)
{
    return cam ? &cam->projection : NULL;
}

const Mat4* camera_get_view_proj(const Camera* cam)
{
    return cam ? &cam->view_proj : NULL;
}

void camera_set_cursor_locked(Camera* cam, PlatformContext* platform, bool locked)
{
    if (!cam || !platform) return;

    if (locked && !cam->cursor_locked) {
        platform_set_cursor_mode(platform, GLFW_CURSOR_DISABLED);
        cam->cursor_locked = true;
    } else if (!locked && cam->cursor_locked) {
        platform_set_cursor_mode(platform, GLFW_CURSOR_NORMAL);
        cam->cursor_locked = false;
    }
}

void camera_toggle_cursor_lock(Camera* cam, PlatformContext* platform)
{
    if (!cam || !platform) return;
    camera_set_cursor_locked(cam, platform, !cam->cursor_locked);
}

bool camera_is_cursor_locked(const Camera* cam)
{
    return cam ? cam->cursor_locked : false;
}

void camera_set_flying(Camera* cam, bool flying)
{
    if (!cam) return;
    cam->flying = flying;
    if (flying) {
        cam->velocity = VEC3_ZERO;
        cam->on_ground = true;
    }
}

bool camera_is_flying(const Camera* cam)
{
    return cam ? cam->flying : false;
}

void camera_set_aspect(Camera* cam, float aspect)
{
    if (!cam) return;
    cam->config.aspect = aspect;
    camera_update_matrices(cam);
}

void camera_set_fov(Camera* cam, float fov_y)
{
    if (!cam) return;
    cam->config.fov_y = fov_y;
    camera_update_matrices(cam);
}

bool camera_frustum_test_aabb(const Camera* cam, Vec3 min_min, Vec3 max_max)
{
    if (!cam) return true;

    /* Test all 8 corners of the AABB */
    Vec3 corners[8] = {
        {min_min.x, min_min.y, min_min.z},
        {max_max.x, min_min.y, min_min.z},
        {min_min.x, max_max.y, min_min.z},
        {max_max.x, max_max.y, min_min.z},
        {min_min.x, min_min.y, max_max.z},
        {max_max.x, min_min.y, max_max.z},
        {min_min.x, max_max.y, max_max.z},
        {max_max.x, max_max.y, max_max.z}
    };

    for (int i = 0; i < 8; i++) {
        bool inside = true;
        for (int p = 0; p < 6; p++) {
            Vec4 plane = cam->frustum_planes[p];
            float dist = plane.x * corners[i].x + plane.y * corners[i].y + plane.z * corners[i].z + plane.w;
            if (dist < 0) {
                inside = false;
                break;
            }
        }
        if (inside) return true;  /* At least one corner inside */
    }
    return false;
}

bool camera_frustum_test_sphere(const Camera* cam, Vec3 center, float radius)
{
    if (!cam) return true;

    for (int p = 0; p < 6; p++) {
        Vec4 plane = cam->frustum_planes[p];
        float dist = plane.x * center.x + plane.y * center.y + plane.z * center.z + plane.w;
        if (dist < -radius) return false;
    }
    return true;
}

float camera_get_near_plane(const Camera* cam)
{
    return cam ? cam->config.near_plane : 0.1f;
}

float camera_get_far_plane(const Camera* cam)
{
    return cam ? cam->config.far_plane : 1000.0f;
}
