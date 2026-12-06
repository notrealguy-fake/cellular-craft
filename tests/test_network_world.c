#include "protocol.h"
#include "world.h"
#include "bytebuf.h"
#include "endian_portable.h"

#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Test Block Update packet parsing */
void test_block_update_packet(void)
{
    /* Create a Block Update packet: Position + Block ID */
    ByteBuf* buf = NULL;
    bytebuf_create(64, &buf);
    
    /* Position: x=100, y=64, z=200 */
    /* Position encoding: x (26 bits) | z << 12 | y << 38 */
    int64_t pos = ((int64_t)100 << 38) | ((int64_t)200 << 12) | (64 & 0xFFF);
    bytebuf_write_i64(buf, pos);
    
    /* Block ID: Stone (1) */
    bytebuf_write_varint(buf, BLOCK_STONE);
    
    /* Parse */
    int32_t x, y, z, block_id;
    int result = protocol_parse_block_update(NULL, buf, &x, &y, &z, &block_id);
    assert(result == 0);
    assert(x == 100);
    assert(y == 64);
    assert(z == 200);
    assert(block_id == BLOCK_STONE);
    
    bytebuf_destroy(buf);
    printf("test_block_update_packet passed\n");
}

/* Test Block Update with negative coordinates */
void test_block_update_negative(void)
{
    ByteBuf* buf = NULL;
    bytebuf_create(64, &buf);
    
    /* Position: x=-100, y=64, z=-200 */
    int64_t pos = ((int64_t)(-100) << 38) | ((int64_t)(-200) << 12) | (64 & 0xFFF);
    bytebuf_write_i64(buf, pos);
    
    bytebuf_write_varint(buf, BLOCK_DIRT);
    
    int32_t x, y, z, block_id;
    int result = protocol_parse_block_update(NULL, buf, &x, &y, &z, &block_id);
    assert(result == 0);
    assert(x == -100);
    assert(y == 64);
    assert(z == -200);
    assert(block_id == BLOCK_DIRT);
    
    bytebuf_destroy(buf);
    printf("test_block_update_negative passed\n");
}

/* Test Multi-Block Change packet parsing */
void test_multi_block_change_packet(void)
{
    ByteBuf* buf = NULL;
    bytebuf_create(256, &buf);
    
    /* Chunk X, Z */
    bytebuf_write_i32(buf, 5);
    bytebuf_write_i32(buf, -3);
    
    /* Record count: 3 */
    bytebuf_write_varint(buf, 3);
    
    /* Record 1: x=10, y=64, z=10, block=STONE */
    int64_t pos1 = ((int64_t)10 << 38) | ((int64_t)10 << 12) | (64 & 0xFFF);
    bytebuf_write_i64(buf, pos1);
    bytebuf_write_varint(buf, BLOCK_STONE);
    
    /* Record 2: x=11, y=65, z=11, block=DIRT */
    int64_t pos2 = ((int64_t)11 << 38) | ((int64_t)11 << 12) | (65 & 0xFFF);
    bytebuf_write_i64(buf, pos2);
    bytebuf_write_varint(buf, BLOCK_DIRT);
    
    /* Record 3: x=12, y=66, z=12, block=GRASS_BLOCK */
    int64_t pos3 = ((int64_t)12 << 38) | ((int64_t)12 << 12) | (66 & 0xFFF);
    bytebuf_write_i64(buf, pos3);
    bytebuf_write_varint(buf, BLOCK_GRASS_BLOCK);
    
    /* Parse */
    int32_t chunk_x, chunk_z;
    MultiBlockChangeRecord* records = NULL;
    int32_t record_count = 0;
    
    int result = protocol_parse_multi_block_change(NULL, buf, &chunk_x, &chunk_z, &records, &record_count);
    assert(result == 0);
    assert(chunk_x == 5);
    assert(chunk_z == -3);
    assert(record_count == 3);
    
    assert(records[0].x == 10 && records[0].y == 64 && records[0].z == 10 && records[0].block_id == BLOCK_STONE);
    assert(records[1].x == 11 && records[1].y == 65 && records[1].z == 11 && records[1].block_id == BLOCK_DIRT);
    assert(records[2].x == 12 && records[2].y == 66 && records[2].z == 12 && records[2].block_id == BLOCK_GRASS_BLOCK);
    
    free(records);
    bytebuf_destroy(buf);
    printf("test_multi_block_change_packet passed\n");
}

/* Test Chunk Data packet parsing (simplified - empty sections) */
void test_chunk_data_packet_empty(void)
{
    ByteBuf* buf = NULL;
    bytebuf_create(128, &buf);
    
    /* Chunk X, Z */
    bytebuf_write_i32(buf, 2);
    bytebuf_write_i32(buf, 3);
    
    /* Heightmaps length: 0 (no heightmaps) */
    bytebuf_write_varint(buf, 0);
    
    /* Section count: 1 */
    bytebuf_write_varint(buf, 1);
    
    /* Section 0: Y=0, non_air=false (empty section) */
    bytebuf_write_i8(buf, 0);
    bytebuf_write_u8(buf, 0);  /* non_air_blocks_present = false */
    
    /* Block entities: 0 */
    bytebuf_write_varint(buf, 0);
    
    /* Parse */
    ChunkDataPacket* packet = NULL;
    int result = protocol_parse_chunk_data(NULL, buf, &packet);
    assert(result == 0);
    assert(packet != NULL);
    assert(packet->chunk_x == 2);
    assert(packet->chunk_z == 3);
    assert(packet->section_count == 1);
    assert(packet->sections[0].y == 0);
    assert(packet->sections[0].non_air_blocks_present == false);
    
    chunk_data_packet_free(packet);
    bytebuf_destroy(buf);
    printf("test_chunk_data_packet_empty passed\n");
}

/* Test Chunk Data packet with palette */
void test_chunk_data_packet_palette(void)
{
    ByteBuf* buf = NULL;
    bytebuf_create(512, &buf);
    
    /* Chunk X, Z */
    bytebuf_write_i32(buf, 0);
    bytebuf_write_i32(buf, 0);
    
    /* Heightmaps: 0 */
    bytebuf_write_varint(buf, 0);
    
    /* Section count: 1 */
    bytebuf_write_varint(buf, 1);
    
    /* Section: Y=4 (overworld surface), non_air=true */
    bytebuf_write_i8(buf, 4);
    bytebuf_write_u8(buf, 1);  /* non_air_blocks_present */
    
    /* Bits per block: 4 */
    bytebuf_write_u8(buf, 4);
    
    /* Palette: 2 entries (AIR=0, STONE=1) */
    bytebuf_write_varint(buf, 2);
    bytebuf_write_varint(buf, 0);  /* AIR */
    bytebuf_write_varint(buf, 1);  /* STONE */
    
    /* Data: 4096 longs (16x16x16 / (64/4) = 4096 blocks / 16 per long = 256 longs) */
    /* Actually: 4096 blocks * 4 bits = 16384 bits = 256 longs */
    int32_t data_len = 256;
    bytebuf_write_varint(buf, data_len);
    
    /* Write 256 longs of alternating 0x1111111111111111 and 0x0000000000000000 */
    for (int i = 0; i < 128; i++) {
        uint64_t val1 = htobe64(0x1111111111111111ULL);  /* All STONE */
        uint64_t val2 = htobe64(0x0000000000000000ULL);  /* All AIR */
        bytebuf_write_bytes(buf, (uint8_t*)&val1, 8);
        bytebuf_write_bytes(buf, (uint8_t*)&val2, 8);
    }
    
    /* Block entities: 0 */
    bytebuf_write_varint(buf, 0);
    
    /* Parse */
    ChunkDataPacket* packet = NULL;
    int result = protocol_parse_chunk_data(NULL, buf, &packet);
    assert(result == 0);
    assert(packet != NULL);
    assert(packet->section_count == 1);
    assert(packet->sections[0].y == 4);
    assert(packet->sections[0].non_air_blocks_present == true);
    assert(packet->sections[0].bits_per_block == 4);
    assert(packet->sections[0].palette_size == 2);
    assert(packet->sections[0].palette[0] == 0);
    assert(packet->sections[0].palette[1] == 1);
    assert(packet->sections[0].data_len == 256);
    
    chunk_data_packet_free(packet);
    bytebuf_destroy(buf);
    printf("test_chunk_data_packet_palette passed\n");
}

/* Test world_apply_block_update */
void test_world_apply_block_update(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    /* Apply block update */
    int result = world_apply_block_update(world, 100, 64, 100, BLOCK_STONE, CHUNK_DIRTY_ALL);
    assert(result == 0);
    
    /* Verify block was set */
    assert(world_get_block(world, 100, 64, 100) == BLOCK_STONE);
    
    /* Check chunk marked dirty */
    ChunkPos cp = world_to_chunk_pos(100, 100);
    int dirty = world_get_chunk_dirty_flags(world, cp.x, cp.z);
    assert(dirty & CHUNK_DIRTY_BLOCKS);
    
    world_destroy(world);
    printf("test_world_apply_block_update passed\n");
}

/* Test world_apply_multi_block_change */
void test_world_apply_multi_block_change(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    MultiBlockChangeRecord records[3] = {
        {10, 64, 10, BLOCK_STONE},
        {11, 65, 11, BLOCK_DIRT},
        {12, 66, 12, BLOCK_GRASS_BLOCK}
    };
    
    int result = world_apply_multi_block_change(world, 0, 0, records, 3, CHUNK_DIRTY_ALL);
    assert(result == 0);
    
    assert(world_get_block(world, 10, 64, 10) == BLOCK_STONE);
    assert(world_get_block(world, 11, 65, 11) == BLOCK_DIRT);
    assert(world_get_block(world, 12, 66, 12) == BLOCK_GRASS_BLOCK);
    
    /* Check chunk marked dirty */
    int dirty = world_get_chunk_dirty_flags(world, 0, 0);
    assert(dirty & CHUNK_DIRTY_BLOCKS);
    
    world_destroy(world);
    printf("test_world_apply_multi_block_change passed\n");
}

/* Test world_mark_chunk_dirty and clear */
void test_world_chunk_dirty_flags(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 5, 5, &chunk) == 0);
    
    /* Initially not dirty */
    int flags = world_get_chunk_dirty_flags(world, 5, 5);
    assert(flags == 0);
    
    /* Mark dirty */
    world_mark_chunk_dirty(world, 5, 5, CHUNK_DIRTY_BLOCKS | CHUNK_DIRTY_LIGHT);
    flags = world_get_chunk_dirty_flags(world, 5, 5);
    assert(flags & CHUNK_DIRTY_BLOCKS);
    assert(flags & CHUNK_DIRTY_LIGHT);
    
    /* Clear some flags */
    world_clear_chunk_dirty(world, 5, 5, CHUNK_DIRTY_LIGHT);
    flags = world_get_chunk_dirty_flags(world, 5, 5);
    assert(flags & CHUNK_DIRTY_BLOCKS);
    assert(!(flags & CHUNK_DIRTY_LIGHT));
    
    /* Clear all */
    world_clear_chunk_dirty(world, 5, 5, CHUNK_DIRTY_BLOCKS);
    flags = world_get_chunk_dirty_flags(world, 5, 5);
    assert(flags == 0);
    
    world_destroy(world);
    printf("test_world_chunk_dirty_flags passed\n");
}

/* Test decode_bitpacked_section helper */
void test_decode_bitpacked(void)
{
    /* Test 4-bit palette: AIR=0, STONE=1 */
    uint32_t palette[] = {0, 1};
    int palette_size = 2;
    int bits_per_block = 4;
    int block_count = 64;  /* 16 longs * 4 blocks per long */
    
    /* Create data: alternating 1 and 0 */
    uint64_t data[16];
    for (int i = 0; i < 16; i++) {
        data[i] = htobe64(0x1111111111111111ULL);  /* All 1s (STONE) */
    }
    
    BlockID* out_blocks = malloc(block_count * sizeof(BlockID));
    assert(out_blocks != NULL);
    
    decode_bitpacked_section(data, 16, bits_per_block, block_count, palette, palette_size, out_blocks);
    
    for (int i = 0; i < block_count; i++) {
        assert(out_blocks[i] == 1);  /* All STONE */
    }
    
    /* Test alternating pattern */
    for (int i = 0; i < 16; i++) {
        data[i] = htobe64(i % 2 == 0 ? 0x1111111111111111ULL : 0x0000000000000000ULL);
    }
    
    decode_bitpacked_section(data, 16, bits_per_block, block_count, palette, palette_size, out_blocks);
    
    for (int i = 0; i < block_count; i++) {
        int long_idx = i / 16;
        int expected = (long_idx % 2 == 0) ? 1 : 0;
        assert(out_blocks[i] == expected);
    }
    
    free(out_blocks);
    printf("test_decode_bitpacked passed\n");
}

int main(void)
{
    test_block_update_packet();
    test_block_update_negative();
    test_multi_block_change_packet();
    test_chunk_data_packet_empty();
    test_chunk_data_packet_palette();
    test_world_apply_block_update();
    test_world_apply_multi_block_change();
    test_world_chunk_dirty_flags();
    test_decode_bitpacked();
    
    printf("\nAll network-world integration tests passed!\n");
    return 0;
}