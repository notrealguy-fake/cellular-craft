with open('C:/Users/Lenovo/Documents/C-MC (Cellular Craft)/src/protocol.c', 'r', encoding='utf-8') as f:
    content = f.read()

# Find the exact function
idx = content.find('int protocol_write_player_digging(ProtocolContext* ctx, int32_t status, int32_t x, int32_t y, int32_t z, int8_t face, int32_t sequence)\n{\n    if (!ctx) return PROTOCOL_EINVAL;\n    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;\n\n    struct { int32_t status; int32_t x, y, z; int8_t face; int32_t sequence; } args = { status, x, y, z, face, sequence };\n\n    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_DIGGING,\n                                        protocol_write_player_digging_cb, &args);\n}')

if idx >= 0:
    new_func = """int protocol_write_player_digging(ProtocolContext* ctx, int32_t status, int32_t x, int32_t y, int32_t z, int8_t face)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    int32_t sequence = ctx->packet_sequence++;

    struct { int32_t status; int32_t x, y, z; int8_t face; int32_t sequence; } args = { status, x, y, z, face, sequence };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_DIGGING,
                                        protocol_write_player_digging_cb, &args);
}"""

    content = content[:idx] + new_func + content[idx+512:]  # 512 should be enough
    with open('C:/Users/Lenovo/Documents/C-MC (Cellular Craft)/src/protocol.c', 'w', encoding='utf-8') as f:
        f.write(content)
    print('Replaced successfully at index', idx)
else:
    print('Pattern not found')