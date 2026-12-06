#ifndef CELLULAR_CRAFT_CAMERA_H
#define CELLULAR_CRAFT_CAMERA_H

#include <stdint.h>
#include <stdbool.h>
#include "math3d.h"
#include "platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file camera.h
 * @brief First-person camera with WASD movement and mouse look.
 *
 * Features:
 * - WASD movement with configurable speed
 * - Yaw/pitch mouse look with sensitivity and smoothing
 * - Cursor lock toggle (ESC or key binding)
 * - Configurable FOV, near/far planes
 * - View and projection matrix getters
 * - Frustum culling helpers
 *
 * Ownership model:
 * - Camera created by camera_create() and owned by caller.
 * - All functions take explicit Camera* pointer; no global state.
 */

/* Camera configuration */
typedef struct CameraConfig {
    float fov_y;              /* Vertical field of view in degrees (default: 70) */
    float aspect;             /* Aspect ratio (width/height) (default: 16/9) */
    float near_plane;         /* Near clipping plane (default: 0.1) */
    float far_plane;          /* Far clipping plane (default: 1000) */
    float move_speed;         /* Movement speed in blocks/second (default: 4.317) */
    float sprint_multiplier;  /* Sprint speed multiplier (default: 1.3) */
    float mouse_sensitivity;  /* Mouse look sensitivity (default: 0.15) */
    float pitch_limit;        /* Max pitch in degrees (default: 89) */
    bool invert_y;            /* Invert mouse Y axis (default: false) */
} CameraConfig;

extern const CameraConfig CAMERA_DEFAULT_CONFIG;

/* Camera state */
typedef struct Camera {
    /* Configuration (immutable after create) */
    CameraConfig config;

    /* Transform */
    Vec3 position;            /* World position */
    float yaw;                /* Yaw in degrees (horizontal rotation, -180 to 180) */
    float pitch;              /* Pitch in degrees (vertical rotation, -pitch_limit to pitch_limit) */

    /* Derived vectors (updated each frame) */
    Vec3 forward;             /* Normalized forward vector */
    Vec3 right;               /* Normalized right vector */
    Vec3 up;                  /* Normalized up vector (usually 0,1,0) */

    /* Matrices (updated each frame) */
    Mat4 view;                /* View matrix (world -> camera) */
    Mat4 projection;          /* Projection matrix */
    Mat4 view_proj;           /* Combined view-projection matrix */

    /* Input state */
    bool cursor_locked;       /* Whether cursor is locked (first-person mode) */
    bool sprinting;           /* Whether sprint modifier is held */
    bool flying;              /* Creative/spectator flying mode */

    /* Movement state */
    Vec3 velocity;            /* Current velocity for smooth movement */
    bool on_ground;           /* Whether player is on ground */
    bool was_on_ground;       /* Previous frame ground state */

    /* Smoothing */
    float yaw_smooth;         /* Smoothed yaw for interpolation */
    float pitch_smooth;       /* Smoothed pitch for interpolation */
    float smooth_factor;      /* Smoothing factor (0 = instant, 1 = no movement) */

    /* Frustum planes for culling (world space) */
    Vec4 frustum_planes[6];   /* 0=left, 1=right, 2=bottom, 3=top, 4=near, 5=far */

    /* Debug */
    bool show_debug;          /* Show debug overlay */
} Camera;

/**
 * @brief Create a new camera with default configuration.
 *
 * @param config Camera configuration (may be NULL for defaults).
 * @param out_camera Pointer to receive created camera.
 * @return 0 on success, non-zero on failure.
 */
int camera_create(const CameraConfig* config, Camera** out_camera);

/**
 * @brief Destroy camera and free resources.
 *
 * @param camera Camera to destroy (may be NULL).
 */
void camera_destroy(Camera* camera);

/**
 * @brief Update camera state (call once per frame).
 *
 * Processes input, updates position/rotation, recalculates matrices.
 *
 * @param camera Camera to update.
 * @param platform Platform context for input.
 * @param delta_time Time since last frame in seconds.
 */
void camera_update(Camera* camera, PlatformContext* platform, float delta_time);

/**
 * @brief Update camera without input (for spectator/replay).
 *
 * @param camera Camera to update.
 * @param delta_time Time since last frame in seconds.
 */
void camera_update_no_input(Camera* camera, float delta_time);

/**
 * @brief Set camera position.
 *
 * @param camera Camera to modify.
 * @param position New position.
 */
void camera_set_position(Camera* camera, Vec3 position);

/**
 * @brief Get camera position.
 */
Vec3 camera_get_position(const Camera* camera);

/**
 * @brief Set camera rotation (yaw, pitch in degrees).
 *
 * @param camera Camera to modify.
 * @param yaw Yaw in degrees.
 * @param pitch Pitch in degrees.
 */
void camera_set_rotation(Camera* camera, float yaw, float pitch);

/**
 * @brief Get camera yaw (degrees).
 */
float camera_get_yaw(const Camera* camera);

/**
 * @brief Get camera pitch (degrees).
 */
float camera_get_pitch(const Camera* camera);

/**
 * @brief Get camera forward vector.
 */
Vec3 camera_get_forward(const Camera* camera);

/**
 * @brief Get camera right vector.
 */
Vec3 camera_get_right(const Camera* camera);

/**
 * @brief Get view matrix (world -> camera).
 */
const Mat4* camera_get_view(const Camera* camera);

/**
 * @brief Get projection matrix.
 */
const Mat4* camera_get_projection(const Camera* camera);

/**
 * @brief Get combined view-projection matrix.
 */
const Mat4* camera_get_view_proj(const Camera* camera);

/**
 * @brief Set cursor lock state.
 *
 * @param camera Camera to modify.
 * @param platform Platform context for cursor control.
 * @param locked True to lock cursor (first-person), false to unlock.
 */
void camera_set_cursor_locked(Camera* camera, PlatformContext* platform, bool locked);

/**
 * @brief Toggle cursor lock.
 *
 * @param camera Camera to modify.
 * @param platform Platform context for cursor control.
 */
void camera_toggle_cursor_lock(Camera* camera, PlatformContext* platform);

/**
 * @brief Check if cursor is locked.
 */
bool camera_is_cursor_locked(const Camera* camera);

/**
 * @brief Set flying mode (creative/spectator).
 *
 * @param camera Camera to modify.
 * @param flying True to enable flying.
 */
void camera_set_flying(Camera* camera, bool flying);

/**
 * @brief Check if flying mode is enabled.
 */
bool camera_is_flying(const Camera* camera);

/**
 * @brief Set aspect ratio (call on window resize).
 *
 * @param camera Camera to modify.
 * @param aspect New aspect ratio (width/height).
 */
void camera_set_aspect(Camera* camera, float aspect);

/**
 * @brief Set field of view.
 *
 * @param camera Camera to modify.
 * @param fov_y Vertical FOV in degrees.
 */
void camera_set_fov(Camera* camera, float fov_y);

/**
 * @brief Check if a bounding box is in view frustum.
 *
 * @param camera Camera to test against.
 * @param min_min Minimum corner of AABB.
 * @param max_max Maximum corner of AABB.
 * @return true if potentially visible, false if fully outside.
 */
bool camera_frustum_test_aabb(const Camera* camera, Vec3 min_min, Vec3 max_max);

/**
 * @brief Check if a sphere is in view frustum.
 *
 * @param camera Camera to test against.
 * @param center Sphere center.
 * @param radius Sphere radius.
 * @return true if potentially visible, false if fully outside.
 */
bool camera_frustum_test_sphere(const Camera* camera, Vec3 center, float radius);

/**
 * @brief Get near plane distance.
 */
float camera_get_near_plane(const Camera* camera);

/**
 * @brief Get far plane distance.
 */
float camera_get_far_plane(const Camera* camera);

/* Frustum plane indices */
#define CAMERA_FRUSTUM_LEFT   0
#define CAMERA_FRUSTUM_RIGHT  1
#define CAMERA_FRUSTUM_BOTTOM 2
#define CAMERA_FRUSTUM_TOP    3
#define CAMERA_FRUSTUM_NEAR   4
#define CAMERA_FRUSTUM_FAR    5

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_CAMERA_H */
