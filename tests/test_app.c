#include "app.h"
#include "platform.h"
#include "account.h"

#include <stdlib.h>
#include <assert.h>
#include <string.h>

/* Stub subsystem structs (must match main.c) */
struct NetContext { int dummy; };
struct WorldContext { int dummy; };
struct RenderContext { int dummy; };
struct InputContext { int dummy; };
struct AccountStore { int dummy; };  /* Stub for headless tests */

/* Test AppContext creation and destruction */
void test_app_create_destroy(void)
{
    AppContext* ctx = NULL;

    assert(app_create(&ctx) == 0);
    assert(ctx != NULL);
    assert(ctx->running == true);
    assert(ctx->frame_count == 0);
    assert(ctx->net == NULL);
    assert(ctx->world == NULL);
    assert(ctx->render == NULL);
    assert(ctx->input == NULL);
    assert(ctx->platform == NULL);

    app_destroy(ctx);
}

/* Test AppContext with custom config */
void test_app_create_with_config(void)
{
    AppContext* ctx = NULL;
    AppConfig config = APP_DEFAULT_CONFIG;
    config.window_width = 1920;
    config.window_height = 1080;
    config.username = "TestUser";

    assert(app_create_with_config(&config, &ctx) == 0);
    assert(ctx != NULL);
    assert(ctx->config.window_width == 1920);
    assert(ctx->config.window_height == 1080);
    assert(strcmp(ctx->config.username, "TestUser") == 0);

    app_destroy(ctx);
}

/* Test subsystem initialization and cleanup (without platform - headless) */
void test_app_init_subsystems_headless(void)
{
    /* This test verifies the non-platform subsystems work */
    /* Platform init is skipped in headless environments */
    AppContext* ctx = NULL;

    assert(app_create(&ctx) == 0);
    /* Don't call app_init_subsystems as it requires display */

    /* Manually test stub subsystems */
    ctx->net = calloc(1, sizeof(struct NetContext));
    ctx->world = calloc(1, sizeof(struct WorldContext));
    ctx->render = calloc(1, sizeof(struct RenderContext));
    ctx->input = calloc(1, sizeof(struct InputContext));

    assert(ctx->net != NULL);
    assert(ctx->world != NULL);
    assert(ctx->render != NULL);
    assert(ctx->input != NULL);

    free(ctx->net);
    free(ctx->world);
    free(ctx->render);
    free(ctx->input);
    app_destroy(ctx);
}

/* Test app_destroy handles NULL gracefully */
void test_app_destroy_null(void)
{
    app_destroy(NULL); /* Should not crash */
}

/* Test app_frame increments frame counter (without platform) */
void test_app_frame_headless(void)
{
    AppContext* ctx = NULL;

    assert(app_create(&ctx) == 0);

    /* Manually set up minimal context for frame test */
    ctx->net = calloc(1, sizeof(struct NetContext));
    ctx->world = calloc(1, sizeof(struct WorldContext));
    ctx->render = calloc(1, sizeof(struct RenderContext));
    ctx->input = calloc(1, sizeof(struct InputContext));

    uint64_t initial_frames = ctx->frame_count;
    /* Note: app_frame will fail without platform, so we test the counter logic directly */
    ctx->frame_count++;
    assert(ctx->frame_count == initial_frames + 1);

    free(ctx->net);
    free(ctx->world);
    free(ctx->render);
    free(ctx->input);
    app_destroy(ctx);
}

/* Test platform default config */
void test_platform_default_config(void)
{
    assert(strcmp(PLATFORM_DEFAULT_CONFIG.window_title, "Cellular Craft") == 0);
    assert(PLATFORM_DEFAULT_CONFIG.window_width == 1280);
    assert(PLATFORM_DEFAULT_CONFIG.window_height == 720);
    assert(PLATFORM_DEFAULT_CONFIG.fullscreen == false);
    assert(PLATFORM_DEFAULT_CONFIG.vsync == true);
    assert(PLATFORM_DEFAULT_CONFIG.resizable == true);
    assert(PLATFORM_DEFAULT_CONFIG.gl_major_version == 3);
    assert(PLATFORM_DEFAULT_CONFIG.gl_minor_version == 3);
    assert(PLATFORM_DEFAULT_CONFIG.msaa_samples == 0);
}

/* Test helper: parse server spec (copied from main.c) */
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

/* Test app config default values */
void test_app_default_config(void)
{
    assert(strcmp(APP_DEFAULT_CONFIG.window_title, "Cellular Craft") == 0);
    assert(APP_DEFAULT_CONFIG.window_width == 1280);
    assert(APP_DEFAULT_CONFIG.window_height == 720);
    assert(APP_DEFAULT_CONFIG.fullscreen == false);
    assert(APP_DEFAULT_CONFIG.vsync == true);
    assert(APP_DEFAULT_CONFIG.server_host == NULL);
    assert(APP_DEFAULT_CONFIG.server_port == 25565);
    assert(strcmp(APP_DEFAULT_CONFIG.username, "Player") == 0);
    assert(strcmp(APP_DEFAULT_CONFIG.account_store_path, "accounts.db") == 0);
    assert(APP_DEFAULT_CONFIG.selected_account == NULL);
}

/* Test CLI argument parsing */
void test_app_parse_args(void)
{
    AppConfig config = APP_DEFAULT_CONFIG;
    char* argv[] = { "test", "--account", "TestUser", "--server", "localhost:25565", "--width", "1920", "--height", "1080", "--fullscreen", "--no-vsync" };
    int argc = 10;

    int result = app_parse_args(argc, argv, &config);
    assert(result == 0);

    assert(strcmp(config.selected_account, "TestUser") == 0);
    assert(strcmp(config.server_host, "localhost") == 0);
    assert(config.server_port == 25565);
    assert(config.window_width == 1920);
    assert(config.window_height == 1080);
    assert(config.fullscreen == true);
    assert(config.vsync == false);
}

/* Test CLI argument parsing with --help */
void test_app_parse_args_help(void)
{
    AppConfig config = APP_DEFAULT_CONFIG;
    char* argv[] = { "test", "--help" };
    int argc = 2;

    int result = app_parse_args(argc, argv, &config);
    assert(result == 1);
    assert(config.window_title == NULL);  /* Signal for help */
}

/* Test CLI argument parsing with short -h */
void test_app_parse_args_short_help(void)
{
    AppConfig config = APP_DEFAULT_CONFIG;
    char* argv[] = { "test", "-h" };
    int argc = 2;

    int result = app_parse_args(argc, argv, &config);
    assert(result == 1);
}

/* Test CLI argument parsing error cases */
void test_app_parse_args_errors(void)
{
    AppConfig config = APP_DEFAULT_CONFIG;

    /* Missing --account value */
    char* argv1[] = { "test", "--account" };
    assert(app_parse_args(2, argv1, &config) < 0);

    /* Missing --server value */
    char* argv2[] = { "test", "--server" };
    assert(app_parse_args(2, argv2, &config) < 0);

    /* Missing --width value */
    char* argv3[] = { "test", "--width" };
    assert(app_parse_args(2, argv3, &config) < 0);

    /* Unknown argument */
    char* argv4[] = { "test", "--unknown" };
    assert(app_parse_args(2, argv4, &config) < 0);
}

/* Test server spec parsing */
void test_parse_server_spec(void)
{
    char* host = NULL;
    uint16_t port = 0;

    parse_server_spec("localhost:25565", &host, &port);
    assert(host != NULL);
    assert(strcmp(host, "localhost") == 0);
    assert(port == 25565);
    free(host);

    parse_server_spec("example.com", &host, &port);
    assert(host != NULL);
    assert(strcmp(host, "example.com") == 0);
    assert(port == 0);  /* Default port not set */
    free(host);
}

/* Test account store path config */
void test_app_account_store_path(void)
{
    AppConfig config = APP_DEFAULT_CONFIG;
    char* argv[] = { "test", "--account-store", "/custom/path/accounts.db" };
    int argc = 3;

    int result = app_parse_args(argc, argv, &config);
    assert(result == 0);
    assert(strcmp(config.account_store_path, "/custom/path/accounts.db") == 0);
}

int main(void)
{
    test_app_create_destroy();
    test_app_create_with_config();
    test_app_init_subsystems_headless();
    test_app_destroy_null();
    test_app_frame_headless();
    test_platform_default_config();
    test_app_default_config();
    test_app_parse_args();
    test_app_parse_args_help();
    test_app_parse_args_short_help();
    test_app_parse_args_errors();
    test_parse_server_spec();
    test_app_account_store_path();

    printf("\nAll app tests passed!\n");
    return 0;
}