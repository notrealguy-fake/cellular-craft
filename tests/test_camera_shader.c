#include "camera.h"
#include "shader.h"
#include "math3d.h"
#include "platform.h"

#include <stdlib.h>
#include <stdio.h>
#include <math.h>

/* Mock platform for headless testing */
static bool g_key_states[512] = {0};
static double g_mouse_x = 400, g_mouse_y = 300;
static bool g_cursor_locked = false;

int mock_platform_poll_events(PlatformContext* ctx) { return 0; }
bool mock_platform_should_close(PlatformContext* ctx) { return false; }
bool mock_platform_is_key_pressed(PlatformContext* ctx, int key) { return g_key_states[key]; }
void mock_platform_get_cursor_pos(PlatformContext* ctx, double* x, double* y) { *x = g_mouse_x; *y = g_mouse_y; }
void mock_platform_set_cursor_pos(PlatformContext* ctx, double x, double y) { g_mouse_x = x; g_mouse_y = y; }
int mock_platform_get_cursor_mode(PlatformContext* ctx) { return g_cursor_locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL; }
void mock_platform_set_cursor_mode(PlatformContext* ctx, int mode) { g_cursor_locked = (mode == GLFW_CURSOR_DISABLED); }
void mock_platform_get_window_size(PlatformContext* ctx, int* w, int* h) { *w = 800; *h = 600; }
float mock_platform_get_time(PlatformContext* ctx) { return 0.0f; }
int mock_platform_get_key(PlatformContext* ctx, int key) { return g_key_states[key]; }
void mock_platform_swap_buffers(PlatformContext* ctx) {}

/* Test camera creation and basic properties */
void test_camera_create(void)
{
    Camera* cam = NULL;
    assert(camera_create(NULL, &cam) == 0);
    assert(cam != NULL);
    
    Vec3 pos = camera_get_position(cam);
    assert(pos.y == 64.0f);  /* Default spawn height */
    assert(pos.x == 0.0f && pos.z == 0.0f);
    
    assert(camera_get_yaw(cam) == -90.0f);
    assert(camera_get_pitch(cam) == 0.0f);
    
    const Mat4* view = camera_get_view(cam);
    const Mat4* proj = camera_get_projection(cam);
    const Mat4* vp = camera_get_view_proj(cam);
    assert(view != NULL);
    assert(proj != NULL);
    assert(vp != NULL);
    
    assert(!camera_is_cursor_locked(cam));
    assert(!camera_is_flying(cam));
    
    camera_destroy(cam);
    printf("test_camera_create passed\n");
}

/* Test camera movement vectors */
void test_camera_vectors(void)
{
    Camera* cam = NULL;
    camera_create(NULL, &cam);
    
    /* Default: looking along -Z */
    Vec3 forward = camera_get_forward(cam);
    assert(fabsf(forward.x - 0.0f) < 0.001f);
    assert(fabsf(forward.y - 0.0f) < 0.001f);
    assert(fabsf(forward.z - (-1.0f)) < 0.001f);
    
    Vec3 right = camera_get_right(cam);
    assert(fabsf(right.x - 1.0f) < 0.001f);
    assert(fabsf(right.y - 0.0f) < 0.001f);
    assert(fabsf(right.z - 0.0f) < 0.001f);
    
    /* Rotate 90 degrees yaw - should look along +X */
    camera_set_rotation(cam, 0.0f, 0.0f);
    forward = camera_get_forward(cam);
    assert(fabsf(forward.x - 1.0f) < 0.001f);
    assert(fabsf(forward.z - 0.0f) < 0.001f);
    
    right = camera_get_right(cam);
    assert(fabsf(right.x - 0.0f) < 0.001f);
    assert(fabsf(right.z - 1.0f) < 0.001f);
    
    camera_destroy(cam);
    printf("test_camera_vectors passed\n");
}

/* Test camera position/rotation setters */
void test_camera_transform(void)
{
    Camera* cam = NULL;
    camera_create(NULL, &cam);
    
    camera_set_position(cam, vec3(100, 70, -50));
    Vec3 pos = camera_get_position(cam);
    assert(pos.x == 100.0f && pos.y == 70.0f && pos.z == -50.0f);
    
    camera_set_rotation(cam, 45.0f, 30.0f);
    assert(fabsf(camera_get_yaw(cam) - 45.0f) < 0.001f);
    assert(fabsf(camera_get_pitch(cam) - 30.0f) < 0.001f);
    
    /* Test pitch clamping */
    camera_set_rotation(cam, 0.0f, 100.0f);
    assert(fabsf(camera_get_pitch(cam) - 89.0f) < 0.001f);  /* Clamped to limit */
    
    camera_set_rotation(cam, 0.0f, -100.0f);
    assert(fabsf(camera_get_pitch(cam) + 89.0f) < 0.001f);
    
    camera_destroy(cam);
    printf("test_camera_transform passed\n");
}

/* Test camera configuration */
void test_camera_config(void)
{
    CameraConfig config = CAMERA_DEFAULT_CONFIG;
    config.fov_y = 90.0f;
    config.move_speed = 10.0f;
    config.mouse_sensitivity = 0.5f;
    
    Camera* cam = NULL;
    camera_create(&config, &cam);
    
    assert(fabsf(cam->config.fov_y - 90.0f) < 0.001f);
    assert(fabsf(cam->config.move_speed - 10.0f) < 0.001f);
    assert(fabsf(cam->config.mouse_sensitivity - 0.5f) < 0.001f);
    
    camera_set_fov(cam, 120.0f);
    assert(fabsf(cam->config.fov_y - 120.0f) < 0.001f);
    
    camera_set_aspect(cam, 4.0f / 3.0f);
    assert(fabsf(cam->config.aspect - 4.0f / 3.0f) < 0.001f);
    
    camera_destroy(cam);
    printf("test_camera_config passed\n");
}

/* Test frustum culling */
void test_camera_frustum(void)
{
    Camera* cam = NULL;
    camera_create(NULL, &cam);
    
    /* Default camera at (0,64,0) looking -Z */
    /* Box in front of camera */
    assert(camera_frustum_test_aabb(cam, vec3(-5, 60, -20), vec3(5, 70, -10)) == true);
    
    /* Box behind camera */
    assert(camera_frustum_test_aabb(cam, vec3(-5, 60, 10), vec3(5, 70, 20)) == false);
    
    /* Box to the side */
    assert(camera_frustum_test_aabb(cam, vec3(20, 60, -15), vec3(30, 70, -5)) == false);
    
    /* Sphere test */
    assert(camera_frustum_test_sphere(cam, vec3(0, 64, -15), 5.0f) == true);
    assert(camera_frustum_test_sphere(cam, vec3(0, 64, 15), 5.0f) == false);
    
    camera_destroy(cam);
    printf("test_camera_frustum passed\n");
}

/* Test shader creation */
void test_shader_create(void)
{
    ShaderProgram* prog = NULL;
    
    assert(shader_create_block_shader(&prog) == 0);
    assert(prog != NULL);
    assert(prog->id > 0);
    shader_destroy(prog);
    
    assert(shader_create_color_shader(&prog) == 0);
    assert(prog != NULL);
    shader_destroy(prog);
    
    assert(shader_create_grid_shader(&prog) == 0);
    assert(prog != NULL);
    shader_destroy(prog);
    
    printf("test_shader_create passed\n");
}

/* Test shader binding and uniforms */
void test_shader_uniforms(void)
{
    ShaderProgram* prog = NULL;
    assert(shader_create_color_shader(&prog) == 0);
    
    assert(shader_bind(prog) == 0);
    
    /* Test getting uniform location */
    int loc = shader_get_uniform_location(prog, "u_view_proj");
    assert(loc >= 0);
    
    /* Test setting uniforms */
    Mat4 m = mat4_identity();
    assert(shader_set_mat4_named(prog, "u_model", &m) == 0);
    assert(shader_set_float_named(prog, "u_time", 1.5f) == 0);
    assert(shader_set_vec3_named(prog, "u_camera_pos", vec3(1,2,3)) == 0);
    assert(shader_set_int_named(prog, "u_texture_0", 0) == 0);
    
    /* Non-existent uniform should not error */
    assert(shader_set_float_named(prog, "nonexistent", 1.0f) == 0);
    
    assert(shader_unbind() == 0);
    shader_destroy(prog);
    
    printf("test_shader_uniforms passed\n");
}

/* Test shader error handling */
void test_shader_errors(void)
{
    ShaderProgram* prog = NULL;
    
    /* Invalid shader source */
    int result = shader_create("invalid", "also invalid", &prog);
    assert(result != 0);
    assert(prog == NULL);
    assert(shader_get_error() != NULL);
    
    printf("test_shader_errors passed\n");
}

/* Test math3d integration */
void test_math3d(void)
{
    /* Vec3 operations */
    Vec3 a = vec3(1, 2, 3);
    Vec3 b = vec3(4, 5, 6);
    Vec3 c = vec3_add(a, b);
    assert(c.x == 5 && c.y == 7 && c.z == 9);
    
    Vec3 d = vec3_sub(b, a);
    assert(d.x == 3 && d.y == 3 && d.z == 3);
    
    Vec3 e = vec3_mul(a, 2.0f);
    assert(e.x == 2 && e.y == 4 && e.z == 6);
    
    float dot = vec3_dot(a, b);
    assert(dot == 1*4 + 2*5 + 3*6);  /* 32 */
    
    Vec3 cross = vec3_cross(vec3(1,0,0), vec3(0,1,0));
    assert(cross.x == 0 && cross.y == 0 && cross.z == 1);
    
    /* Mat4 operations */
    Mat4 m = mat4_identity();
    assert(m.m[0] == 1 && m.m[5] == 1 && m.m[10] == 1 && m.m[15] == 1);
    
    Mat4 t = mat4_translate(vec3(1, 2, 3));
    assert(t.m[12] == 1 && t.m[13] == 2 && t.m[14] == 3);
    
    Mat4 s = mat4_scale(vec3(2, 3, 4));
    assert(s.m[0] == 2 && s.m[5] == 3 && s.m[10] == 4);
    
    /* Mat4 multiplication */
    Mat4 r = mat4_mul(&t, &s);
    /* Should be translate * scale */
    
    /* Look-at */
    Mat4 view = mat4_look_at(vec3(0, 0, 5), vec3(0, 0, 0), vec3(0, 1, 0));
    
    /* Perspective */
    Mat4 proj = mat4_perspective(DEG2RAD(90), 1.0f, 0.1f, 100.0f);
    
    printf("test_math3d passed\n");
}

int main(void)
{
    test_math3d();
    test_camera_create();
    test_camera_vectors();
    test_camera_transform();
    test_camera_config();
    test_camera_frustum();
    test_shader_create();
    test_shader_uniforms();
    test_shader_errors();
    
    printf("\nAll camera/shader/math tests passed!\n");
    return 0;
}