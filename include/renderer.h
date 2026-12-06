#ifndef CELLULAR_CRAFT_RENDERER_H
#define CELLULAR_CRAFT_RENDERER_H

#include <stdint.h>
#include <stdbool.h>
#include "math3d.h"
#include "camera.h"
#include "shader.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file renderer.h
 * @brief High-level renderer for voxel world with camera and shader integration.
 *
 * Features:
 * - Grid rendering for debugging
 * - Camera integration (view/projection matrices)
 * - Shader management (block, color, grid)
 * - Fog and lighting configuration
 * - Debug rendering options
 *
 * Ownership model:
 * - Renderer created by renderer_create() and owned by caller.
 * - Camera is not owned (must outlive renderer).
 * - All functions take explicit Renderer*; no global state.
 */

typedef struct Renderer Renderer;

/**
 * @brief Create a renderer with camera and platform context.
 *
 * @param camera Camera to use for rendering (must outlive renderer).
 * @param platform Platform context for time and input.
 * @param out_renderer Pointer to receive created renderer.
 * @return 0 on success, non-zero on failure.
 */
int renderer_create(Camera* camera, PlatformContext* platform, Renderer** out_renderer);

/**
 * @brief Destroy renderer and free resources.
 *
 * @param renderer Renderer to destroy (may be NULL).
 */
void renderer_destroy(Renderer* renderer);

/**
 * @brief Begin a new frame.
 *
 * Clears screen, sets up depth test and culling.
 *
 * @param renderer Renderer to use.
 */
void renderer_begin_frame(Renderer* renderer);

/**
 * @brief End current frame.
 *
 * Updates frame statistics.
 *
 * @param renderer Renderer to use.
 */
void renderer_end_frame(Renderer* renderer);

/**
 * @brief Draw debug grid at Y=0.
 *
 * @param renderer Renderer to use.
 */
void renderer_draw_grid(Renderer* renderer);

/**
 * @brief Set wireframe mode.
 *
 * @param renderer Renderer to use.
 * @param enabled True for wireframe, false for solid.
 */
void renderer_set_wireframe(Renderer* renderer, bool enabled);

/**
 * @brief Set grid visibility.
 *
 * @param renderer Renderer to use.
 * @param visible True to show grid.
 */
void renderer_set_grid_visible(Renderer* renderer, bool visible);

/**
 * @brief Set debug overlay visibility.
 *
 * @param renderer Renderer to use.
 * @param visible True to show debug info.
 */
void renderer_set_debug_overlay(Renderer* renderer, bool visible);

/**
 * @brief Configure fog settings.
 *
 * @param renderer Renderer to use.
 * @param color Fog color.
 * @param density Fog density (exp2).
 * @param start Linear fog start distance.
 * @param end Linear fog end distance.
 */
void renderer_set_fog(Renderer* renderer, Vec3 color, float density, float start, float end);

/**
 * @brief Configure lighting.
 *
 * @param renderer Renderer to use.
 * @param dir Light direction (normalized).
 * @param color Light color.
 * @param ambient Ambient color.
 */
void renderer_set_light(Renderer* renderer, Vec3 dir, Vec3 color, Vec3 ambient);

/**
 * @brief Get number of frames rendered.
 */
uint64_t renderer_get_frames(const Renderer* renderer);

/**
 * @brief Get number of triangles rendered in last frame.
 */
uint64_t renderer_get_triangles(const Renderer* renderer);

/**
 * @brief Get number of draw calls in last frame.
 */
uint64_t renderer_get_draw_calls(const Renderer* renderer);

/**
 * @brief Render a chunk's mesh with the block shader.
 *
 * @param renderer Renderer.
 * @param chunk_mesh GPU mesh to render.
 * @param chunk_pos Chunk position for model matrix.
 * @param block_shader Block shader program (use renderer's block_shader).
 */
void renderer_draw_chunk(Renderer* renderer, const ChunkMesh* chunk_mesh, const ChunkPos* chunk_pos, ShaderProgram* block_shader);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_RENDERER_H */
