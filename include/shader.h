#ifndef CELLULAR_CRAFT_SHADER_H
#define CELLULAR_CRAFT_SHADER_H

#include <stdint.h>
#include <stdbool.h>
#include "math3d.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file shader.h
 * @brief GLSL shader program management and uniform handling.
 *
 * Supports:
 * - Vertex/fragment shader compilation and linking
 * - Uniform location caching
 * - Common uniform setters (mat4, vec3, vec4, float, int, sampler)
 * - Shader program binding/unbinding
 * - Error reporting with shader info logs
 *
 * Ownership model:
 * - ShaderProgram created by shader_create() and owned by caller.
 * - All functions take explicit ShaderProgram*; no global state.
 */

/* Shader types */
typedef enum ShaderType {
    SHADER_VERTEX   = 0x8B31,  /* GL_VERTEX_SHADER */
    SHADER_FRAGMENT = 0x8B30,  /* GL_FRAGMENT_SHADER */
    SHADER_GEOMETRY = 0x8DD9   /* GL_GEOMETRY_SHADER */
} ShaderType;

/* Uniform types for validation */
typedef enum UniformType {
    UNIFORM_FLOAT,
    UNIFORM_VEC2,
    UNIFORM_VEC3,
    UNIFORM_VEC4,
    UNIFORM_INT,
    UNIFORM_IVEC2,
    UNIFORM_IVEC3,
    UNIFORM_IVEC4,
    UNIFORM_UINT,
    UNIFORM_UIVEC2,
    UNIFORM_UIVEC3,
    UNIFORM_UIVEC4,
    UNIFORM_BOOL,
    UNIFORM_MAT2,
    UNIFORM_MAT3,
    UNIFORM_MAT4,
    UNIFORM_SAMPLER_1D,
    UNIFORM_SAMPLER_2D,
    UNIFORM_SAMPLER_3D,
    UNIFORM_SAMPLER_CUBE
} UniformType;

/* Opaque shader program handle */
typedef struct ShaderProgram ShaderProgram;

/**
 * @brief Create a shader program from vertex and fragment shader sources.
 *
 * @param vertex_src Vertex shader source code (null-terminated).
 * @param fragment_src Fragment shader source code (null-terminated).
 * @param out_program Pointer to receive created program.
 * @return 0 on success, non-zero on failure (check shader_get_error()).
 */
int shader_create(const char* vertex_src, const char* fragment_src, ShaderProgram** out_program);

/**
 * @brief Create a shader program from files.
 *
 * @param vertex_path Path to vertex shader file.
 * @param fragment_path Path to fragment shader file.
 * @param out_program Pointer to receive created program.
 * @return 0 on success, non-zero on failure.
 */
int shader_create_from_files(const char* vertex_path, const char* fragment_path, ShaderProgram** out_program);

/**
 * @brief Destroy a shader program and free resources.
 *
 * @param program Shader program to destroy (may be NULL).
 */
void shader_destroy(ShaderProgram* program);

/**
 * @brief Bind (use) a shader program.
 *
 * @param program Shader program to bind (NULL to unbind).
 * @return 0 on success, non-zero on failure.
 */
int shader_bind(ShaderProgram* program);

/**
 * @brief Unbind current shader program.
 *
 * @return 0 on success.
 */
int shader_unbind(void);

/**
 * @brief Get last shader error message.
 *
 * @return Error string (valid until next shader operation).
 */
const char* shader_get_error(void);

/* ------------------------------------------------------------------------- */
/* Uniform Setters                                                           */
/* ------------------------------------------------------------------------- */

/**
 * @brief Set a uniform by location (faster than by name).
 *
 * @param program Shader program (must be bound).
 * @param location Uniform location from shader_get_uniform_location().
 * @param type Uniform type.
 * @param count Number of elements (1 for scalars, >1 for arrays).
 * @param value Pointer to value data.
 * @return 0 on success, non-zero on failure.
 */
int shader_set_uniform(ShaderProgram* program, int location, UniformType type, int count, const void* value);

/**
 * @brief Set a uniform by name (caches location on first call).
 *
 * @param program Shader program (must be bound).
 * @param name Uniform name.
 * @param type Uniform type.
 * @param count Number of elements (1 for scalars, >1 for arrays).
 * @param value Pointer to value data.
 * @return 0 on success, non-zero on failure.
 */
int shader_set_uniform_named(ShaderProgram* program, const char* name, UniformType type, int count, const void* value);

/* Convenience uniform setters (by location) */

static inline int shader_set_float(ShaderProgram* prog, int loc, float v)
{
    return shader_set_uniform(prog, loc, UNIFORM_FLOAT, 1, &v);
}

static inline int shader_set_vec3(ShaderProgram* prog, int loc, Vec3 v)
{
    return shader_set_uniform(prog, loc, UNIFORM_VEC3, 1, &v);
}

static inline int shader_set_vec4(ShaderProgram* prog, int loc, Vec4 v)
{
    return shader_set_uniform(prog, loc, UNIFORM_VEC4, 1, &v);
}

static inline int shader_set_mat4(ShaderProgram* prog, int loc, const Mat4* m)
{
    return shader_set_uniform(prog, loc, UNIFORM_MAT4, 1, m->m);
}

static inline int shader_set_int(ShaderProgram* prog, int loc, int v)
{
    return shader_set_uniform(prog, loc, UNIFORM_INT, 1, &v);
}

/* Convenience uniform setters (by name) */

static inline int shader_set_float_named(ShaderProgram* prog, const char* name, float v)
{
    return shader_set_uniform_named(prog, name, UNIFORM_FLOAT, 1, &v);
}

static inline int shader_set_vec3_named(ShaderProgram* prog, const char* name, Vec3 v)
{
    return shader_set_uniform_named(prog, name, UNIFORM_VEC3, 1, &v);
}

static inline int shader_set_vec4_named(ShaderProgram* prog, const char* name, Vec4 v)
{
    return shader_set_uniform_named(prog, name, UNIFORM_VEC4, 1, &v);
}

static inline int shader_set_mat4_named(ShaderProgram* prog, const char* name, const Mat4* m)
{
    return shader_set_uniform_named(prog, name, UNIFORM_MAT4, 1, m->m);
}

static inline int shader_set_int_named(ShaderProgram* prog, const char* name, int v)
{
    return shader_set_uniform_named(prog, name, UNIFORM_INT, 1, &v);
}

/**
 * @brief Get uniform location by name (caches for reuse).
 *
 * @param program Shader program.
 * @param name Uniform name.
 * @return Uniform location, or -1 if not found.
 */
int shader_get_uniform_location(ShaderProgram* program, const char* name);

/**
 * @brief Get attribute location by name.
 *
 * @param program Shader program.
 * @param name Attribute name.
 * @return Attribute location, or -1 if not found.
 */
int shader_get_attrib_location(ShaderProgram* program, const char* name);

/* ------------------------------------------------------------------------- */
/* Built-in Shader Presets                                                   */
/* ------------------------------------------------------------------------- */

/**
 * @brief Create the standard block shader (textured cubes with lighting).
 *
 * @param out_program Pointer to receive created program.
 * @return 0 on success, non-zero on failure.
 */
int shader_create_block_shader(ShaderProgram** out_program);

/**
 * @brief Create a simple color shader (vertex color passthrough).
 *
 * @param out_program Pointer to receive created program.
 * @return 0 on success, non-zero on failure.
 */
int shader_create_color_shader(ShaderProgram** out_program);

/**
 * @brief Create a grid/line shader (for debug grids).
 *
 * @param out_program Pointer to receive created program.
 * @return 0 on success, non-zero on failure.
 */
int shader_create_grid_shader(ShaderProgram** out_program);

/* ------------------------------------------------------------------------- */
/* Standard Uniform Names (for block shader)                                 */
/* ------------------------------------------------------------------------- */

#define SHADER_UNIFORM_VIEW_PROJ      "u_view_proj"
#define SHADER_UNIFORM_VIEW           "u_view"
#define SHADER_UNIFORM_PROJECTION     "u_projection"
#define SHADER_UNIFORM_MODEL          "u_model"
#define SHADER_UNIFORM_NORMAL_MATRIX  "u_normal_matrix"
#define SHADER_UNIFORM_LIGHT_DIR      "u_light_dir"
#define SHADER_UNIFORM_LIGHT_COLOR    "u_light_color"
#define SHADER_UNIFORM_SUN_COLOR      "u_sun_color"
#define SHADER_UNIFORM_SUN_DIR        "u_sun_dir"
#define SHADER_UNIFORM_AMBIENT        "u_ambient"
#define SHADER_UNIFORM_CAMERA_POS     "u_camera_pos"
#define SHADER_UNIFORM_TIME           "u_time"
#define SHADER_UNIFORM_SUN_ANGLE      "u_sun_angle"
#define SHADER_UNIFORM_TEXTURE_ARRAY  "u_texture_array"
#define SHADER_UNIFORM_FOG_COLOR      "u_fog_color"
#define SHADER_UNIFORM_FOG_START      "u_fog_start"
#define SHADER_UNIFORM_FOG_END        "u_fog_end"

#define SHADER_ATTRIB_POSITION        "a_position"
#define SHADER_ATTRIB_NORMAL          "a_normal"
#define SHADER_ATTRIB_TEXCOORD        "a_texcoord"
#define SHADER_ATTRIB_COLOR           "a_color"
#define SHADER_ATTRIB_BLOCK_ID        "a_block_id"
#define SHADER_ATTRIB_FACE_ID         "a_face_id"

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_SHADER_H */
