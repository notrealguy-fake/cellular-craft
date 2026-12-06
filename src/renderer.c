#include "renderer.h"
#include "camera.h"
#include "shader.h"
#include "math3d.h"
#include "platform.h"
#include "texture_atlas.h"
#include "world.h"
#include "mesh.h"
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <stdlib.h>
#include <stdio.h>
#include <math.h>

/* ------------------------------------------------------------------------- */
/* Internal Constants and Structures                                         */
/* ------------------------------------------------------------------------- */

#define RENDERER_MAX_CHUNKS 1024
#define RENDERER_MAX_VERTICES (RENDERER_MAX_CHUNKS * 65536)  /* 16x16x16 chunks */

typedef struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 texcoord;
    uint32_t block_id;  /* Block type for texture array layer */
    uint32_t face_id;   /* Face ID for face-based shading */
} Vertex;

typedef struct RenderBatch {
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    size_t vertex_count;
    size_t index_count;
    ShaderProgram* shader;
    Mat4 model;
} RenderBatch;

typedef struct Renderer {
    /* Shaders */
    ShaderProgram* block_shader;
    ShaderProgram* color_shader;
    ShaderProgram* grid_shader;
    
    /* Texture Atlas */
    TextureAtlas* texture_atlas;
    
    /* Camera */
    Camera* camera;
    
    /* Platform (for time) */
    PlatformContext* platform;
    
    /* Grid rendering */
    RenderBatch* grid_batch;
    bool show_grid;
    
    /* Debug */
    bool show_debug;
    bool wireframe;
    
    /* Fog settings */
    Vec3 fog_color;
    float fog_density;
    float fog_start;
    float fog_end;
    
    /* Light settings */
    Vec3 light_dir;
    Vec3 light_color;
    Vec3 ambient_color;
    Vec3 sun_color;
    Vec3 sun_dir;
    
    /* Stats */
    uint64_t frames_rendered;
    uint64_t triangles_rendered;
    uint64_t draw_calls;
} Renderer;

/* ------------------------------------------------------------------------- */
/* Grid Generation                                                           */
/* ------------------------------------------------------------------------- */

static RenderBatch* renderer_create_grid_batch(Renderer* renderer, int size, float spacing)
{
    if (!renderer) return NULL;
    
    /* Grid lines: X and Z axes */
    int line_count = (size * 2 + 2) * 2;  /* X lines + Z lines */
    int vertex_count = line_count * 2;    /* 2 vertices per line */
    
    Vertex* vertices = malloc(vertex_count * sizeof(Vertex));
    uint16_t* indices = malloc(line_count * 2 * sizeof(uint16_t));
    
    if (!vertices || !indices) {
        free(vertices);
        free(indices);
        return NULL;
    }
    
    int v = 0, i = 0;
    float half = size * spacing * 0.5f;
    float y = 0.0f;
    
    /* X-axis lines (along Z) */
    for (int x = -size; x <= size; x++) {
        float wx = x * spacing;
        /* Start point */
        vertices[v++] = (Vertex){{wx, y, -half}, {0, 1, 0}, {0, 0}};
        /* End point */
        vertices[v++] = (Vertex){{wx, y, half}, {0, 1, 0}, {0, 0}};
        indices[i++] = v - 2;
        indices[i++] = v - 1;
    }
    
    /* Z-axis lines (along X) */
    for (int z = -size; z <= size; z++) {
        float wz = z * spacing;
        vertices[v++] = (Vertex){{-half, y, wz}, {0, 1, 0}, {0, 0}};
        vertices[v++] = (Vertex){{half, y, wz}, {0, 1, 0}, {0, 0}};
        indices[i++] = v - 2;
        indices[i++] = v - 1;
    }
    
    /* Axis markers (brighter) */
    /* X axis - red */
    vertices[v++] = (Vertex){{0, y + 0.01f, 0}, {0, 1, 0}, {0, 0}};
    vertices[v++] = (Vertex){{half, y + 0.01f, 0}, {0, 1, 0}, {0, 0}};
    indices[i++] = v - 2;
    indices[i++] = v - 1;
    /* Z axis - blue */
    vertices[v++] = (Vertex){{0, y + 0.01f, 0}, {0, 1, 0}, {0, 0}};
    vertices[v++] = (Vertex){{0, y + 0.01f, -half}, {0, 1, 0}, {0, 0}};
    indices[i++] = v - 2;
    indices[i++] = v - 1;
    
    RenderBatch* batch = calloc(1, sizeof(RenderBatch));
    batch->shader = renderer->color_shader;
    batch->vertex_count = v;
    batch->index_count = i;
    
    glGenVertexArrays(1, &batch->vao);
    glGenBuffers(1, &batch->vbo);
    glGenBuffers(1, &batch->ebo);
    
    glBindVertexArray(batch->vao);
    
    glBindBuffer(GL_ARRAY_BUFFER, batch->vbo);
    glBufferData(GL_ARRAY_BUFFER, v * sizeof(Vertex), vertices, GL_STATIC_DRAW);
    
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, batch->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, i * sizeof(uint16_t), indices, GL_STATIC_DRAW);
    
    /* Position */
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
    
    /* Normal */
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    
    /* Texcoord */
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texcoord));
    
    glBindVertexArray(0);
    
    free(vertices);
    free(indices);
    
    return batch;
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

int renderer_create(Camera* camera, PlatformContext* platform, Renderer** out_renderer)
{
    if (!camera || !platform || !out_renderer) return -1;
    
    Renderer* r = calloc(1, sizeof(Renderer));
    if (!r) return -1;
    
    r->camera = camera;
    r->platform = platform;
    
    /* Create texture atlas */
    TextureAtlasConfig atlas_config = TEXTURE_ATLAS_DEFAULT_CONFIG;
    int result = texture_atlas_create(&atlas_config, &r->texture_atlas);
    if (result != 0) { 
        fprintf(stderr, "Failed to create texture atlas\n");
        renderer_destroy(r); 
        return -1; 
    }
    
    /* Create shaders */
    int result = shader_create_block_shader(&r->block_shader);
    if (result != 0) { renderer_destroy(r); return -1; }
    
    result = shader_create_color_shader(&r->color_shader);
    if (result != 0) { renderer_destroy(r); return -1; }
    
    result = shader_create_grid_shader(&r->grid_shader);
    if (result != 0) { renderer_destroy(r); return -1; }
    
    /* Create grid batch */
    r->grid_batch = renderer_create_grid_batch(r, 50, 1.0f);
    if (!r->grid_batch) { renderer_destroy(r); return -1; }
    
    /* Default settings */
    r->show_grid = true;
    r->show_debug = false;
    r->wireframe = false;
    
    r->fog_color = vec3(0.53f, 0.81f, 0.92f);  /* Sky color */
    r->fog_density = 0.001f;
    r->fog_start = 50.0f;
    r->fog_end = 200.0f;
    
    r->light_dir = vec3_norm(vec3(-0.5f, -1.0f, -0.3f));
    r->light_color = vec3(1.0f, 0.95f, 0.85f);
    r->ambient_color = vec3(0.3f, 0.35f, 0.4f);
    r->sun_color = vec3(1.0f, 0.95f, 0.8f);
    r->sun_dir = vec3_norm(vec3(-0.5f, -1.0f, -0.3f));
    
    *out_renderer = r;
    return 0;
}

void renderer_destroy(Renderer* r)
{
    if (!r) return;
    
    if (r->grid_batch) {
        glDeleteVertexArrays(1, &r->grid_batch->vao);
        glDeleteBuffers(1, &r->grid_batch->vbo);
        glDeleteBuffers(1, &r->grid_batch->ebo);
        free(r->grid_batch);
    }
    
    if (r->texture_atlas) {
        texture_atlas_destroy(r->texture_atlas);
    }
    
    if (r->block_shader) shader_destroy(r->block_shader);
    if (r->color_shader) shader_destroy(r->color_shader);
    if (r->grid_shader) shader_destroy(r->grid_shader);
    
    free(r);
}

void renderer_begin_frame(Renderer* r)
{
    if (!r) return;
    
    r->draw_calls = 0;
    r->triangles_rendered = 0;
    
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    
    if (r->wireframe) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    } else {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    
    glClearColor(r->fog_color.x, r->fog_color.y, r->fog_color.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    /* Bind texture atlas */
    if (r->texture_atlas) {
        texture_atlas_bind(r->texture_atlas);
    }
}

void renderer_end_frame(Renderer* r)
{
    if (!r) return;
    r->frames_rendered++;
}

void renderer_draw_grid(Renderer* r)
{
    if (!r || !r->grid_batch || !r->show_grid) return;
    
    ShaderProgram* shader = r->grid_batch->shader;
    if (!shader) return;
    
    shader_bind(shader);
    
    const Mat4* vp = camera_get_view_proj(r->camera);
    shader_set_mat4_named(shader, "u_view_proj", vp);
    
    Mat4 model = mat4_identity();
    shader_set_mat4_named(shader, "u_model", &model);
    
    glBindVertexArray(r->grid_batch->vao);
    glDrawElements(GL_LINES, (GLsizei)r->grid_batch->index_count, GL_UNSIGNED_SHORT, 0);
    glBindVertexArray(0);
    
    r->draw_calls++;
    r->triangles_rendered += r->grid_batch->index_count / 3;
    
    shader_unbind();
}

void renderer_set_wireframe(Renderer* r, bool enabled)
{
    if (r) r->wireframe = enabled;
}

void renderer_set_grid_visible(Renderer* r, bool visible)
{
    if (r) r->show_grid = visible;
}

void renderer_set_debug_overlay(Renderer* r, bool visible)
{
    if (r) r->show_debug = visible;
}

void renderer_set_fog(Renderer* r, Vec3 color, float density, float start, float end)
{
    if (!r) return;
    r->fog_color = color;
    r->fog_density = density;
    r->fog_start = start;
    r->fog_end = end;
}

void renderer_set_light(Renderer* r, Vec3 dir, Vec3 color, Vec3 ambient)
{
    if (!r) return;
    r->light_dir = vec3_norm(dir);
    r->light_color = color;
    r->ambient_color = ambient;
}

/* ------------------------------------------------------------------------- */
/* Chunk Rendering                                                           */
/* ------------------------------------------------------------------------- */

/**
 * @brief Render a chunk's mesh with the block shader.
 *
 * @param r Renderer.
 * @param chunk_mesh GPU mesh to render.
 * @param chunk_pos Chunk position for model matrix.
 * @param block_shader Block shader program.
 */
void renderer_draw_chunk(Renderer* r, const ChunkMesh* chunk_mesh, const ChunkPos* chunk_pos, ShaderProgram* block_shader)
{
    if (!r || !chunk_mesh || !chunk_pos || !block_shader || !chunk_mesh->uploaded) return;
    if (chunk_mesh->index_count == 0) return;
    
    /* Bind texture atlas */
    if (r->texture_atlas) {
        texture_atlas_bind(r->texture_atlas);
    }
    
    shader_bind(block_shader);
    
    /* Set uniforms */
    const Mat4* vp = camera_get_view_proj(r->camera);
    shader_set_mat4_named(block_shader, SHADER_UNIFORM_VIEW_PROJ, vp);
    
    /* Model matrix for chunk position */
    Mat4 model = mat4_identity();
    model.m[12] = chunk_pos->x * CHUNK_SIZE_X;
    model.m[13] = 0;
    model.m[14] = chunk_pos->z * CHUNK_SIZE_Z;
    shader_set_mat4_named(block_shader, SHADER_UNIFORM_MODEL, &model);
    
    /* Normal matrix (inverse transpose of model - for uniform scale it's just model) */
    Mat4 normal_matrix = model;  /* Simplified for uniform scale */
    shader_set_mat4_named(block_shader, SHADER_UNIFORM_NORMAL_MATRIX, &normal_matrix);
    
    /* Light uniforms */
    shader_set_vec3_named(r->block_shader, SHADER_UNIFORM_LIGHT_DIR, r->light_dir);
    shader_set_vec3_named(r->block_shader, SHADER_UNIFORM_LIGHT_COLOR, r->light_color);
    shader_set_vec3_named(r->block_shader, SHADER_UNIFORM_SUN_COLOR, r->sun_color);
    shader_set_vec3_named(r->block_shader, SHADER_UNIFORM_SUN_DIR, r->sun_dir);
    shader_set_vec3_named(r->block_shader, SHADER_UNIFORM_AMBIENT, r->ambient_color);
    shader_set_vec3_named(r->block_shader, SHADER_UNIFORM_CAMERA_POS, camera_get_position(r->camera));
    shader_set_float_named(r->block_shader, SHADER_UNIFORM_TIME, (float)platform_get_time(r->platform));
    
    /* Fog uniforms */
    shader_set_vec3_named(r->block_shader, SHADER_UNIFORM_FOG_COLOR, r->fog_color);
    shader_set_float_named(r->block_shader, SHADER_UNIFORM_FOG_START, r->fog_start);
    shader_set_float_named(r->block_shader, SHADER_UNIFORM_FOG_END, r->fog_end);
    
    /* Texture array */
    shader_set_int_named(r->block_shader, SHADER_UNIFORM_TEXTURE_ARRAY, 0);
    
    /* Bind mesh and draw */
    chunk_mesh_bind(chunk_mesh);
    glDrawElements(GL_TRIANGLES, (GLsizei)chunk_mesh->index_count, GL_UNSIGNED_INT, 0);
    chunk_mesh_unbind();
    
    r->draw_calls++;
    r->triangles_rendered += chunk_mesh->index_count / 3;
    
    shader_unbind();
}

/* Debug info accessors */
uint64_t renderer_get_frames(const Renderer* r) { return r ? r->frames_rendered : 0; }
uint64_t renderer_get_triangles(const Renderer* r) { return r ? r->triangles_rendered : 0; }
uint64_t renderer_get_draw_calls(const Renderer* r) { return r ? r->draw_calls : 0; }
