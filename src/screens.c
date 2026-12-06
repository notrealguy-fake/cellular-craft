#include "screens.h"
#include "bg_world.h"
#include "json_text.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdarg.h>
#include <time.h>

/* Platform-specific OpenGL includes */
#if defined(_WIN32)
    #include <windows.h>
    #include <GL/gl.h>
    #include <GL/glu.h>
#else
    #include <GL/gl.h>
    #include <GL/glu.h>
#endif

/* ------------------------------------------------------------------------- */
/* Internal Constants                                                        */
/* ------------------------------------------------------------------------- */

#define TITLE_LOGO_SCALE 1.0f
#define TITLE_LOGO_BOUNCE_SPEED 2.0f
#define TITLE_LOGO_BOUNCE_AMPLITUDE 10.0f
#define TITLE_SPLASH_CYCLE_TIME 10.0f
#define SPLASH_TEXT_COUNT 12

static const char* SPLASH_TEXTS[] = {
    "Wilderness Bound!",
    "Now with 100% more dirt!",
    "Now with bees!",
    "Finally with copper!",
    "Also try Terraria!",
    "Follow us on Twitter!",
    "Check out the wiki!",
    "Report bugs on GitHub!",
    "Buy the game on minecraft.net!",
    "Wilderness Bound is here!",
    "Now with deep dark!",
    "Don't forget to breathe!",
};

static const char* SPLASH_TEXTS_2[] = {
    "The 26.3 update!",
    "Wilderness Bound!",
    "Also try Minecraft Dungeons!",
    "Also try Minecraft Legends!",
    "Follow @Minecraft on Twitter!",
    "Check out the Minecraft Wiki!",
    "Report bugs at bugs.mojang.com!",
    "Buy the game on minecraft.net!",
    "Wilderness Bound is here!",
    "Now with cherry wood!",
    "Also try Minecraft Dungeons!",
    "Follow us on Twitter!",
};

/* ------------------------------------------------------------------------- */
/* Forward Declarations                                                      */
/* ------------------------------------------------------------------------- */

static void screen_title_init(Screen* screen);
static void screen_title_destroy(Screen* screen);
static void screen_title_update(Screen* screen, float dt);
static void screen_title_render(Screen* screen, UIContext* ui, float dt);
static void screen_title_key_press(Screen* screen, int key, int mods);
void screen_title_mouse_button(Screen* screen, int button, int action);

static void screen_multiplayer_init(Screen* screen);
static void screen_multiplayer_destroy(Screen* screen);
static void screen_multiplayer_update(Screen* screen, float dt);
static void screen_multiplayer_render(Screen* screen, UIContext* ui, float dt);
static void screen_multiplayer_key_press(Screen* screen, int key, int mods);
void screen_multiplayer_mouse_button(Screen* screen, int button, int action);

static void screen_connecting_init(Screen* screen);
static void screen_connecting_destroy(Screen* screen);
static void screen_connecting_update(Screen* screen, float dt);
static void screen_connecting_render(Screen* screen, UIContext* ui, float dt);

static void screen_disconnect_init(Screen* screen);
static void screen_disconnect_destroy(Screen* screen);
static void screen_disconnect_update(Screen* screen, float dt);
static void screen_disconnect_render(Screen* screen, UIContext* ui, float dt);

static void screen_account_manager_init(Screen* screen);
static void screen_account_manager_destroy(Screen* screen);
static void screen_account_manager_update(Screen* screen, float dt);
static void screen_account_manager_render(Screen* screen, UIContext* ui, float dt);

/* ------------------------------------------------------------------------- */
/* VTables                                                                   */
/* ------------------------------------------------------------------------- */

static const ScreenVTable TITLE_SCREEN_VTABLE = {
    .init = screen_title_init,
    .destroy = screen_title_destroy,
    .update = screen_title_update,
    .render = screen_title_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = screen_title_key_press,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = screen_title_mouse_button,
    .scroll = NULL,
};

static const ScreenVTable MULTIPLAYER_SCREEN_VTABLE = {
    .init = screen_multiplayer_init,
    .destroy = screen_multiplayer_destroy,
    .update = screen_multiplayer_update,
    .render = screen_multiplayer_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = screen_multiplayer_key_press,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = screen_multiplayer_mouse_button,
    .scroll = NULL,
};

static const ScreenVTable CONNECTING_SCREEN_VTABLE = {
    .init = screen_connecting_init,
    .destroy = screen_connecting_destroy,
    .update = screen_connecting_update,
    .render = screen_connecting_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = NULL,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = NULL,
    .scroll = NULL,
};

static const ScreenVTable DISCONNECT_SCREEN_VTABLE = {
    .init = screen_disconnect_init,
    .destroy = screen_disconnect_destroy,
    .update = screen_disconnect_update,
    .render = screen_disconnect_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = NULL,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = NULL,
    .scroll = NULL,
};

static const ScreenVTable ACCOUNT_MANAGER_VTABLE = {
    .init = screen_account_manager_init,
    .destroy = screen_account_manager_destroy,
    .update = screen_account_manager_update,
    .render = screen_account_manager_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = NULL,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = NULL,
    .scroll = NULL,
};

/* ------------------------------------------------------------------------- */
/* Screen Factory                                                            */
/* ------------------------------------------------------------------------- */

int screen_create(ScreenType type, UIContext* ui, ProtocolContext* protocol,
                   AccountStore* accounts, RaycastContext* raycast,
                   Screen** out_screen, ...) {
    if (!ui || !protocol || !accounts || !out_screen) return -1;
    
    Screen* screen = calloc(1, sizeof(Screen));
    if (!screen) return -1;
    
    screen->ui = ui;
    screen->protocol = protocol;
    screen->accounts = accounts;
    screen->raycast = raycast;
    screen->type = type;
    
    switch (type) {
        case SCREEN_TITLE:
            screen->vtable = &TITLE_SCREEN_VTABLE;
            screen->data = calloc(1, sizeof(TitleScreenData));
            break;
        case SCREEN_MULTIPLAYER:
            screen->vtable = &MULTIPLAYER_SCREEN_VTABLE;
            screen->data = calloc(1, sizeof(MultiplayerScreenData));
            break;
        case SCREEN_CONNECTING:
            screen->vtable = &CONNECTING_SCREEN_VTABLE;
            screen->data = calloc(1, sizeof(ConnectingScreenData));
            break;
        case SCREEN_DISCONNECT:
            screen->vtable = &DISCONNECT_SCREEN_VTABLE;
            screen->data = calloc(1, sizeof(DisconnectScreenData));
            break;
        case SCREEN_ACCOUNT_MANAGER:
            screen->vtable = &ACCOUNT_MANAGER_VTABLE;
            screen->data = calloc(1, sizeof(AccountManagerData));
            break;
        default:
            free(screen);
            return -1;
    }
    
    if (!screen->data) {
        free(screen);
        return -1;
    }
    
    if (screen->vtable->init) {
        screen->vtable->init(screen);
    }
    screen->initialized = true;
    screen->transitioning_out = false;
    screen->transition_timer = 0.0f;
    
    *out_screen = screen;
    return 0;
}

void screen_destroy(Screen* screen) {
    if (!screen) return;
    
    if (screen->vtable && screen->vtable->destroy) {
        screen->vtable->destroy(screen);
    }
    
    if (screen->data) {
        free(screen->data);
    }
    free(screen);
}

void screen_update(Screen* screen, float dt) {
    if (!screen || !screen->initialized) return;
    if (screen->vtable && screen->vtable->update) {
        screen->vtable->update(screen, dt);
    }
    
    if (screen->transitioning_out) {
        screen->transition_timer += dt;
        if (screen->transition_timer >= 1.0f) {
            screen->transitioning_out = false;
        }
    }
}

void screen_render(Screen* screen, UIContext* ui, float dt) {
    if (!screen || !screen->initialized) return;
    if (screen->vtable && screen->vtable->render) {
        screen->vtable->render(screen, ui, dt);
    }
}

void screen_key_press(Screen* screen, int key, int scancode, int action, int mods) {
    if (!screen || screen->vtable && screen->vtable->key_press) {
        screen->vtable->key_press(screen, key, mods);
    }
}

void screen_key_release(Screen* screen, int key, int scancode, int action, int mods) {
    if (screen && screen->vtable && screen->vtable->key_release) {
        screen->vtable->key_release(screen, key);
    }
}

void screen_char_input(Screen* screen, uint32_t codepoint) {
    if (screen && screen->vtable && screen->vtable->char_input) {
        screen->vtable->char_input(screen, codepoint);
    }
}

void screen_mouse_move(Screen* screen, float x, float y) {
    if (screen && screen->vtable && screen->vtable->mouse_move) {
        screen->vtable->mouse_move(screen, x, y);
    }
}

void screen_mouse_button(Screen* screen, int button, int action) {
    if (screen && screen->vtable && screen->vtable->mouse_button) {
        screen->vtable->mouse_button(screen, button, action);
    }
}

void screen_scroll(Screen* screen, float xoffset, float yoffset) {
    if (screen && screen->vtable && screen->vtable->scroll) {
        screen->vtable->scroll(screen, xoffset, yoffset);
    }
}

/* ------------------------------------------------------------------------- */
/* Screen Transition Management                                              */
/* ------------------------------------------------------------------------- */

int ui_transition_to(UIContext* ui, ScreenType screen_type, ...) {
    if (!ui) return -1;
    
    va_list args;
    va_start(args, screen_type);
    
    Screen* new_screen = NULL;
    int result = screen_create(screen_type, ui, ui->protocol, ui->accounts, ui->raycast, &new_screen, args);
    va_end(args);
    
    if (result != 0) return result;
    
    /* Transition from current screen */
    if (ui->current_screen) {
        ui->current_screen->transitioning_out = true;
        ui->current_screen->transition_timer = 0.0f;
        ui->next_screen = new_screen;
    } else {
        ui->current_screen = new_screen;
    }
    
    return 0;
}

bool ui_process_transition(UIContext* ui) {
    if (!ui || !ui->next_screen) return false;
    
    if (ui->current_screen) {
        if (ui->current_screen->transition_timer >= 1.0f) {
            screen_destroy(ui->current_screen);
            ui->current_screen = ui->next_screen;
            ui->next_screen = NULL;
            return true;
        }
    } else {
        ui->current_screen = ui->next_screen;
        ui->next_screen = NULL;
        return true;
    }
    return false;
}

/* ------------------------------------------------------------------------- */
/* Utility Functions                                                         */
/* ------------------------------------------------------------------------- */

void screen_format_motd(const char* motd_json, char* out_buffer, size_t buffer_size) {
    if (!motd_json || !out_buffer || buffer_size == 0) return;
    
    /* Simplified - just copy for now */
    strncpy(out_buffer, motd_json, buffer_size - 1);
    out_buffer[buffer_size - 1] = '\0';
}

void screen_format_player_count(int online, int max, char* out_buffer, size_t size) {
    if (!out_buffer || size == 0) return;
    snprintf(out_buffer, size, "%d/%d", online, max);
}

void screen_format_ping(int ping_ms, char* out_buffer, size_t size) {
    if (!out_buffer || size == 0) return;
    if (ping_ms < 0) {
        snprintf(out_buffer, size, "???");
    } else if (ping_ms < 100) {
        snprintf(out_buffer, size, "%dms", ping_ms);
    } else if (ping_ms < 300) {
        snprintf(out_buffer, size, "%dms", ping_ms);
    } else {
        snprintf(out_buffer, size, "%dms", ping_ms);
    }
}

bool screen_parse_address(const char* str, char* out_host, size_t host_size, uint16_t* out_port) {
    if (!str || !out_host || !out_port) return false;
    
    const char* colon = strrchr(str, ':');
    if (!colon) {
        strncpy(out_host, str, host_size - 1);
        out_host[host_size - 1] = '\0';
        *out_port = 25565;
        return true;
    }
    
    size_t host_len = colon - str;
    if (host_len >= host_size) host_len = host_size - 1;
    memcpy(out_host, str, host_len);
    out_host[host_len] = '\0';
    *out_port = (uint16_t)atoi(colon + 1);
    return true;
}

GLuint screen_generate_server_icon_placeholder(const char* server_name) {
    (void)server_name;
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    
    /* Generate a simple colored square as placeholder */
    uint8_t pixels[64 * 64 * 4];
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            int idx = (y * 64 + x) * 4;
            int cx = x - 32;
            int cy = y - 32;
            if (cx*cx + cy*cy < 800) {
                pixels[idx] = 100;
                pixels[idx+1] = 100;
                pixels[idx+2] = 200;
                pixels[idx+3] = 255;
            } else {
                pixels[idx] = 50;
                pixels[idx+1] = 50;
                pixels[idx+2] = 50;
                pixels[idx+3] = 255;
            }
        }
    }
    
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

/* ------------------------------------------------------------------------- */
/* Title Screen Implementation                                               */
/* ------------------------------------------------------------------------- */

static void screen_title_init(Screen* screen) {
    if (!screen || !screen->data) return;
    TitleScreenData* data = (TitleScreenData*)screen->data;
    UIContext* ui = screen->ui;
    ProtocolContext* protocol = screen->protocol;
    AccountStore* accounts = screen->accounts;
    
    /* Create background world */
    data->bg_world = NULL;
    bg_world_create(&data->bg_world);
    if (data->bg_world) {
        bg_world_set_camera_params(data->bg_world, 
            0.2f,        /* yaw_speed ~12 deg/sec */
            0.07f,        /* pitch_amplitude ~4 degrees */
            0.15f,        /* pitch_frequency 0.15 Hz */
            50.0f,        /* orbit_radius */
            0.05f         /* orbit_speed */
        );
    }
    
    data->logo_y_offset = 0.0f;
    data->logo_bob_timer = 0.0f;
    data->splash_timer = 0.0f;
    data->splash_cycle_timer = 0.0f;
    
    /* Generate version string */
    snprintf(data->version_string, sizeof(data->version_string),
             "Minecraft 26.3 (Protocol 777)");
    
    /* Initialize splash text */
    srand((unsigned)time(NULL));
    const char** splashes = (rand() % 2 == 0) ? SPLASH_TEXTS : SPLASH_TEXTS_2;
    strncpy(data->splash_text, splashes[rand() % 12], sizeof(data->splash_text) - 1);
    data->splash_text[sizeof(data->splash_text) - 1] = '\0';
    
    /* Create UI widgets */
    UIContext* ui = screen->ui;
    
    /* Singleplayer button */
    data->btn_singleplayer = ui_button_create(ui, "Singleplayer", UI_BUTTON_STONE,
        160 - 100, 80, 200, 20, NULL, screen);
    
    /* Multiplayer button */
    data->btn_multiplayer = ui_button_create(ui, "Multiplayer", UI_BUTTON_STONE,
        160 - 100, 110, 200, 20, NULL, screen);
    
    /* Options button */
    data->btn_options = ui_button_create(ui, "Options", UI_BUTTON_STONE,
        160 - 100, 140, 200, 20, NULL, screen);
    
    /* Account Manager button */
    data->btn_account_manager = ui_button_create(ui, "Account Manager", UI_BUTTON_STONE,
        160 - 100, 170, 200, 20, NULL, screen);
    
    /* Quit button */
    data->btn_quit = ui_button_create(ui, "Quit Game", UI_BUTTON_RED,
        160 - 100, 200, 200, 20, NULL, screen);
}

static void screen_title_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    TitleScreenData* data = (TitleScreenData*)screen->data;
    /* Cleanup logo texture */
    if (data->logo_texture) {
        glDeleteTextures(1, &data->logo_texture);
        data->logo_texture = 0;
    }
    /* Destroy background world */
    if (data->bg_world) {
        bg_world_destroy(data->bg_world);
        data->bg_world = NULL;
    }
    free(screen->data);
    screen->data = NULL;
}

static void screen_title_update(Screen* screen, float dt) {
    if (!screen || !screen->data) return;
    TitleScreenData* data = (TitleScreenData*)screen->data;
    
    /* Update background world */
    if (data->bg_world) {
        bg_world_update(data->bg_world, dt);
    }
    
    /* Bob animation for logo */
    data->logo_bob_timer += dt * TITLE_LOGO_BOUNCE_SPEED;
    data->logo_y_offset = sinf(data->logo_bob_timer) * TITLE_LOGO_BOUNCE_AMPLITUDE;
    
    /* Splash text cycle */
    data->splash_timer += dt;
    if (data->splash_timer >= TITLE_SPLASH_CYCLE_TIME) {
        data->splash_timer = 0.0f;
        data->splash_cycle_timer += dt;
        if (data->splash_cycle_timer >= TITLE_SPLASH_CYCLE_TIME) {
            data->splash_cycle_timer = 0.0f;
            const char** splashes = (rand() % 2 == 0) ? SPLASH_TEXTS : SPLASH_TEXTS_2;
            strncpy(data->splash_text, splashes[rand() % 12], sizeof(data->splash_text) - 1);
            data->splash_text[sizeof(data->splash_text) - 1] = '\0';
        }
    }
}

static void screen_title_render(Screen* screen, UIContext* ui, float dt) {
    if (!screen || !screen->data) return;
    TitleScreenData* data = (TitleScreenData*)screen->data;
    UIContext* ui_ctx = screen->ui;
    
    /* Update background world */
    if (data->bg_world) {
        bg_world_update(data->bg_world, dt);
    }
    
    /* Render background world using new system */
    if (data->bg_world) {
        BgCameraUniforms camera_uniforms;
        bg_world_render(data->bg_world, &camera_uniforms);
    } else {
        /* Fallback to simple sky */
        glClearColor(0.53f, 0.81f, 0.92f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    
    /* Render 2D UI overlay */
    ui_render(ui);
}

void screen_title_key_press(Screen* screen, int key, int mods) {
    if (!screen || !screen->data) return;
    (void)mods;
    
    if (key == 256 /* GLFW_KEY_ESCAPE */) {
        /* Quit confirmation or just quit */
        exit(0);
    }
}

void screen_title_mouse_button(Screen* screen, int button, int action) {
    if (!screen || !screen->data) return;
    
    UIContext* ui = screen->ui;
    float vx, vy;
    ui_screen_to_virtual(screen->ui, 0, 0, &vx, &vy);  // Get current mouse position
    
    if (action == 1) {  // Press
        UIWidget* under = ui_find_widget_at(screen->ui, vx, vy);
        if (under && under->on_click) {
            under->on_click(under, under->user_data);
        }
    }
}

/* ========================================================================= */
/* Multiplayer Screen Implementation                                         */
/* ------------------------------------------------------------------------- */

static void screen_multiplayer_init(Screen* screen) {
    if (!screen || !screen->data) return;
    MultiplayerScreenData* data = (MultiplayerScreenData*)screen->data;
    UIContext* ui = screen->ui;
    
    data->server_count = 0;
    data->selected_index = -1;
    data->scroll_offset = 0;
    data->list_scroll_y = 0.0f;
    data->list_scroll_target = 0.0f;
    data->pinging = false;
    data->pinging_index = -1;
    data->ping_timer = 0.0f;
    
    /* Create UI widgets */
    UIContext* ui = screen->ui;
    
    /* Server list panel */
    data->server_list_panel = ui_panel_create(ui, UI_PANEL_DIRT, 10, 10, 300, 220);
    
    /* Refresh button */
    data->btn_refresh = ui_button_create(ui, "Refresh", UI_BUTTON_STONE,
        10, 235, 80, 20, NULL, screen);
    
    /* Direct Connect button */
    data->btn_direct_connect = ui_button_create(ui, "Direct Connect", UI_BUTTON_STONE,
        100, 235, 110, 20, NULL, screen);
    
    /* Add Server button */
    data->btn_add_server = ui_button_create(ui, "Add Server", UI_BUTTON_STONE,
        215, 235, 95, 20, NULL, screen);
    
    /* Back button */
    data->btn_back = ui_button_create(ui, "Back", UI_BUTTON_RED,
        10, 260, 300, 20, NULL, screen);
}

static void screen_multiplayer_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    free(screen->data);
    screen->data = NULL;
}

static void screen_multiplayer_update(Screen* screen, float dt) {
    if (!screen || !screen->data) return;
    MultiplayerScreenData* data = (MultiplayerScreenData*)screen->data;
    
    /* Smooth scroll */
    data->list_scroll_y += (data->list_scroll_target - data->list_scroll_y) * dt * 10.0f;
    
    /* Handle pinging servers */
    if (data->pinging && data->pinging_index >= 0 && data->pinging_index < data->server_count) {
        data->ping_timer += dt;
        if (data->ping_timer > 5.0f) {
            /* Timeout */
            data->servers[data->pinging_index].ping_ms = -1;
            data->pinging = false;
        }
    }
}

static void screen_multiplayer_render(Screen* screen, UIContext* ui, float dt) {
    if (!screen || !screen->data) return;
    MultiplayerScreenData* data = (MultiplayerScreenData*)screen->data;
    
    /* Render background */
    ui_render_background(screen->ui);
    
    /* Render title */
    // font_render_text_with_shadow(screen->ui->font, "Multiplayer", 160, 20, 0);
    
    /* Render server list */
    float y = 40;
    int visible_count = 0;
    for (int i = 0; i < data->server_count && visible_count < 10; i++) {
        if (i < data->scroll_offset) continue;
        if (visible_count >= 10) break;
        
        ServerEntry* s = &data->servers[i];
        float y_pos = 40 + visible_count * 22;
        
        /* Server entry background */
        if (i == data->selected_index) {
            ui_draw_panel_background(screen->ui, 10, y_pos, 300, 20, UI_PANEL_STONE, 0.8f);
        } else {
            ui_draw_panel_background(screen->ui, 10, y_pos, 300, 20, UI_PANEL_DIRT, 0.8f);
        }
        
        /* Server name */
        // font_render_text_with_shadow(screen->ui->font, s->name, 20, y_pos + 2, 0);
        
        /* Player count */
        char player_str[64];
        snprintf(player_str, sizeof(player_str), "%d/%d", s->players_online, s->players_max);
        // font_render_text_with_shadow(screen->ui->font, player_str, 280, y_pos + 2, 0);
        
        /* Ping */
        char ping_str[32];
        if (s->ping_ms >= 0) {
            snprintf(ping_str, sizeof(ping_str), "%dms", s->ping_ms);
        } else {
            snprintf(ping_str, sizeof(ping_str), "???");
        }
        // font_render_text_with_shadow(screen->ui->font, ping_str, 280, y_pos + 2, 0);
        
        visible_count++;
    }
    
    /* Render UI widgets */
    ui_render(screen->ui);
}

void screen_multiplayer_key_press(Screen* screen, int key, int mods) {
    (void)mods;
    if (!screen || !screen->data) return;
    MultiplayerScreenData* data = (MultiplayerScreenData*)screen->data;
    
    if (key == 256 /* GLFW_KEY_ESCAPE */) {
        screen->next_screen = NULL;  /* Go back to title */
    } else if (key == 265 /* GLFW_KEY_UP */) {
        if (data->selected_index > 0) data->selected_index--;
        if (data->selected_index < data->scroll_offset) data->scroll_offset = data->selected_index;
        data->list_scroll_target = data->selected_index * 22.0f;
    } else if (key == 264 /* GLFW_KEY_DOWN */) {
        if (data->selected_index < data->server_count - 1) data->selected_index++;
        if (data->selected_index >= data->scroll_offset + 10) data->scroll_offset = data->selected_index - 9;
        data->list_scroll_target = data->selected_index * 22.0f;
    } else if (key == 257 /* GLFW_KEY_ENTER */) {
        if (data->selected_index >= 0 && data->selected_index < data->server_count) {
            /* Join server */
        }
    }
}

void screen_multiplayer_mouse_button(Screen* screen, int button, int action) {
    if (!screen || !screen->data) return;
    if (action == 1) {  // Press
        float vx, vy;
        ui_screen_to_virtual(screen->ui, 0, 0, &vx, &vy);  // Get current mouse position
        MultiplayerScreenData* data = (MultiplayerScreenData*)screen->data;
        
        /* Check server list clicks */
        for (int i = 0; i < data->server_count; i++) {
            float y_pos = 40 + (i - data->scroll_offset) * 22;
            if (y >= 10 && y < 310 && vy >= y_pos && vy <= y_pos + 20) {
                data->selected_index = i;
                break;
            }
        }
    }
}

/* ========================================================================= */
/* Connecting Screen                                                         */
/* ========================================================================= */

static void screen_connecting_init(Screen* screen) {
    if (!screen || !screen->data) return;
    ConnectingScreenData* data = (ConnectingScreenData*)screen->data;
    
    data->phase = CONNECT_RESOLVING;
    data->status_text = (String255){.data = "Resolving address...", .len = 20};
    data->status_detail = (String32767){.data = "", .len = 0};
    data->progress = 0.0f;
    data->phase_timer = 0.0f;
    data->current_step = 0;
    data->total_steps = 6;
    data->failed = false;
    data->can_retry = true;
    data->spinner_angle = 0.0f;
    data->dots_timer = 0.0f;
    data->dots_count = 0;
    
    UIContext* ui = screen->ui;
    
    data->status_label = ui_label_create(ui, "Resolving address...", 
        (FontFormat){.color={1,1,1,1}, .shadow=true}, 160, 100, UI_ALIGN_CENTER);
    data->detail_label = ui_label_create(screen->ui, "", 
        (FontFormat){.color={0.8f,0.8f,0.8f,1.0f}, .shadow=true}, 160, 130, UI_ALIGN_CENTER);
    data->btn_cancel = ui_button_create(ui, "Cancel", UI_BUTTON_RED,
        160 - 100, 150, 200, 20, NULL, screen);
    data->progress_bar = NULL; // Would create progress bar widget
}

static void screen_connecting_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    free(screen->data);
    screen->data = NULL;
}

static void screen_connecting_update(Screen* screen, float dt) {
    if (!screen || !screen->data) return;
    ConnectingScreenData* data = (ConnectingScreenData*)screen->data;
    
    data->spinner_angle += dt * 360.0f;
    data->dots_timer += dt;
    if (data->dots_timer >= 0.5f) {
        data->dots_timer = 0.0f;
        data->dots_count = (data->dots_count + 1) % 4;
    }
    data->phase_timer += dt;
    
    switch (data->phase) {
        case CONNECT_RESOLVING:
            if (data->phase_timer > 0.5f) {
                data->phase = CONNECT_CONNECTING;
                data->status_text = (String255){.data = "Connecting...", .len = 13};
                data->phase_timer = 0.0f;
            }
            break;
        case CONNECT_CONNECTING:
            if (data->phase_timer > 1.0f) {
                data->phase = CONNECT_HANDSHAKE;
                data->status_text = (String255){.data = "Handshaking...", .len = 14};
                data->phase_timer = 0.0f;
            }
            break;
        case CONNECT_HANDSHAKE:
            if (data->phase_timer > 0.5f) {
                data->phase = CONNECT_LOGIN;
                data->status_text = (String255){.data = "Logging in...", .len = 13};
                data->phase_timer = 0.0f;
            }
            break;
        case CONNECT_LOGIN:
            if (data->phase_timer > 1.0f) {
                data->phase = CONNECT_CONFIGURATION;
                data->status_text = (String255){.data = "Downloading resources...", .len = 22};
                data->phase_timer = 0.0f;
            }
            break;
        case CONNECT_CONFIGURATION:
            if (data->phase_timer > 1.5f) {
                data->phase = CONNECT_SYNCING;
                data->status_text = (String255){.data = "Syncing world...", .len = 16};
                data->phase_timer = 0.0f;
            }
            break;
        case CONNECT_SYNCING:
            if (data->phase_timer > 1.0f) {
                data->phase = CONNECT_SPAWNING;
                data->status_text = (String255){.data = "Spawning...", .len = 11};
                data->phase_timer = 0.0f;
            }
            break;
        case CONNECT_SPAWNING:
            if (data->phase_timer > 0.5f) {
                /* Success - transition to game */
                screen->transitioning_out = true;
            }
            break;
        case CONNECT_FAILED:
            /* Wait for user action */
            break;
    }
}

static void screen_connecting_render(Screen* screen, UIContext* ui, float dt) {
    if (!screen || !screen->data) return;
    ConnectingScreenData* data = (ConnectingScreenData*)screen->data;
    
    ui_render_background(screen->ui);
    
    /* Render spinner */
    float cx = 160.0f, cy = 80.0f;
    float radius = 20.0f;
    int segments = 12;
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glColor4f(1.0f, 1.0f, 1.0f, 0.5f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 12; i++) {
        float angle = data->spinner_angle * M_PI / 180.0f + i * 2.0f * M_PI / 12.0f;
        float x = 160.0f + 20.0f * cosf(i * 2.0f * M_PI / 12.0f);
        float y = 80.0f + 20.0f * sinf(i * 2.0f * M_PI / 12.0f);
        glVertex2f(x, y);
    }
    glEnd();
    
    /* Spinner rotation */
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 6; i++) {
        float angle = fmodf(data->spinner_angle, 360.0f) * M_PI / 180.0f - i * 0.5f;
        float x = 160.0f + 25.0f * cosf(angle);
        float y = 80.0f + 25.0f * sinf(angle);
        glVertex2f(x, y);
    }
    glEnd();
    
    /* Status text */
    // font_render_text_with_shadow(screen->ui->font, data->status_text.data, 160, 110, 0);
    
    /* Dots animation */
    char dots[5] = "";
    for (int i = 0; i < data->dots_count; i++) strcat(dots, ".");
    // font_render_text_with_shadow(screen->ui->font, dots, 160, 130, 0);
    
    /* Progress bar */
    if (screen->data->progress > 0) {
        glColor4f(0.2f, 0.6f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
        glVertex2f(60, 170);
        glVertex2f(60 + 200 * screen->data->progress, 170);
        glVertex2f(60 + 200 * screen->data->progress, 190);
        glVertex2f(60, 190);
        glEnd();
    }
    
    /* Error state */
    if (screen->data->failed) {
        glColor4f(1.0f, 0.2f, 0.2f, 1.0f);
        // font_render_text_with_shadow(... error message ...);
    }
    
    ui_render(screen->ui);
}

static void screen_connecting_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    free(screen->data);
    screen->data = NULL;
}

/* ========================================================================= */
/* Disconnect Screen                                                         */
/* ========================================================================= */

static void screen_disconnect_init(Screen* screen) {
    if (!screen || !screen->data) return;
    DisconnectScreenData* data = (DisconnectScreenData*)screen->data;
    UIContext* ui = screen->ui;
    
    data->fade_in_timer = 0.0f;
    data->shake_timer = 0.0f;
    data->shake_intensity = 5.0f;
    data->shake_active = true;
    
    /* Parse JSON reason if provided */
    // json_text_parse(screen->protocol->last_disconnect_reason, &data->parsed_reason);
    
    data->reason_label = ui_label_create(ui, "Disconnected", 
        (FontFormat){.color={1,1,1,1}, .shadow=true}, 160, 80, UI_ALIGN_CENTER);
    
    data->btn_back_to_title = ui_button_create(ui, "Back to Title", UI_BUTTON_STONE,
        160 - 100, 140, 200, 20, NULL, screen);
    
    data->btn_reconnect = ui_button_create(ui, "Reconnect", UI_BUTTON_GREEN,
        160 - 100, 170, 200, 20, NULL, screen);
    
    data->btn_quit = ui_button_create(ui, "Quit Game", UI_BUTTON_RED,
        160 - 100, 200, 200, 20, NULL, screen);
}

static void screen_disconnect_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    DisconnectScreenData* data = (DisconnectScreenData*)screen->data;
    if (data->parsed_reason) json_text_parse_result_free(data->parsed_reason);
    free(screen->data);
    screen->data = NULL;
}

static void screen_disconnect_update(Screen* screen, float dt) {
    if (!screen || !screen->data) return;
    DisconnectScreenData* data = (DisconnectScreenData*)screen->data;
    
    data->fade_in_timer += dt;
    if (data->fade_in_timer > 1.0f) data->fade_in_timer = 1.0f;
    
    if (data->shake_active) {
        data->shake_timer += dt;
        if (data->shake_timer > 0.5f) {
            data->shake_active = false;
            data->shake_timer = 0.0f;
        }
    }
}

static void screen_disconnect_render(Screen* screen, UIContext* ui, float dt) {
    if (!screen || !screen->data) return;
    DisconnectScreenData* data = (DisconnectScreenData*)screen->data;
    
    ui_render_background(screen->ui);
    
    /* Dark overlay */
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, data->fade_in_timer * 0.8f);
    glBegin(GL_QUADS);
    glVertex2f(0, 0);
    glVertex2f(320, 0);
    glVertex2f(320, 240);
    glVertex2f(0, 240);
    glEnd();
    
    /* Red tint overlay for disconnect */
    glColor4f(0.5f, 0.0f, 0.0f, data->fade_in_timer * 0.3f);
    glBegin(GL_QUADS);
    glVertex2f(0, 0);
    glVertex2f(320, 0);
    glVertex2f(320, 240);
    glVertex2f(0, 240);
    glEnd();
    
    /* Shake effect */
    float shake_x = 0, shake_y = 0;
    if (data->shake_active) {
        shake_x = (float)(rand() % (int)data->shake_intensity) - data->shake_intensity * 0.5f;
        shake_y = (float)(rand() % (int)data->shake_intensity) - data->shake_intensity * 0.5f;
    }
    
    /* Render JSON disconnect reason */
    // if (data->parsed_reason) {
    //     json_text_render(screen->ui->font, data->parsed_reason, 
    //                      160 + shake_x, 80 + shake_y, 280);
    // }
    
    ui_render(screen->ui);
}

static void screen_disconnect_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    DisconnectScreenData* data = (DisconnectScreenData*)screen->data;
    if (data->parsed_reason) json_text_parse_result_free(data->parsed_reason);
    free(screen->data);
    screen->data = NULL;
}

/* ========================================================================= */
/* Account Manager Screen                                                    */
/* ========================================================================= */

static void screen_account_manager_init(Screen* screen) {
    if (!screen || !screen->data) return;
    AccountManagerData* data = (AccountManagerData*)screen->data;
    UIContext* ui = screen->ui;
    data->accounts = screen->accounts;
    data->selected_account_index = -1;
    
    data->account_list_panel = ui_panel_create(ui, UI_PANEL_DEEP_SLATE, 10, 10, 300, 220);
    data->btn_add_account = ui_button_create(ui, "Add Account", UI_BUTTON_GREEN,
        10, 235, 90, 20, NULL, screen);
    data->btn_remove_account = ui_button_create(ui, "Remove", UI_BUTTON_RED,
        105, 235, 90, 20, NULL, screen);
    data->btn_set_active = ui_button_create(ui, "Set Active", UI_BUTTON_STONE,
        200, 235, 100, 20, NULL, screen);
    data->btn_back = ui_button_create(ui, "Back", UI_BUTTON_RED,
        10, 260, 300, 20, NULL, screen);
    
    /* Add account dialog */
    data->add_account_dialog = ui_panel_create(ui, UI_PANEL_STONE, 60, 80, 200, 120);
    data->add_account_name_box = ui_textbox_create(ui, 70, 100, 180, 20, 0, "Username");
    data->btn_add_confirm = ui_button_create(ui, "Add", UI_BUTTON_GREEN,
        70, 130, 80, 20, NULL, screen);
    data->btn_add_cancel = ui_button_create(ui, "Cancel", UI_BUTTON_RED,
        160, 130, 80, 20, NULL, screen);
}

static void screen_account_manager_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    free(screen->data);
    screen->data = NULL;
}

static void screen_account_manager_update(Screen* screen, float dt) {
    (void)dt;
    if (!screen || !screen->data) return;
}

static void screen_account_manager_render(Screen* screen, UIContext* ui, float dt) {
    (void)dt;
    if (!screen || !screen->data) return;
    
    ui_render_background(ui);
    
    /* Title */
    // font_render_text_with_shadow(ui->font, "Account Manager", 160, 20, 0);
    
    /* Render account list from store */
    AccountStore* store = screen->accounts;
    int count = account_store_count(store);
    
    int y = 40;
    for (int i = 0; i < count; i++) {
        Account acc;
        if (account_store_get(store, i, &acc) != 0) continue;
        
        /* Account entry background */
        if (i == ((AccountManagerData*)screen->data)->selected_account_index) {
            ui_draw_panel_background(ui, 10, y, 300, 22, UI_PANEL_STONE, 0.8f);
        } else {
            ui_draw_panel_background(ui, 10, y, 300, 22, UI_PANEL_DEEP_SLATE, 0.8f);
        }
        
        /* Username */
        // font_render_text_with_shadow(ui->font, acc.username, 20, y + 2, 0);
        
        /* UUID */
        char uuid_str[37];
        bytebuf_format_uuid(&acc.uuid, uuid_str);
        // font_render_text_with_shadow(ui->font, uuid_str, 20, y + 12, 0);
        
        /* Active indicator */
        if (acc.is_active) {
            // font_render_text_with_shadow(ui->font, "[ACTIVE]", 250, y + 2, 0);
        }
        
        y += 24;
    }
    
    ui_render(ui);
}

static void screen_account_manager_destroy(Screen* screen) {
    if (!screen || !screen->data) return;
    free(screen->data);
    screen->data = NULL;
}

/* ========================================================================= */
/* Screen Factory & Management                                               */
/* ========================================================================= */

static const ScreenVTable TITLE_SCREEN_VTABLE = {
    .init = screen_title_init,
    .destroy = screen_title_destroy,
    .update = screen_title_update,
    .render = screen_title_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = screen_title_key_press,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = screen_title_mouse_button,
    .scroll = NULL,
};

static const ScreenVTable MULTIPLAYER_SCREEN_VTABLE = {
    .init = screen_multiplayer_init,
    .destroy = screen_multiplayer_destroy,
    .update = screen_multiplayer_update,
    .render = screen_multiplayer_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = screen_multiplayer_key_press,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = screen_multiplayer_mouse_button,
    .scroll = NULL,
};

static const ScreenVTable CONNECTING_SCREEN_VTABLE = {
    .init = screen_connecting_init,
    .destroy = screen_connecting_destroy,
    .update = screen_connecting_update,
    .render = screen_connecting_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = NULL,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = NULL,
    .scroll = NULL,
};

static const ScreenVTable DISCONNECT_SCREEN_VTABLE = {
    .init = screen_disconnect_init,
    .destroy = screen_disconnect_destroy,
    .update = screen_disconnect_update,
    .render = screen_disconnect_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = NULL,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = NULL,
    .scroll = NULL,
};

static const ScreenVTable ACCOUNT_MANAGER_VTABLE = {
    .init = screen_account_manager_init,
    .destroy = screen_account_manager_destroy,
    .update = screen_account_manager_update,
    .render = screen_account_manager_render,
    .on_enter = NULL,
    .on_exit = NULL,
    .key_press = NULL,
    .key_release = NULL,
    .char_input = NULL,
    .mouse_move = NULL,
    .mouse_button = NULL,
    .scroll = NULL,
};

static const ScreenVTable* SCREEN_VTABLES[] = {
    [SCREEN_TITLE] = &TITLE_SCREEN_VTABLE,
    [SCREEN_MULTIPLAYER] = &MULTIPLAYER_SCREEN_VTABLE,
    [SCREEN_CONNECTING] = &CONNECTING_SCREEN_VTABLE,
    [SCREEN_DISCONNECT] = &DISCONNECT_SCREEN_VTABLE,
    [SCREEN_ACCOUNT_MANAGER] = &ACCOUNT_MANAGER_VTABLE,
};

/* ------------------------------------------------------------------------- */
/* Screen Factory & Management                                               */
/* ------------------------------------------------------------------------- */

int screen_create(ScreenType type, UIContext* ui, ProtocolContext* protocol,
                   AccountStore* accounts, RaycastContext* raycast,
                   Screen** out_screen, ...) {
    if (!ui || !protocol || !accounts || !out_screen) return -1;
    
    Screen* screen = calloc(1, sizeof(Screen));
    if (!screen) return -1;
    
    screen->ui = ui;
    screen->protocol = protocol;
    screen->accounts = accounts;
    screen->raycast = raycast;
    screen->type = type;
    
    if (type < sizeof(SCREEN_VTABLES)/sizeof(SCREEN_VTABLES[0])) {
        screen->vtable = SCREEN_VTABLES[type];
    } else {
        free(screen);
        return -1;
    }
    
    screen->data = calloc(1, 
        type == SCREEN_TITLE ? sizeof(TitleScreenData) :
        type == SCREEN_MULTIPLAYER ? sizeof(MultiplayerScreenData) :
        type == SCREEN_CONNECTING ? sizeof(ConnectingScreenData) :
        type == SCREEN_DISCONNECT ? sizeof(DisconnectScreenData) :
        type == SCREEN_ACCOUNT_MANAGER ? sizeof(AccountManagerData) : 0);
    
    if (!screen->data) {
        free(screen);
        return -1;
    }
    
    if (screen->vtable->init) {
        screen->vtable->init(screen);
    }
    screen->initialized = true;
    screen->transitioning_out = false;
    screen->transition_timer = 0.0f;
    
    *out_screen = screen;
    return 0;
}

void screen_destroy(Screen* screen) {
    if (!screen) return;
    
    if (screen->vtable && screen->vtable->destroy) {
        screen->vtable->destroy(screen);
    }
    
    if (screen->data) {
        free(screen->data);
    }
    free(screen);
}

void screen_update(Screen* screen, float dt) {
    if (!screen || !screen->initialized) return;
    if (screen->vtable && screen->vtable->update) {
        screen->vtable->update(screen, dt);
    }
    
    if (screen->transitioning_out) {
        screen->transition_timer += dt;
        if (screen->transition_timer >= 1.0f) {
            screen->transitioning_out = false;
        }
    }
}

void screen_render(Screen* screen, UIContext* ui, float dt) {
    if (!screen || !screen->initialized) return;
    if (screen->vtable && screen->vtable->render) {
        screen->vtable->render(screen, ui, dt);
    }
}

void screen_key_press(Screen* screen, int key, int scancode, int action, int mods) {
    if (!screen || screen->vtable && screen->vtable->key_press) {
        screen->vtable->key_press(screen, key, mods);
    }
}

void screen_key_release(Screen* screen, int key, int scancode, int action, int mods) {
    if (screen && screen->vtable && screen->vtable->key_release) {
        screen->vtable->key_release(screen, key);
    }
}

void screen_char_input(Screen* screen, uint32_t codepoint) {
    if (screen && screen->vtable && screen->vtable->char_input) {
        screen->vtable->char_input(screen, codepoint);
    }
}

void screen_mouse_move(Screen* screen, float x, float y) {
    if (screen && screen->vtable && screen->vtable->mouse_move) {
        screen->vtable->mouse_move(screen, x, y);
    }
}

void screen_mouse_button(Screen* screen, int button, int action) {
    if (screen && screen->vtable && screen->vtable->mouse_button) {
        screen->vtable->mouse_button(screen, button, action);
    }
}

void screen_scroll(Screen* screen, float xoffset, float yoffset) {
    if (screen && screen->vtable && screen->vtable->scroll) {
        screen->vtable->scroll(screen, xoffset, yoffset);
    }
}

/* ------------------------------------------------------------------------- */
/* Screen Transition Management                                              */
/* ------------------------------------------------------------------------- */

int ui_transition_to(UIContext* ui, ScreenType screen_type, ...) {
    if (!ui) return -1;
    
    va_list args;
    va_start(args, screen_type);
    
    Screen* new_screen = NULL;
    int result = screen_create(screen_type, ui, ui->protocol, ui->accounts, ui->raycast, &new_screen, args);
    va_end(args);
    
    if (result != 0) return result;
    
    /* Transition from current screen */
    if (ui->current_screen) {
        ui->current_screen->transitioning_out = true;
        ui->current_screen->transition_timer = 0.0f;
        ui->next_screen = new_screen;
    } else {
        ui->current_screen = new_screen;
    }
    
    return 0;
}

bool ui_process_transition(UIContext* ui) {
    if (!ui || !ui->next_screen) return false;
    
    if (ui->current_screen) {
        if (ui->current_screen->transition_timer >= 1.0f) {
            screen_destroy(ui->current_screen);
            ui->current_screen = ui->next_screen;
            ui->next_screen = NULL;
            return true;
        }
    } else {
        ui->current_screen = ui->next_screen;
        ui->next_screen = NULL;
        return true;
    }
    return false;
}

/* ------------------------------------------------------------------------- */
/* Utility Functions                                                         */
/* ------------------------------------------------------------------------- */

void screen_format_motd(const char* motd_json, char* out_buffer, size_t buffer_size) {
    if (!motd_json || !out_buffer || buffer_size == 0) return;
    
    /* Simplified - just copy for now */
    strncpy(out_buffer, motd_json, buffer_size - 1);
    out_buffer[buffer_size - 1] = '\0';
}

void screen_format_player_count(int online, int max, char* out_buffer, size_t size) {
    if (!out_buffer || size == 0) return;
    snprintf(out_buffer, size, "%d/%d", online, max);
}

void screen_format_ping(int ping_ms, char* out_buffer, size_t size) {
    if (!out_buffer || size == 0) return;
    if (ping_ms < 0) {
        snprintf(out_buffer, size, "???");
    } else if (ping_ms < 100) {
        snprintf(out_buffer, size, "%dms", ping_ms);
    } else if (ping_ms < 300) {
        snprintf(out_buffer, size, "%dms", ping_ms);
    } else {
        snprintf(out_buffer, size, "%dms", ping_ms);
    }
}

bool screen_parse_address(const char* str, char* out_host, size_t host_size, uint16_t* out_port) {
    if (!str || !out_host || !out_port) return false;
    
    const char* colon = strrchr(str, ':');
    if (!colon) {
        strncpy(out_host, str, host_size - 1);
        out_host[host_size - 1] = '\0';
        *out_port = 25565;
        return true;
    }
    
    size_t host_len = colon - str;
    if (host_len >= host_size) host_len = host_size - 1;
    memcpy(out_host, str, host_len);
    out_host[host_len] = '\0';
    *out_port = (uint16_t)atoi(colon + 1);
    return true;
}

GLuint screen_generate_server_icon_placeholder(const char* server_name) {
    (void)server_name;
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    
    /* Generate a simple colored square as placeholder */
    uint8_t pixels[64 * 64 * 4];
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            int idx = (y * 64 + x) * 4;
            int cx = x - 32;
            int cy = y - 32;
            if (cx*cx + cy*cy < 800) {
                pixels[idx] = 100;
                pixels[idx+1] = 100;
                pixels[idx+2] = 200;
                pixels[idx+3] = 255;
            } else {
                pixels[idx] = 50;
                pixels[idx+1] = 50;
                pixels[idx+2] = 50;
                pixels[idx+3] = 255;
            }
        }
    }
    
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}