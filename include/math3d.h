#ifndef CELLULAR_CRAFT_MATH3D_H
#define CELLULAR_CRAFT_MATH3D_H

#include <stdint.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file math3d.h
 * @brief Lightweight 3D math library for camera and rendering.
 * Column-major matrices (OpenGL compatible).
 */

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define DEG2RAD(x) ((x) * M_PI / 180.0f)
#define RAD2DEG(x) ((x) * 180.0f / M_PI)

/* ------------------------------------------------------------------------- */
/* Vec3                                                                      */
/* ------------------------------------------------------------------------- */

typedef struct Vec3 {
    float x, y, z;
} Vec3;

static inline Vec3 vec3(float x, float y, float z)
{
    Vec3 v = {x, y, z};
    return v;
}

static inline Vec3 vec3_add(Vec3 a, Vec3 b)
{
    return vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline Vec3 vec3_sub(Vec3 a, Vec3 b)
{
    return vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vec3 vec3_mul(Vec3 a, float s)
{
    return vec3(a.x * s, a.y * s, a.z * s);
}

static inline Vec3 vec3_div(Vec3 a, float s)
{
    return vec3(a.x / s, a.y / s, a.z / s);
}

static inline float vec3_dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline Vec3 vec3_cross(Vec3 a, Vec3 b)
{
    return vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

static inline float vec3_len(Vec3 a)
{
    return sqrtf(vec3_dot(a, a));
}

static inline Vec3 vec3_norm(Vec3 a)
{
    float len = vec3_len(a);
    if (len == 0.0f) return vec3(0, 0, 0);
    return vec3_div(a, len);
}

static inline Vec3 vec3_lerp(Vec3 a, Vec3 b, float t)
{
    return vec3(
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    );
}

/* ------------------------------------------------------------------------- */
/* Vec4                                                                      */
/* ------------------------------------------------------------------------- */

typedef struct Vec4 {
    float x, y, z, w;
} Vec4;

static inline Vec4 vec4(float x, float y, float z, float w)
{
    Vec4 v = {x, y, z, w};
    return v;
}

static inline Vec4 vec4_from_vec3(Vec3 v, float w)
{
    return vec4(v.x, v.y, v.z, w);
}

/* ------------------------------------------------------------------------- */
/* Mat4 (column-major, OpenGL compatible)                                    */
/* ------------------------------------------------------------------------- */

typedef struct Mat4 {
    float m[16];  /* column-major: m[col*4 + row] */
} Mat4;

static inline Mat4 mat4_identity(void)
{
    Mat4 m = {0};
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0f;
    return m;
}

static inline Mat4 mat4_zero(void)
{
    Mat4 m = {0};
    return m;
}

/* Element access: column-major */
static inline float mat4_get(const Mat4* m, int row, int col)
{
    return m->m[col * 4 + row];
}

static inline void mat4_set(Mat4* m, int row, int col, float val)
{
    m->m[col * 4 + row] = val;
}

/* Matrix multiplication: result = a * b */
static inline Mat4 mat4_mul(const Mat4* a, const Mat4* b)
{
    Mat4 r = mat4_zero();
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 4; row++) {
            float sum = 0;
            for (int k = 0; k < 4; k++) {
                sum += mat4_get(a, row, k) * mat4_get(b, k, col);
            }
            mat4_set(&r, row, col, sum);
        }
    }
    return r;
}

/* Matrix * Vector (Vec4) */
static inline Vec4 mat4_mul_vec4(const Mat4* m, Vec4 v)
{
    Vec4 r = {0};
    for (int row = 0; row < 4; row++) {
        float sum = 0;
        for (int col = 0; col < 4; col++) {
            sum += mat4_get(m, row, col) * (&v.x)[col];
        }
        (&r.x)[row] = sum;
    }
    return r;
}

/* Matrix * Vector (Vec3, w=1) */
static inline Vec3 mat4_mul_vec3(const Mat4* m, Vec3 v)
{
    Vec4 v4 = vec4_from_vec3(v, 1.0f);
    Vec4 r = mat4_mul_vec4(m, v4);
    if (r.w != 0.0f && r.w != 1.0f) {
        return vec3(r.x / r.w, r.y / r.w, r.z / r.w);
    }
    return vec3(r.x, r.y, r.z);
}

/* Matrix * Vector (Vec3 direction, w=0) */
static inline Vec3 mat4_mul_dir(const Mat4* m, Vec3 v)
{
    Vec4 v4 = vec4(v.x, v.y, v.z, 0.0f);
    Vec4 r = mat4_mul_vec4(m, v4);
    return vec3(r.x, r.y, r.z);
}

/* Transpose */
static inline Mat4 mat4_transpose(const Mat4* m)
{
    Mat4 r;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            r.m[j * 4 + i] = m->m[i * 4 + j];
        }
    }
    return r;
}

/* ------------------------------------------------------------------------- */
/* Transform Matrices                                                        */
/* ------------------------------------------------------------------------- */

static inline Mat4 mat4_translate(Vec3 t)
{
    Mat4 m = mat4_identity();
    m.m[12] = t.x;
    m.m[13] = t.y;
    m.m[14] = t.z;
    return m;
}

static inline Mat4 mat4_scale(Vec3 s)
{
    Mat4 m = mat4_zero();
    m.m[0] = s.x;
    m.m[5] = s.y;
    m.m[10] = s.z;
    m.m[15] = 1.0f;
    return m;
}

static inline Mat4 mat4_rotate_x(float angle)
{
    Mat4 m = mat4_identity();
    float c = cosf(angle);
    float s = sinf(angle);
    m.m[5] = c;   m.m[9] = -s;
    m.m[6] = s;   m.m[10] = c;
    return m;
}

static inline Mat4 mat4_rotate_y(float angle)
{
    Mat4 m = mat4_identity();
    float c = cosf(angle);
    float s = sinf(angle);
    m.m[0] = c;   m.m[8] = s;
    m.m[2] = -s;  m.m[10] = c;
    return m;
}

static inline Mat4 mat4_rotate_z(float angle)
{
    Mat4 m = mat4_identity();
    float c = cosf(angle);
    float s = sinf(angle);
    m.m[0] = c;   m.m[4] = -s;
    m.m[1] = s;   m.m[5] = c;
    return m;
}

/* Rotate around arbitrary axis (normalized) */
static inline Mat4 mat4_rotate_axis(Vec3 axis, float angle)
{
    Mat4 m = mat4_identity();
    float c = cosf(angle);
    float s = sinf(angle);
    float t = 1.0f - c;
    float x = axis.x, y = axis.y, z = axis.z;

    m.m[0] = t*x*x + c;
    m.m[4] = t*x*y - s*z;
    m.m[8] = t*x*z + s*y;

    m.m[1] = t*x*y + s*z;
    m.m[5] = t*y*y + c;
    m.m[9] = t*y*z - s*x;

    m.m[2] = t*x*z - s*y;
    m.m[6] = t*y*z + s*x;
    m.m[10] = t*z*z + c;

    return m;
}

/* TRS matrix: translate * rotate * scale */
static inline Mat4 mat4_trs(Vec3 t, Vec3 r, Vec3 s)
{
    /* YXZ rotation order (yaw, pitch, roll) */
    Mat4 rz = mat4_rotate_z(r.z);
    Mat4 ry = mat4_rotate_y(r.y);
    Mat4 rx = mat4_rotate_x(r.x);
    Mat4 ryx = mat4_mul(&ry, &rx);
    Mat4 rot = mat4_mul(&rz, &ryx);
    Mat4 trans = mat4_translate(t);
    Mat4 scal = mat4_scale(s);
    Mat4 rs = mat4_mul(&rot, &scal);
    return mat4_mul(&trans, &rs);
}

/* ------------------------------------------------------------------------- */
/* Camera Matrices                                                           */
/* ------------------------------------------------------------------------- */

/* Look-at matrix: eye -> center, up vector */
static inline Mat4 mat4_look_at(Vec3 eye, Vec3 center, Vec3 up)
{
    Vec3 f = vec3_norm(vec3_sub(center, eye));
    Vec3 r = vec3_norm(vec3_cross(f, up));
    Vec3 u = vec3_cross(r, f);

    Mat4 m = mat4_identity();
    m.m[0] = r.x;   m.m[4] = r.y;   m.m[8] = r.z;
    m.m[1] = u.x;   m.m[5] = u.y;   m.m[9] = u.z;
    m.m[2] = -f.x;  m.m[6] = -f.y;  m.m[10] = -f.z;
    m.m[12] = -vec3_dot(r, eye);
    m.m[13] = -vec3_dot(u, eye);
    m.m[14] = vec3_dot(f, eye);
    return m;
}

/* Perspective projection matrix */
static inline Mat4 mat4_perspective(float fov_y, float aspect, float near, float far)
{
    Mat4 m = mat4_zero();
    float f = 1.0f / tanf(fov_y * 0.5f);
    m.m[0] = f / aspect;
    m.m[5] = f;
    m.m[10] = (far + near) / (near - far);
    m.m[11] = -1.0f;
    m.m[14] = (2.0f * far * near) / (near - far);
    return m;
}

/* Orthographic projection matrix */
static inline Mat4 mat4_ortho(float left, float right, float bottom, float top, float near, float far)
{
    Mat4 m = mat4_identity();
    m.m[0] = 2.0f / (right - left);
    m.m[5] = 2.0f / (top - bottom);
    m.m[10] = -2.0f / (far - near);
    m.m[12] = -(right + left) / (right - left);
    m.m[13] = -(top + bottom) / (top - bottom);
    m.m[14] = -(far + near) / (far - near);
    return m;
}

/* ------------------------------------------------------------------------- */
/* Inverse (for view matrix)                                                 */
/* ------------------------------------------------------------------------- */

static inline Mat4 mat4_inverse(const Mat4* m)
{
    /* Simplified inverse for affine transforms (no projection) */
    /* Assumes matrix is: [R | t; 0 | 1] where R is 3x3 rotation+scale */
    Mat4 r = mat4_identity();
    
    /* Transpose 3x3 upper-left (inverse of rotation) */
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            r.m[j * 4 + i] = m->m[i * 4 + j];
        }
    }
    
    /* Translation: -R^T * t */
    Vec3 t = {m->m[12], m->m[13], m->m[14]};
    Vec3 inv_t = vec3(
        -(r.m[0] * t.x + r.m[4] * t.y + r.m[8] * t.z),
        -(r.m[1] * t.x + r.m[5] * t.y + r.m[9] * t.z),
        -(r.m[2] * t.x + r.m[6] * t.y + r.m[10] * t.z)
    );
    r.m[12] = inv_t.x;
    r.m[13] = inv_t.y;
    r.m[14] = inv_t.z;
    
    return r;
}

/* ------------------------------------------------------------------------- */
/* Constants                                                                 */
/* ------------------------------------------------------------------------- */

static const Vec3 VEC3_ZERO = {0, 0, 0};
static const Vec3 VEC3_ONE = {1, 1, 1};
static const Vec3 VEC3_UP = {0, 1, 0};
static const Vec3 VEC3_DOWN = {0, -1, 0};
static const Vec3 VEC3_LEFT = {-1, 0, 0};
static const Vec3 VEC3_RIGHT = {1, 0, 0};
static const Vec3 VEC3_FORWARD = {0, 0, -1};
static const Vec3 VEC3_BACK = {0, 0, 1};

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_MATH3D_H */
