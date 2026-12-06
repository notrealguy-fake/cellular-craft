#ifndef CELLULAR_CRAFT_PROTOCOL_H
#define CELLULAR_CRAFT_PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "bytebuf.h"
#include "net_socket.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file protocol.h
 * @brief Minecraft protocol state machine and packet framing.
 *
 * Implements the Minecraft Java Edition connection flow:
 *   Handshaking → Status / Login → Configuration → Play
 *
 * Packet format: [VarInt PacketLength] [VarInt PacketID] [Payload]
 *   PacketLength = length of (PacketID + Payload)
 *
 * Ownership model:
 * - ProtocolContext created by protocol_create() and owned by caller.
 * - All functions take explicit ProtocolContext*; no global state.
 * - Internal read buffer manages partial TCP reads.
 */

/* ------------------------------------------------------------------------- */
/* Connection States                                                         */
/* ------------------------------------------------------------------------- */

/**
 * @brief Protocol connection state.
 *
 * Follows Minecraft Java Edition state machine:
 *   1. HANDSHAKING - Initial state, client sends Handshake packet
 *   2. STATUS      - Server list ping (after Handshake with next_state=1)
 *   3. LOGIN       - Authentication (after Handshake with next_state=2)
 *   4. CONFIGURATION - Modern (1.19.3+) registry sync, after Login Success
 *   5. PLAY        - Gameplay state
 */
typedef enum ProtocolState {
    PROTOCOL_STATE_HANDSHAKING  = 0,
    PROTOCOL_STATE_STATUS       = 1,
    PROTOCOL_STATE_LOGIN        = 2,
    PROTOCOL_STATE_CONFIGURATION = 3,
    PROTOCOL_STATE_PLAY         = 4
} ProtocolState;

/**
 * @brief Protocol configuration.
 */
typedef struct ProtocolConfig {
    size_t max_packet_size;        /* Maximum allowed packet size (default: 2MB) */
    size_t read_buffer_size;       /* Internal read buffer size (default: 16KB) */
    bool enable_compression;       /* Enable compression after Set Compression */
    int compression_threshold;     /* Compress packets >= this size (default: 256) */
    bool strict_protocol;          /* Enforce state transitions strictly */
} ProtocolConfig;

extern const ProtocolConfig PROTOCOL_DEFAULT_CONFIG;

/* ------------------------------------------------------------------------- */
/* Packet Direction                                                          */
/* ------------------------------------------------------------------------- */

/**
 * @brief Packet direction (relative to client).
 */
typedef enum PacketDirection {
    PACKET_DIR_CLIENTBOUND = 0,  /* Server → Client */
    PACKET_DIR_SERVERBOUND = 1   /* Client → Server */
} PacketDirection;

/* ------------------------------------------------------------------------- */
/* Packet ID Definitions (per protocol version)                              */
/* ------------------------------------------------------------------------- */

/* Handshaking (clientbound = none, serverbound) */
#define PKT_HANDSHAKE_HANDSHAKE          0x00  /* Serverbound */

/* Status (clientbound) */
#define PKT_STATUS_RESPONSE              0x00  /* Clientbound */
#define PKT_STATUS_PONG                  0x01  /* Clientbound */

/* Status (serverbound) */
#define PKT_STATUS_REQUEST               0x00  /* Serverbound */
#define PKT_STATUS_PING                  0x01  /* Serverbound */

/* Login (clientbound) */
#define PKT_LOGIN_DISCONNECT             0x00  /* Clientbound */
#define PKT_LOGIN_ENCRYPTION_REQUEST     0x01  /* Clientbound */
#define PKT_LOGIN_SUCCESS                0x02  /* Clientbound */
#define PKT_LOGIN_SET_COMPRESSION        0x03  /* Clientbound */
#define PKT_LOGIN_PLUGIN_REQUEST         0x04  /* Clientbound */

/* Login (serverbound) */
#define PKT_LOGIN_LOGIN_START            0x00  /* Serverbound */
#define PKT_LOGIN_ENCRYPTION_RESPONSE    0x01  /* Serverbound */
#define PKT_LOGIN_PLUGIN_RESPONSE        0x02  /* Serverbound */
#define PKT_LOGIN_ACKNOWLEDGED           0x03  /* Serverbound (config ack) */

/* Configuration (clientbound) */
#define PKT_CONFIG_REGISTRY_DATA         0x00  /* Clientbound */
#define PKT_CONFIG_FINISH_CONFIGURATION  0x01  /* Clientbound */
#define PKT_CONFIG_PLUGIN_REQUEST        0x02  /* Clientbound */
#define PKT_CONFIG_DISCONNECT            0x03  /* Clientbound */
#define PKT_CONFIG_KEEP_ALIVE            0x04  /* Clientbound */

/* Configuration (serverbound) */
#define PKT_CONFIG_CLIENT_INFORMATION    0x00  /* Serverbound */
#define PKT_CONFIG_PLUGIN_RESPONSE       0x01  /* Serverbound */
#define PKT_CONFIG_ACKNOWLEDGE_FINISH    0x02  /* Serverbound */
#define PKT_CONFIG_KEEP_ALIVE            0x03  /* Serverbound */

/* Play (clientbound) - subset */
#define PKT_PLAY_SPAWN_ENTITY            0x00
#define PKT_PLAY_SPAWN_PLAYER            0x01
#define PKT_PLAY_ENTITY_ANIMATION        0x02
#define PKT_PLAY_CHUNK_DATA              0x1E
#define PKT_PLAY_PLAYER_POSITION         0x31
#define PKT_PLAY_KEEP_ALIVE              0x1F
#define PKT_PLAY_CHAT_MESSAGE            0x0E
#define PKT_PLAY_DISCONNECT              0x1A
#define PKT_PLAY_ENTITY_DESTROY          0x30
#define PKT_PLAY_PLAYER_INFO             0x32
#define PKT_PLAY_SET_HEALTH              0x41  /* Approximate, varies by version */
#define PKT_PLAY_RESPAWN                 0x42  /* Approximate, varies by version */

/* Play (serverbound) - subset */
#define PKT_PLAY_TELEPORT_CONFIRM        0x00
#define PKT_PLAY_CHAT_COMMAND            0x03
#define PKT_PLAY_CLIENT_INFORMATION      0x04
#define PKT_PLAY_KEEP_ALIVE              0x0F
#define PKT_PLAY_PLAYER_POSITION         0x11
#define PKT_PLAY_PLAYER_ROTATION         0x12
#define PKT_PLAY_PLAYER_POS_ROT          0x13
#define PKT_PLAY_PLAYER_DIGGING          0x1A
#define PKT_PLAY_PLAYER_BLOCK_PLACEMENT  0x1B
#define PKT_PLAY_HELD_ITEM_CHANGE        0x1C
#define PKT_PLAY_ANIMATION               0x1D
#define PKT_PLAY_ENTITY_ACTION           0x1E

/* ------------------------------------------------------------------------- */
/* Packet Header                                                             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Parsed packet header (without payload).
 */
typedef struct PacketHeader {
    int32_t packet_length;   /* Total length of packet_id + payload */
    int32_t packet_id;       /* Packet ID (VarInt) */
    ProtocolState state;     /* State when packet was sent/received */
    PacketDirection direction;
} PacketHeader;

/* ------------------------------------------------------------------------- */
/* Protocol Context                                                          */
/* ------------------------------------------------------------------------- */

typedef struct ProtocolContext ProtocolContext;

/**
 * @brief Create a protocol context with socket.
 *
 * @param socket Connected NetSocket (ownership not transferred).
 * @param config Protocol configuration (may be NULL for defaults).
 * @param out_ctx Pointer to receive created context.
 * @return 0 on success, non-zero on failure.
 */
int protocol_create(NetSocket* socket, const ProtocolConfig* config, ProtocolContext** out_ctx);

/**
 * @brief Destroy protocol context.
 *
 * Does not close the underlying socket.
 *
 * @param ctx Context to destroy (may be NULL).
 */
void protocol_destroy(ProtocolContext* ctx);

/**
 * @brief Get current protocol state.
 */
ProtocolState protocol_get_state(const ProtocolContext* ctx);

/**
 * @brief Set protocol state (with validation if strict_protocol enabled).
 *
 * @param ctx Protocol context.
 * @param new_state New state.
 * @return 0 on success, non-zero on invalid transition.
 */
int protocol_set_state(ProtocolContext* ctx, ProtocolState new_state);

/**
 * @brief Check if state transition is valid.
 */
bool protocol_is_valid_transition(ProtocolState from, ProtocolState to);

/**
 * @brief Get underlying socket.
 */
NetSocket* protocol_get_socket(ProtocolContext* ctx);

/* ------------------------------------------------------------------------- */
/* Packet Reading                                                            */
/* ------------------------------------------------------------------------- */

/**
 * @brief Read next complete packet from socket.
 *
 * Handles partial reads internally. Blocks until a full packet is available
 * or error/timeout/EOF occurs.
 *
 * @param ctx Protocol context.
 * @param out_header Pointer to receive packet header (may be NULL).
 * @param out_payload Pointer to receive payload ByteBuf (owned by caller, must destroy).
 * @return 0 on success, NET_SOCKET_EOF on clean disconnect,
 *         NET_SOCKET_EAGAIN on timeout (non-blocking),
 *         negative on protocol error.
 */
int protocol_read_packet(ProtocolContext* ctx, PacketHeader* out_header, ByteBuf** out_payload);

/**
 * @brief Try to read a packet without blocking.
 *
 * Returns immediately if no complete packet available.
 *
 * @param ctx Protocol context.
 * @param out_header Pointer to receive packet header (may be NULL).
 * @param out_payload Pointer to receive payload ByteBuf (may be NULL).
 * @return 0 on success (packet read), NET_SOCKET_EAGAIN if incomplete,
 *         NET_SOCKET_EOF on disconnect, negative on error.
 */
int protocol_try_read_packet(ProtocolContext* ctx, PacketHeader* out_header, ByteBuf** out_payload);

/**
 * @brief Read exactly one packet (blocking until complete or error).
 *
 * Convenience wrapper around protocol_read_packet.
 *
 * @param ctx Protocol context.
 * @param out_header Pointer to receive packet header.
 * @param out_payload Pointer to receive payload ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_read_packet_blocking(ProtocolContext* ctx, PacketHeader* out_header, ByteBuf** out_payload);

/* ------------------------------------------------------------------------- */
/* Packet Writing                                                            */
/* ------------------------------------------------------------------------- */

/**
 * @brief Write a packet to socket.
 *
 * Encodes: [VarInt PacketLength] [VarInt PacketID] [Payload]
 * PacketLength = length of (PacketID + Payload)
 *
 * @param ctx Protocol context.
 * @param packet_id Packet ID (VarInt).
 * @param payload Payload buffer (read from read_pos to write_pos).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_packet(ProtocolContext* ctx, int32_t packet_id, const ByteBuf* payload);

/**
 * @brief Write a packet with dynamically created payload.
 *
 * Calls callback to write payload, then sends complete packet.
 *
 * @param ctx Protocol context.
 * @param packet_id Packet ID.
 * @param write_payload Callback to write payload (receives ByteBuf*).
 * @param user_data User data passed to callback.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_packet_with(ProtocolContext* ctx, int32_t packet_id,
                                int (*write_payload)(ByteBuf*, void*), void* user_data);

/**
 * @brief Flush any buffered writes (if using buffered socket).
 *
 * @param ctx Protocol context.
 * @return 0 on success, non-zero on error.
 */
int protocol_flush(ProtocolContext* ctx);

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Handshake & Status                                        */
/* ------------------------------------------------------------------------- */

/**
 * @brief Write Handshake packet (serverbound, state=HANDSHAKING).
 *
 * Packet ID: 0x00
 * Fields: protocol_version (VarInt), server_address (String), server_port (Unsigned Short), next_state (VarInt)
 *
 * @param ctx Protocol context (must be in HANDSHAKING state).
 * @param protocol_version Minecraft protocol version (e.g., 765 for 1.20.4).
 * @param server_address Server hostname or IP (string).
 * @param server_port Server port (host byte order).
 * @param next_state Next state: 1=STATUS, 2=LOGIN.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_handshake(ProtocolContext* ctx, int32_t protocol_version,
                              const char* server_address, uint16_t server_port,
                              int32_t next_state);

/**
 * @brief Write Status Request packet (serverbound, state=STATUS).
 *
 * Packet ID: 0x00
 * Fields: none
 *
 * @param ctx Protocol context (must be in STATUS state).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_status_request(ProtocolContext* ctx);

/**
 * @brief Write Ping Request packet (serverbound, state=STATUS).
 *
 * Packet ID: 0x01
 * Fields: payload (Long) - timestamp in milliseconds
 *
 * @param ctx Protocol context (must be in STATUS state).
 * @param payload Timestamp to send (typically current time in ms).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_ping_request(ProtocolContext* ctx, int64_t payload);

/**
 * @brief Parse Status Response packet (clientbound, state=STATUS).
 *
 * Packet ID: 0x00
 * Fields: json_response (String) - MOTD JSON
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_json Buffer to receive JSON string (must be large enough).
 * @param max_len Size of out_json buffer.
 * @param out_len Pointer to receive actual JSON length (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_status_response(ProtocolContext* ctx, const ByteBuf* payload,
                                    char* out_json, size_t max_len, size_t* out_len);

/**
 * @brief Parse Pong Response packet (clientbound, state=STATUS).
 *
 * Packet ID: 0x01
 * Fields: payload (Long) - same timestamp sent in Ping Request
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_payload Pointer to receive payload value.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_pong_response(ProtocolContext* ctx, const ByteBuf* payload, int64_t* out_payload);

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Login                                                     */
/* ------------------------------------------------------------------------- */

/**
 * @brief Write Login Start packet (serverbound, state=LOGIN).
 *
 * Packet ID: 0x00
 * Fields: name (String), UUID16 (UUID16, optional for offline-mode but we send it)
 *
 * @param ctx Protocol context (must be in LOGIN state).
 * @param username Player username (1-16 chars, alphanumeric/underscore).
 * @param UUID16 Player UUID16 (offline-mode UUID16 v3 from "OfflinePlayer:<username>").
 * @return 0 on success, non-zero on error.
 */
int protocol_write_login_start(ProtocolContext* ctx, const char* username, const ByteBufUUID* UUID16);

/**
 * @brief Write Login Acknowledge packet (serverbound, state=LOGIN or CONFIGURATION).
 *
 * Packet ID: 0x03 (LOGIN) / 0x02 (CONFIGURATION)
 * Fields: none (empty packet)
 *
 * @param ctx Protocol context (must be in LOGIN or CONFIGURATION state).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_login_acknowledge(ProtocolContext* ctx);

/**
 * @brief Parse Set Compression packet (clientbound, state=LOGIN).
 *
 * Packet ID: 0x03
 * Fields: threshold (VarInt) - max size before compression (negative = disable)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_threshold Pointer to receive threshold value.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_set_compression(ProtocolContext* ctx, const ByteBuf* payload, int32_t* out_threshold);

/**
 * @brief Parse Login Success packet (clientbound, state=LOGIN).
 *
 * Packet ID: 0x02
 * Fields: UUID16 (UUID16), username (String), properties (array, optional)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_uuid Pointer to receive UUID16 (may be NULL).
 * @param out_username Buffer to receive username (may be NULL, max 17 bytes).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_login_success(ProtocolContext* ctx, const ByteBuf* payload,
                                  ByteBufUUID* out_uuid, char* out_username);

/**
 * @brief Parse Disconnect packet (clientbound, any state).
 *
 * Packet ID: 0x00 (LOGIN), 0x03 (CONFIGURATION), 0x1A (PLAY)
 * Fields: reason (String - JSON chat component)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_reason Buffer to receive JSON reason string (may be NULL).
 * @param max_len Size of out_reason buffer.
 * @param out_len Pointer to receive actual length (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_disconnect(ProtocolContext* ctx, const ByteBuf* payload,
                               char* out_reason, size_t max_len, size_t* out_len);

/**
 * @brief Parse Encryption Request packet (clientbound, state=LOGIN).
 *
 * Packet ID: 0x01
 * Fields: server_id (String, empty for offline), public_key (ByteArray), verify_token (ByteArray)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_server_id Buffer for server ID (may be NULL).
 * @param max_server_id_len Size of server_id buffer.
 * @param out_public_key Pointer to receive public key ByteBuf (owned by caller, may be NULL).
 * @param out_verify_token Pointer to receive verify token ByteBuf (owned by caller, may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_encryption_request(ProtocolContext* ctx, const ByteBuf* payload,
                                       char* out_server_id, size_t max_server_id_len,
                                       ByteBuf** out_public_key, ByteBuf** out_verify_token);

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Configuration                                             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Write Client Information packet (serverbound, state=CONFIGURATION).
 *
 * Packet ID: 0x00
 * Fields: locale (String), view_distance (Byte), chat_mode (Byte),
 *         chat_colors (Boolean), displayed_skin_parts (Unsigned Byte),
 *         main_hand (VarInt), enable_text_filtering (Boolean),
 *         allow_server_listings (Boolean)
 *
 * @param ctx Protocol context (must be in CONFIGURATION state).
 * @param locale Language locale (e.g., "en_us").
 * @param view_distance View distance in chunks (2-32).
 * @param chat_mode Chat mode: 0=Enabled, 1=Commands Only, 2=Hidden.
 * @param chat_colors Whether chat colors are enabled.
 * @param skin_parts Bitmask of displayed skin parts.
 * @param main_hand 0=Left, 1=Right.
 * @param text_filtering Whether text filtering is enabled.
 * @param server_listings Whether to allow server listings.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_client_information(ProtocolContext* ctx,
                                       const char* locale, int8_t view_distance,
                                       int8_t chat_mode, bool chat_colors,
                                       uint8_t skin_parts, int32_t main_hand,
                                       bool text_filtering, bool server_listings);

/**
 * @brief Write Plugin Response packet (serverbound, state=CONFIGURATION).
 *
 * Packet ID: 0x01
 * Fields: message_id (VarInt), successful (Boolean), data (ByteArray, optional)
 *
 * @param ctx Protocol context (must be in CONFIGURATION state).
 * @param message_id ID from Plugin Request.
 * @param successful Whether the request was handled successfully.
 * @param data Optional response data (NULL if none).
 * @param data_len Length of response data.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_plugin_response(ProtocolContext* ctx, int32_t message_id,
                                    bool successful, const uint8_t* data, size_t data_len);

/**
 * @brief Write Acknowledge Finish Configuration packet (serverbound, state=CONFIGURATION).
 *
 * Packet ID: 0x02
 * Fields: none (empty packet)
 *
 * @param ctx Protocol context (must be in CONFIGURATION state).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_acknowledge_finish_configuration(ProtocolContext* ctx);

/**
 * @brief Write Keep Alive packet (serverbound, state=CONFIGURATION or PLAY).
 *
 * Packet ID: 0x03 (CONFIGURATION) / 0x0F (PLAY)
 * Fields: keep_alive_id (Long)
 *
 * @param ctx Protocol context (must be in CONFIGURATION or PLAY state).
 * @param keep_alive_id The ID to echo back (from server's Keep Alive).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_keep_alive(ProtocolContext* ctx, int64_t keep_alive_id);

/**
 * @brief Parse Registry Data packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x00
 * Fields: registry_id (String), entries (Array of {name (String), data (NBT)})
 *
 * This is a complex packet with NBT data. This function provides basic parsing
 * to skip over it and extract the registry ID for logging.
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_registry_id Buffer to receive registry ID (may be NULL, max 256 bytes).
 * @param max_id_len Size of registry_id buffer.
 * @param out_entry_count Pointer to receive entry count (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_registry_data(ProtocolContext* ctx, const ByteBuf* payload,
                                  char* out_registry_id, size_t max_id_len,
                                  int32_t* out_entry_count);

/**
 * @brief Parse Finish Configuration packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x01
 * Fields: none (empty packet)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet (should be empty).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_finish_configuration(ProtocolContext* ctx, const ByteBuf* payload);

/**
 * @brief Parse Plugin Request packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x02
 * Fields: message_id (VarInt), channel (String), data (ByteArray)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_message_id Pointer to receive message ID.
 * @param out_channel Buffer to receive channel name (may be NULL, max 256 bytes).
 * @param max_channel_len Size of channel buffer.
 * @param out_data Pointer to receive data ByteBuf (owned by caller, may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_plugin_request(ProtocolContext* ctx, const ByteBuf* payload,
                                   int32_t* out_message_id,
                                   char* out_channel, size_t max_channel_len,
                                   ByteBuf** out_data);

/**
 * @brief Parse Disconnect packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x03
 * Fields: reason (String - JSON chat component)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_reason Buffer to receive JSON reason string (may be NULL).
 * @param max_len Size of out_reason buffer.
 * @param out_len Pointer to receive actual length (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_config_disconnect(ProtocolContext* ctx, const ByteBuf* payload,
                                      char* out_reason, size_t max_len, size_t* out_len);

/**
 * @brief Parse Keep Alive packet (clientbound, state=CONFIGURATION).
 *
 * Packet ID: 0x04
 * Fields: keep_alive_id (Long)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_keep_alive_id Pointer to receive keep alive ID.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_config_keep_alive(ProtocolContext* ctx, const ByteBuf* payload, int64_t* out_keep_alive_id);

/* ------------------------------------------------------------------------- */
/* Player State (PLAY)                                                       */
/* ------------------------------------------------------------------------- */

/**
 * @brief Player state in the game world (main-thread accessible).
 *
 * Updated when receiving Synchronize Player Position (0x31) and
 * Spawn Player (0x01) packets. Thread-safe for main-thread access.
 * For multi-threaded access, external synchronization is required.
 */
typedef struct PlayerState {
    /* Position and rotation */
    double x, y, z;           /* Position in blocks */
    float yaw, pitch;         /* Rotation in degrees */
    bool on_ground;           /* Whether player is on ground */

    /* Teleport synchronization */
    int32_t teleport_id;      /* Last teleport ID received from server */
    bool teleport_pending;    /* Whether we need to confirm teleport */

    /* Player identity */
    int32_t entity_id;        /* Player's entity ID */
    ByteBufUUID UUID16;         /* Player's UUID16 */
    char username[17];        /* Player's username */

    /* Game mode and abilities */
    int32_t game_mode;        /* 0=Survival, 1=Creative, 2=Adventure, 3=Spectator */
    bool is_flying;           /* Whether player is flying (creative/spectator) */
    bool allow_flying;        /* Whether flying is allowed */
    float fly_speed;          /* Flying speed multiplier */
    float walk_speed;         /* Walking speed multiplier */

    /* Health and hunger */
    float health;             /* Current health (0-20) */
    float max_health;         /* Maximum health */
    float food;               /* Food level (0-20) */
    float food_saturation;    /* Food saturation */

    /* Dimension and spawn */
    int32_t dimension;        /* Dimension ID (-1=Nether, 0=Overworld, 1=End) */
    char dimension_name[64];  /* Dimension name (e.g., "minecraft:overworld") */
    bool hardcore;            /* Hardcore mode */
    double spawn_x, spawn_y, spawn_z;  /* Spawn position */
    int32_t spawn_angle;      /* Spawn angle */

    /* Synchronization */
    uint64_t last_update_tick; /* Tick when state was last updated */
    bool state_valid;         /* Whether state has been initialized */
} PlayerState;

/**
 * @brief Get mutable pointer to player state (main thread only).
 *
 * @param ctx Protocol context.
 * @return Pointer to PlayerState, or NULL if not in PLAY state.
 */
PlayerState* protocol_get_player_state(ProtocolContext* ctx);

/**
 * @brief Get const pointer to player state (main thread only).
 *
 * @param ctx Protocol context.
 * @return Const pointer to PlayerState, or NULL if not in PLAY state.
 */
const PlayerState* protocol_get_const_player_state(const ProtocolContext* ctx);

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Play (Clientbound)                                        */
/* ------------------------------------------------------------------------- */

/**
 * @brief Parse Keep Alive packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x1F
 * Fields: keep_alive_id (Long)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_keep_alive_id Pointer to receive keep alive ID.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_play_keep_alive(ProtocolContext* ctx, const ByteBuf* payload, int64_t* out_keep_alive_id);

/**
 * @brief Write Keep Alive response packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x0F
 * Fields: keep_alive_id (Long) - must match server's ID
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param keep_alive_id The ID to echo back.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_play_keep_alive(ProtocolContext* ctx, int64_t keep_alive_id);

/**
 * @brief Parse Synchronize Player Position packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x31
 * Fields: x (Double), y (Double), z (Double), yaw (Float), pitch (Float),
 *         flags (Unsigned Byte), teleport_id (VarInt), dismount (Boolean)
 *
 * Updates internal PlayerState and returns teleport_id for confirmation.
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_teleport_id Pointer to receive teleport ID (for confirmation).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_synchronize_player_position(ProtocolContext* ctx, const ByteBuf* payload, int32_t* out_teleport_id);

/**
 * @brief Write Teleport Confirm packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x00
 * Fields: teleport_id (VarInt) - ID from Synchronize Player Position
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param teleport_id Teleport ID to confirm.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_teleport_confirm(ProtocolContext* ctx, int32_t teleport_id);

/**
 * @brief Parse Spawn Player packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x01
 * Fields: entity_id (VarInt), UUID16 (UUID16), x (Double), y (Double), z (Double),
 *         yaw (Float), pitch (Float)
 *
 * Updates internal PlayerState if this is our player.
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_entity_id Pointer to receive entity ID (may be NULL).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_spawn_player(ProtocolContext* ctx, const ByteBuf* payload, int32_t* out_entity_id);

/**
 * @brief Parse Player Position and Look (clientbound, state=PLAY) - legacy.
 *
 * Packet ID: 0x31 (same as Synchronize Player Position in modern versions)
 * This is an alias for protocol_parse_synchronize_player_position.
 */
#define protocol_parse_player_position_and_look protocol_parse_synchronize_player_position

/**
 * @brief Parse Set Player Health packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x41 (approximate, varies by version)
 * Fields: health (Float), food (VarInt), food_saturation (Float)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_set_health(ProtocolContext* ctx, const ByteBuf* payload);

/**
 * @brief Parse Set Experience packet (clientbound, state=PLAY).
 *
 * Packet ID: varies by version
 * Fields: experience_bar (Float), level (VarInt), total_experience (VarInt)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_set_experience(ProtocolContext* ctx, const ByteBuf* payload);

/**
 * @brief Parse Respawn packet (clientbound, state=PLAY).
 *
 * Packet ID: varies by version
 * Fields: dimension (Int), difficulty (Byte), game_mode (Unsigned Byte),
 *         level_type (String), seed (Long, optional), ...
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_respawn(ProtocolContext* ctx, const ByteBuf* payload);

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Play (Clientbound) - Chunk & Block Updates                */
/* ------------------------------------------------------------------------- */

/* Chunk section data for parsing */
typedef struct ChunkSectionData {
    int32_t y;                      /* Section Y coordinate (-4 to 19 for 256 height) */
    bool non_air_blocks_present;    /* Whether section has any non-air blocks */
    uint16_t block_count;           /* Number of non-air blocks */
    uint8_t bits_per_block;         /* Bits per block in palette */
    int32_t palette_size;           /* Number of entries in palette */
    uint32_t* palette;              /* Palette of block state IDs (length = palette_size) */
    uint64_t* data;                 /* Bit-packed block data (length varies) */
    size_t data_len;                /* Number of longs in data array */
} ChunkSectionData;

/* Parsed Chunk Data packet result */
typedef struct ChunkDataPacket {
    int32_t chunk_x;                /* Chunk X coordinate */
    int32_t chunk_z;                /* Chunk Z coordinate */
    int32_t heightmaps_len;         /* Number of heightmaps */
    char** heightmap_names;         /* Heightmap names */
    uint64_t* heightmap_data;       /* Heightmap data arrays */
    int32_t section_count;          /* Number of chunk sections */
    ChunkSectionData* sections;     /* Array of chunk sections */
    int32_t block_entity_count;     /* Number of block entities */
    /* Block entities not parsed in this version */
} ChunkDataPacket;

/**
 * @brief Parse Chunk Data packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x1E (varies by version)
 * Fields: chunk_x (Int), chunk_z (Int), heightmaps (NBT), chunk_sections (Array),
 *         block_entities (Array), ... 
 *
 * Parses the modern paletted/bit-packed format:
 * - Each section has a palette (VarInt array) and bit-packed data (Long array)
 * - Bits per block = ceil(log2(palette_size)), minimum 4
 * - Data is packed into Long array, little-endian within each long
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_packet Pointer to receive parsed packet (caller must free with chunk_data_packet_free).
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_chunk_data(ProtocolContext* ctx, const ByteBuf* payload, ChunkDataPacket** out_packet);

/**
 * @brief Free a parsed ChunkDataPacket and all its resources.
 *
 * @param packet Packet to free (may be NULL).
 */
void chunk_data_packet_free(ChunkDataPacket* packet);

/**
 * @brief Parse Block Update packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x0B (varies by version)
 * Fields: location (Position), block_id (VarInt)
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_x Pointer to receive block X coordinate.
 * @param out_y Pointer to receive block Y coordinate.
 * @param out_z Pointer to receive block Z coordinate.
 * @param out_block_id Pointer to receive block state ID.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_block_update(ProtocolContext* ctx, const ByteBuf* payload,
                                 int32_t* out_x, int32_t* out_y, int32_t* out_z,
                                 int32_t* out_block_id);

/**
 * @brief Parse Multi-Block Change packet (clientbound, state=PLAY).
 *
 * Packet ID: 0x0F (varies by version)
 * Fields: chunk_x (Int), chunk_z (Int), records (Array of {position (Position), block_id (VarInt)})
 *
 * @param ctx Protocol context.
 * @param payload Payload buffer from received packet.
 * @param out_chunk_x Pointer to receive chunk X coordinate.
 * @param out_chunk_z Pointer to receive chunk Z coordinate.
 * @param out_records Pointer to receive array of records (caller must free).
 * @param out_record_count Pointer to receive number of records.
 * @return 0 on success, non-zero on error.
 */
int protocol_parse_multi_block_change(ProtocolContext* ctx, const ByteBuf* payload,
                                       int32_t* out_chunk_x, int32_t* out_chunk_z,
                                       struct MultiBlockChangeRecord** out_records,
                                       int32_t* out_record_count);

/* Multi-Block Change record */
typedef struct MultiBlockChangeRecord {
    int32_t x, y, z;   /* Block position (world coordinates) */
    int32_t block_id;  /* Block state ID */
} MultiBlockChangeRecord;

/* ------------------------------------------------------------------------- */
/* Packet Codecs - Play (Serverbound)                                        */
/* ------------------------------------------------------------------------- */

/**
 * @brief Write Player Position packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x11
 * Fields: x (Double), y (Double), z (Double), on_ground (Boolean)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param x X coordinate.
 * @param y Y coordinate.
 * @param z Z coordinate.
 * @param on_ground Whether player is on ground.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_position(ProtocolContext* ctx, double x, double y, double z, bool on_ground);

/**
 * @brief Write Player Rotation packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x12
 * Fields: yaw (Float), pitch (Float), on_ground (Boolean)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param yaw Yaw in degrees.
 * @param pitch Pitch in degrees.
 * @param on_ground Whether player is on ground.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_rotation(ProtocolContext* ctx, float yaw, float pitch, bool on_ground);

/**
 * @brief Write Player Position and Rotation packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x13
 * Fields: x (Double), y (Double), z (Double), yaw (Float), pitch (Float), on_ground (Boolean)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param x X coordinate.
 * @param y Y coordinate.
 * @param z Z coordinate.
 * @param yaw Yaw in degrees.
 * @param pitch Pitch in degrees.
 * @param on_ground Whether player is on ground.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_position_and_rotation(ProtocolContext* ctx, double x, double y, double z, float yaw, float pitch, bool on_ground);

/**
 * @brief Write Player Digging packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x1A
 * Fields: status (VarInt), position (Position), face (Byte), sequence (VarInt)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param status Digging status: 0=Started, 1=Cancelled, 2=Finished, 3=Drop item, 4=Drop stack, 5=Shoot arrow.
 * @param x Block X coordinate.
 * @param y Block Y coordinate.
 * @param z Block Z coordinate.
 * @param face Block face (0-5).
 * @param sequence Sequence number.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_digging(ProtocolContext* ctx, int32_t status, int32_t x, int32_t y, int32_t z, int8_t face);

/**
 * @brief Write Player Block Placement packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x1B
 * Fields: hand (VarInt), position (Position), face (Byte), cursor_x (Float), cursor_y (Float), cursor_z (Float), sequence (VarInt)
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param hand Hand: 0=Main hand, 1=Off hand.
 * @param x Block X coordinate.
 * @param y Block Y coordinate.
 * @param z Block Z coordinate.
 * @param face Block face (0-5).
 * @param cursor_x Cursor X position on block (0-1).
 * @param cursor_y Cursor Y position on block (0-1).
 * @param cursor_z Cursor Z position on block (0-1).
 * @param sequence Sequence number.
 * @return 0 on success, non-zero on error.
 */
int protocol_write_player_block_placement(ProtocolContext* ctx, int32_t hand, int32_t x, int32_t y, int32_t z, int8_t face, float cursor_x, float cursor_y, float cursor_z);

/**
 * @brief Write Held Item Change packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x1C
 * Fields: slot (Short) - hotbar slot 0-8
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param slot Hotbar slot (0-8).
 * @return 0 on success, non-zero on error.
 */
int protocol_write_held_item_change(ProtocolContext* ctx, int16_t slot);

/**
 * @brief Write Chat Command packet (serverbound, state=PLAY).
 *
 * Packet ID: 0x03
 * Fields: command (String), timestamp (Long), salt (Long), argument_count (VarInt), ...
 *
 * @param ctx Protocol context (must be in PLAY state).
 * @param command Chat command (e.g., "/gamemode creative").
 * @return 0 on success, non-zero on error.
 */
int protocol_write_chat_command(ProtocolContext* ctx, const char* command);

/* ------------------------------------------------------------------------- */
/* Compression                                                               */
/* ------------------------------------------------------------------------- */

/**
 * @brief Enable/disable compression.
 *
 * Called after receiving Set Compression packet (Login) or sending it.
 *
 * @param ctx Protocol context.
 * @param enable true to enable compression.
 * @param threshold Compress packets with uncompressed size >= threshold.
 * @return 0 on success.
 */
int protocol_set_compression(ProtocolContext* ctx, bool enable, int threshold);

/**
 * @brief Check if compression is enabled.
 */
bool protocol_is_compression_enabled(const ProtocolContext* ctx);

/**
 * @brief Get compression threshold.
 */
int protocol_get_compression_threshold(const ProtocolContext* ctx);

/* ------------------------------------------------------------------------- */
/* Error Codes                                                               */
/* ------------------------------------------------------------------------- */

#define PROTOCOL_OK                    0
#define PROTOCOL_ERROR                -1
#define PROTOCOL_EINVAL               -2
#define PROTOCOL_EOVERFLOW            -3  /* Packet too large */
#define PROTOCOL_EBADSTATE            -4  /* Invalid state for packet */
#define PROTOCOL_EBADPACKETID         -5  /* Unknown packet ID for state */
#define PROTOCOL_ECOMPRESSION         -6  /* Compression/decompression error */
#define PROTOCOL_EPROTOCOL            -7  /* Protocol violation */
#define PROTOCOL_EUNEXPECTED_EOF      -8  /* EOF mid-packet */
#define PROTOCOL_EAGAIN               -9  /* Would block (non-blocking) */

/* ------------------------------------------------------------------------- */
/* Utility                                                                   */
/* ------------------------------------------------------------------------- */

/**
 * @brief Get human-readable state name.
 */
const char* protocol_state_name(ProtocolState state);

/**
 * @brief Get human-readable packet direction name.
 */
const char* protocol_direction_name(PacketDirection dir);

/**
 * @brief Get packet ID name for debugging (returns "UNKNOWN" if not recognized).
 */
const char* protocol_packet_id_name(ProtocolState state, PacketDirection dir, int32_t packet_id);

/**
 * @brief Validate packet ID for current state and direction.
 *
 * @param ctx Protocol context.
 * @param packet_id Packet ID to validate.
 * @param direction Direction of packet.
 * @return 0 if valid, non-zero if invalid/unknown.
 */
int protocol_validate_packet_id(const ProtocolContext* ctx, int32_t packet_id, PacketDirection direction);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_PROTOCOL_H */
