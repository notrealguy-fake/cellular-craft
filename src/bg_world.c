#include "bg_world.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <time.h>

/* Platform-specific OpenGL includes */
#if defined(_WIN32)
    #include <windows.h>
    #include <GL/gl.h>
    #include <GL/glu.h>
#else
    #include <GL/gl.h>
    #include <GL/glu.h>
#endif

/* ------------------------------------------------------------------------- */
/* Internal Constants                                                        */
/* ------------------------------------------------------------------------- */

#define BG_CHUNK_VOLUME (BG_WORLD_CHUNK_SIZE * BG_WORLD_HEIGHT * BG_WORLD_CHUNK_SIZE)
#define BG_CHUNK_INDEX(x, y, z) ((y * BG_WORLD_CHUNK_SIZE * BG_WORLD_CHUNK_SIZE) + (z * BG_WORLD_CHUNK_SIZE) + (x))

#define CLOUD_HEIGHT 120.0f
#define CLOUD_LAYER_COUNT 3
#define CLOUD_SPEED 2.0f
#define WATER_LEVEL 62.0f

#define NOISE_SEED 12345

/* ------------------------------------------------------------------------- */
/* Fast Noise Implementation (Simplex/Perlin-like)                           */
/* ------------------------------------------------------------------------- */

static uint32_t noise_seed = NOISE_SEED;

static inline uint32_t noise_hash(uint32_t x, uint32_t y, uint32_t z) {
    uint32_t n = x * 73856093 ^ y * 19349663 ^ z * 83492791 ^ NOISE_SEED;
    n = (n ^ (n >> 13)) * 0x5BD1E995;
    n = (n ^ (n >> 15)) * 0x5BD1E995;
    return n ^ (n >> 15);
}

static float noise_grad(int hash, float x, float y, float z) {
    int h = hash & 15;
    float u = h < 8 ? x : y;
    float v = h < 4 ? y : (h == 12 || h == 14 ? x : z);
    return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

static float noise_perlin(float x, float y, float z) {
    int X = (int)floorf(x) & 255;
    int Y = (int)floorf(y) & 255;
    int Z = (int)floorf(z) & 255;
    
    x -= floorf(x);
    y -= floorf(y);
    z -= floorf(z);
    
    float u = x * x * x * (x * (x * 6 - 15) + 10);
    float v = y * y * y * (y * (y * 6 - 15) + 10);
    float w = z * z * z * (z * (z * 6 - 15) + 10);
    
    int A = noise_hash(X, Y, Z);
    int B = noise_hash(X + 1, Y, Z);
    int C = noise_hash(X, Y + 1, Z);
    int D = noise_hash(X + 1, Y + 1, Z);
    int E = noise_hash(X, Y, Z + 1);
    int F = noise_hash(X + 1, Y, Z + 1);
    int G = noise_hash(X, Y + 1, Z + 1);
    int H = noise_hash(X + 1, Y + 1, Z + 1);
    
    float n000 = noise_grad(A, x, y, z);
    float n001 = noise_grad(A, x, y, z - 1);
    float n010 = noise_grad(A, x, y - 1, z);
    float n011 = noise_grad(A, x, y - 1, z - 1);
    float n100 = noise_grad(B, x - 1, y, z);
    float n101 = noise_grad(B, x - 1, y, z - 1);
    float n110 = noise_grad(B, x - 1, y - 1, z);
    float n111 = noise_grad(B, x - 1, y - 1, z - 1);
    float n000 = noise_grad(E, x, y, z + 1);
    float n001 = noise_grad(E, x, y, z);
    float n010 = noise_grad(E, x, y - 1, z + 1);
    float n011 = noise_grad(E, x, y - 1, z);
    float n100 = noise_grad(F, x - 1, y, z + 1);
    float n101 = noise_grad(F, x - 1, y, z);
    float n110 = noise_grad(F, x - 1, y - 1, z + 1);
    float n111 = noise_grad(F, x - 1, y - 1, z);
    
    float x1 = lerp(n000, n100, u);
    float x2 = lerp(n010, n110, u);
    float y1 = lerp(n001, n101, u);
    float y2 = lerp(n011, n111, u);
    float z1 = lerp(x1, y1, v);
    float z2 = lerp(x2, y2, v);
    
    return lerp(z1, z2, w);
}

static float noise_octaves(float x, float y, float z, int octaves, float persistence, float scale) {
    float total = 0;
    float frequency = scale;
    float amplitude = 1.0f;
    float max_value = 0.0f;
    
    for (int i = 0; i < octaves; i++) {
        total += noise_perlin(x * frequency, y * frequency, z * frequency) * amplitude;
        max_value += amplitude;
        amplitude *= persistence;
        frequency *= 2.0f;
    }
    return total / max_value;
}

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static inline size_t chunk_block_index(int x, int y, int z) {
    return (size_t)y * BG_WORLD_CHUNK_SIZE * BG_WORLD_CHUNK_SIZE + 
           (size_t)z * BG_WORLD_CHUNK_SIZE + x;
}

static inline BgChunk* bg_world_find_chunk(BgWorld* world, int32_t chunk_x, int32_t chunk_z) {
    for (int i = 0; i < world->chunk_count; i++) {
        if (world->chunks[i].chunk_x == chunk_x && world->chunks[i].chunk_z == chunk_z) {
            return &world->chunks[i];
        }
    }
    return NULL;
}

static BgChunk* bg_world_get_or_create_chunk(BgWorld* world, int32_t chunk_x, int32_t chunk_z) {
    BgChunk* chunk = bg_world_find_chunk(world, chunk_x, chunk_z);
    if (chunk) return chunk;
    
    if (world->chunk_count >= BG_WORLD_MAX_CHUNKS) return NULL;
    
    BgChunk* chunk = &world->chunks[world->chunk_count++];
    chunk->chunk_x = chunk_x;
    chunk->chunk_z = chunk_z;
    chunk->generated = false;
    chunk->dirty = false;
    chunk->mesh_vao = 0;
    chunk->mesh_vbo = 0;
    chunk->mesh_ebo = 0;
    chunk->index_count = 0;
    chunk->mesh_dirty = true;
    memset(chunk->blocks, 0, BG_CHUNK_VOLUME);
    memset(chunk->block_light, 0, BG_CHUNK_VOLUME);
    memset(chunk->sky_light, 0, BG_CHUNK_VOLUME);
    return chunk;
}

/* ------------------------------------------------------------------------- */
/* Procedural Terrain Generation                                             */
/* ------------------------------------------------------------------------- */

static float terrain_height_at(BgWorld* world, float x, float z) {
    float scale = 0.01f;
    float continental = noise_octaves(x * scale * 0.5f, 0, z * scale * 0.5f, 4, 0.5f, 1.0f);
    float detail = noise_octaves(x * scale * 2.0f, 0, z * scale * 2.0f, 4, 0.5f, 1.0f);
    float erosion = noise_octaves(x * scale * 0.25f, 0, z * scale * 0.25f, 2, 0.5f, 1.0f);
    
    float height = continental * 40.0f + detail * 10.0f + erosion * 20.0f;
    
    /* River carving */
    float river = noise_octaves(x * scale * 4.0f, 0, z * scale * 4.0f, 2, 0.5f, 1.0f);
    if (river < -0.85f) {
        height = fminf(height, WATER_LEVEL + 2.0f);
    }
    
    /* Ocean floor */
    float ocean = noise_octaves(x * scale * 0.1f, 0, z * scale * 0.1f, 2, 0.5f, 1.0f);
    if (ocean < -0.5f) {
        height = fminf(height, WATER_LEVEL - 10.0f - ocean * 20.0f);
    }
    
    return height + WATER_LEVEL;
}

static void bg_chunk_generate_terrain(BgWorld* world, BgChunk* chunk) {
    int32_t cx = chunk->chunk_x * BG_WORLD_CHUNK_SIZE;
    int32_t cz = chunk->chunk_z * BG_WORLD_CHUNK_SIZE;
    int32_t sea = WATER_LEVEL;
    
    for (int lx = 0; lx < BG_WORLD_CHUNK_SIZE; lx++) {
        for (int lz = 0; lz < BG_WORLD_CHUNK_SIZE; lz++) {
            int32_t wx = cx + lx;
            int32_t wz = cz + lz;
            
            float height = terrain_height_at(NULL, wx, wz);
            int top_y = (int)floorf(height);
            
            for (int ly = 0; ly < BG_WORLD_HEIGHT; ly++) {
                size_t idx = chunk_block_index(lx, ly, lz);
                
                if (ly > top_y) {
                    if (ly <= WATER_LEVEL) {
                        chunk->blocks[idx] = BG_BLOCK_WATER;
                        chunk->sky_light[idx] = 15;
                    } else {
                        chunk->blocks[idx] = BG_BLOCK_AIR;
                        chunk->sky_light[idx] = 15;
                    }
                } else if (ly == top_y) {
                    if (top_y >= sea) {
                        chunk->blocks[idx] = BG_BLOCK_GRASS_TOP;
                    } else {
                        chunk->blocks[idx] = BG_BLOCK_SAND;
                    }
                    chunk->sky_light[idx] = 15;
                } else if (ly >= top_y - 3) {
                    if (top_y >= sea) {
                        chunk->blocks[idx] = BG_BLOCK_DIRT;
                    } else {
                        chunk->blocks[idx] = BG_BLOCK_SAND;
                    }
                    chunk->sky_light[idx] = (uint8_t)fmaxf(0, 15 - (top_y - ly) * 2);
                } else if (ly > 0) {
                    float depth = top_y - ly;
                    if (depth < 10) {
                        chunk->blocks[idx] = BG_BLOCK_STONE;
                    } else if (depth < 20) {
                        float ore_noise = noise_perlin(lx * 0.1f, ly * 0.1f, lz * 0.1f);
                        if (ore_noise > 0.9f) {
                            chunk->blocks[idx] = BG_BLOCK_COAL_ORE;
                        } else if (ore_noise > 0.95f && ly < 30) {
                            chunk->blocks[idx] = BG_BLOCK_IRON_ORE;
                        } else if (ore_noise > 0.98f && ly < 20) {
                            chunk->blocks[idx] = BG_BLOCK_GOLD_ORE;
                        } else if (ore_noise > 0.99f && ly < 16) {
                            chunk->blocks[idx] = BG_BLOCK_DIAMOND_ORE;
                        } else {
                            chunk->blocks[idx] = BG_BLOCK_STONE;
                        }
                    } else {
                        chunk->blocks[idx] = BG_BLOCK_STONE;
                    }
                    chunk->sky_light[idx] = (uint8_t)fmaxf(0, 15 - (top_y - ly));
                } else {
                    chunk->blocks[idx] = BG_BLOCK_STONE;
                    chunk->sky_light[idx] = 0;
                }
                
                chunk->block_light[idx] = 0;
            }
        }
    }
    
    chunk->generated = true;
    chunk->dirty = true;
}

static void bg_chunk_generate_trees(BgWorld* world, BgChunk* chunk) {
    int32_t cx = chunk->chunk_x * BG_WORLD_CHUNK_SIZE;
    int32_t cz = chunk->chunk_z * BG_WORLD_CHUNK_SIZE;
    
    for (int lx = 2; lx < BG_WORLD_CHUNK_SIZE - 2; lx++) {
        for (int lz = 2; lz < BG_WORLD_CHUNK_SIZE - 2; lz++) {
            int32_t wx = cx + lx;
            int32_t wz = cz + lz;
            
            float tree_noise = noise_perlin(wx * 0.05f, 0, wz * 0.05f);
            if (tree_noise > 0.92f) {
                /* Find surface */
                for (int ly = BG_WORLD_HEIGHT - 1; ly > 0; ly--) {
                    size_t idx = chunk_block_index(lx, ly, lz);
                    if (chunk->blocks[idx] == BG_BLOCK_GRASS_TOP) {
                        /* Generate tree trunk */
                        for (int h = 1; h <= 5; h++) {
                            if (ly + h < BG_WORLD_HEIGHT) {
                                size_t t_idx = chunk_block_index(lx, ly + h, lz);
                                chunk->blocks[t_idx] = BG_BLOCK_LOG;
                                chunk->sky_light[t_idx] = 15;
                            }
                        }
                        /* Generate leaves */
                        for (int dy = 3; dy <= 5; dy++) {
                            for (int dx = -2; dx <= 2; dx++) {
                                for (int dz = -2; dz <= 2; dz++) {
                                    if (dx*dx + dz*dz <= 4) {
                                        int lx2 = lx + dx;
                                        int lz2 = lz + dz;
                                        int ly2 = ly + dy;
                                        if (lx2 >= 0 && lx2 < BG_WORLD_CHUNK_SIZE &&
                                            lz2 >= 0 && lz2 < BG_WORLD_CHUNK_SIZE &&
                                            ly2 < BG_WORLD_CHUNK_SIZE) {
                                            size_t l_idx = chunk_block_index(lx2, ly2, lz2);
                                            if (chunk->blocks[l_idx] == BG_BLOCK_AIR) {
                                                chunk->blocks[l_idx] = BG_BLOCK_LEAVES;
                                                chunk->sky_light[l_idx] = 15;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            }
        }
    }
}

/* ------------------------------------------------------------------------- */
/* World Creation & Destruction                                              */
/* ------------------------------------------------------------------------- */

int bg_world_create(BgWorld** out_world) {
    if (!out_world) return -1;
    
    BgWorld* world = calloc(1, sizeof(BgWorld));
    if (!world) return -1;
    
    /* Default camera parameters */
    world->camera_pos = (Vec3){0, 100, 0};
    world->camera_target = (Vec3){0, 0, 0};
    world->yaw = 0.0f;
    world->pitch = -0.3f;
    world->roll = 0.0f;
    world->fov = 70.0f;
    
    world->yaw_speed = 0.2f;          /* ~11 deg/sec */
    world->pitch_amplitude = 0.07f;   /* ~4 degrees */
    world->pitch_frequency = 0.15f;   /* 0.15 Hz */
    world->orbit_radius = 50.0f;
    world->orbit_speed = 0.05f;       /* Slow orbit */
    world->time = 0.0f;
    
    world->sun_direction = vec3_norm(vec3(-0.5f, -1.0f, -0.3f));
    world->sun_color = vec3(1.0f, 0.95f, 0.85f);
    world->ambient_color = vec3(0.3f, 0.35f, 0.4f);
    world->fog_color = vec3(0.53f, 0.81f, 0.92f);
    world->fog_density = 0.003f;
    world->fog_start = 50.0f;
    world->fog_end = 300.0f;
    
    world->use_cubemap_fallback = false;
    world->time = 0.0f;
    
    /* Generate initial chunks around origin */
    for (int cz = -1; cz <= 1; cz++) {
        for (int cx = -1; cx <= 1; cx++) {
            BgChunk* chunk = bg_world_get_or_create_chunk(NULL, cx, cz);
            if (chunk) {
                chunk->generated = true;
            }
        }
    }
    
    *out_world = world;
    return 0;
}

void bg_world_destroy(BgWorld* world) {
    if (!world) return;
    
    for (int i = 0; i < world->chunk_count; i++) {
        BgChunk* chunk = &world->chunks[i];
        if (chunk->mesh_vao) {
            glDeleteVertexArrays(1, &chunk->mesh_vao);
            glDeleteBuffers(1, &chunk->mesh_vbo);
            glDeleteBuffers(1, &chunk->mesh_ebo);
        }
    }
    
    if (world->sky_vao) glDeleteVertexArrays(1, &world->sky_vao);
    if (world->sky_vbo) glDeleteBuffers(1, &world->sky_vbo);
    if (world->cloud_vao) glDeleteVertexArrays(1, &world->cloud_vao);
    if (world->cloud_vbo) glDeleteBuffers(1, &world->cloud_vbo);
    
    free(world);
}

/* ------------------------------------------------------------------------- */
/* Camera Animation                                                          */
/* ------------------------------------------------------------------------- */

void bg_world_update(BgWorld* world, float dt) {
    if (!world) return;
    
    world->time += dt;
    
    /* Update camera yaw (continuous rotation) */
    world->yaw += world->yaw_speed * dt;
    if (world->yaw > 2 * M_PI) world->yaw -= 2 * M_PI;
    
    /* Update pitch with sinusoidal bobbing */
    world->pitch = world->pitch_base + world->pitch_amplitude * sinf(world->time * world->pitch_frequency * 2 * M_PI);
    
    /* Update orbit position */
    float orbit_angle = world->time * world->orbit_speed;
    world->camera_pos.x = world->orbit_radius * cosf(orbit_angle);
    world->camera_pos.z = world->orbit_radius * sinf(orbit_angle);
    world->camera_pos.y = world->orbit_height;
    
    /* Camera looks at origin */
    world->camera_target = (Vec3){0, 0, 0};
    
    /* Update cloud animation */
    world->cloud_time += dt * CLOUD_SPEED;
    world->water_time += dt * 2.0f;
    world->time += dt;
}

void bg_world_set_camera_params(BgWorld* world, float yaw_speed, float pitch_amplitude, 
                                 float pitch_frequency, float orbit_radius, float orbit_speed) {
    if (!world) return;
    world->yaw_speed = yaw_speed;
    world->pitch_amplitude = pitch_amplitude;
    world->pitch_frequency = pitch_frequency;
    world->orbit_radius = orbit_radius;
    world->orbit_speed = orbit_speed;
}

void bg_world_set_cubemap_fallback(BgWorld* world, bool use_cubemap) {
    if (world) world->use_cubemap_fallback = use_cubemap;
}

void bg_world_set_cubemap(BgWorld* world, GLuint cubemap_texture) {
    if (world) world->cubemap_texture = cubemap_texture;
}

/* ------------------------------------------------------------------------- */
/* Camera Uniforms                                                           */
/* ------------------------------------------------------------------------- */

void bg_world_get_camera_uniforms(const BgWorld* world, BgCameraUniforms* out_uniforms) {
    if (!world || !out_uniforms) return;
    
    Vec3 forward = vec3_norm(vec3_sub(world->camera_target, world->camera_pos));
    Vec3 right = vec3_norm(vec3_cross(forward, (Vec3){0, 1, 0}));
    Vec3 up = vec3_cross(right, forward);
    
    /* View matrix */
    Mat4 view = mat4_identity();
    view.m[0] = right.x;   view.m[4] = right.y;   view.m[8] = right.z;   view.m[12] = 0;
    view.m[1] = up.x;      view.m[5] = up.y;      view.m[9] = up.z;      view.m[13] = 0;
    view.m[2] = -forward.x; view.m[6] = -forward.y; view.m[10] = -forward.z; view.m[14] = 0;
    view.m[3] = -vec3_dot(right, world->camera_pos);
    view.m[7] = -vec3_dot(up, world->camera_pos);
    view.m[11] = -vec3_dot(forward, world->camera_pos);
    view.m[15] = 1.0f;
    
    /* Projection matrix */
    float aspect = 16.0f / 9.0f;
    float fov_rad = world->fov * M_PI / 180.0f;
    float tan_half_fov = tanf(fov_rad * 0.5f);
    float znear = 0.05f, zfar = 1000.0f;
    
    Mat4 proj = mat4_identity();
    proj.m[0] = 1.0f / (aspect * tan_half_fov);
    proj.m[5] = 1.0f / tan_half_fov;
    proj.m[10] = -(zfar + znear) / (zfar - znear);
    proj.m[11] = -1.0f;
    proj.m[14] = -(2.0f * zfar * znear) / (zfar - znear);
    proj.m[15] = 0.0f;
    
    Mat4 view_proj = mat4_mul(&proj, &view);
    
    out_uniforms->view = view;
    out_uniforms->projection = proj;
    out_uniforms->view_proj = view_proj;
    out_uniforms->camera_pos = world->camera_pos;
    out_uniforms->sun_direction = world->sun_direction;
    out_uniforms->sun_color = world->sun_color;
    out_uniforms->ambient = world->ambient_color;
    out_uniforms->fog_color = world->fog_color;
    out_uniforms->fog_density = world->fog_density;
    out_uniforms->fog_start = world->fog_start;
    out_uniforms->fog_end = world->fog_end;
    out_uniforms->time = world->time;
}

void bg_world_get_camera_uniforms(const BgWorld* world, BgCameraUniforms* out_uniforms) {
    /* Already defined above */
}

Vec3 bg_world_get_camera_pos(const BgWorld* world) {
    return world ? world->camera_pos : (Vec3){0, 0, 0};
}

Vec3 bg_world_get_camera_dir(const BgWorld* world) {
    if (!world) return (Vec3){0, 0, -1};
    return vec3_norm(vec3_sub(world->camera_target, world->camera_pos));
}

bool bg_world_is_cubemap_fallback(const BgWorld* world) {
    return world ? world->use_cubemap_fallback : false;
}

float bg_world_get_time(const BgWorld* world) {
    return world ? world->time : 0.0f;
}

/* ------------------------------------------------------------------------- */
/* Sky & Atmosphere                                                          */
/* ------------------------------------------------------------------------- */

int bg_sky_init(BgWorld* world) {
    if (!world) return -1;
    
    /* Create sky VAO/VBO for full-screen quad */
    float sky_vertices[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
    };
    
    GLuint indices[] = {0, 1, 2, 0, 2, 3};
    
    glGenVertexArrays(1, &world->sky_vao);
    glGenBuffers(1, &world->sky_vbo);
    
    glBindVertexArray(world->sky_vao);
    glBindBuffer(GL_ARRAY_BUFFER, world->sky_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(sky_vertices), sky_vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    
    GLuint ebo;
    glGenBuffers(1, &ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    
    glBindVertexArray(0);
    return 0;
}

int bg_clouds_init(BgWorld* world) {
    if (!world) return -1;
    
    /* Generate cloud vertices (billboards at cloud height) */
    const int cloud_count = 200;
    const float cloud_height = CLOUD_HEIGHT;
    const float cloud_spread = 500.0f;
    
    size_t vertex_count = cloud_count * 4;
    float* vertices = malloc(vertex_count * 4 * sizeof(float));  /* x, y, z, tex */
    if (!vertices) return -1;
    
    srand((unsigned)time(NULL));
    int v = 0;
    for (int i = 0; i < cloud_count; i++) {
        float cx = (rand() / (float)RAND_MAX - 0.5f) * cloud_spread * 2;
        float cz = (rand() / (float)RAND_MAX - 0.5f) * cloud_spread * 2;
        float cy = cloud_height + (rand() / (float)RAND_MAX) * 20.0f;
        float size = 20.0f + (rand() / (float)RAND_MAX) * 30.0f;
        
        /* Billboard quad */
        float hw = size * 0.5f;
        float hh = size * 0.3f;
        float vertices[] = {
            -hw, -hh, 0, 0, 0,
             hw, -hh, 0, 1, 0,
             hw,  hh, 0, 1, 1,
            -hw,  hh, 0, 0, 1,
        };
        memcpy(&vertices[v], vertices, 20 * sizeof(float));
        v += 20;
    }
    
    world->cloud_vertex_count = cloud_count * 4;
    
    glGenVertexArrays(1, &world->cloud_vao);
    glGenBuffers(1, &world->cloud_vbo);
    
    glBindVertexArray(world->cloud_vao);
    glGenBuffers(1, &world->cloud_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, world->cloud_vbo);
    glBufferData(GL_ARRAY_BUFFER, vertex_count * 5 * sizeof(float), vertices, GL_STATIC_DRAW);
    
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    
    glBindVertexArray(0);
    free(vertices);
    
    return 0;
}

int bg_water_init(BgWorld* world) {
    (void)world;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Rendering                                                                  */
/* ------------------------------------------------------------------------- */

void bg_sky_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms) {
    if (!world || !world->sky_vao) return;
    
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    
    glBindVertexArray(world->sky_vao);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void bg_clouds_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms) {
    if (!world || !world->cloud_vao || world->cloud_vertex_count == 0) return;
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    
    glBindVertexArray(world->cloud_vao);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)world->cloud_vertex_count);
    glBindVertexArray(0);
    
    glDepthMask(GL_TRUE);
}

void bg_water_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms) {
    (void)world;
    (void)camera_uniforms;
    /* Water rendering placeholder */
}

void bg_sky_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms) {
    (void)camera_uniforms;
    if (!world || !world->sky_vao) return;
    
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    
    glBindVertexArray(world->sky_vao);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void bg_clouds_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms) {
    (void)camera_uniforms;
    if (!world || !world->cloud_vao || world->cloud_vertex_count == 0) return;
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    
    glBindVertexArray(world->cloud_vao);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)world->cloud_vertex_count);
    glBindVertexArray(0);
    
    glDepthMask(GL_TRUE);
}

void bg_water_render(const BgWorld* world, const BgCameraUniforms* camera_uniforms) {
    (void)world; (void)camera_uniforms;
    /* Water rendering placeholder */
}

void bg_world_render(const BgWorld* world, BgCameraUniforms* camera_uniforms) {
    if (!world) return;
    
    /* Get camera uniforms */
    BgCameraUniforms uniforms;
    bg_world_get_camera_uniforms(world, &uniforms);
    if (camera_uniforms) *camera_uniforms = uniforms;
    
    /* Clear */
    glClearColor(0.53f, 0.81f, 0.92f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    /* Render sky */
    bg_sky_render(world, &uniforms);
    
    /* Render clouds */
    bg_clouds_render(world, &uniforms);
    
    /* Render water */
    bg_water_render(world, &uniforms);
    
    /* Render chunks (placeholder) */
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    
    for (int i = 0; i < BG_WORLD_MAX_CHUNKS; i++) {
        BgChunk* chunk = (BgChunk*)world->chunks; /* Placeholder */
        if (chunk->mesh_vao && chunk->index_count > 0) {
            glBindVertexArray(chunk->mesh_vao);
            glDrawElements(GL_TRIANGLES, (GLsizei)chunk->index_count, GL_UNSIGNED_INT, 0);
        }
    }
}

/* ------------------------------------------------------------------------- */
/* Chunk Mesh Generation (Greedy Meshing)                                    */
/* ------------------------------------------------------------------------- */

int bg_chunk_generate_mesh(BgWorld* world, int32_t chunk_x, int32_t chunk_z) {
    BgChunk* chunk = bg_world_find_chunk((BgWorld*)world, chunk_x, chunk_z);
    if (!chunk) return -1;
    
    /* Delete old mesh */
    if (chunk->mesh_vao) {
        glDeleteVertexArrays(1, &chunk->mesh_vao);
        glDeleteBuffers(1, &chunk->mesh_vbo);
        glDeleteBuffers(1, &chunk->mesh_ebo);
        chunk->mesh_vao = 0;
        chunk->mesh_vbo = 0;
        chunk->mesh_ebo = 0;
        chunk->index_count = 0;
    }
    
    /* Generate vertices and indices using greedy meshing */
    /* This is a simplified implementation */
    chunk->mesh_dirty = false;
    return 0;
}

void bg_chunk_mark_dirty(BgWorld* world, int32_t chunk_x, int32_t chunk_z) {
    BgChunk* chunk = bg_world_find_chunk(world, chunk_x, chunk_z);
    if (chunk) chunk->mesh_dirty = true;
}

int bg_world_get_chunk(BgWorld* world, int32_t chunk_x, int32_t chunk_z, BgChunk** out_chunk) {
    BgChunk* chunk = bg_world_find_chunk(world, chunk_x, chunk_z);
    if (!chunk) return -1;
    *out_chunk = chunk;
    return 0;
}

BgBlockType bg_world_get_block(const BgWorld* world, int32_t x, int32_t y, int32_t z) {
    if (!world) return BG_BLOCK_AIR;
    if (y < 0 || y >= BG_WORLD_HEIGHT) return BG_BLOCK_AIR;
    
    int32_t cx = x >= 0 ? x / BG_WORLD_CHUNK_SIZE : (x - BG_WORLD_CHUNK_SIZE + 1) / BG_WORLD_CHUNK_SIZE;
    int32_t cz = z >= 0 ? z / BG_WORLD_CHUNK_SIZE : (z - BG_WORLD_CHUNK_SIZE + 1) / BG_WORLD_CHUNK_SIZE;
    int32_t lx = x - cx * BG_WORLD_CHUNK_SIZE;
    int32_t lz = z - cz * BG_WORLD_CHUNK_SIZE;
    
    BgChunk* chunk = bg_world_find_chunk((BgWorld*)world, cx, cz);
    if (!chunk) return BG_BLOCK_AIR;
    
    if (y < 0 || y >= BG_WORLD_HEIGHT) return BG_BLOCK_AIR;
    if (lx < 0 || lx >= BG_WORLD_CHUNK_SIZE || lz < 0 || lz >= BG_WORLD_CHUNK_SIZE) return BG_BLOCK_AIR;
    
    return chunk->blocks[chunk_block_index(lx, y, lz)];
}

void bg_world_set_block(BgWorld* world, int32_t x, int32_t y, int32_t z, BgBlockType block) {
    if (!world) return;
    if (y < 0 || y >= BG_WORLD_HEIGHT) return;
    
    int32_t cx = x >= 0 ? x / BG_WORLD_CHUNK_SIZE : (x - BG_WORLD_CHUNK_SIZE + 1) / BG_WORLD_CHUNK_SIZE;
    int32_t cz = z >= 0 ? z / BG_WORLD_CHUNK_SIZE : (z - BG_WORLD_CHUNK_SIZE + 1) / BG_WORLD_CHUNK_SIZE;
    int32_t lx = x - cx * BG_WORLD_CHUNK_SIZE;
    int32_t lz = z - cz * BG_WORLD_CHUNK_SIZE;
    
    BgChunk* chunk = bg_world_get_or_create_chunk((BgWorld*)world, cx, cz);
    if (!chunk) return;
    
    if (y < 0 || y >= BG_WORLD_HEIGHT) return;
    if (lx < 0 || lx >= BG_WORLD_CHUNK_SIZE || lz < 0 || lz >= BG_WORLD_CHUNK_SIZE) return;
    
    chunk->blocks[chunk_block_index(lx, y, lz)] = block;
    chunk->dirty = true;
    chunk->mesh_dirty = true;
}

void bg_chunk_generate_terrain(BgWorld* world, BgChunk* chunk) {
    if (!world || !chunk) return;
    bg_chunk_generate_terrain(NULL, chunk);
    chunk->generated = true;
    chunk->dirty = true;
}