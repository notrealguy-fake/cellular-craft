#include "shader.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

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
/* Shader Source Strings                                                     */
/* ------------------------------------------------------------------------- */

/* Block shader - textured cubes with texture array, fog, and directional sunlight */
static const char* BLOCK_VERTEX_SHADER = 
    "#version 330 core\n"
    "\n"
    "layout(location = 0) in vec3 a_position;\n"
    "layout(location = 1) in vec3 a_normal;\n"
    "layout(location = 2) in vec2 a_texcoord;\n"
    "layout(location = 3) in uint a_block_id;\n"
    "layout(location = 4) in uint a_face_id;\n"
    "\n"
    "uniform mat4 u_view_proj;\n"
    "uniform mat4 u_model;\n"
    "uniform mat3 u_normal_matrix;\n"
    "uniform vec3 u_light_dir;\n"
    "uniform vec3 u_light_color;\n"
    "uniform vec3 u_ambient;\n"
    "uniform vec3 u_camera_pos;\n"
    "uniform float u_time;\n"
    "uniform float u_sun_angle;\n"
    "\n"
    "out vec2 v_texcoord;\n"
    "out vec3 v_normal;\n"
    "out vec3 v_world_pos;\n"
    "out float v_light;\n"
    "out uint v_block_id;\n"
    "out uint v_face_id;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    vec4 world_pos = u_model * vec4(a_position, 1.0);\n"
    "    v_world_pos = world_pos.xyz;\n"
    "    v_texcoord = a_texcoord;\n"
    "    v_block_id = a_block_id;\n"
    "    v_face_id = a_face_id;\n"
    "    \n"
    "    v_normal = normalize(u_normal_matrix * a_normal);\n"
    "    \n    /* Directional sunlight with angle-based intensity */\n"
    "    float sun_intensity = max(dot(v_normal, -u_light_dir), 0.0);\n"
    "    \n    /* Sun angle modulation (dawn/dusk) */\n"
    "    float sun_factor = smoothstep(0.0, 0.2, max(dot(-u_light_dir, vec3(0.0, 1.0, 0.0)), 0.0));\n"
    "    sun_intensity *= sun_factor;\n"
    "    \n    v_light = sun_intensity;\n"
    "    \n    gl_Position = u_view_proj * world_pos;\n"
    "}\n";

static const char* BLOCK_FRAGMENT_SHADER = 
    "#version 330 core\n"
    "\n"
    "in vec2 v_texcoord;\n"
    "in vec3 v_normal;\n"
    "in vec3 v_world_pos;\n"
    "in float v_light;\n"
    "in uint v_block_id;\n"
    "in uint v_face_id;\n"
    "\n"
    "uniform sampler2DArray u_texture_array;\n"
    "uniform vec3 u_light_color;\n"
    "uniform vec3 u_sun_color;\n"
    "uniform vec3 u_ambient;\n"
    "uniform vec3 u_fog_color;\n"
    "uniform float u_fog_start;\n"
    "uniform float u_fog_end;\n"
    "uniform vec3 u_camera_pos;\n"
    "uniform float u_time;\n"
    "uniform vec3 u_sun_dir;\n"
    "\n"
    "out vec4 frag_color;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    /* Sample from texture array using block ID as layer */\n"
    "    vec4 tex_color = texture(u_texture_array, vec3(v_texcoord, float(v_block_id)));\n"
    "    \n    /* Alpha test for transparent blocks */\n"
    "    if (tex_color.a < 0.1) discard;\n"
    "    \n    /* Sunlight calculation */\n    "    float sun_factor = max(dot(v_normal, -u_sun_dir), 0.0);\n"
    "    vec3 sunlight = u_sun_color * v_light * sun_factor;\n"
    "    \n    /* Ambient + Sunlight */\n"
    "    vec3 light = u_ambient + sunlight;\n"
    "    \n    /* Block face shading (subtle face-based shading) */\n"
    "    float face_shade = 1.0;\n"
    "    if (v_face_id == 0u) face_shade = 0.5;      /* Bottom */\n"
    "    else if (v_face_id == 1u) face_shade = 1.0;  /* Top */\n"
    "    else if (v_face_id == 2u || v_face_id == 3u) face_shade = 0.8;  /* North/South */\n"
    "    else face_shade = 0.6;                       /* East/West */\n"
    "    \n    vec3 color = tex_color.rgb * light * face_shade;\n"
    "    \n    /* Exponential fog with height-based density */\n"
    "    float dist = length(v_world_pos - u_camera_pos);\n"
    "    float height_factor = smoothstep(-10.0, 100.0, v_world_pos.y);\n"
    "    float fog_density = 0.003 * (1.0 - height_factor * 0.5);\n"
    "    float fog_factor = 1.0 - exp(-fog_density * dist * dist);\n"
    "    fog_factor = clamp(fog_factor, 0.0, 1.0);\n"
    "    \n    /* Sky color blending at horizon */\n"
    "    float horizon = dot(normalize(v_world_pos - u_camera_pos), vec3(0.0, 1.0, 0.0));\n"
    "    vec3 sky_color = mix(u_fog_color, vec3(0.5, 0.7, 1.0), smoothstep(-0.1, 0.3, horizon));\n"
    "    \n"
    "    color = mix(color, sky_color, fog_factor);\n"
    "    \n    frag_color = vec4(color, tex_color.a);\n"
    "}\n";

/* Simple color shader - vertex color passthrough */
static const char* COLOR_VERTEX_SHADER = 
    "#version 330 core\n"
    "\n"
    "layout(location = 0) in vec3 a_position;\n"
    "layout(location = 1) in vec4 a_color;\n"
    "\n"
    "uniform mat4 u_view_proj;\n"
    "uniform mat4 u_model;\n"
    "\n"
    "out vec4 v_color;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    gl_Position = u_view_proj * u_model * vec4(a_position, 1.0);\n"
    "    v_color = a_color;\n"
    "}\n";

static const char* COLOR_FRAGMENT_SHADER = 
    "#version 330 core\n"
    "\n"
    "in vec4 v_color;\n"
    "out vec4 frag_color;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    frag_color = v_color;\n"
    "}\n";

/* Grid shader - for debug grid lines */
static const char* GRID_VERTEX_SHADER = 
    "#version 330 core\n"
    "\n"
    "layout(location = 0) in vec3 a_position;\n"
    "layout(location = 1) in vec4 a_color;\n"
    "\n"
    "uniform mat4 u_view_proj;\n"
    "\n"
    "out vec4 v_color;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    gl_Position = u_view_proj * vec4(a_position, 1.0);\n"
    "    v_color = a_color;\n"
    "}\n";

static const char* GRID_FRAGMENT_SHADER = 
    "#version 330 core\n"
    "\n"
    "in vec4 v_color;\n"
    "out vec4 frag_color;\n"
    "\n"
    "void main()\n"
    "{\n"
    "    frag_color = v_color;\n"
    "}\n";

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static void shader_set_error(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(g_shader_error, SHADER_MAX_ERROR_LEN, fmt, args);
    va_end(args);
}

static GLuint shader_compile(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLchar info_log[1024];
        glGetShaderInfoLog(shader, 1024, NULL, info_log);
        shader_set_error("Shader compilation failed: %s", info_log);
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

static GLuint shader_link(GLuint vertex, GLuint fragment)
{
    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);

    GLint success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        GLchar info_log[1024];
        glGetProgramInfoLog(program, 1024, NULL, info_log);
        shader_set_error("Shader linking failed: %s", info_log);
        glDeleteProgram(program);
        return 0;
    }

    return program;
}

static int shader_find_uniform_cache(ShaderProgram* prog, const char* name)
{
    for (int i = 0; i < prog->uniform_count; i++) {
        if (prog->uniforms[i].valid && strcmp(prog->uniforms[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

int shader_create(const char* vertex_src, const char* fragment_src, ShaderProgram** out_program)
{
    if (!vertex_src || !fragment_src || !out_program) return -1;

    GLuint vertex = shader_compile(GL_VERTEX_SHADER, vertex_src);
    if (!vertex) return -1;

    GLuint fragment = shader_compile(GL_FRAGMENT_SHADER, fragment_src);
    if (!fragment) {
        glDeleteShader(vertex);
        return -1;
    }

    GLuint program = shader_link(vertex, fragment);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (!program) return -1;

    ShaderProgram* prog = calloc(1, sizeof(ShaderProgram));
    if (!prog) {
        glDeleteProgram(program);
        return -1;
    }

    prog->id = program;
    prog->uniform_count = 0;

    *out_program = prog;
    return 0;
}

int shader_create_from_files(const char* vertex_path, const char* fragment_path, ShaderProgram** out_program)
{
    FILE* f = fopen(vertex_path, "rb");
    if (!f) {
        shader_set_error("Failed to open vertex shader: %s", vertex_path);
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long vlen = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* vsrc = malloc(vlen + 1);
    fread(vsrc, 1, vlen, f);
    vsrc[vlen] = '\0';
    fclose(f);

    f = fopen(fragment_path, "rb");
    if (!f) {
        free(vsrc);
        shader_set_error("Failed to open fragment shader: %s", fragment_path);
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long flen = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* fsrc = malloc(flen + 1);
    fread(fsrc, 1, flen, f);
    fsrc[flen] = '\0';
    fclose(f);

    int result = shader_create(vsrc, fsrc, out_program);
    free(vsrc);
    free(fsrc);
    return result;
}

void shader_destroy(ShaderProgram* prog)
{
    if (!prog) return;
    if (prog->id) {
        glDeleteProgram(prog->id);
    }
    free(prog);
}

int shader_bind(ShaderProgram* prog)
{
    if (!prog) {
        glUseProgram(0);
        return 0;
    }
    glUseProgram(prog->id);
    return 0;
}

int shader_unbind(void)
{
    glUseProgram(0);
    return 0;
}

const char* shader_get_error(void)
{
    return g_shader_error;
}

int shader_set_uniform(ShaderProgram* prog, int location, UniformType type, int count, const void* value)
{
    if (!prog || location < 0) return -1;

    switch (type) {
        case UNIFORM_FLOAT:
            glUniform1fv(location, count, (const GLfloat*)value);
            break;
        case UNIFORM_VEC2:
            glUniform2fv(location, count, (const GLfloat*)value);
            break;
        case UNIFORM_VEC3:
            glUniform3fv(location, count, (const GLfloat*)value);
            break;
        case UNIFORM_VEC4:
            glUniform4fv(location, count, (const GLfloat*)value);
            break;
        case UNIFORM_INT:
            glUniform1iv(location, count, (const GLint*)value);
            break;
        case UNIFORM_IVEC2:
            glUniform2iv(location, count, (const GLint*)value);
            break;
        case UNIFORM_IVEC3:
            glUniform3iv(location, count, (const GLint*)value);
            break;
        case UNIFORM_IVEC4:
            glUniform4iv(location, count, (const GLint*)value);
            break;
        case UNIFORM_BOOL:
            glUniform1iv(location, count, (const GLint*)value);
            break;
        case UNIFORM_MAT4:
            glUniformMatrix4fv(location, count, GL_FALSE, (const GLfloat*)value);
            break;
        default:
            return -1;
    }
    return 0;
}

int shader_set_uniform_named(ShaderProgram* prog, const char* name, UniformType type, int count, const void* value)
{
    if (!prog || !name) return -1;

    int cache_idx = shader_find_uniform_cache(prog, name);
    int location;

    if (cache_idx >= 0) {
        location = prog->uniforms[cache_idx].location;
    } else {
        location = glGetUniformLocation(prog->id, name);
        if (location < 0) {
            /* Uniform not found or optimized out - not an error */
            return 0;
        }
        if (prog->uniform_count < SHADER_MAX_UNIFORMS) {
            strncpy(prog->uniforms[prog->uniform_count].name, name, 63);
            prog->uniforms[prog->uniform_count].name[63] = '\0';
            prog->uniforms[prog->uniform_count].location = location;
            prog->uniforms[prog->uniform_count].valid = true;
            prog->uniform_count++;
        }
    }

    return shader_set_uniform(prog, location, type, count, value);
}

int shader_get_uniform_location(ShaderProgram* prog, const char* name)
{
    if (!prog || !name) return -1;

    int cache_idx = shader_find_uniform_cache(prog, name);
    if (cache_idx >= 0) {
        return prog->uniforms[cache_idx].location;
    }

    int location = glGetUniformLocation(prog->id, name);
    if (location >= 0 && prog->uniform_count < SHADER_MAX_UNIFORMS) {
        strncpy(prog->uniforms[prog->uniform_count].name, name, 63);
        prog->uniforms[prog->uniform_count].name[63] = '\0';
        prog->uniforms[prog->uniform_count].location = location;
        prog->uniforms[prog->uniform_count].valid = true;
        prog->uniform_count++;
    }
    return location;
}

int shader_get_attrib_location(ShaderProgram* prog, const char* name)
{
    if (!prog || !name) return -1;
    return glGetAttribLocation(prog->id, name);
}

/* ------------------------------------------------------------------------- */
/* Built-in Shader Presets                                                   */
/* ------------------------------------------------------------------------- */

int shader_create_block_shader(ShaderProgram** out_program)
{
    return shader_create(BLOCK_VERTEX_SHADER, BLOCK_FRAGMENT_SHADER, out_program);
}

int shader_create_color_shader(ShaderProgram** out_program)
{
    return shader_create(COLOR_VERTEX_SHADER, COLOR_FRAGMENT_SHADER, out_program);
}

int shader_create_grid_shader(ShaderProgram** out_program)
{
    return shader_create(GRID_VERTEX_SHADER, GRID_FRAGMENT_SHADER, out_program);
}
