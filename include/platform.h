#ifndef CELLULAR_CRAFT_PLATFORM_H
#define CELLULAR_CRAFT_PLATFORM_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file platform.h
 * @brief Platform abstraction layer (GLFW + GLAD backend).
 *
 * Ownership model:
 * - PlatformContext is created by platform_create() and owned by AppContext.
 * - All platform functions take a non-owning PlatformContext* pointer.
 * - No global mutable state; all state lives in PlatformContext.
 */

/* Forward declaration for GLFWwindow (opaque in GLFW) */
struct GLFWwindow;

/**
 * @brief Platform-specific context handle.
 *
 * Contains window handle, OpenGL context, and input state.
 * Created by platform_create(), destroyed by platform_destroy().
 */
typedef struct PlatformContext {
    struct GLFWwindow* window;      /* GLFW window handle (owned) */
    int framebuffer_width;          /* Current framebuffer width in pixels */
    int framebuffer_height;         /* Current framebuffer height in pixels */
    int window_width;               /* Current window width in screen coordinates */
    int window_height;              /* Current window height in screen coordinates */
    bool should_close;              /* Set true when window close requested */
    bool minimized;                 /* True when window is minimized/iconified */
    double last_frame_time;         /* Time of last frame (seconds) */
    double current_frame_time;      /* Time of current frame (seconds) */
    float delta_time;               /* Time between frames (seconds) */
} PlatformContext;

/**
 * @brief Platform configuration (immutable after creation).
 */
typedef struct PlatformConfig {
    const char* window_title;
    int window_width;
    int window_height;
    bool fullscreen;
    bool vsync;
    bool resizable;
    int gl_major_version;           /* OpenGL major version (default 3) */
    int gl_minor_version;           /* OpenGL minor version (default 3) */
    int msaa_samples;               /* MSAA samples (0 = disabled) */
} PlatformConfig;

/**
 * @brief Default platform configuration.
 */
extern const PlatformConfig PLATFORM_DEFAULT_CONFIG;

/**
 * @brief Create and initialize platform context (window + OpenGL context).
 *
 * Initializes GLFW, creates window, loads GLAD, sets up callbacks.
 *
 * @param config Configuration to use (copied, not retained).
 * @param out_ctx Pointer to receive created PlatformContext*.
 *                Must be freed with platform_destroy().
 * @return 0 on success, non-zero on failure.
 */
int platform_create(const PlatformConfig* config, PlatformContext** out_ctx);

/**
 * @brief Destroy platform context and terminate GLFW.
 *
 * Safe to call on NULL or partially-initialized context.
 *
 * @param ctx PlatformContext to destroy (may be NULL).
 */
void platform_destroy(PlatformContext* ctx);

/**
 * @brief Poll events and update input state.
 *
 * Must be called once per frame before platform_swap_buffers().
 *
 * @param ctx Valid PlatformContext.
 */
void platform_poll_events(PlatformContext* ctx);

/**
 * @brief Swap front and back buffers.
 *
 * @param ctx Valid PlatformContext.
 */
void platform_swap_buffers(PlatformContext* ctx);

/**
 * @brief Get framebuffer size (for glViewport).
 *
 * @param ctx Valid PlatformContext.
 * @param out_width Pointer to receive width (may be NULL).
 * @param out_height Pointer to receive height (may be NULL).
 */
void platform_get_framebuffer_size(const PlatformContext* ctx, int* out_width, int* out_height);

/**
 * @brief Get window size (in screen coordinates).
 *
 * @param ctx Valid PlatformContext.
 * @param out_width Pointer to receive width (may be NULL).
 * @param out_height Pointer to receive height (may be NULL).
 */
void platform_get_window_size(const PlatformContext* ctx, int* out_width, int* out_height);

/**
 * @brief Check if window should close (close button or ESC).
 *
 * @param ctx Valid PlatformContext.
 * @return true if close requested.
 */
bool platform_should_close(const PlatformContext* ctx);

/**
 * @brief Set window close flag.
 *
 * @param ctx Valid PlatformContext.
 * @param value true to request close.
 */
void platform_set_should_close(PlatformContext* ctx, bool value);

/**
 * @brief Get time since platform initialization (seconds, high precision).
 *
 * @param ctx Valid PlatformContext.
 * @return Time in seconds.
 */
double platform_get_time(const PlatformContext* ctx);

/**
 * @brief Key callback data for input handling.
 */
typedef struct KeyEvent {
    int key;            /* GLFW key code (GLFW_KEY_*) */
    int scancode;       /* Platform-specific scancode */
    int action;         /* GLFW_PRESS, GLFW_RELEASE, GLFW_REPEAT */
    int mods;           /* Bitfield of GLFW_MOD_* */
} KeyEvent;

/**
 * @brief Mouse button callback data.
 */
typedef struct MouseButtonEvent {
    int button;         /* GLFW mouse button (GLFW_MOUSE_BUTTON_*) */
    int action;         /* GLFW_PRESS, GLFW_RELEASE */
    int mods;           /* Bitfield of GLFW_MOD_* */
    double xpos;        /* Cursor X position at event time */
    double ypos;        /* Cursor Y position at event time */
} MouseButtonEvent;

/**
 * @brief Cursor position callback data.
 */
typedef struct CursorPosEvent {
    double xpos;        /* Cursor X position */
    double ypos;        /* Cursor Y position */
} CursorPosEvent;

/**
 * @brief Scroll callback data.
 */
typedef struct ScrollEvent {
    double xoffset;     /* Horizontal scroll offset */
    double yoffset;     /* Vertical scroll offset */
} ScrollEvent;

/**
 * @brief Function pointer type for key callbacks.
 */
typedef void (*PlatformKeyCallback)(const KeyEvent* event, void* user_data);

/**
 * @brief Function pointer type for mouse button callbacks.
 */
typedef void (*PlatformMouseButtonCallback)(const MouseButtonEvent* event, void* user_data);

/**
 * @brief Function pointer type for cursor position callbacks.
 */
typedef void (*PlatformCursorPosCallback)(const CursorPosEvent* event, void* user_data);

/**
 * @brief Function pointer type for scroll callbacks.
 */
typedef void (*PlatformScrollCallback)(const ScrollEvent* event, void* user_data);

/**
 * @brief Function pointer type for framebuffer resize callbacks.
 */
typedef void (*PlatformFramebufferSizeCallback)(int width, int height, void* user_data);

/**
 * @brief Set key event callback.
 *
 * @param ctx Valid PlatformContext.
 * @param callback Function to call on key events (NULL to disable).
 * @param user_data Opaque pointer passed to callback.
 */
void platform_set_key_callback(PlatformContext* ctx, PlatformKeyCallback callback, void* user_data);

/**
 * @brief Set mouse button event callback.
 *
 * @param ctx Valid PlatformContext.
 * @param callback Function to call on mouse button events (NULL to disable).
 * @param user_data Opaque pointer passed to callback.
 */
void platform_set_mouse_button_callback(PlatformContext* ctx, PlatformMouseButtonCallback callback, void* user_data);

/**
 * @brief Set cursor position event callback.
 *
 * @param ctx Valid PlatformContext.
 * @param callback Function to call on cursor move events (NULL to disable).
 * @param user_data Opaque pointer passed to callback.
 */
void platform_set_cursor_pos_callback(PlatformContext* ctx, PlatformCursorPosCallback callback, void* user_data);

/**
 * @brief Set scroll event callback.
 *
 * @param ctx Valid PlatformContext.
 * @param callback Function to call on scroll events (NULL to disable).
 * @param user_data Opaque pointer passed to callback.
 */
void platform_set_scroll_callback(PlatformContext* ctx, PlatformScrollCallback callback, void* user_data);

/**
 * @brief Set framebuffer resize callback.
 *
 * @param ctx Valid PlatformContext.
 * @param callback Function to call on framebuffer resize (NULL to disable).
 * @param user_data Opaque pointer passed to callback.
 */
void platform_set_framebuffer_size_callback(PlatformContext* ctx, PlatformFramebufferSizeCallback callback, void* user_data);

/**
 * @brief Set cursor mode.
 *
 * @param ctx Valid PlatformContext.
 * @param mode GLFW_CURSOR_NORMAL, GLFW_CURSOR_HIDDEN, or GLFW_CURSOR_DISABLED.
 */
void platform_set_cursor_mode(PlatformContext* ctx, int mode);

/**
 * @brief Get current cursor mode.
 *
 * @param ctx Valid PlatformContext.
 * @return Current cursor mode.
 */
int platform_get_cursor_mode(const PlatformContext* ctx);

/**
 * @brief Get current cursor position.
 *
 * @param ctx Valid PlatformContext.
 * @param out_x Pointer to receive X position (may be NULL).
 * @param out_y Pointer to receive Y position (may be NULL).
 */
void platform_get_cursor_pos(const PlatformContext* ctx, double* out_x, double* out_y);

/**
 * @brief Set cursor position.
 *
 * @param ctx Valid PlatformContext.
 * @param x X position.
 * @param y Y position.
 */
void platform_set_cursor_pos(PlatformContext* ctx, double x, double y);

/**
 * @brief Check if a key is currently pressed.
 *
 * @param ctx Valid PlatformContext.
 * @param key GLFW key code (GLFW_KEY_*).
 * @return true if key is pressed.
 */
bool platform_is_key_pressed(const PlatformContext* ctx, int key);

/**
 * @brief Check if a mouse button is currently pressed.
 *
 * @param ctx Valid PlatformContext.
 * @param button GLFW mouse button (GLFW_MOUSE_BUTTON_*).
 * @return true if button is pressed.
 */
bool platform_is_mouse_button_pressed(const PlatformContext* ctx, int button);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_PLATFORM_H */
