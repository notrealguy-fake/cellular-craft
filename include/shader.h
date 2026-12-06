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

/* Shader program types */
typedef enum ShaderType {
    SHADER_BLOCK = 0,   /* Block rendering with texture array, fog, sunlight */
    SHADER_COLOR,       /* Simple vertex color passthrough */
    SHADER_GRID         /* Debug grid lines */
} ShaderType;

/* Opaque shader program handle */
typedef struct ShaderProgram ShaderProgram;

/**
 * @brief Create a shader program by type (loads from assets/shaders/).
 *
 * @param type Shader type (SHADER_BLOCK, SHADER_COLOR, SHADER_GRID).
 * @param out_program Pointer to receive created program.
 * @return 0 on success, non-zero on failure (check shader_get_error()).
 */
int shader_create(ShaderType type, ShaderProgram** out_program);

/**
 * @brief Destroy shader program and free resources.
 */
void shader_destroy(ShaderProgram* program);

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
/* Shader Program Usage                                                      */
/* ------------------------------------------------------------------------- */

/**
 * @brief Bind a shader program for use.
 *
 * @param program Shader program to bind.
 * @return 0 on success, non-zero on failure.
 */
int shader_use(ShaderProgram* program);

/* ------------------------------------------------------------------------- */
/* Uniform Setters (by name, with location caching)                          */
/* ------------------------------------------------------------------------- */

/**
 * @brief Set a mat4 uniform by name.
 *
 * @param program Shader program (must be bound via shader_use).
 * @param name Uniform name.
 * @param mat Pointer to 16 floats (column-major).
 * @return 0 on success, non-zero on failure.
 */
int shader_set_mat4(ShaderProgram* program, const char* name, const float* mat);

/**
 * @brief Set a mat3 uniform by name.
 *
 * @param program Shader program (must be bound via shader_use).
 * @param name Uniform name.
 * @param mat Pointer to 9 floats (column-major).
 * @return 0 on success, non-zero on failure.
 */
int shader_set_mat3(ShaderProgram* program, const char* name, const float* mat);

/**
 * @brief Set a vec3 uniform by name.
 *
 * @param program Shader program (must be bound via shader_use).
 * @param name Uniform name.
 * @param x, y, z Components of the vector.
 * @return 0 on success, non-zero on failure.
 */
int shader_set_vec3(ShaderProgram* program, const char* name, float x, float y, float z);

/**
 * @brief Set a vec4 uniform by name.
 *
 * @param program Shader program (must be bound via shader_use).
 * @param name Uniform name.
 * @param x, y, z, w Components of the vector.
 * @return 0 on success, non-zero on failure.
 */
int shader_set_vec4(ShaderProgram* program, const char* name, float x, float y, float z, float w);

/**
 * @brief Set a float uniform by name.
 *
 * @param program Shader program (must be bound via shader_use).
 * @param name Uniform name.
 * @param value Float value.
 * @return 0 on success, non-zero on failure.
 */
int shader_set_float(ShaderProgram* program, const char* name, float value);

/**
 * @brief Set an int uniform by name.
 *
 * @param program Shader program (must be bound via shader_use).
 * @param name Uniform name.
 * @param value Integer value.
 * @return 0 on success, non-zero on failure.
 */
int shader_set_int(ShaderProgram* program, const char* name, int value);

/**
 * @brief Set a uint uniform by name.
 *
 * @param program Shader program (must be bound via shader_use).
 * @param name Uniform name.
 * @param value Unsigned integer value.
 * @return 0 on success, non-zero on failure.
 */
int shader_set_uint(ShaderProgram* program, const char* name, unsigned int value);

/* ------------------------------------------------------------------------- */
/* Error Reporting                                                           */
/* ------------------------------------------------------------------------- */

/**
 * @brief Get last shader error message.
 *
 * @return Error string, or "No error" if no error occurred.
 */
const char* shader_get_error(void);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_SHADER_H */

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
