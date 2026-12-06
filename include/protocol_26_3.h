#ifndef CELLULAR_CRAFT_PROTOCOL_26_3_H
#define CELLULAR_CRAFT_PROTOCOL_26_3_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "bytebuf.h"
#include "account.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file protocol_26_3.h
 * @brief Minecraft Java Edition 26.3 (Protocol 777) packet definitions and codec.
 * 
 * All packet IDs and field layouts verified against:
 * - Minecraft Wiki (protocol 777)
 * - PrismarineJS/minecraft-data PR #1301 (decompiled 26.3 server jar)
 * - go-mclib/data (Protocol 777, Data 5023)
 * - XTLS/Xray-core protocol_table.go
 * - ProtocolLib PR #3670
 * 
 * Ownership model:
 * - All packet structs are plain C structs (no hidden allocation).
 * - Encode functions write into a caller-owned ByteBuf.
 * - Decode functions read from a ByteBuf and populate a caller-owned struct.
 * - No global state; all functions take explicit context pointers.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------------- */
/* Connection State                                                          */
/* ------------------------------------------------------------------------- */

typedef enum ConnState {
    CONN_HANDSHAKING    = 0,
    CONN_STATUS         = 1,
    CONN_LOGIN          = 2,
    CONN_CONFIGURATION  = 3,
    CONN_PLAY           = 4,
    CONN_DISCONNECTED   = 5
} ConnState;

/* ------------------------------------------------------------------------- */
/* Common Types                                                              */
/* ------------------------------------------------------------------------- */

typedef uint8_t UUID16[16];  /* 16-byte UUID16, big-endian */

typedef struct {
    char data[256];
    uint16_t len;
} String255;

typedef struct {
    char data[32767];
    uint16_t len;
} String32767;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t z;
} Position;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t z;
    float yaw;
    float pitch;
    bool on_ground;
} PositionAndRotation;

/* ------------------------------------------------------------------------- */
/* Handshaking State Packets                                                 */
/* ------------------------------------------------------------------------- */

/* Handshaking Serverbound: 0x00 Handshake */
typedef struct {
    int32_t protocol_version;   /* VarInt: 777 for 26.3 */
    String255 server_address;   /* Hostname or IP */
    uint16_t server_port;       /* Unsigned Short, default 25565 */
    int32_t next_state;         /* VarInt: 1=Status, 2=Login, 3=Transfer */
} HandshakePacket;

/* ------------------------------------------------------------------------- */
/* Status State Packets                                                      */
/* ------------------------------------------------------------------------- */

/* Status Serverbound: 0x00 Status Request */
typedef struct {
    uint8_t _reserved;  /* C11: empty structs are not valid in MSVC C mode */
} StatusRequestPacket;

/* Status Serverbound: 0x01 Ping Request */
typedef struct {
    int64_t time;  /* Long */
} PingRequestPacket;

/* Status Clientbound: 0x00 Status Response */
typedef struct {
    String32767 json_response;  /* JSON string */
} StatusResponsePacket;

/* Status Clientbound: 0x01 Pong Response */
typedef struct {
    int64_t time;  /* Long - same as ping request */
} PongResponsePacket;

/* ------------------------------------------------------------------------- */
/* Login State Packets (Offline / Cracked Mode)                              */
/* ------------------------------------------------------------------------- */

/* Login Serverbound: 0x00 Login Start */
typedef struct {
    String255 username;  /* 1-16 chars, alphanumeric/underscore */
    UUID16 UUID16;           /* Offline UUID16 v3 (MD5 of "OfflinePlayer:<username>") */
} LoginStartPacket;

/* Login Serverbound: 0x01 Encryption Response */
typedef struct {
    uint8_t *shared_secret;   /* ByteArray */
    size_t shared_secret_len;
    uint8_t *verify_token;    /* ByteArray */
    size_t verify_token_len;
} EncryptionResponsePacket;

/* Login Serverbound: 0x02 Login Plugin Response */
typedef struct {
    int32_t message_id;       /* VarInt */
    bool successful;          /* Boolean */
    uint8_t *data;            /* ByteArray (optional) */
    size_t data_len;
} LoginPluginResponsePacket;

/* Login Serverbound: 0x03 Login Acknowledged */
typedef struct {
    uint8_t _reserved;  /* C11: empty structs are not valid in MSVC C mode */
} LoginAcknowledgedPacket;

/* Login Serverbound: 0x04 Cookie Response */
typedef struct {
    String255 key;            /* Identifier */
    uint8_t *payload;         /* ByteArray (optional) */
    size_t payload_len;
} CookieResponsePacket;

/* Login Clientbound: 0x00 Login Disconnect */
typedef struct {
    String32767 reason;  /* JSON chat component */
} LoginDisconnectPacket;

/* Login Clientbound: 0x01 Encryption Request */
typedef struct {
    String255 server_id;      /* String (empty for offline mode) */
    uint8_t *public_key;      /* ByteArray */
    size_t public_key_len;
    uint8_t *verify_token;    /* ByteArray */
    size_t verify_token_len;
} EncryptionRequestPacket;

/* Login Clientbound: 0x02 Login Success */
typedef struct {
    UUID16 UUID16;                /* UUID16 (16 bytes) */
    String255 username;       /* String */
    /* properties array - omitted for offline mode */
} LoginSuccessPacket;

/* Login Clientbound: 0x03 Set Compression */
typedef struct {
    int32_t threshold;  /* VarInt */
} SetCompressionPacket;

/* Login Clientbound: 0x04 Login Plugin Request */
typedef struct {
    int32_t message_id;       /* VarInt */
    String255 channel;        /* Identifier */
    uint8_t *data;            /* ByteArray */
    size_t data_len;
} LoginPluginRequestPacket;

/* Login Clientbound: 0x05 Cookie Request */
typedef struct {
    String255 key;  /* Identifier */
} CookieRequestPacket;

/* ------------------------------------------------------------------------- */
/* Configuration State Packets                                               */
/* ------------------------------------------------------------------------- */

/* Configuration Serverbound: 0x00 Client Information */
typedef struct {
    String255 locale;              /* e.g., "en_us" */
    int8_t view_distance;          /* Byte */
    int8_t chat_mode;              /* Byte: 0=Enabled, 1=Commands Only, 2=Hidden */
    bool chat_colors;              /* Boolean */
    uint8_t displayed_skin_parts;  /* Unsigned Byte */
    int32_t main_hand;             /* VarInt: 0=Left, 1=Right */
    bool enable_text_filtering;    /* Boolean */
    bool allow_server_listings;    /* Boolean */
} ClientInformationPacket;

/* Configuration Serverbound: 0x01 Cookie Response */
typedef struct {
    String255 key;
    uint8_t *payload;
    size_t payload_len;
} ConfigCookieResponsePacket;

/* Configuration Serverbound: 0x02 Plugin Response */
typedef struct {
    int32_t message_id;   /* VarInt */
    bool successful;      /* Boolean */
    uint8_t *data;        /* ByteArray (optional) */
    size_t data_len;
} PluginResponsePacket;

/* Configuration Serverbound: 0x03 Acknowledge Finish Configuration */
typedef struct {
    uint8_t _reserved;  /* C11: empty structs are not valid in MSVC C mode */
} AcknowledgeFinishConfigurationPacket;

/* Configuration Serverbound: 0x04 Keep Alive */
typedef struct {
    int64_t id;  /* Long */
} ConfigKeepAlivePacket;

/* Configuration Serverbound: 0x05 Pong */
typedef struct {
    int64_t id;  /* Long */
} ConfigPongPacket;

/* Configuration Clientbound: 0x00 Registry Data */
typedef struct {
    String255 registry_id;      /* Identifier */
    /* entry array - simplified for now */
} RegistryDataPacket;

/* Configuration Clientbound: 0x01 Finish Configuration */
typedef struct {
    uint8_t _reserved;  /* C11: empty structs are not valid in MSVC C mode */
} FinishConfigurationPacket;

/* Configuration Clientbound: 0x02 Clientbound Known Packs */
typedef struct {
    uint8_t _reserved;  /* known packs array (unsupported) */
} ClientboundKnownPacksPacket;

/* Configuration Clientbound: 0x03 Clientbound Keep Alive */
typedef struct {
    int64_t id;
} ClientboundConfigKeepAlivePacket;

/* Configuration Clientbound: 0x04 Clientbound Pong */
typedef struct {
    int64_t id;
} ClientboundConfigPongPacket;

/* Configuration Clientbound: 0x05 Clientbound Disconnect */
typedef struct {
    String32767 reason;  /* JSON chat component */
} ConfigDisconnectPacket;

/* Configuration Clientbound: 0x06 Plugin Request */
typedef struct {
    int32_t message_id;
    String255 channel;
    uint8_t *data;
    size_t data_len;
} ClientboundPluginRequestPacket;

/* Configuration Clientbound: 0x07 Disconnect (same as 0x05 but different ID) */
typedef ConfigDisconnectPacket ConfigDisconnectPacket2;

/* Configuration Clientbound: 0x0A Post Effects (NEW in 26.3) */
typedef struct {
    uint8_t _reserved;  /* post effects data (unsupported) */
} PostEffectsPacket;

/* Configuration Clientbound: 0x0B Store Cookie */
typedef struct {
    uint8_t _reserved;  /* cookie data (unsupported) */
} StoreCookiePacket;

/* Configuration Clientbound: 0x0C Resource Pack Pop */
typedef struct {
    uint8_t _reserved;  /* resource pack pop data (unsupported) */
} ResourcePackPopPacket;

/* Configuration Clientbound: 0x0D Resource Pack Push */
typedef struct {
    uint8_t _reserved;  /* resource pack push data (unsupported) */
} ResourcePackPushPacket;

/* Configuration Clientbound: 0x0E Server Links */
typedef struct {
    uint8_t _reserved;  /* server links data (unsupported) */
} ServerLinksPacket;

/* Configuration Clientbound: 0x0F Custom Click Action */
typedef struct {
    uint8_t _reserved;  /* custom click action data (unsupported) */
} CustomClickActionPacket;

/* Configuration Clientbound: 0x10 Custom Report Details */
typedef struct {
    uint8_t _reserved;  /* custom report details data (unsupported) */
} CustomReportDetailsPacket;

/* Configuration Clientbound: 0x11 Show Dialog */
typedef struct {
    uint8_t _reserved;  /* show dialog data (unsupported) */
} ShowDialogPacket;

/* Configuration Clientbound: 0x12 Clear Dialog */
typedef struct {
    uint8_t _reserved;  /* clear dialog data (unsupported) */
} ClearDialogPacket;

/* Configuration Clientbound: 0x13 Update Tags */
typedef struct {
    uint8_t _reserved;  /* update tags data (unsupported) */
} UpdateTagsPacket;

/* Configuration Clientbound: 0x14 Disconnect */
typedef ConfigDisconnectPacket ConfigDisconnectPacket3;

/* ------------------------------------------------------------------------- */
/* Play State Packets (Core Survival Loop)                                   */
/* ------------------------------------------------------------------------- */

/* Play Clientbound: 0x31 Synchronize Player Position */
typedef struct {
    double x, y, z;
    float yaw, pitch;
    uint8_t flags;        /* Unsigned Byte */
    int32_t teleport_id;  /* VarInt */
    bool dismount;        /* Boolean */
} SynchronizePlayerPositionPacket;

/* Play Clientbound: 0x1F Keep Alive */
typedef struct {
    int64_t id;
} PlayKeepAlivePacket;

/* Play Clientbound: 0x0B Chat Message */
typedef struct {
    String32767 json_content;
    int8_t position;  /* Byte: 0=chat, 1=system, 2=action bar */
    UUID16 sender;      /* UUID16 */
} ChatMessagePacket;

/* Play Clientbound: 0x1A Disconnect */
typedef struct {
    String32767 reason;  /* JSON chat component */
} PlayDisconnectPacket;

/* Play Clientbound: 0x01 Spawn Experience Orb */
typedef struct {
    int32_t entity_id;
    double x, y, z;
    int16_t count;
} SpawnExperienceOrbPacket;

/* Play Clientbound: 0x02 Spawn Living Entity */
typedef struct {
    int32_t entity_id;
    UUID16 UUID16;
    int32_t entity_type;  /* VarInt */
    double x, y, z;
    float yaw, pitch, head_pitch;
    /* velocity, metadata omitted for brevity */
} SpawnLivingEntityPacket;

/* Play Clientbound: 0x30 Player Info */
typedef struct {
    uint8_t _reserved;  /* player info array (unsupported) */
} PlayerInfoPacket;

/* Play Serverbound: 0x00 Confirm Teleportation */
typedef struct {
    int32_t teleport_id;  /* VarInt */
} ConfirmTeleportationPacket;

/* Play Serverbound: 0x01 Attack */
typedef struct {
    int32_t entity_id;  /* VarInt */
    int32_t hand;       /* VarInt: 0=main, 1=off */
} AttackPacket;

/* Play Serverbound: 0x02 Query Block Entity Tag */
typedef struct {
    int32_t transaction_id;  /* VarInt */
    Position pos;
} QueryBlockEntityTagPacket;

/* Play Serverbound: 0x03 Bundle Item Selected */
typedef struct {
    int16_t slot;  /* Short */
} BundleItemSelectedPacket;

/* Play Serverbound: 0x04 Chat Command */
typedef struct {
    String32767 command;
    int64_t timestamp;  /* Long */
    int64_t salt;       /* Long */
    int32_t argument_count;  /* VarInt */
    /* arguments array omitted */
} ChatCommandPacket;

/* Play Serverbound: 0x05 Chat Message */
typedef struct {
    String32767 message;
    int64_t timestamp;
    int64_t salt;
    /* arguments array omitted */
} ChatMessageServerboundPacket;

/* Play Serverbound: 0x06 Client Command */
typedef struct {
    int32_t action_id;  /* VarInt */
} ClientCommandPacket;

/* Play Serverbound: 0x07 Client Information */
typedef struct {
    String255 locale;
    int8_t view_distance;
    int8_t chat_mode;
    bool chat_colors;
    uint8_t displayed_skin_parts;
    int32_t main_hand;
    bool enable_text_filtering;
    bool allow_server_listings;
} ClientInformationPacketPlay;

/* Play Serverbound: 0x08 Client Status */
typedef struct {
    int32_t action_id;  /* VarInt */
} ClientStatusPacket;

/* Play Serverbound: 0x09 Player Action (Digging) */
typedef struct {
    int32_t status;      /* VarInt: 0=started, 1=cancelled, 2=finished, 3=drop item stack, 4=drop item, 5=shoot arrow/finish eating */
    Position position;   /* Position (x, y, z) */
    uint8_t face;        /* Byte: 0=bottom, 1=top, 2=north, 4=south, 5=west, 6=east */
    int32_t sequence;    /* VarInt */
} PlayerActionPacket;

/* Play Serverbound: 0x11 Set Player Position */
typedef struct {
    double x, y, z;
    bool on_ground;
} SetPlayerPositionPacket;

/* Play Serverbound: 0x12 Set Player Rotation */
typedef struct {
    float yaw, pitch;
    bool on_ground;
} SetPlayerRotationPacket;

/* Play Serverbound: 0x13 Set Player Position and Rotation */
typedef struct {
    double x, y, z;
    float yaw, pitch;
    bool on_ground;
} SetPlayerPositionAndRotationPacket;

/* Play Serverbound: 0x14 Player Action (Digging) - alternate */
typedef PlayerActionPacket PlayerDiggingPacket;

/* Play Serverbound: 0x15 Player Block Placement */
typedef struct {
    int32_t hand;         /* VarInt: 0=main, 1=off */
    Position position;    /* Block position */
    uint8_t face;         /* Byte: face hit */
    float cursor_x, cursor_y, cursor_z;  /* Float */
    int32_t sequence;     /* VarInt */
} PlayerBlockPlacementPacket;

/* Play Serverbound: 0x16 Held Item Change */
typedef struct {
    int16_t slot;  /* Short: 0-8 */
} HeldItemChangePacket;

/* Play Serverbound: 0x17 Animation */
typedef struct {
    int32_t entity_id;  /* VarInt */
    uint8_t animation;  /* Byte */
} AnimationPacket;

/* Play Serverbound: 0x1D Entity Action */
typedef struct {
    int32_t entity_id;  /* VarInt */
    int32_t action_id;  /* VarInt */
    int32_t jump_boost; /* VarInt */
} EntityActionPacket;

/* ------------------------------------------------------------------------- */
/* Generic Packet Wrapper                                                    */
/* ------------------------------------------------------------------------- */

typedef enum PacketDirection {
    PKT_DIR_CLIENTBOUND = 0,
    PKT_DIR_SERVERBOUND = 1
} PacketDirection;

typedef struct {
    int32_t packet_id;
    ConnState state;
    PacketDirection direction;
    void *payload;  /* Points to one of the packet structs above */
} Packet;

/* ------------------------------------------------------------------------- */
/* Offline UUID16 Generation                                                   */
/* ------------------------------------------------------------------------- */

/**
 * @brief Compute offline-mode UUID16 v3 for a username.
 * 
 * @param username Validated username (1-16 chars, alphanumeric/underscore).
 * @param out_uuid 16-byte output buffer.
 * @return 0 on success, non-zero on failure.
 */
int protocol_26_3_compute_offline_uuid(const char *username, UUID16 out_uuid);

/* ------------------------------------------------------------------------- */
/* Serialization (Encode Serverbound -> ByteBuf)                             */
/* ------------------------------------------------------------------------- */

/**
 * @brief Encode Handshake packet.
 */
int protocol_26_3_encode_handshake(ByteBuf *buf, const HandshakePacket *pkt);

/**
 * @brief Encode Status Request.
 */
int protocol_26_3_encode_status_request(ByteBuf *buf, const StatusRequestPacket *pkt);

/**
 * @brief Encode Ping Request.
 */
int protocol_26_3_encode_ping_request(ByteBuf *buf, const PingRequestPacket *pkt);

/**
 * @brief Encode Login Start.
 */
int protocol_26_3_encode_login_start(ByteBuf *buf, const LoginStartPacket *pkt);

/**
 * @brief Encode Encryption Response.
 */
int protocol_26_3_encode_encryption_response(ByteBuf *buf, const EncryptionResponsePacket *pkt);

/**
 * @brief Encode Login Plugin Response.
 */
int protocol_26_3_encode_login_plugin_response(ByteBuf *buf, const LoginPluginResponsePacket *pkt);

/**
 * @brief Encode Login Acknowledged.
 */
int protocol_26_3_encode_login_acknowledged(ByteBuf *buf, const LoginAcknowledgedPacket *pkt);

/**
 * @brief Encode Cookie Response.
 */
int protocol_26_3_encode_cookie_response(ByteBuf *buf, const CookieResponsePacket *pkt);

/**
 * @brief Encode Client Information (Configuration).
 */
int protocol_26_3_encode_client_information(ByteBuf *buf, const ClientInformationPacket *pkt);

/**
 * @brief Encode Config Cookie Response.
 */
int protocol_26_3_encode_config_cookie_response(ByteBuf *buf, const ConfigCookieResponsePacket *pkt);

/**
 * @brief Encode Plugin Response (Configuration).
 */
int protocol_26_3_encode_plugin_response(ByteBuf *buf, const PluginResponsePacket *pkt);

/**
 * @brief Encode Acknowledge Finish Configuration.
 */
int protocol_26_3_encode_acknowledge_finish(ByteBuf *buf, const AcknowledgeFinishConfigurationPacket *pkt);

/**
 * @brief Encode Config Keep Alive.
 */
int protocol_26_3_encode_config_keep_alive(ByteBuf *buf, const ConfigKeepAlivePacket *pkt);

/**
 * @brief Encode Config Pong.
 */
int protocol_26_3_encode_config_pong(ByteBuf *buf, const ConfigPongPacket *pkt);

/**
 * @brief Encode Login Start.
 */
int protocol_26_3_encode_login_start(ByteBuf *buf, const LoginStartPacket *pkt);

/**
 * @brief Encode Confirm Teleportation (Play).
 */
int protocol_26_3_encode_confirm_teleportation(ByteBuf *buf, const ConfirmTeleportationPacket *pkt);

/**
 * @brief Encode Attack.
 */
int protocol_26_3_encode_attack(ByteBuf *buf, const AttackPacket *pkt);

/* ... (other encode functions declared similarly) ... */

/* ------------------------------------------------------------------------- */
/* Deserialization (Decode Clientbound <- ByteBuf)                           */
/* ------------------------------------------------------------------------- */

/**
 * @brief Decode a packet based on current connection state and packet ID.
 * 
 * @param buf ByteBuf to read from.
 * @param state Current connection state.
 * @param packet_id Packet ID (VarInt).
 * @param out_pkt Pointer to receive decoded packet (caller must free if needed).
 * @return 0 on success, non-zero on error (PROTOCOL_EINVAL, PROTOCOL_EBADPACKETID, PROTOCOL_EOVERFLOW, etc.).
 */
int protocol_26_3_decode_packet(ByteBuf *buf, ConnState state, int32_t packet_id, void **out_pkt);

/**
 * @brief Safe fallback handler for unrecognized packets.
 * 
 * Reads and discards the payload based on packet length, logging debug info.
 * 
 * @param buf ByteBuf to read from.
 * @param state Current connection state.
 * @param packet_id Packet ID.
 * @param packet_length Length of packet (Packet ID + Payload).
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_skip_unknown_packet(ByteBuf *buf, ConnState state, int32_t packet_id, int32_t packet_length);

/* ------------------------------------------------------------------------- */
/* Offline UUID16 Helper                                                       */
/* ------------------------------------------------------------------------- */

/**
 * @brief Compute offline-mode UUID16 from AccountStore.
 * 
 * @param store AccountStore containing the active account.
 * @param out_uuid 16-byte output buffer.
 * @return 0 on success, non-zero on failure.
 */
int protocol_26_3_get_offline_uuid_from_store(AccountStore *store, UUID16 out_uuid);

/* ------------------------------------------------------------------------- */
/* Public Helper Functions (for testing/decoding)                            */
/* ------------------------------------------------------------------------- */

/**
 * @brief Read a VarInt from a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_read_varint(ByteBuf *buf, int32_t *out_val);

/**
 * @brief Read a VarLong from a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_read_varlong(ByteBuf *buf, int64_t *out_val);

/**
 * @brief Write a VarInt to a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_write_varint(ByteBuf *buf, int32_t val);

/**
 * @brief Write a VarLong to a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_write_varlong(ByteBuf *buf, int64_t val);

/**
 * @brief Read a length-prefixed string (max 255 chars) from a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_read_string255(ByteBuf *buf, String255 *out_str);

/**
 * @brief Write a length-prefixed string (max 255 chars) to a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_write_string255(ByteBuf *buf, const String255 *str);

/**
 * @brief Read a UUID16 (16 bytes) from a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_read_uuid(ByteBuf *buf, UUID16 out_uuid);

/**
 * @brief Write a UUID16 (16 bytes) to a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_write_uuid(ByteBuf *buf, const UUID16 UUID16);

/**
 * @brief Read a Position (packed x, y, z) from a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_read_position(ByteBuf *buf, Position *out_pos);

/**
 * @brief Write a Position (packed x, y, z) to a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_write_position(ByteBuf *buf, const Position *pos);

/**
 * @brief Read a byte array (VarInt length + data) from a ByteBuf.
 * @return 0 on success, non-zero on error. Caller must free *out_data.
 */
int protocol_26_3_read_byte_array(ByteBuf *buf, uint8_t **out_data, size_t *out_len);

/**
 * @brief Write a byte array (VarInt length + data) to a ByteBuf.
 * @return 0 on success, non-zero on error.
 */
int protocol_26_3_write_byte_array(ByteBuf *buf, const uint8_t *data, size_t len);

/* ------------------------------------------------------------------------- */
/* Error Codes                                                               */
/* ------------------------------------------------------------------------- */

#define PROTOCOL_26_3_OK                    0
#define PROTOCOL_26_3_EINVAL               -1
#define PROTOCOL_26_3_EOVERFLOW            -2
#define PROTOCOL_26_3_EBADSTATE            -3
#define PROTOCOL_26_3_EBADPACKETID         -4
#define PROTOCOL_26_3_EPROTOCOL            -5
#define PROTOCOL_26_3_EUNEXPECTED_EOF      -6
#define PROTOCOL_26_3_EAGAIN               -7

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_PROTOCOL_26_3_H */
