#include "shader.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Platform-specific OpenGL includes */
#if defined(_WIN32)
    #include <windows.h>
    #include <glad/gl.h>
#else
    #include <glad/gl.h>
#endif

/* ------------------------------------------------------------------------- */
/* Internal Shader Program Structure                                         */
/* ------------------------------------------------------------------------- */

#define SHADER_MAX_UNIFORMS 128
#define SHADER_MAX_ERROR_LEN 1024
#define SHADER_MAX_SOURCE_LEN 65536

typedef struct UniformCacheEntry {
    char name[64];
    int location;
    bool valid;
} UniformCacheEntry;

struct ShaderProgram {
    GLuint id;
    UniformCacheEntry uniforms[SHADER_MAX_UNIFORMS];
    int uniform_count;
    char last_error[SHADER_MAX_ERROR_LEN];
};

static char g_shader_error[SHADER_MAX_ERROR_LEN] = {0};

/* ------------------------------------------------------------------------- */
/* Shader File Loading                                                       */
/* ------------------------------------------------------------------------- */

static bool shader_read_file(const char* path, char* buffer, size_t buffer_size, size_t* out_len) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    if (size < 0 || (size_t)size >= buffer_size) {
        fclose(f);
        return false;
    }
    
    size_t read = fread(buffer, 1, (size_t)size, f);
    fclose(f);
    
    if (read != (size_t)size) return false;
    
    buffer[size] = '\0';
    if (out_len) *out_len = (size_t)size;
    return true;
}

static GLuint shader_compile_from_file(GLenum type, const char* path) {
    char source[SHADER_MAX_SOURCE_LEN];
    if (!shader_read_file(path, source, sizeof(source), NULL)) {
        snprintf(g_shader_error, SHADER_MAX_ERROR_LEN, "Failed to read shader file: %s", path);
        return 0;
    }
    
    GLuint shader = glCreateShader(type);
    const char* src_ptr = source;
    glShaderSource(shader, 1, &src_ptr, NULL);
    glCompileShader(shader);
    
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        GLint log_len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &log_len);
        if (log_len > 0) {
            glGetShaderInfoLog(shader, SHADER_MAX_ERROR_LEN, NULL, g_shader_error);
        }
        glDeleteShader(shader);
        return 0;
    }
    
    return shader;
}

/* ------------------------------------------------------------------------- */
/* Shader Program Creation                                                   */
/* ------------------------------------------------------------------------- */

int shader_create(ShaderType type, ShaderProgram** out_program) {
    if (!out_program) return -1;
    
    ShaderProgram* prog = calloc(1, sizeof(ShaderProgram));
    if (!prog) return -1;
    
    prog->id = 0;
    prog->uniform_count = 0;
    prog->last_error[0] = '\0';
    
    const char* vert_path = NULL;
    const char* frag_path = NULL;
    
    switch (type) {
        case SHADER_BLOCK:
            vert_path = "assets/shaders/block.vert";
            frag_path = "assets/shaders/block.frag";
            break;
        case SHADER_COLOR:
            vert_path = "assets/shaders/color.vert";
            frag_path = "assets/shaders/color.frag";
            break;
        case SHADER_GRID:
            vert_path = "assets/shaders/grid.vert";
            frag_path = "assets/shaders/grid.frag";
            break;
        default:
            free(prog);
            return -1;
    }
    
    GLuint vert = shader_compile_from_file(GL_VERTEX_SHADER, vert_path);
    if (!vert) {
        free(prog);
        return -1;
    }
    
    GLuint frag = shader_compile_from_file(GL_FRAGMENT_SHADER, frag_path);
    if (!frag) {
        glDeleteShader(vert);
        free(prog);
        return -1;
    }
    
    prog->id = glCreateProgram();
    glAttachShader(prog->id, vert);
    glAttachShader(prog->id, frag);
    glLinkProgram(prog->id);
    
    GLint linked = 0;
    glGetProgramiv(prog->id, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint log_len = 0;
        glGetProgramiv(prog->id, GL_INFO_LOG_LENGTH, &log_len);
        if (log_len > 0) {
            glGetProgramInfoLog(prog->id, SHADER_MAX_ERROR_LEN, NULL, g_shader_error);
        }
        glDeleteProgram(prog->id);
        glDeleteShader(vert);
        glDeleteShader(frag);
        free(prog);
        return -1;
    }
    
    glDeleteShader(vert);
    glDeleteShader(frag);
    
    *out_program = prog;
    return 0;
}

void shader_destroy(ShaderProgram* program) {
    if (!program) return;
    if (program->id) {
        glDeleteProgram(program->id);
    }
    free(program);
}

int shader_use(ShaderProgram* program) {
    if (!program || !program->id) return -1;
    glUseProgram(program->id);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Uniform Location Caching                                                  */
/* ------------------------------------------------------------------------- */

static int shader_get_uniform_location_cached(ShaderProgram* program, const char* name) {
    if (!program || !name) return -1;
    
    /* Check cache first */
    for (int i = 0; i < program->uniform_count; i++) {
        if (program->uniforms[i].valid && strcmp(program->uniforms[i].name, name) == 0) {
            return program->uniforms[i].location;
        }
    }
    
    /* Query location */
    GLint loc = glGetUniformLocation(program->id, name);
    
    /* Add to cache if there's space */
    if (program->uniform_count < SHADER_MAX_UNIFORMS) {
        strncpy(program->uniforms[program->uniform_count].name, name, 63);
        program->uniforms[program->uniform_count].name[63] = '\0';
        program->uniforms[program->uniform_count].location = loc;
        program->uniforms[program->uniform_count].valid = true;
        program->uniform_count++;
    }
    
    return loc;
}

/* ------------------------------------------------------------------------- */
/* Uniform Setters                                                           */
/* ------------------------------------------------------------------------- */

int shader_set_mat4(ShaderProgram* program, const char* name, const float* mat) {
    int loc = shader_get_uniform_location_cached(program, name);
    if (loc < 0) return -1;
    glUniformMatrix4fv(loc, 1, GL_FALSE, mat);
    return 0;
}

int shader_set_mat3(ShaderProgram* program, const char* name, const float* mat) {
    int loc = shader_get_uniform_location_cached(program, name);
    if (loc < 0) return -1;
    glUniformMatrix3fv(loc, 1, GL_FALSE, mat);
    return 0;
}

int shader_set_vec3(ShaderProgram* program, const char* name, float x, float y, float z) {
    int loc = shader_get_uniform_location_cached(program, name);
    if (loc < 0) return -1;
    glUniform3f(loc, x, y, z);
    return 0;
}

int shader_set_vec4(ShaderProgram* program, const char* name, float x, float y, float z, float w) {
    int loc = shader_get_uniform_location_cached(program, name);
    if (loc < 0) return -1;
    glUniform4f(loc, x, y, z, w);
    return 0;
}

int shader_set_float(ShaderProgram* program, const char* name, float value) {
    int loc = shader_get_uniform_location_cached(program, name);
    if (loc < 0) return -1;
    glUniform1f(loc, value);
    return 0;
}

int shader_set_int(ShaderProgram* program, const char* name, int value) {
    int loc = shader_get_uniform_location_cached(program, name);
    if (loc < 0) return -1;
    glUniform1i(loc, value);
    return 0;
}

int shader_set_uint(ShaderProgram* program, const char* name, unsigned int value) {
    int loc = shader_get_uniform_location_cached(program, name);
    if (loc < 0) return -1;
    glUniform1ui(loc, value);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Error Reporting                                                           */
/* ------------------------------------------------------------------------- */

const char* shader_get_error(void) {
    return g_shader_error[0] ? g_shader_error : "No error";
}
