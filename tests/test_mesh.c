#include "mesh.h"
#include "world.h"
#include "math3d.h"

#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Test mesh data creation and destruction */
void test_mesh_data_lifecycle(void)
{
    MeshData* mesh = NULL;
    assert(mesh_data_create(NULL, &mesh) == 0);
    assert(mesh != NULL);
    assert(mesh->vertex_count == 0);
    assert(mesh->index_count == 0);
    assert(mesh->vertex_capacity >= MESH_DEFAULT_VERTEX_CAPACITY);
    assert(mesh->index_capacity >= MESH_DEFAULT_INDEX_CAPACITY);
    
    mesh_data_destroy(mesh);
    mesh_data_destroy(NULL);  /* Safe */
    printf("test_mesh_data_lifecycle passed\n");
}

/* Test mesh data reserve */
void test_mesh_data_reserve(void)
{
    MeshData* mesh = NULL;
    assert(mesh_data_create(NULL, &mesh) == 0);
    
    size_t old_vcap = mesh->vertex_capacity;
    size_t old_icap = mesh->index_capacity;
    
    assert(mesh_data_reserve(mesh, 1000, 1500) == 0);
    assert(mesh->vertex_capacity >= 1000);
    assert(mesh->index_capacity >= 1500);
    
    /* Reserve less - should not shrink */
    assert(mesh_data_reserve(mesh, 100, 100) == 0);
    assert(mesh->vertex_capacity >= 1000);
    
    mesh_data_destroy(mesh);
    printf("test_mesh_data_reserve passed\n");
}

/* Test adding quads */
void test_mesh_add_quad(void)
{
    MeshData* mesh = NULL;
    assert(mesh_data_create(NULL, &mesh) == 0);
    
    MeshVertex v0 = {{0,0,0, 0,0,1, 0,0, 0x0F0F0303, 1}};
    MeshVertex v1 = {{1,0,0, 0,0,1, 1,0, 0x0F0F0303, 1}};
    MeshVertex v2 = {{1,1,0, 0,0,1, 1,1, 0x0F0F0303, 1}};
    MeshVertex v3 = {{0,1,0, 0,0,1, 0,1, 0x0F0F0303, 1}};
    
    assert(mesh_data_add_quad(mesh, &v0, &v1, &v2, &v3) == 0);
    assert(mesh->vertex_count == 4);
    assert(mesh->index_count == 6);
    
    /* Add second quad */
    MeshVertex v4 = {{0,0,1, 0,0,-1, 0,0, 0x0F0F0303, 1}};
    MeshVertex v5 = {{0,1,1, 0,0,-1, 0,1, 0x0F0F0303, 1}};
    MeshVertex v6 = {{1,1,1, 0,0,-1, 1,1, 0x0F0F0303, 1}};
    MeshVertex v7 = {{1,0,1, 0,0,-1, 1,0, 0x0F0F0303, 1}};
    
    assert(mesh_data_add_quad(mesh, &v4, &v5, &v6, &v7) == 0);
    assert(mesh->vertex_count == 8);
    assert(mesh->index_count == 12);
    
    /* Verify indices */
    assert(mesh->indices[0] == 0 && mesh->indices[1] == 1 && mesh->indices[2] == 2);
    assert(mesh->indices[3] == 0 && mesh->indices[4] == 2 && mesh->indices[5] == 3);
    assert(mesh->indices[6] == 4 && mesh->indices[7] == 5 && mesh->indices[8] == 6);
    assert(mesh->indices[9] == 4 && mesh->indices[10] == 6 && mesh->indices[11] == 7);
    
    mesh_data_destroy(mesh);
    printf("test_mesh_add_quad passed\n");
}

/* Test face data constants */
void test_face_constants(void)
{
    /* Normals */
    assert(FACE_NORMALS[FACE_DOWN].y == -1.0f);
    assert(FACE_NORMALS[FACE_UP].y == 1.0f);
    assert(FACE_NORMALS[FACE_NORTH].z == -1.0f);
    assert(FACE_NORMALS[FACE_SOUTH].z == 1.0f);
    assert(FACE_NORMALS[FACE_WEST].x == -1.0f);
    assert(FACE_NORMALS[FACE_EAST].x == 1.0f);
    
    /* UV coordinates */
    assert(FACE_UV[FACE_UP][0] == 0.0f && FACE_UV[FACE_UP][1] == 0.0f);
    assert(FACE_UV[FACE_UP][6] == 1.0f && FACE_UV[FACE_UP][7] == 1.0f);
    
    /* Vertex positions */
    assert(FACE_VERTS[FACE_UP][0].y == 1.0f);
    assert(FACE_VERTS[FACE_DOWN][0].y == 0.0f);
    assert(FACE_VERTS[FACE_NORTH][0].z == 0.0f);
    assert(FACE_VERTS[FACE_SOUTH][0].z == 1.0f);
    assert(FACE_VERTS[FACE_WEST][0].x == 0.0f);
    assert(FACE_VERTS[FACE_EAST][0].x == 1.0f);
    
    /* AO corners */
    assert(FACE_AO_CORNERS[FACE_UP][0][1] == 1);  /* UP face has +Y offset */
    assert(FACE_AO_CORNERS[FACE_DOWN][0][1] == -1);  /* DOWN face has -Y offset */
    
    printf("test_face_constants passed\n");
}

/* Test block UV mapping */
void test_block_uv(void)
{
    float u_min, v_min, u_max, v_max;
    
    /* Stone - single texture */
    assert(block_get_uv(BLOCK_STONE, FACE_UP, &u_min, &v_min, &u_max, &v_max) == 0);
    assert(u_max - u_min == 1.0f/16.0f);
    assert(v_max - v_min == 1.0f/16.0f);
    
    /* Grass block - different textures per face */
    assert(block_get_uv(BLOCK_GRASS_BLOCK, FACE_UP, &u_min, &v_min, &u_max, &v_max) == 0);
    assert(u_min == 0.0f && v_min == 0.0f);  /* Top = grass */
    
    assert(block_get_uv(BLOCK_GRASS_BLOCK, FACE_DOWN, &u_min, &v_min, &u_max, &v_max) == 0);
    assert(u_min == 2.0f/16.0f && v_min == 0.0f);  /* Bottom = dirt */
    
    assert(block_get_uv(BLOCK_GRASS_BLOCK, FACE_NORTH, &u_min, &v_min, &u_max, &v_max) == 0);
    assert(u_min == 3.0f/16.0f && v_min == 0.0f);  /* Side = grass side */
    
    /* Log - different top/bottom vs sides */
    assert(block_get_uv(BLOCK_LOG, FACE_UP, &u_min, &v_min, &u_max, &v_max) == 0);
    assert(u_min == 4.0f/16.0f && v_min == 1.0f/16.0f);  /* Ring */
    
    assert(block_get_uv(BLOCK_LOG, FACE_NORTH, &u_min, &v_min, &u_max, &v_max) == 0);
    assert(u_min == 5.0f/16.0f && v_min == 1.0f/16.0f);  /* Bark */
    
    printf("test_block_uv passed\n");
}

/* Test mesh config */
void test_mesh_config(void)
{
    assert(MESH_DEFAULT_CONFIG.greedy_meshing == true);
    assert(MESH_DEFAULT_CONFIG.ao_enabled == true);
    assert(MESH_DEFAULT_CONFIG.smooth_lighting == false);
    assert(MESH_DEFAULT_CONFIG.max_vertices == 0);
    
    MeshConfig cfg = MESH_DEFAULT_CONFIG;
    cfg.greedy_meshing = false;
    cfg.max_vertices = 10000;
    
    assert(cfg.greedy_meshing == false);
    assert(cfg.max_vertices == 10000);
    
    printf("test_mesh_config passed\n");
}

/* Test chunk mesh build (requires world) */
void test_chunk_mesh_build(void)
{
    World* world = NULL;
    WorldConfig config = WORLD_DEFAULT_CONFIG;
    config.seed = 12345;
    assert(world_create(&config, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    MeshData* mesh_data = NULL;
    MeshConfig mesh_config = MESH_DEFAULT_CONFIG;
    mesh_config.greedy_meshing = false;  /* Use simple face culling */
    
    int result = chunk_mesh_build(world, chunk, &mesh_config, &mesh_data);
    assert(result == 0);
    assert(mesh_data != NULL);
    assert(mesh_data->vertex_count > 0);
    assert(mesh_data->index_count > 0);
    assert(mesh_data->index_count % 6 == 0);  /* Quads = 6 indices each */
    assert(mesh_data->vertex_count % 4 == 0);  /* Quads = 4 vertices each */
    
    printf("  Mesh: %zu vertices, %zu indices, %zu quads\n",
           mesh_data->vertex_count, mesh_data->index_count,
           mesh_data->index_count / 6);
    
    /* Verify vertex attributes */
    for (size_t i = 0; i < mesh_data->vertex_count; i++) {
        const MeshVertex* v = &mesh_data->vertices[i];
        /* Position should be in world space */
        assert(v->x >= 0 && v->x <= 16);
        assert(v->y >= 0 && v->y <= 256);
        assert(v->z >= 0 && v->z <= 16);
        /* Normal should be unit length */
        float len = sqrtf(v->nx*v->nx + v->ny*v->ny + v->nz*v->nz);
        assert(fabsf(len - 1.0f) < 0.01f);
        /* UV in [0,1] */
        assert(v->u >= 0.0f && v->u <= 1.0f);
        assert(v->v >= 0.0f && v->v <= 1.0f);
        /* Block ID non-zero */
        assert(v->block_id != 0);
    }
    
    mesh_data_destroy(mesh_data);
    world_destroy(world);
    printf("test_chunk_mesh_build passed\n");
}

/* Test opaque/transparent block detection */
void test_block_opacity(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    /* Find a solid block */
    int32_t stone_x = -1, stone_y = -1, stone_z = -1;
    for (int32_t ly = 0; ly < CHUNK_SIZE_Y; ly++) {
        for (int32_t lx = 0; lx < CHUNK_SIZE_X; lx++) {
            for (int32_t lz = 0; lz < CHUNK_SIZE_Z; lz++) {
                size_t idx = chunk_block_index(lx, ly, lz);
                if (chunk->blocks[idx] == BLOCK_STONE) {
                    stone_x = lx; stone_y = ly; stone_z = lz;
                    break;
                }
            }
        }
    }
    
    assert(stone_x >= 0);
    
    int32_t wx = stone_x;
    int32_t wy = stone_y;
    int32_t wz = stone_z;
    
    /* Solid block should be opaque */
    assert(block_is_opaque(world, wx, wy, wz) == true);
    assert(block_is_transparent(world, wx, wy, wz) == false);
    
    /* Air should be transparent */
    assert(block_is_opaque(world, 0, 200, 0) == false);
    assert(block_is_transparent(world, 0, 200, 0) == true);
    
    /* Water should be transparent */
    assert(block_is_opaque(world, 0, 50, 0) == false);  /* Below sea level = water */
    assert(block_is_transparent(world, 0, 50, 0) == true);
    
    world_destroy(world);
    printf("test_block_opacity passed\n");
}

/* Test vertex AO calculation */
void test_vertex_ao(void)
{
    World* world = NULL;
    assert(world_create(NULL, &world) == 0);
    
    Chunk* chunk = NULL;
    assert(world_get_chunk(world, 0, 0, &chunk) == 0);
    assert(world_generate_chunk(world, chunk) == 0);
    
    /* Find a surface block */
    int32_t top_y = -1;
    for (int32_t ly = CHUNK_SIZE_Y - 1; ly >= 0; ly--) {
        size_t idx = chunk_block_index(8, ly, 8);
        if (chunk->blocks[idx] != BLOCK_AIR && chunk->blocks[idx] != BLOCK_WATER) {
            top_y = ly;
            break;
        }
    }
    assert(top_y >= 0);
    
    int32_t wx = chunk->pos.x * CHUNK_SIZE_X + 8;
    int32_t wy = top_y;
    int32_t wz = chunk->pos.z * CHUNK_SIZE_Z + 8;
    
    /* Top face of surface block should have AO = 3 (fully lit) */
    int ao = vertex_ao(world, FACE_UP, wx, wy + 1, wz);
    assert(ao >= 2);  /* Should be well-lit */
    
    /* Side face adjacent to another block should have lower AO */
    int ao_side = vertex_ao(world, FACE_NORTH, wx, wy, wz);
    assert(ao_side >= 0 && ao_side <= 3);
    
    world_destroy(world);
    printf("test_vertex_ao passed\n");
}

/* Test mesh data with large reserve */
void test_mesh_large(void)
{
    MeshData* mesh = NULL;
    assert(mesh_data_create(NULL, &mesh) == 0);
    
    /* Reserve large capacity */
    assert(mesh_data_reserve(mesh, 100000, 150000) == 0);
    assert(mesh->vertex_capacity >= 100000);
    assert(mesh->index_capacity >= 150000);
    
    /* Add many quads */
    MeshVertex v = {{0,0,0, 0,1,0, 0,0, 0xFFFFFF03, 1}};
    for (int i = 0; i < 1000; i++) {
        v.x = (float)(i % 16);
        v.y = (float)(i / 16);
        v.z = 0;
        assert(mesh_data_add_quad(mesh, &v, &v, &v, &v) == 0);
    }
    
    assert(mesh->vertex_count == 4000);
    assert(mesh->index_count == 6000);
    
    mesh_data_destroy(mesh);
    printf("test_mesh_large passed\n");
}

int main(void)
{
    test_mesh_data_lifecycle();
    test_mesh_data_reserve();
    test_mesh_add_quad();
    test_face_constants();
    test_block_uv();
    test_mesh_config();
    test_chunk_mesh_build();
    test_block_opacity();
    test_vertex_ao();
    test_mesh_large();
    
    printf("\nAll mesh tests passed!\n");
    return 0;
}