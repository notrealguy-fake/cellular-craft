#ifndef CELLULAR_CRAFT_APP_H
#define CELLULAR_CRAFT_APP_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/**
 * @file app.h
 * @brief Core application context and lifecycle management.
 *
 * Ownership model:
 * - AppContext is created by app_create() and owned by the caller (main).
 * - All subsystems receive a non-owning AppContext* pointer.
 * - AppContext owns all subsystem handles; they are destroyed in app_destroy().
 * - No global mutable state; all state lives in AppContext.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations for subsystem handles (opaque pointers) */
struct NetContext;
struct WorldContext;
struct RenderContext;
struct InputContext;
struct PlatformContext;  /* From platform.h */
struct AccountStore;     /* From account.h */

/**
 * @brief Application configuration (immutable after creation).
 */
typedef struct AppConfig {
    const char* window_title;
    int window_width;
    int window_height;
    bool fullscreen;
    bool vsync;
    const char* server_host;        /* NULL for singleplayer */
    uint16_t server_port;           /* 25565 default */
    const char* username;           /* Offline mode username (CLI override) */
    const char* account_store_path; /* Path to accounts.db (NULL = default) */
    const char* selected_account;   /* CLI --account <name> override */
} AppConfig;

/**
 * @brief Core application context.
 *
 * Contains all subsystem handles and global runtime state.
 * Passed explicitly to every subsystem function.
 */
typedef struct AppContext {
    /* Configuration (set at creation, read-only thereafter) */
    AppConfig config;

    /* Subsystem handles (owned by AppContext, created in app_init_subsystems) */
    struct NetContext*       net;
    struct WorldContext*     world;
    struct RenderContext*    render;
    struct InputContext*     input;
    struct PlatformContext*  platform;
    struct AccountStore*     account_store;

    /* Runtime state */
    bool running;              /* Main loop continues while true */
    uint64_t frame_count;      /* Monotonically increasing frame counter */
    double delta_time;         /* Seconds since last frame */
    double current_time;       /* Seconds since app start */

    /* Memory tracking (debug only) */
    size_t alloc_count;        /* Number of active allocations */
    size_t total_allocated;    /* Total bytes currently allocated */
} AppContext;

/**
 * @brief Create and initialize an AppContext with default configuration.
 *
 * @param out_ctx Pointer to receive the created AppContext*.
 *                Must be freed with app_destroy().
 * @return 0 on success, non-zero on failure (out_ctx unmodified on failure).
 */
int app_create(AppContext** out_ctx);

/**
 * @brief Create and initialize an AppContext with custom configuration.
 *
 * @param config Configuration to copy (fields are copied, not retained).
 * @param out_ctx Pointer to receive the created AppContext*.
 *                Must be freed with app_destroy().
 * @return 0 on success, non-zero on failure.
 */
int app_create_with_config(const AppConfig* config, AppContext** out_ctx);

/**
 * @brief Initialize all subsystems (networking, world, render, input).
 *
 * Must be called after app_create() before entering main loop.
 * On failure, subsystems already initialized are cleaned up.
 *
 * @param ctx Valid AppContext from app_create().
 * @return 0 on success, non-zero on failure.
 */
int app_init_subsystems(AppContext* ctx);

/**
 * @brief Run a single frame: poll input, update, render.
 *
 * @param ctx Valid initialized AppContext.
 * @return 0 to continue, non-zero to request exit.
 */
int app_frame(AppContext* ctx);

/**
 * @brief Destroy all subsystems and free the AppContext.
 *
 * Safe to call on partially-initialized context (after failed app_init_subsystems).
 * After this call, ctx pointer is invalid.
 *
 * @param ctx AppContext to destroy (may be NULL).
 */
void app_destroy(AppContext* ctx);

/**
 * @brief Default configuration values.
 */
extern const AppConfig APP_DEFAULT_CONFIG;

/**
 * @brief Parse command-line arguments into AppConfig.
 *
 * Recognized flags:
 *   --account <name>       Select offline account by username
 *   --server <host>[:port] Set server to connect to
 *   --username <name>      Set offline username (legacy, prefer --account)
 *   --fullscreen           Start in fullscreen
 *   --windowed             Start in windowed mode
 *   --width <n>            Window width
 *   --height <n>           Window height
 *   --vsync / --no-vsync   Enable/disable VSync
 *   --help                 Print usage and exit (sets config.window_title to NULL)
 *
 * @param argc Argument count from main().
 * @param argv Argument vector from main().
 * @param config Config to populate (must be pre-initialized with defaults).
 * @return 0 on success, 1 on --help, negative on error.
 */
int app_parse_args(int argc, char** argv, AppConfig* config);

/**
 * @brief Print usage/help to stdout.
 */
void app_print_usage(const char* program_name);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_APP_H */
