#ifndef CELLULAR_CRAFT_SCREENS_H
#define CELLULAR_CRAFT_SCREENS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "ui.h"
#include "protocol.h"
#include "protocol_26_3.h"
#include "raycast.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file screens.h
 * @brief Screen management for Minecraft-style UI flow.
 * 
 * Screens:
 * - Title Screen (with rotating 3D background)
 * - Multiplayer Server List
 * - Connecting/Progress Screen
 * - Disconnect Screen (JSON text)
 * - Account Manager (Cracked Account Switcher)
 * 
 * Ownership model:
 * - Screens created by screen_*_create() and owned by AppContext.
 * - Screen transitions handled by UIContext->next_screen.
 * - All state in ScreenContext owned by AppContext.
 */

#define SCREEN_MAX_BUTTONS 32

/* Screen types */
typedef enum ScreenType {
    SCREEN_NONE = 0,
    SCREEN_TITLE,
    SCREEN_MULTIPLAYER,
    SCREEN_CONNECTING,
    SCREEN_DISCONNECT,
    SCREEN_ACCOUNT_MANAGER,
    SCREEN_OPTIONS,
    SCREEN_WORLD_SELECT,
    SCREEN_PAUSE,
} ScreenType;

/* Screen base structure */
typedef struct Screen Screen;

typedef struct ScreenVTable {
    void (*init)(Screen* screen);
    void (*destroy)(Screen* screen);
    void (*update)(Screen* screen, float dt);
    void (*render)(Screen* screen, UIContext* ui, float dt);
    void (*on_enter)(Screen* screen);
    void (*on_exit)(Screen* screen);
    /* Input */
    void (*key_press)(Screen* screen, int key, int mods);
    void (*key_release)(Screen* screen, int key);
    void (*char_input)(Screen* screen, uint32_t codepoint);
    void (*mouse_move)(Screen* screen, float x, float y);
    void (*mouse_button)(Screen* screen, int button, int action);
    void (*scroll)(Screen* screen, float xoffset, float yoffset);
} ScreenVTable;

struct Screen {
    ScreenType type;
    const ScreenVTable* vtable;
    UIContext* ui;
    ProtocolContext* protocol;
    AccountStore* accounts;
    RaycastContext* raycast;
    void* data;  /* Screen-specific data */
    bool initialized;
    bool transitioning_out;
    float transition_timer;
    Screen* next_screen;  /* For transitions */
};

/* ------------------------------------------------------------------------- */
/* Title Screen                                                              */
/* ------------------------------------------------------------------------- */

/* Title screen data */
typedef struct TitleScreenData {
    /* Background 3D world */
    BgWorld* bg_world;
    
    /* UI widgets */
    UIWidget* btn_singleplayer;
    UIWidget* btn_multiplayer;
    UIWidget* btn_options;
    UIWidget* btn_quit;
    UIWidget* btn_account_manager;
    
    /* Animation */
    float logo_y_offset;
    float logo_bob_timer;
    float splash_timer;
    char splash_text[256];
    
    /* Version text */
    char version_string[64];
    
    /* Minecraft logo texture */
    GLuint logo_texture;
    
    /* Splash text */
    float splash_cycle_timer;
} TitleScreenData;

/**
 * @brief Create title screen with rotating 3D background.
 * @param ui UI context.
 * @param protocol Protocol context (for version string).
 * @param accounts Account store (for account switcher).
 * @param raycast Raycast context (for 3D background interaction).
 * @param out_screen Pointer to receive created screen.
 * @return 0 on success, non-zero on failure.
 */
int screen_title_create(UIContext* ui, ProtocolContext* protocol,
                         AccountStore* accounts, RaycastContext* raycast,
                         Screen** out_screen);

/* ------------------------------------------------------------------------- */
/* Multiplayer Server List                                                   */
/* ------------------------------------------------------------------------- */

/* Server list entry */
typedef struct ServerEntry {
    String255 name;
    String255 address;      /* host:port */
    String32767 motd;       /* MOTD (JSON text) */
    String255 version;      /* Version string */
    String255 protocol_version; /* Protocol version string */
    int32_t players_online;
    int32_t players_max;
    int32_t ping_ms;        /* -1 = unknown */
    bool favorite;
    bool requires_mods;
    String255 icon_hash;    /* Server icon hash */
    /* Cached */
    GLuint icon_texture;
    bool icon_loaded;
    float ping_timer;
} ServerEntry;

#define MULTIPLAYER_MAX_SERVERS 64

/* Multiplayer screen data */
typedef struct MultiplayerScreenData {
    ServerEntry servers[MULTIPLAYER_MAX_SERVERS];
    int server_count;
    int selected_index;
    int scroll_offset;
    
    /* UI widgets */
    UIWidget* server_list_panel;
    UIWidget* btn_refresh;
    UIWidget* btn_direct_connect;
    UIWidget* btn_add_server;
    UIWidget* btn_edit_server;
    UIWidget* btn_delete_server;
    UIWidget* btn_join_server;
    UIWidget* btn_back;
    UIWidget* server_scroll_panel;
    UIWidget* server_list_widget;
    UIWidget* direct_connect_dialog;
    UIWidget* add_server_dialog;
    UIWidget* edit_server_dialog;
    
    /* Direct connect dialog */
    UIWidget* dc_address_box;
    UIWidget* dc_port_box;
    
    /* Add/Edit server dialog */
    UIWidget* es_name_box;
    UIWidget* es_address_box;
    UIWidget* es_port_box;
    
    /* Ping state */
    bool pinging;
    int pinging_index;
    float ping_timer;
    
    /* Scroll */
    float list_scroll_y;
    float list_scroll_target;
} MultiplayerScreenData;

/**
 * @brief Create multiplayer server list screen.
 * @param ui UI context.
 * @param protocol Protocol context (for server communication).
 * @param accounts Account store (for offline UUID16).
 * @param out_screen Pointer to receive created screen.
 * @return 0 on success, non-zero on failure.
 */
int screen_multiplayer_create(UIContext* ui, ProtocolContext* protocol,
                               AccountStore* accounts, Screen** out_screen);

/* ------------------------------------------------------------------------- */
/* Direct Connect / Add Server Dialog                                        */
/* ------------------------------------------------------------------------- */

typedef struct DirectConnectData {
    UIWidget* address_box;
    UIWidget* port_box;
    UIWidget* btn_connect;
    UIWidget* btn_cancel;
} DirectConnectData;

int screen_direct_connect_create(UIContext* ui, ProtocolContext* protocol,
                                  Screen** out_screen);

int screen_add_server_create(UIContext* ui, ProtocolContext* protocol,
                              Screen** out_screen);

int screen_edit_server_create(UIContext* ui, ProtocolContext* protocol,
                               const ServerEntry* server, Screen** out_screen);

/* ------------------------------------------------------------------------- */
/* Connecting Screen                                                         */
/* ------------------------------------------------------------------------- */

typedef enum ConnectPhase {
    CONNECT_RESOLVING = 0,
    CONNECT_CONNECTING,
    CONNECT_HANDSHAKE,
    CONNECT_LOGIN,
    CONNECT_CONFIGURATION,
    CONNECT_SYNCING,
    CONNECT_SPAWNING,
    CONNECT_FAILED,
} ConnectPhase;

typedef struct ConnectingScreenData {
    ConnectPhase phase;
    String255 server_address;
    uint16_t server_port;
    String255 status_text;
    String32767 status_detail;
    
    /* UI widgets */
    UIWidget* status_label;
    UIWidget* detail_label;
    UIWidget* progress_bar;
    UIWidget* btn_cancel;
    
    /* Progress */
    float progress;  /* 0.0 - 1.0 */
    float phase_timer;
    int current_step;
    int total_steps;
    
    /* Error state */
    bool failed;
    String32767 error_message;
    bool can_retry;
    
    /* Connection */
    ProtocolContext* protocol;
    AccountStore* accounts;
    Account active_account;
    char server_address[256];
    uint16_t server_port;
    UUID16 player_uuid;
    String255 username;
    
    /* Animation */
    float spinner_angle;
    float dots_timer;
    int dots_count;
} ConnectingScreenData;

/**
 * @brief Create connecting/progress screen.
 * @param ui UI context.
 * @param protocol Protocol context.
 * @param accounts Account store.
 * @param address Server address (hostname or IP).
 * @param port Server port.
 * @param account Active account for login.
 * @param out_screen Pointer to receive created screen.
 * @return 0 on success, non-zero on failure.
 */
int screen_connecting_create(UIContext* ui, ProtocolContext* protocol,
                              AccountStore* accounts,
                              const char* address, uint16_t port,
                              const Account* account,
                              Screen** out_screen);

/* ------------------------------------------------------------------------- */
/* Disconnect Screen (Full JSON Support)                                     */
/* ------------------------------------------------------------------------- */

typedef struct DisconnectScreenData {
    String32767 reason_json;    /* Raw JSON reason */
    String32767 reason_plain;   /* Parsed plain text */
    JsonTextParseResult* parsed_reason;  /* Parsed JSON for rendering */
    
    /* UI widgets */
    UIWidget* reason_label;
    UIWidget* btn_back_to_title;
    UIWidget* btn_reconnect;
    UIWidget* btn_quit;
    
    /* Animation */
    float fade_in_timer;
    float shake_timer;
    float shake_intensity;
    bool shake_active;
} DisconnectScreenData;

/**
 * @brief Create disconnect screen with JSON reason.
 * 
 * Parses and renders full JSON disconnect reason (supports formatting,
 * click events, hover events, translatable text, etc.).
 * 
 * @param ui UI context.
 * @param protocol Protocol context.
 * @param reason_json Raw JSON reason string from server.
 * @param out_screen Pointer to receive created screen.
 * @return 0 on success, non-zero on failure.
 */
int screen_disconnect_create(UIContext* ui, ProtocolContext* protocol,
                              const char* reason_json,
                              Screen** out_screen);

/* ------------------------------------------------------------------------- */
/* Account Manager (Cracked Account Switcher)                               */
/* ------------------------------------------------------------------------- */

typedef struct AccountManagerData {
    UIWidget* account_list_panel;
    UIWidget* btn_add_account;
    UIWidget* btn_remove_account;
    UIWidget* btn_set_active;
    UIWidget* btn_back;
    UIWidget* account_scroll_panel;
    UIWidget* account_list_widget;
    
    UIWidget* add_account_dialog;
    UIWidget* add_account_name_box;
    UIWidget* btn_add_confirm;
    UIWidget* btn_add_cancel;
    
    int selected_account_index;
    AccountStore* accounts;
} AccountManagerData;

int screen_account_manager_create(UIContext* ui, AccountStore* accounts,
                                   Screen** out_screen);

/* ------------------------------------------------------------------------- */
/* Generic Screen Management                                                 */
/* ------------------------------------------------------------------------- */

/**
 * @brief Create a screen by type.
 * @param type Screen type to create.
 * @param ui UI context.
 * @param protocol Protocol context.
 * @param accounts Account store.
 * @param raycast Raycast context (for 3D backgrounds).
 * @param args Type-specific arguments (varargs).
 * @param out_screen Pointer to receive created screen.
 * @return 0 on success, non-zero on failure.
 */
int screen_create(ScreenType type, UIContext* ui, ProtocolContext* protocol,
                   AccountStore* accounts, RaycastContext* raycast,
                   Screen** out_screen, ...);

/**
 * @brief Destroy a screen and free all resources.
 * @param screen Screen to destroy.
 */
void screen_destroy(Screen* screen);

/**
 * @brief Update screen (call each frame).
 * @param screen Screen to update.
 * @param dt Delta time in seconds.
 */
void screen_update(Screen* screen, float dt);

/**
 * @brief Render screen.
 * @param screen Screen to render.
 * @param ui UI context.
 * @param dt Delta time.
 */
void screen_render(Screen* screen, UIContext* ui, float dt);

/**
 * @brief Handle input for screen.
 * @param screen Screen.
 * @param key Key code (GLFW key codes).
 * @param scancode Scancode.
 * @param action Action (1=press, 0=release, 2=repeat).
 * @param mods Modifier keys.
 */
void screen_key_press(Screen* screen, int key, int scancode, int action, int mods);
void screen_key_release(Screen* screen, int key, int scancode, int action, int mods);

/**
 * @brief Handle character input.
 * @param screen Screen.
 * @param codepoint Unicode codepoint.
 */
void screen_char_input(Screen* screen, uint32_t codepoint);

/**
 * @brief Handle mouse movement.
 * @param screen Screen.
 * @param x Virtual X coordinate.
 * @param y Virtual Y coordinate.
 */
void screen_mouse_move(Screen* screen, float x, float y);

/**
 * @brief Handle mouse button.
 * @param screen Screen.
 * @param button Button (0=left, 1=right, 2=middle).
 * @param action Action (1=press, 0=release).
 */
void screen_mouse_button(Screen* screen, int button, int action);

/**
 * @brief Handle scroll.
 * @param screen Screen.
 * @param xoffset Horizontal scroll offset.
 * @param yoffset Vertical scroll offset.
 */
void screen_scroll(Screen* screen, float xoffset, float yoffset);

/* ------------------------------------------------------------------------- */
/* Screen Transition Management                                              */
/* ------------------------------------------------------------------------- */

/**
 * @brief Request screen transition.
 * @param ui UI context.
 * @param screen_type Target screen type.
 * @param ... Screen-specific arguments.
 * @return 0 on success, non-zero on failure.
 */
int ui_transition_to(UIContext* ui, ScreenType screen_type, ...);

/**
 * @brief Process pending screen transition.
 * @param ui UI context.
 * @return True if transition occurred.
 */
bool ui_process_transition(UIContext* ui);

/* ------------------------------------------------------------------------- */
/* Utility Functions                                                         */
/* ------------------------------------------------------------------------- */

/* Format MOTD (JSON or legacy) for display */
void screen_format_motd(const char* motd_json, char* out_buffer, size_t buffer_size);

/* Format player count string */
void screen_format_player_count(int online, int max, char* out_buffer, size_t size);

/* Format ping for display */
void screen_format_ping(int ping_ms, char* out_buffer, size_t size);

/* Parse server address string (host:port) */
bool screen_parse_address(const char* str, char* out_host, size_t host_size, uint16_t* out_port);

/* Generate server icon placeholder */
GLuint screen_generate_server_icon_placeholder(const char* server_name);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_SCREENS_H */
