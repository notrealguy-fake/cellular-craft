#include "protocol.h"
#include "net_socket.h"
#include "bytebuf.h"
#include "account.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
    #include <windows.h>
    static int64_t get_time_ms(void)
    {
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        uint64_t tt = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
        tt /= 10000;
        tt -= 11644473600000ULL;
        return (int64_t)tt;
    }
#else
    static int64_t get_time_ms(void)
    {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    }
#endif

/* Print JSON with basic formatting */
static void print_json_formatted(const char* json)
{
    int indent = 0;
    bool in_string = false;
    bool escape_next = false;

    for (const char* p = json; *p; p++) {
        char c = *p;

        if (escape_next) {
            putchar(c);
            escape_next = false;
            continue;
        }

        if (c == '\\' && in_string) {
            putchar(c);
            escape_next = true;
            continue;
        }

        if (c == '"' && !escape_next) {
            in_string = !in_string;
            putchar(c);
            continue;
        }

        if (!in_string) {
            if (c == '{' || c == '[') {
                putchar(c);
                putchar('\n');
                indent += 2;
                for (int i = 0; i < indent; i++) putchar(' ');
            }
            else if (c == '}' || c == ']') {
                putchar('\n');
                indent -= 2;
                for (int i = 0; i < indent; i++) putchar(' ');
                putchar(c);
            }
            else if (c == ',') {
                putchar(c);
                putchar('\n');
                for (int i = 0; i < indent; i++) putchar(' ');
            }
            else if (c == ':') {
                putchar(c);
                putchar(' ');
            }
            else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
                putchar(c);
            }
        }
        else {
            putchar(c);
        }
    }
    putchar('\n');
}

/* Print UUID in standard format */
static void print_uuid(const ByteBufUUID* uuid)
{
    char uuid_str[37];
    bytebuf_format_uuid(uuid, uuid_str);
    printf("%s", uuid_str);
}

int main(int argc, char** argv)
{
    /* Default server */
    const char* host = "localhost";
    uint16_t port = 25565;
    int32_t protocol_version = 765;  /* 1.20.4 */
    const char* username = NULL;
    const char* account_store_path = "accounts.db";

    /* Parse arguments */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            host = argv[++i];
        }
        else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            port = (uint16_t)atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--protocol") == 0 && i + 1 < argc) {
            protocol_version = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--username") == 0 && i + 1 < argc) {
            username = argv[++i];
        }
        else if (strcmp(argv[i], "--account-store") == 0 && i + 1 < argc) {
            account_store_path = argv[++i];
        }
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [options]\n", argv[0]);
            printf("Options:\n");
            printf("  --host <host>           Server hostname (default: localhost)\n");
            printf("  --port <port>           Server port (default: 25565)\n");
            printf("  --protocol <ver>        Protocol version (default: 765 = 1.20.4)\n");
            printf("  --username <name>       Username to login with (default: from account store)\n");
            printf("  --account-store <path>  Path to accounts database (default: accounts.db)\n");
            printf("  --help, -h              Show this help\n");
            return EXIT_SUCCESS;
        }
        else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
    }

    printf("=== Minecraft Login Test ===\n");
    printf("Target: %s:%u (protocol %d)\n\n", host, port, protocol_version);

    /* Initialize socket subsystem */
    if (net_socket_init_subsystem() != 0) {
        fprintf(stderr, "Failed to initialize socket subsystem\n");
        return EXIT_FAILURE;
    }

    /* Load or create account store */
    AccountStore* account_store = NULL;
    AccountStoreConfig store_config = { .max_accounts = 32 };
    int result = account_store_create(&store_config, &account_store);
    if (result != 0) {
        fprintf(stderr, "Failed to create account store\n");
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    /* Load existing accounts */
    account_store_load(account_store, account_store_path);

    Account active_account;
    bool has_active = false;

    /* Determine which account to use */
    if (username) {
        /* Use specified username */
        result = account_store_find(account_store, username, &active_account);
        if (result != 0) {
            /* Account doesn't exist, create it */
            printf("Account '%s' not found, creating new offline account...\n", username);
            result = account_store_add(account_store, username, &active_account);
            if (result != 0) {
                fprintf(stderr, "Failed to create account\n");
                account_store_destroy(account_store);
                net_socket_cleanup_subsystem();
                return EXIT_FAILURE;
            }
        } else {
            account_store_set_active(account_store, username);
        }
        has_active = true;
    } else {
        /* Use active account from store */
        result = account_store_get_active(account_store, &active_account);
        if (result == 0) {
            has_active = true;
        }
    }

    if (!has_active) {
        /* No active account, create default "Player" */
        printf("No active account found, creating default 'Player'...\n");
        result = account_store_add(account_store, "Player", &active_account);
        if (result != 0) {
            fprintf(stderr, "Failed to create default account\n");
            account_store_destroy(account_store);
            net_socket_cleanup_subsystem();
            return EXIT_FAILURE;
        }
        has_active = true;
    }

    printf("Active account: %s (UUID: ", active_account.username);
    print_uuid(&active_account.uuid);
    printf(")\n");

    /* Save account store */
    account_store_save(account_store, account_store_path);

    /* Create socket */
    NetSocket* socket = NULL;
    NetSocketConfig sock_config = NET_SOCKET_DEFAULT_CONFIG;
    sock_config.connect_timeout_ms = 10000;
    sock_config.send_timeout_ms = 10000;
    sock_config.recv_timeout_ms = 10000;

    if (net_socket_create(&sock_config, &socket) != 0) {
        fprintf(stderr, "Failed to create socket: %s\n", net_socket_get_error_string(socket));
        account_store_destroy(account_store);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    /* Connect to server */
    printf("Connecting to %s:%u... ", host, port);
    fflush(stdout);

    int connect_result = net_socket_connect(socket, host, port);
    if (connect_result != NET_SOCKET_OK) {
        fprintf(stderr, "FAILED\n");
        fprintf(stderr, "Connection error: %s\n", net_socket_get_error_string(socket));
        net_socket_destroy(socket);
        account_store_destroy(account_store);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK\n");

    /* Create protocol context */
    ProtocolContext* proto = NULL;
    ProtocolConfig proto_config = PROTOCOL_DEFAULT_CONFIG;
    proto_config.strict_protocol = true;

    if (protocol_create(socket, &proto_config, &proto) != 0) {
        fprintf(stderr, "Failed to create protocol context\n");
        net_socket_destroy(socket);
        account_store_destroy(account_store);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }

    /* Step 1: Send Handshake (next_state = 2 for LOGIN) */
    printf("Sending Handshake (protocol=%d, next_state=LOGIN)... ", protocol_version);
    fflush(stdout);

    result = protocol_write_handshake(proto, protocol_version, host, port, 2);
    if (result != 0) {
        fprintf(stderr, "FAILED (error %d)\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        account_store_destroy(account_store);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK\n");

    /* Step 2: Transition to LOGIN state */
    protocol_set_state(proto, PROTOCOL_STATE_LOGIN);

    /* Step 3: Send Login Start with username and offline UUID */
    printf("Sending Login Start (username=%s)... ", active_account.username);
    fflush(stdout);

    ByteBufUUID uuid;
    uuid.msb = 0;  /* Will be filled from account UUID string */
    uuid.lsb = 0;
    bytebuf_parse_uuid(active_account.uuid, &uuid);

    result = protocol_write_login_start(proto, active_account.username, &uuid);
    if (result != 0) {
        fprintf(stderr, "FAILED (error %d)\n", result);
        protocol_destroy(proto);
        net_socket_destroy(socket);
        account_store_destroy(account_store);
        net_socket_cleanup_subsystem();
        return EXIT_FAILURE;
    }
    printf("OK\n");

    /* Step 4: Read packets until Login Success or Disconnect */
    printf("\nWaiting for login response...\n");

    bool login_complete = false;
    bool compression_enabled = false;

    while (!login_complete) {
        PacketHeader header;
        ByteBuf* payload = NULL;

        result = protocol_read_packet(proto, &header, &payload);
        if (result != 0) {
            if (result == NET_SOCKET_EOF || result == PROTOCOL_EUNEXPECTED_EOF) {
                fprintf(stderr, "Server disconnected\n");
            } else {
                fprintf(stderr, "Read error: %d\n", result);
            }
            if (payload) bytebuf_destroy(payload);
            break;
        }

        printf("Received packet: 0x%02X (%s) in state %s\n",
               header.packet_id,
               protocol_packet_id_name(header.state, header.direction, header.packet_id),
               protocol_state_name(header.state));

        if (header.packet_id == PKT_LOGIN_SET_COMPRESSION) {
            int32_t threshold = 0;
            result = protocol_parse_set_compression(proto, payload, &threshold);
            bytebuf_destroy(payload);
            if (result != 0) {
                fprintf(stderr, "Failed to parse Set Compression\n");
                break;
            }
            printf("  Set Compression: threshold=%d\n", threshold);
            if (threshold >= 0) {
                protocol_set_compression(proto, true, threshold);
                compression_enabled = true;
                printf("  Compression enabled\n");
            } else {
                protocol_set_compression(proto, false, 0);
                printf("  Compression disabled\n");
            }
        }
        else if (header.packet_id == PKT_LOGIN_SUCCESS) {
            ByteBufUUID login_uuid = {0};
            char login_username[17] = {0};
            result = protocol_parse_login_success(proto, payload, &login_uuid, login_username);
            bytebuf_destroy(payload);
            if (result != 0) {
                fprintf(stderr, "Failed to parse Login Success\n");
                break;
            }
            printf("  Login Success!\n");
            printf("    UUID: ");
            print_uuid(&login_uuid);
            printf("\n");
            printf("    Username: %s\n", login_username);

            /* Verify UUID matches */
            if (login_uuid.msb == uuid.msb && login_uuid.lsb == uuid.lsb) {
                printf("  UUID verification: PASSED\n");
            } else {
                printf("  UUID verification: MISMATCH (server returned different UUID)\n");
            }

            login_complete = true;
        }
        else if (header.packet_id == PKT_LOGIN_DISCONNECT) {
            char reason[2048];
            result = protocol_parse_disconnect(proto, payload, reason, sizeof(reason), NULL);
            bytebuf_destroy(payload);
            if (result != 0) {
                fprintf(stderr, "Failed to parse Disconnect\n");
            } else {
                fprintf(stderr, "Disconnected: %s\n", reason);
            }
            break;
        }
        else if (header.packet_id == PKT_LOGIN_ENCRYPTION_REQUEST) {
            /* Offline mode servers shouldn't send this, but handle gracefully */
            char server_id[256];
            ByteBuf* public_key = NULL;
            ByteBuf* verify_token = NULL;
            result = protocol_parse_encryption_request(proto, payload, server_id, sizeof(server_id), &public_key, &verify_token);
            bytebuf_destroy(payload);
            if (public_key) bytebuf_destroy(public_key);
            if (verify_token) bytebuf_destroy(verify_token);

            if (result != 0) {
                fprintf(stderr, "Failed to parse Encryption Request\n");
            } else {
                fprintf(stderr, "Server requested encryption (online-mode=true?), server_id='%s'\n", server_id);
                fprintf(stderr, "Offline-mode login not supported by this server\n");
            }
            break;
        }
        else if (header.packet_id == PKT_LOGIN_PLUGIN_REQUEST) {
            /* Plugin request - ignore for now */
            bytebuf_destroy(payload);
            printf("  Plugin Request (ignored)\n");
        }
        else {
            printf("  Unknown packet in LOGIN state, ignoring\n");
            bytebuf_destroy(payload);
        }
    }

    if (login_complete) {
        printf("\n=== Login Successful! ===\n");

        /* Send Login Acknowledge (required for Configuration state in modern versions) */
        printf("Sending Login Acknowledge... ");
        fflush(stdout);
        result = protocol_write_login_acknowledge(proto);
        if (result != 0) {
            fprintf(stderr, "FAILED (error %d)\n", result);
        } else {
            printf("OK\n");
        }

        /* Transition to CONFIGURATION state */
        protocol_set_state(proto, PROTOCOL_STATE_CONFIGURATION);
        printf("State transitioned to CONFIGURATION\n");

        /* Handle Configuration state packets */
        printf("\nHandling Configuration state...\n");
        bool config_complete = false;

        while (!config_complete) {
            PacketHeader header;
            ByteBuf* payload = NULL;

            result = protocol_read_packet(proto, &header, &payload);
            if (result != 0) {
                if (result == NET_SOCKET_EOF || result == PROTOCOL_EUNEXPECTED_EOF) {
                    fprintf(stderr, "Server disconnected during Configuration\n");
                } else {
                    fprintf(stderr, "Read error: %d\n", result);
                }
                if (payload) bytebuf_destroy(payload);
                break;
            }

            printf("Received packet: 0x%02X (%s) in state %s\n",
                   header.packet_id,
                   protocol_packet_id_name(header.state, header.direction, header.packet_id),
                   protocol_state_name(header.state));

            if (header.packet_id == PKT_CONFIG_REGISTRY_DATA) {
                char registry_id[256] = {0};
                int32_t entry_count = 0;
                result = protocol_parse_registry_data(proto, payload, registry_id, sizeof(registry_id), &entry_count);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Registry Data\n");
                } else {
                    printf("  Registry Data: id='%s', entries=%d\n", registry_id, entry_count);
                }
            }
            else if (header.packet_id == PKT_CONFIG_PLUGIN_REQUEST) {
                int32_t message_id = 0;
                char channel[256] = {0};
                ByteBuf* data = NULL;
                result = protocol_parse_plugin_request(proto, payload, &message_id, channel, sizeof(channel), &data);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Plugin Request\n");
                } else {
                    printf("  Plugin Request: message_id=%d, channel='%s'\n", message_id, channel);
                    if (data) {
                        bytebuf_destroy(data);
                    }

                    /* Auto-respond to minecraft:brand plugin request */
                    if (strcmp(channel, "minecraft:brand") == 0) {
                        printf("  Responding to minecraft:brand...\n");
                        const char* brand = "Cellular Craft";
                        result = protocol_write_plugin_response(proto, message_id, true,
                                                                 (const uint8_t*)brand, strlen(brand));
                        if (result != 0) {
                            fprintf(stderr, "  Failed to send Plugin Response\n");
                        } else {
                            printf("  Sent Plugin Response: '%s'\n", brand);
                        }
                    }
                }
            }
            else if (header.packet_id == PKT_CONFIG_FINISH_CONFIGURATION) {
                result = protocol_parse_finish_configuration(proto, payload);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Finish Configuration\n");
                } else {
                    printf("  Finish Configuration received\n");
                }

                /* Send Client Information */
                printf("  Sending Client Information... ");
                fflush(stdout);
                result = protocol_write_client_information(proto, "en_us", 12, 0, true, 0xFF, 1, false, false);
                if (result != 0) {
                    fprintf(stderr, "FAILED (error %d)\n", result);
                } else {
                    printf("OK\n");
                }

                /* Send Acknowledge Finish Configuration */
                printf("  Sending Acknowledge Finish Configuration... ");
                fflush(stdout);
                result = protocol_write_acknowledge_finish_configuration(proto);
                if (result != 0) {
                    fprintf(stderr, "FAILED (error %d)\n", result);
                } else {
                    printf("OK\n");
                }

                config_complete = true;
            }
            else if (header.packet_id == PKT_CONFIG_KEEP_ALIVE) {
                int64_t keep_alive_id = 0;
                result = protocol_parse_config_keep_alive(proto, payload, &keep_alive_id);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Keep Alive\n");
                } else {
                    printf("  Keep Alive: id=%lld\n", (long long)keep_alive_id);
                    /* Echo back */
                    result = protocol_write_keep_alive(proto, keep_alive_id);
                    if (result != 0) {
                        fprintf(stderr, "  Failed to send Keep Alive response\n");
                    }
                }
            }
            else if (header.packet_id == PKT_CONFIG_DISCONNECT) {
                char reason[2048];
                result = protocol_parse_config_disconnect(proto, payload, reason, sizeof(reason), NULL);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Disconnect\n");
                } else {
                    fprintf(stderr, "Disconnected during Configuration: %s\n", reason);
                }
                break;
            }
            else {
                printf("  Unknown packet in CONFIGURATION state, ignoring\n");
                bytebuf_destroy(payload);
            }
        }

        if (config_complete) {
            /* Transition to PLAY state */
            protocol_set_state(proto, PROTOCOL_STATE_PLAY);
            printf("State transitioned to PLAY\n");
        }
    }

    /* Handle PLAY state */
    if (config_complete) {
        printf("\nHandling PLAY state...\n");
        bool play_running = true;
        int teleport_confirm_pending = -1;

        while (play_running) {
            PacketHeader header;
            ByteBuf* payload = NULL;

            result = protocol_read_packet(proto, &header, &payload);
            if (result != 0) {
                if (result == NET_SOCKET_EOF || result == PROTOCOL_EUNEXPECTED_EOF) {
                    fprintf(stderr, "Server disconnected during PLAY\n");
                } else {
                    fprintf(stderr, "Read error: %d\n", result);
                }
                if (payload) bytebuf_destroy(payload);
                break;
            }

            printf("Received packet: 0x%02X (%s) in state %s\n",
                   header.packet_id,
                   protocol_packet_id_name(header.state, header.direction, header.packet_id),
                   protocol_state_name(header.state));

            if (header.packet_id == PKT_PLAY_KEEP_ALIVE) {
                int64_t keep_alive_id = 0;
                result = protocol_parse_play_keep_alive(proto, payload, &keep_alive_id);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Keep Alive\n");
                } else {
                    printf("  Keep Alive: id=%lld\n", (long long)keep_alive_id);
                    /* Echo back */
                    result = protocol_write_play_keep_alive(proto, keep_alive_id);
                    if (result != 0) {
                        fprintf(stderr, "  Failed to send Keep Alive response\n");
                    }
                }
            }
            else if (header.packet_id == PKT_PLAY_PLAYER_POSITION) {
                int32_t teleport_id = 0;
                result = protocol_parse_synchronize_player_position(proto, payload, &teleport_id);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Synchronize Player Position\n");
                } else {
                    PlayerState* player = protocol_get_player_state(proto);
                    if (player) {
                        printf("  Synchronize Player Position:\n");
                        printf("    Position: (%.2f, %.2f, %.2f)\n", player->x, player->y, player->z);
                        printf("    Rotation: yaw=%.2f, pitch=%.2f\n", player->yaw, player->pitch);
                        printf("    On Ground: %s\n", player->on_ground ? "true" : "false");
                        printf("    Teleport ID: %d\n", teleport_id);
                    }

                    /* Send Teleport Confirm */
                    teleport_confirm_pending = teleport_id;
                    result = protocol_write_teleport_confirm(proto, teleport_id);
                    if (result != 0) {
                        fprintf(stderr, "  Failed to send Teleport Confirm\n");
                    } else {
                        printf("  Sent Teleport Confirm for ID %d\n", teleport_id);
                    }
                }
            }
            else if (header.packet_id == PKT_PLAY_SPAWN_PLAYER) {
                int32_t entity_id = 0;
                result = protocol_parse_spawn_player(proto, payload, &entity_id);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Spawn Player\n");
                } else {
                    PlayerState* player = protocol_get_player_state(proto);
                    if (player) {
                        printf("  Spawn Player:\n");
                        printf("    Entity ID: %d\n", entity_id);
                        printf("    Position: (%.2f, %.2f, %.2f)\n", player->x, player->y, player->z);
                        printf("    Rotation: yaw=%.2f, pitch=%.2f\n", player->yaw, player->pitch);
                    }
                }
            }
            else if (header.packet_id == PKT_PLAY_SET_HEALTH) {
                result = protocol_parse_set_health(proto, payload);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Set Health\n");
                } else {
                    PlayerState* player = protocol_get_player_state(proto);
                    if (player) {
                        printf("  Set Health: health=%.1f, food=%.1f, saturation=%.1f\n",
                               player->health, player->food, player->food_saturation);
                    }
                }
            }
            else if (header.packet_id == PKT_PLAY_RESPAWN) {
                result = protocol_parse_respawn(proto, payload);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Respawn\n");
                } else {
                    PlayerState* player = protocol_get_player_state(proto);
                    if (player) {
                        printf("  Respawn:\n");
                        printf("    Dimension: %d\n", player->dimension);
                        printf("    Game Mode: %d\n", player->game_mode);
                    }
                }
            }
            else if (header.packet_id == PKT_PLAY_CHAT_MESSAGE) {
                char message[1024];
                size_t msg_len = 0;
                result = bytebuf_read_string(payload, message, sizeof(message), &msg_len);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Chat Message\n");
                } else {
                    printf("  Chat Message: %s\n", message);
                }
            }
            else if (header.packet_id == PKT_PLAY_DISCONNECT) {
                char reason[2048];
                result = bytebuf_read_string(payload, reason, sizeof(reason), NULL);
                bytebuf_destroy(payload);
                if (result != 0) {
                    fprintf(stderr, "Failed to parse Disconnect\n");
                } else {
                    fprintf(stderr, "Disconnected during PLAY: %s\n", reason);
                }
                play_running = false;
                break;
            }
            else {
                printf("  Unknown packet in PLAY state, ignoring\n");
                bytebuf_destroy(payload);
            }

            /* For demo purposes, exit after a few seconds or after receiving position */
            static int packet_count = 0;
            packet_count++;
            if (packet_count >= 50) {
                printf("\nDemo limit reached (50 packets), exiting...\n");
                play_running = false;
            }
        }
    }

    /* Cleanup */
    protocol_destroy(proto);
    net_socket_destroy(socket);
    account_store_destroy(account_store);
    net_socket_cleanup_subsystem();

    if (login_complete && config_complete) {
        printf("\nDone - gameplay loop exited cleanly!\n");
        return EXIT_SUCCESS;
    } else {
        printf("\nLogin/Configuration failed\n");
        return EXIT_FAILURE;
    }
}