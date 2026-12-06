#include "platform.h"

#include <GLFW/glfw3.h>
#include <glad/glad.h>

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Default configuration */
const PlatformConfig PLATFORM_DEFAULT_CONFIG = {
    .window_title = "Cellular Craft",
    .window_width = 1280,
    .window_height = 720,
    .fullscreen = false,
    .vsync = true,
    .resizable = true,
    .gl_major_version = 3,
    .gl_minor_version = 3,
    .msaa_samples = 0
};

/* User callback storage */
typedef struct PlatformCallbacks {
    PlatformKeyCallback key_cb;
    void* key_user_data;
    PlatformMouseButtonCallback mouse_button_cb;
    void* mouse_button_user_data;
    PlatformCursorPosCallback cursor_pos_cb;
    void* cursor_pos_user_data;
    PlatformScrollCallback scroll_cb;
    void* scroll_user_data;
    PlatformFramebufferSizeCallback framebuffer_size_cb;
    void* framebuffer_size_user_data;
} PlatformCallbacks;

/* Internal platform state (extends PlatformContext) */
struct PlatformContextInternal {
    PlatformContext public_ctx;
    PlatformCallbacks callbacks;
    bool glfw_initialized;
    bool glad_loaded;
};

/* GLFW callbacks forward to user callbacks */
static void glfw_key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;

    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    if (internal->callbacks.key_cb) {
        KeyEvent event = { .key = key, .scancode = scancode, .action = action, .mods = mods };
        internal->callbacks.key_cb(&event, internal->callbacks.key_user_data);
    }
}

static void glfw_mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;

    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    if (internal->callbacks.mouse_button_cb) {
        double xpos, ypos;
        glfwGetCursorPos(window, &xpos, &ypos);
        MouseButtonEvent event = { .button = button, .action = action, .mods = mods, .xpos = xpos, .ypos = ypos };
        internal->callbacks.mouse_button_cb(&event, internal->callbacks.mouse_button_user_data);
    }
}

static void glfw_cursor_pos_callback(GLFWwindow* window, double xpos, double ypos)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;

    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    if (internal->callbacks.cursor_pos_cb) {
        CursorPosEvent event = { .xpos = xpos, .ypos = ypos };
        internal->callbacks.cursor_pos_cb(&event, internal->callbacks.cursor_pos_user_data);
    }
}

static void glfw_scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;

    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    if (internal->callbacks.scroll_cb) {
        ScrollEvent event = { .xoffset = xoffset, .yoffset = yoffset };
        internal->callbacks.scroll_cb(&event, internal->callbacks.scroll_user_data);
    }
}

static void glfw_framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;

    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    ctx->framebuffer_width = width;
    ctx->framebuffer_height = height;

    if (internal->callbacks.framebuffer_size_cb) {
        internal->callbacks.framebuffer_size_cb(width, height, internal->callbacks.framebuffer_size_user_data);
    }
}

static void glfw_window_size_callback(GLFWwindow* window, int width, int height)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;
    ctx->window_width = width;
    ctx->window_height = height;
}

static void glfw_window_iconify_callback(GLFWwindow* window, int iconified)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;
    ctx->minimized = iconified != 0;
}

static void glfw_window_close_callback(GLFWwindow* window)
{
    (void)window;
    PlatformContext* ctx = (PlatformContext*)glfwGetWindowUserPointer(window);
    if (!ctx) return;
    ctx->should_close = true;
}

int platform_create(const PlatformConfig* config, PlatformContext** out_ctx)
{
    if (!out_ctx) {
        return -1;
    }

    struct PlatformContextInternal* internal = calloc(1, sizeof(struct PlatformContextInternal));
    if (!internal) {
        return -1;
    }

    PlatformContext* ctx = &internal->public_ctx;
    PlatformConfig cfg = config ? *config : PLATFORM_DEFAULT_CONFIG;

    /* Initialize GLFW */
    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW\n");
        free(internal);
        return -1;
    }
    internal->glfw_initialized = true;

    /* Configure OpenGL context */
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, cfg.gl_major_version);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, cfg.gl_minor_version);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, cfg.resizable ? GLFW_TRUE : GLFW_FALSE);
    if (cfg.msaa_samples > 0) {
        glfwWindowHint(GLFW_SAMPLES, cfg.msaa_samples);
    }

    /* Create window */
    GLFWmonitor* monitor = cfg.fullscreen ? glfwGetPrimaryMonitor() : NULL;
    ctx->window = glfwCreateWindow(cfg.window_width, cfg.window_height, cfg.window_title, monitor, NULL);
    if (!ctx->window) {
        fprintf(stderr, "Failed to create GLFW window\n");
        platform_destroy(ctx);
        return -1;
    }

    /* Set user pointer for callbacks */
    glfwSetWindowUserPointer(ctx->window, ctx);

    /* Make context current */
    glfwMakeContextCurrent(ctx->window);

    /* Load GLAD */
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        fprintf(stderr, "Failed to initialize GLAD\n");
        platform_destroy(ctx);
        return -1;
    }
    internal->glad_loaded = true;

    /* Set swap interval (vsync) */
    glfwSwapInterval(cfg.vsync ? 1 : 0);

    /* Register GLFW callbacks */
    glfwSetKeyCallback(ctx->window, glfw_key_callback);
    glfwSetMouseButtonCallback(ctx->window, glfw_mouse_button_callback);
    glfwSetCursorPosCallback(ctx->window, glfw_cursor_pos_callback);
    glfwSetScrollCallback(ctx->window, glfw_scroll_callback);
    glfwSetFramebufferSizeCallback(ctx->window, glfw_framebuffer_size_callback);
    glfwSetWindowSizeCallback(ctx->window, glfw_window_size_callback);
    glfwSetWindowIconifyCallback(ctx->window, glfw_window_iconify_callback);
    glfwSetWindowCloseCallback(ctx->window, glfw_window_close_callback);

    /* Get initial sizes */
    glfwGetFramebufferSize(ctx->window, &ctx->framebuffer_width, &ctx->framebuffer_height);
    glfwGetWindowSize(ctx->window, &ctx->window_width, &ctx->window_height);

    ctx->should_close = false;
    ctx->minimized = false;
    ctx->last_frame_time = glfwGetTime();
    ctx->current_frame_time = ctx->last_frame_time;
    ctx->delta_time = 0.0f;

    *out_ctx = ctx;
    return 0;
}

void platform_destroy(PlatformContext* ctx)
{
    if (!ctx) {
        return;
    }

    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;

    if (ctx->window) {
        glfwDestroyWindow(ctx->window);
        ctx->window = NULL;
    }

    if (internal->glfw_initialized) {
        glfwTerminate();
        internal->glfw_initialized = false;
    }

    free(internal);
}

void platform_poll_events(PlatformContext* ctx)
{
    if (!ctx || !ctx->window) {
        return;
    }

    ctx->last_frame_time = ctx->current_frame_time;
    ctx->current_frame_time = glfwGetTime();
    ctx->delta_time = (float)(ctx->current_frame_time - ctx->last_frame_time);

    glfwPollEvents();
}

void platform_swap_buffers(PlatformContext* ctx)
{
    if (!ctx || !ctx->window) {
        return;
    }
    glfwSwapBuffers(ctx->window);
}

void platform_get_framebuffer_size(const PlatformContext* ctx, int* out_width, int* out_height)
{
    if (!ctx) return;
    if (out_width) *out_width = ctx->framebuffer_width;
    if (out_height) *out_height = ctx->framebuffer_height;
}

void platform_get_window_size(const PlatformContext* ctx, int* out_width, int* out_height)
{
    if (!ctx) return;
    if (out_width) *out_width = ctx->window_width;
    if (out_height) *out_height = ctx->window_height;
}

bool platform_should_close(const PlatformContext* ctx)
{
    return ctx ? ctx->should_close : true;
}

void platform_set_should_close(PlatformContext* ctx, bool value)
{
    if (ctx) {
        ctx->should_close = value;
    }
}

double platform_get_time(const PlatformContext* ctx)
{
    (void)ctx;
    return glfwGetTime();
}

void platform_set_key_callback(PlatformContext* ctx, PlatformKeyCallback callback, void* user_data)
{
    if (!ctx) return;
    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    internal->callbacks.key_cb = callback;
    internal->callbacks.key_user_data = user_data;
}

void platform_set_mouse_button_callback(PlatformContext* ctx, PlatformMouseButtonCallback callback, void* user_data)
{
    if (!ctx) return;
    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    internal->callbacks.mouse_button_cb = callback;
    internal->callbacks.mouse_button_user_data = user_data;
}

void platform_set_cursor_pos_callback(PlatformContext* ctx, PlatformCursorPosCallback callback, void* user_data)
{
    if (!ctx) return;
    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    internal->callbacks.cursor_pos_cb = callback;
    internal->callbacks.cursor_pos_user_data = user_data;
}

void platform_set_scroll_callback(PlatformContext* ctx, PlatformScrollCallback callback, void* user_data)
{
    if (!ctx) return;
    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    internal->callbacks.scroll_cb = callback;
    internal->callbacks.scroll_user_data = user_data;
}

void platform_set_framebuffer_size_callback(PlatformContext* ctx, PlatformFramebufferSizeCallback callback, void* user_data)
{
    if (!ctx) return;
    struct PlatformContextInternal* internal = (struct PlatformContextInternal*)ctx;
    internal->callbacks.framebuffer_size_cb = callback;
    internal->callbacks.framebuffer_size_user_data = user_data;
}

void platform_set_cursor_mode(PlatformContext* ctx, int mode)
{
    if (!ctx || !ctx->window) return;
    glfwSetInputMode(ctx->window, GLFW_CURSOR, mode);
}

int platform_get_cursor_mode(const PlatformContext* ctx)
{
    if (!ctx || !ctx->window) return GLFW_CURSOR_NORMAL;
    return glfwGetInputMode(ctx->window, GLFW_CURSOR);
}

void platform_get_cursor_pos(const PlatformContext* ctx, double* out_x, double* out_y)
{
    if (!ctx || !ctx->window) {
        if (out_x) *out_x = 0.0;
        if (out_y) *out_y = 0.0;
        return;
    }
    glfwGetCursorPos(ctx->window, out_x, out_y);
}

void platform_set_cursor_pos(PlatformContext* ctx, double x, double y)
{
    if (!ctx || !ctx->window) return;
    glfwSetCursorPos(ctx->window, x, y);
}

bool platform_is_key_pressed(const PlatformContext* ctx, int key)
{
    if (!ctx || !ctx->window) return false;
    return glfwGetKey(ctx->window, key) == GLFW_PRESS;
}

bool platform_is_mouse_button_pressed(const PlatformContext* ctx, int button)
{
    if (!ctx || !ctx->window) return false;
    return glfwGetMouseButton(ctx->window, button) == GLFW_PRESS;
}