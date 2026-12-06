#include "app.h"

#include <stdlib.h>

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
            printf("Active account: %s (%s)\n", active.username, active.UUID16);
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
