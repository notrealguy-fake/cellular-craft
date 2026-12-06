with open('C:/Users/Lenovo/Documents/C-MC (Cellular Craft)/src/protocol.c', 'r', encoding='utf-8') as f:
    content = f.read()

old = '''int protocol_write_player_digging(ProtocolContext* ctx, int32_t status, int32_t x, int32_t y, int32_t z, int8_t face, int32_t sequence)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    struct { int32_t status; int32_t x, y, z; int8_t face; int32_t sequence; } args = { status, x, y, z, face, sequence };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_DIGGING,
                                        protocol_write_player_digging_cb, &args);
}'''

new = '''int protocol_write_player_digging(ProtocolContext* ctx, int32_t status, int32_t x, int32_t y, int32_t z, int8_t face)
{
    if (!ctx) return PROTOCOL_EINVAL;
    if (ctx->state != PROTOCOL_STATE_PLAY) return PROTOCOL_EBADSTATE;

    int32_t sequence = ctx->packet_sequence++;

    struct { int32_t status; int32_t x, y, z; int8_t face; int32_t sequence; } args = { status, x, y, z, face, sequence };

    return protocol_write_packet_with(ctx, PKT_PLAY_PLAYER_DIGGING,
                                        protocol_write_player_digging_cb, &args);
}'''

if old in content:
    content = content.replace(old, new)
    with open('C:/Users/Lenovo/Documents/C-MC (Cellular Craft)/src/protocol.c', 'w', encoding='utf-8') as f:
        f.write(content)
    print('Replaced successfully')
else:
    print('Pattern not found')
    idx = content.find('int protocol_write_player_digging')
    if idx >= 0:
        print('Found at:', idx)
        print(repr(content[idx:idx+300]))