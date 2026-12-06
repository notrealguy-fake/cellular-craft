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

