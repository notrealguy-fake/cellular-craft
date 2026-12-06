#ifndef CELLULAR_CRAFT_MESH_H
#define CELLULAR_CRAFT_MESH_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <glad/gl.h>
#include "world.h"
#include "math3d.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file mesh.h
 * @brief Chunk mesh generation with greedy face culling and GPU upload.
 *
 * Features:
 * - Greedy meshing (merges adjacent coplanar quads) or simple face culling
 * - Vertex attributes: position (vec3), normal (vec3), UV (vec2), light/AO (packed uvec4)
 * - Heap buffers for CPU-side construction, uploaded to GPU VBO/VAO
 * - Explicit chunk_mesh_free() for deterministic cleanup
 * - Per-chunk mesh handles for rendering
 *
 * Ownership model:
 * - ChunkMesh created by chunk_mesh_build() and owned by caller.
 * - Must be freed with chunk_mesh_free() to release GPU/CPU resources.
 * - All functions take explicit handles; no global state.
 */

/* Mesh configuration */
typedef struct MeshConfig {
    bool greedy_meshing;      /* Merge coplanar quads (default: true) */
    bool ao_enabled;          /* Ambient occlusion (default: true) */
    bool smooth_lighting;     /* Smooth vertex lighting (default: false) */
    int32_t max_vertices;     /* Max vertices per chunk (0 = unlimited) */
} MeshConfig;

extern const MeshConfig MESH_DEFAULT_CONFIG;

/* Vertex format (packed for GPU) */
typedef struct MeshVertex {
    float x, y, z;        /* Position (12 bytes) */
    float nx, ny, nz;     /* Normal (12 bytes) */
    float u, v;           /* Texture coordinates (8 bytes) */
    uint32_t light_ao;    /* Packed: block_light(4) | sky_light(4) | ao(24) (4 bytes) */
    uint32_t block_id;    /* Block ID for texture array index (4 bytes) */
} MeshVertex;

/* Mesh data (CPU-side heap buffers) */
typedef struct MeshData {
    MeshVertex* vertices;
    uint32_t* indices;
    size_t vertex_count;
    size_t index_count;
    size_t vertex_capacity;
    size_t index_capacity;
} MeshData;

/* GPU mesh handle */
typedef struct ChunkMesh {
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    size_t index_count;
    ChunkPos chunk_pos;
    bool uploaded;
    bool dirty;
} ChunkMesh;

/**
 * @brief Create empty mesh data buffers.
 *
 * @param config Mesh configuration (may be NULL for defaults).
 * @param out_mesh Pointer to receive mesh data.
 * @return 0 on success, non-zero on failure.
 */
int mesh_data_create(const MeshConfig* config, MeshData** out_mesh);

/**
 * @brief Destroy mesh data and free heap buffers.
 *
 * @param mesh Mesh data to destroy (may be NULL).
 */
void mesh_data_destroy(MeshData* mesh);

/**
 * @brief Reserve capacity in mesh buffers.
 *
 * @param mesh Mesh data.
 * @param vertex_count Estimated vertex count.
 * @param index_count Estimated index count.
 * @return 0 on success, non-zero on failure.
 */
int mesh_data_reserve(MeshData* mesh, size_t vertex_count, size_t index_count);

/**
 * @brief Add a quad to the mesh.
 *
 * Vertices are added in CCW order (front face).
 *
 * @param mesh Mesh data.
 * @param v0-v3 Four vertices (position, normal, UV, light_ao, block_id).
 * @return 0 on success, non-zero on failure.
 */
int mesh_data_add_quad(MeshData* mesh,
                        const MeshVertex* v0, const MeshVertex* v1,
                        const MeshVertex* v2, const MeshVertex* v3);

/**
 * @brief Build chunk mesh from world data.
 *
 * Performs face culling (and greedy merging if enabled).
 * Generates vertices with position, normal, UV, light, AO.
 *
 * @param world World context (for block/light queries).
 * @param chunk Chunk to mesh (must be generated).
 * @param config Mesh configuration (may be NULL).
 * @param out_mesh_data Pointer to receive built mesh data.
 * @return 0 on success, non-zero on failure.
 */
int chunk_mesh_build(const World* world, const Chunk* chunk,
                      const MeshConfig* config, MeshData** out_mesh_data);

/**
 * @brief Create GPU mesh from mesh data.
 *
 * Uploads vertex/index buffers to GPU.
 *
 * @param mesh_data Built mesh data.
 * @param chunk_pos Chunk position for identification.
 * @param out_mesh Pointer to receive GPU mesh handle.
 * @return 0 on success, non-zero on failure.
 */
int chunk_mesh_upload(const MeshData* mesh_data, const ChunkPos* chunk_pos,
                       ChunkMesh** out_mesh);

/**
 * @brief Update GPU mesh with new data (re-upload).
 *
 * @param mesh Existing GPU mesh.
 * @param mesh_data New mesh data.
 * @return 0 on success, non-zero on failure.
 */
int chunk_mesh_update(ChunkMesh* mesh, const MeshData* mesh_data);

/**
 * @brief Bind chunk mesh for rendering.
 *
 * @param mesh GPU mesh to bind.
 * @return 0 on success, non-zero on failure.
 */
int chunk_mesh_bind(const ChunkMesh* mesh);

/**
 * @brief Unbind current mesh.
 *
 * @return 0 on success.
 */
int chunk_mesh_unbind(void);

/**
 * @brief Free GPU mesh resources (VAO, VBO, EBO).
 *
 * Does not free the mesh handle itself (use chunk_mesh_destroy).
 *
 * @param mesh GPU mesh to free resources.
 * @return 0 on success.
 */
int chunk_mesh_free(ChunkMesh* mesh);

/**
 * @brief Destroy GPU mesh handle and free resources.
 *
 * @param mesh GPU mesh to destroy (may be NULL).
 */
void chunk_mesh_destroy(ChunkMesh* mesh);

/**
 * @brief Check if mesh needs rebuild.
 */
static inline bool chunk_mesh_is_dirty(const ChunkMesh* mesh)
{
    return mesh ? mesh->dirty : false;
}

/**
 * @brief Mark mesh as dirty (needs rebuild).
 */
static inline void chunk_mesh_mark_dirty(ChunkMesh* mesh)
{
    if (mesh) mesh->dirty = true;
}

/**
 * @brief Get mesh chunk position.
 */
static inline ChunkPos chunk_mesh_get_pos(const ChunkMesh* mesh)
{
    return mesh ? mesh->chunk_pos : (ChunkPos){0, 0};
}

/**
 * @brief Get mesh index count for draw call.
 */
static inline size_t chunk_mesh_get_index_count(const ChunkMesh* mesh)
{
    return mesh ? mesh->index_count : 0;
}

/* ------------------------------------------------------------------------- */
/* Block face data (for mesh generation)                                     */
/* ------------------------------------------------------------------------- */

/* Face directions */
typedef enum BlockFace {
    FACE_DOWN  = 0,  /* -Y */
    FACE_UP    = 1,  /* +Y */
    FACE_NORTH = 2,  /* -Z */
    FACE_SOUTH = 3,  /* +Z */
    FACE_WEST  = 4,  /* -X */
    FACE_EAST  = 5,  /* +X */
    FACE_COUNT = 6
} BlockFace;

/* Face normal vectors */
extern const Vec3 FACE_NORMALS[FACE_COUNT];

/* Face UV coordinates (0-1 for each corner) */
extern const float FACE_UV[FACE_COUNT][8];

/* Face vertex offsets (for unit cube at origin) */
extern const Vec3 FACE_VERTS[FACE_COUNT][4];

/* Face AO corners (for ambient occlusion calculation) */
extern const int FACE_AO_CORNERS[FACE_COUNT][4][3];

/**
 * @brief Check if block is opaque (blocks face culling).
 *
 * @param world World context.
 * @param x,y,z Block position.
 * @return true if opaque, false if transparent/air.
 */
bool block_is_opaque(const World* world, int32_t x, int32_t y, int32_t z);

/**
 * @brief Check if block is transparent (for light/render).
 */
bool block_is_transparent(const World* world, int32_t x, int32_t y, int32_t z);

/**
 * @brief Get block texture UV coordinates (atlas).
 *
 * @param block_id Block ID.
 * @param face Face direction.
 * @param out_u_min, out_v_min, out_u_max, out_v_max UV bounds.
 * @return 0 on success.
 */
int block_get_uv(BlockID block_id, BlockFace face,
                  float* out_u_min, float* out_v_min,
                  float* out_u_max, float* out_v_max);

/**
 * @brief Calculate ambient occlusion for a vertex.
 *
 * Uses 3 neighboring voxels (side1, side2, corner).
 *
 * @param world World context.
 * @param face Face being rendered.
 * @param x,y,z Vertex position (world).
 * @return AO value (0-3, 0=fully occluded, 3=fully lit).
 */
int vertex_ao(const World* world, BlockFace face, int32_t x, int32_t y, int32_t z);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_MESH_H */
