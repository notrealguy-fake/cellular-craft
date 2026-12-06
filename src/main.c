#include "app.h"
#include "platform.h"
#include "account.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Default configuration */
const AppConfig APP_DEFAULT_CONFIG = {
    .window_title = "Cellular Craft",
    .window_width = 1280,
    .window_height = 720,
    .fullscreen = false,
    .vsync = true,
    .server_host = NULL,
    .server_port = 25565,
    .username = "Player",
    .account_store_path = "accounts.db",
    .selected_account = NULL
};

/* Internal helper to zero-initialize AppContext */
static void app_context_zero(AppContext* ctx)
{
    memset(ctx, 0, sizeof(AppContext));
    ctx->config = APP_DEFAULT_CONFIG;
    ctx->running = true;
}

/* Internal helper to allocate AppContext */
static int app_context_alloc(AppContext** out_ctx)
{
    AppContext* ctx = calloc(1, sizeof(AppContext));
    if (!ctx) {
        return -1;
    }
    app_context_zero(ctx);
    *out_ctx = ctx;
    return 0;
}

int app_create(AppContext** out_ctx)
{
    if (!out_ctx) {
        return -1;
    }
    return app_context_alloc(out_ctx);
}

int app_create_with_config(const AppConfig* config, AppContext** out_ctx)
{
    if (!out_ctx) {
        return -1;
    }

    int result = app_context_alloc(out_ctx);
    if (result != 0) {
        return result;
    }

    if (config) {
        (*out_ctx)->config = *config;
    }

    return 0;
}

/* Subsystem stubs - to be implemented in later phases */
struct NetContext { int dummy; };
struct WorldContext { int dummy; };
struct RenderContext { int dummy; };
struct InputContext { int dummy; };

static int platform_init(AppContext* ctx)
{
    if (!ctx) return -1;

    PlatformConfig cfg = {
        .window_title = ctx->config.window_title,
        .window_width = ctx->config.window_width,
        .window_height = ctx->config.window_height,
        .fullscreen = ctx->config.fullscreen,
        .vsync = ctx->config.vsync,
        .resizable = true,
        .gl_major_version = 3,
        .gl_minor_version = 3,
        .msaa_samples = 0
    };

    return platform_create(&cfg, &ctx->platform);
}

static void platform_destroy_ctx(struct PlatformContext* platform)
{
    platform_destroy(platform);
}

static int net_init(AppContext* ctx)
{
    (void)ctx;
    ctx->net = calloc(1, sizeof(struct NetContext));
    return ctx->net ? 0 : -1;
}

static void net_destroy(struct NetContext* net)
{
    free(net);
}

static int world_init(AppContext* ctx)
{
    (void)ctx;
    ctx->world = calloc(1, sizeof(struct WorldContext));
    return ctx->world ? 0 : -1;
}

static void world_destroy(struct WorldContext* world)
{
    free(world);
}

static int render_init(AppContext* ctx)
{
    (void)ctx;
    ctx->render = calloc(1, sizeof(struct RenderContext));
    return ctx->render ? 0 : -1;
}

static void render_destroy(struct RenderContext* render)
{
    free(render);
}

static int input_init(AppContext* ctx)
{
    (void)ctx;
    ctx->input = calloc(1, sizeof(struct InputContext));
    return ctx->input ? 0 : -1;
}

static void input_destroy(struct InputContext* input)
{
    free(input);
}

static int account_store_init(AppContext* ctx)
{
    if (!ctx) return -1;

    AccountStoreConfig cfg = { .max_accounts = 32 };

    int result = account_store_create(&cfg, &ctx->account_store);
    if (result != 0) {
        return -1;
    }

    /* Load existing accounts from disk */
    const char* store_path = ctx->config.account_store_path ? ctx->config.account_store_path : "accounts.db";
    account_store_load(ctx->account_store, store_path);

    /* If CLI specified an account, ensure it exists and set as active */
    if (ctx->config.selected_account) {
        Account acc;
        if (account_store_find(ctx->account_store, ctx->config.selected_account, &acc) == 0) {
            account_store_set_active(ctx->account_store, ctx->config.selected_account);
        } else {
            /* Account doesn't exist, create it */
            if (account_store_add(ctx->account_store, ctx->config.selected_account, NULL) != 0) {
                fprintf(stderr, "Failed to create account: %s\n", ctx->config.selected_account);
                return -1;
            }
        }
    } else if (ctx->config.username && strcmp(ctx->config.username, "Player") != 0) {
        /* Legacy username config - treat as selected account */
        Account acc;
        if (account_store_find(ctx->account_store, ctx->config.username, &acc) == 0) {
            account_store_set_active(ctx->account_store, ctx->config.username);
        } else {
            account_store_add(ctx->account_store, ctx->config.username, NULL);
        }
    }

    /* Ensure we have an active account */
    Account active;
    if (account_store_get_active(ctx->account_store, &active) != 0) {
        /* No active account, create default */
        if (account_store_add(ctx->account_store, "Player", NULL) != 0) {
            return -1;
        }
    }

    /* Save updated store */
    account_store_save(ctx->account_store, store_path);

    return 0;
}

static void account_store_destroy_ctx(struct AccountStore* store)
{
    if (store) {
        /* Save before destroy */
        /* Note: In a real app, we'd save on account changes, not just on exit */
        account_store_destroy(store);
    }
}

int app_init_subsystems(AppContext* ctx)
{
    if (!ctx) {
        return -1;
    }

    int result = 0;

    /* Initialize account store first (needed for network auth) */
    result = account_store_init(ctx);
    if (result != 0) goto fail;

    /* Initialize platform first (window + GL context) */
    result = platform_init(ctx);
    if (result != 0) goto fail;

    result = net_init(ctx);
    if (result != 0) goto fail;

    result = world_init(ctx);
    if (result != 0) goto fail;

    result = render_init(ctx);
    if (result != 0) goto fail;

    result = input_init(ctx);
    if (result != 0) goto fail;

    return 0;

fail:
    /* Clean up in reverse order */
    if (ctx->input) input_destroy(ctx->input);
    if (ctx->render) render_destroy(ctx->render);
    if (ctx->world) world_destroy(ctx->world);
    if (ctx->net) net_destroy(ctx->net);
    if (ctx->platform) platform_destroy_ctx(ctx->platform);
    if (ctx->account_store) account_store_destroy_ctx(ctx->account_store);

    ctx->net = NULL;
    ctx->world = NULL;
    ctx->render = NULL;
    ctx->input = NULL;
    ctx->platform = NULL;
    ctx->account_store = NULL;

    return -1;
}

int app_frame(AppContext* ctx)
{
    if (!ctx || !ctx->platform) {
        return -1;
    }

    PlatformContext* platform = ctx->platform;

    /* Poll events (updates delta_time internally) */
    platform_poll_events(platform);

    /* Check for close request (ESC or window close button) */
    if (platform_should_close(platform) || platform_is_key_pressed(platform, GLFW_KEY_ESCAPE)) {
        ctx->running = false;
        return 1;
    }

    /* Skip rendering if minimized */
    if (platform->minimized) {
        return 0;
    }

    /* Get framebuffer size for viewport */
    int fb_width, fb_height;
    platform_get_framebuffer_size(platform, &fb_width, &fb_height);
    glViewport(0, 0, fb_width, fb_height);

    /* Clear to sky color (Minecraft-style light blue) */
    glClearColor(0.53f, 0.81f, 0.92f, 1.0f);  /* #87CEEB - sky blue */
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    /* Swap buffers */
    platform_swap_buffers(platform);

    /* Update timing */
    ctx->frame_count++;
    ctx->delta_time = platform->delta_time;
    ctx->current_time = platform->current_frame_time;

    return ctx->running ? 0 : 1;
}

void app_destroy(AppContext* ctx)
{
    if (!ctx) {
        return;
    }

    /* Destroy subsystems in reverse order of initialization */
    if (ctx->input) {
        input_destroy(ctx->input);
        ctx->input = NULL;
    }
    if (ctx->render) {
        render_destroy(ctx->render);
        ctx->render = NULL;
    }
    if (ctx->world) {
        world_destroy(ctx->world);
        ctx->world = NULL;
    }
    if (ctx->net) {
        net_destroy(ctx->net);
        ctx->net = NULL;
    }
    if (ctx->platform) {
        platform_destroy_ctx(ctx->platform);
        ctx->platform = NULL;
    }
    if (ctx->account_store) {
        account_store_destroy_ctx(ctx->account_store);
        ctx->account_store = NULL;
    }

    free(ctx);
}

/* ------------------------------------------------------------------------- */
/* CLI Argument Parsing                                                      */
/* ------------------------------------------------------------------------- */

static void parse_server_spec(const char* spec, char** out_host, uint16_t* out_port)
{
    if (!spec) return;

    char* colon = strchr(spec, ':');
    if (colon) {
        size_t host_len = colon - spec;
        *out_host = malloc(host_len + 1);
        if (*out_host) {
            memcpy(*out_host, spec, host_len);
            (*out_host)[host_len] = '\0';
        }
        *out_port = (uint16_t)atoi(colon + 1);
    } else {
        *out_host = strdup(spec);
    }
}

int app_parse_args(int argc, char** argv, AppConfig* config)
{
    if (!config) return -1;

    for (int i = 1; i < argc; i++) {
        const char* arg = argv[i];

        if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            config->window_title = NULL;  /* Signal to print help */
            return 1;
        }
        else if (strcmp(arg, "--account") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --account requires a username\n");
                return -1;
            }
            config->selected_account = argv[++i];
        }
        else if (strcmp(arg, "--server") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --server requires host[:port]\n");
                return -1;
            }
            parse_server_spec(argv[++i], (char**)&config->server_host, &config->server_port);
        }
        else if (strcmp(arg, "--username") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --username requires a name\n");
                return -1;
            }
            config->username = argv[++i];
        }
        else if (strcmp(arg, "--fullscreen") == 0) {
            config->fullscreen = true;
        }
        else if (strcmp(arg, "--windowed") == 0) {
            config->fullscreen = false;
        }
        else if (strcmp(arg, "--width") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --width requires a number\n");
                return -1;
            }
            config->window_width = atoi(argv[++i]);
        }
        else if (strcmp(arg, "--height") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --height requires a number\n");
                return -1;
            }
            config->window_height = atoi(argv[++i]);
        }
        else if (strcmp(arg, "--vsync") == 0) {
            config->vsync = true;
        }
        else if (strcmp(arg, "--no-vsync") == 0) {
            config->vsync = false;
        }
        else if (strcmp(arg, "--account-store") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --account-store requires a path\n");
                return -1;
            }
            config->account_store_path = argv[++i];
        }
        else {
            fprintf(stderr, "Unknown argument: %s\n", arg);
            return -1;
        }
    }

    return 0;
}

void app_print_usage(const char* program_name)
{
    printf("Usage: %s [options]\n\n", program_name ? program_name : "cellular_craft");
    printf("Options:\n");
    printf("  --account <name>       Select offline account by username\n");
    printf("  --server <host>[:port] Set server to connect to (default: 25565)\n");
    printf("  --username <name>      Set offline username (legacy)\n");
    printf("  --account-store <path> Path to accounts database (default: accounts.db)\n");
    printf("  --fullscreen           Start in fullscreen mode\n");
    printf("  --windowed             Start in windowed mode\n");
    printf("  --width <n>            Window width (default: 1280)\n");
    printf("  --height <n>           Window height (default: 720)\n");
    printf("  --vsync                Enable vertical sync (default)\n");
    printf("  --no-vsync             Disable vertical sync\n");
    printf("  --help, -h             Show this help and exit\n");
}

/* Entry point */
int main(int argc, char** argv)
{
    AppConfig config = APP_DEFAULT_CONFIG;

    int parse_result = app_parse_args(argc, argv, &config);
    if (parse_result == 1) {
        /* --help requested */
        app_print_usage(argv[0]);
        return EXIT_SUCCESS;
    }
    else if (parse_result < 0) {
        return EXIT_FAILURE;
    }

    AppContext* ctx = NULL;

    if (app_create_with_config(&config, &ctx) != 0) {
        fprintf(stderr, "Failed to create AppContext\n");
        return EXIT_FAILURE;
    }

    if (app_init_subsystems(ctx) != 0) {
        fprintf(stderr, "Failed to initialize subsystems\n");
        app_destroy(ctx);
        return EXIT_FAILURE;
    }

    /* Print active account info */
    if (ctx->account_store) {
        Account active;
        if (account_store_get_active(ctx->account_store, &active) == 0) {
            printf("Active account: %s (%s)\n", active.username, active.uuid);
        }
    }

    /* Main loop */
    while (ctx->running) {
        if (app_frame(ctx) != 0) {
            ctx->running = false;
        }
    }

    app_destroy(ctx);
    return EXIT_SUCCESS;
}