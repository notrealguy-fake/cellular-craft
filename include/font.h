#ifndef CELLULAR_CRAFT_FONT_H
#define CELLULAR_CRAFT_FONT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <glad/gl.h>
#include "math3d.h"
#include "protocol_26_3.h"  /* String255 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file font.h
 * @brief Bitmap font rendering with Minecraft formatting codes support.
 *
 * Features:
 * - Embedded 8x8 ASCII bitmap font (code points 32-126)
 * - Proportional advance widths per glyph
 * - Minecraft formatting codes (§0-§f, §l, §o, §n, §m, §r)
 * - Drop shadows (+1, +1 pixel, darkened RGB * 0.25)
 * - Bold (duplicate +1 pixel), Italic (shear), Underline, Strikethrough
 * - No hidden globals; all state in FontContext.
 */

#define FONT_TEXTURE_WIDTH 256
#define FONT_TEXTURE_HEIGHT 128
#define FONT_GLYPH_SIZE 8
#define FONT_GLYPH_COLS 16
#define FONT_GLYPH_ROWS 8
#define FONT_FIRST_GLYPH 32
#define FONT_LAST_GLYPH 126
#define FONT_GLYPH_COUNT (FONT_LAST_GLYPH - FONT_FIRST_GLYPH + 1)

/* Text formatting state (Minecraft § codes) */
typedef struct FontFormat {
    Vec4 color;          /* Current color (RGBA) */
    bool bold;           /* §l - bold */
    bool italic;         /* §o - italic */
    bool underline;      /* §n - underline */
    bool strikethrough;  /* §m - strikethrough */
    bool shadow;         /* Drop shadow enabled */
    bool obfuscated;     /* §k - obfuscated (random chars) */
} FontFormat;

/* Glyph advance width table (16x16 glyphs) */
typedef struct GlyphInfo {
    float advance;       /* Advance width in pixels (at 1x scale) */
    uint8_t x, y;        /* Position in atlas (0-15) */
    bool valid;          /* Whether glyph exists */
} GlyphInfo;

/* Font rendering context */
typedef struct FontContext {
    GLuint atlas_texture;        /* Font atlas texture (GL_TEXTURE_2D) */
    GlyphInfo glyphs[FONT_GLYPH_COUNT]; /* Glyph metrics */
    FontFormat current_format;   /* Current formatting state */
    float scale;                 /* UI scale factor (GUI scale) */
    int shadow_offset;           /* Shadow offset in pixels (at 1x scale) */
    Vec4 shadow_color;           /* Shadow color (darkened base * 0.25) */
} FontContext;

/* Default glyph advance widths for 8x8 font (proportional) */
extern const uint8_t FONT_DEFAULT_ADVANCES[FONT_GLYPH_COUNT];

/**
 * @brief Create font context with embedded 8x8 bitmap font.
 * 
 * Generates font atlas texture with embedded 8x8 ASCII glyphs (32-126).
 * Sets up proportional advance widths and formatting state.
 * 
 * @param out_font Pointer to receive created FontContext.
 * @return 0 on success, non-zero on failure.
 */
int font_create(FontContext** out_font);

/**
 * @brief Destroy font context and free GPU resources.
 * @param font Font context to destroy (may be NULL).
 */
void font_destroy(FontContext* font);

/**
 * @brief Set UI scale factor (GUI scale).
 * @param font Font context.
 * @param scale Scale factor (1.0, 2.0, 3.0, 4.0...).
 */
void font_set_scale(FontContext* font, float scale);

/**
 * @brief Enable/disable drop shadow.
 * @param font Font context.
 * @param enabled True to enable drop shadow.
 */
void font_set_shadow(FontContext* font, bool enabled);

/**
 * @brief Set shadow color (defaults to darkened base * 0.25).
 * @param font Font context.
 * @param color Shadow color (RGBA, 0-1 range).
 */
void font_set_shadow_color(FontContext* font, Vec4 color);

/**
 * @brief Reset formatting to defaults (white, no styles).
 * @param font Font context.
 */
void font_reset_format(FontContext* font);

/**
 * @brief Apply Minecraft formatting code (§0-§f, §l, §o, §n, §m, §k, §r).
 * @param font Font context.
 * @param code Format character (e.g., 'c' for red, 'l' for bold).
 * @return 0 on success, -1 on invalid code.
 */
int font_apply_format_code(FontContext* font, char code);

/**
 * @brief Get current formatting state.
 * @param font Font context.
 * @return Current FontFormat state.
 */
FontFormat font_get_format(const FontContext* font);

/**
 * @brief Measure text width in virtual pixels (at current scale).
 * 
 * Parses formatting codes, applies advance widths, bold/italic adjustments.
 * 
 * @param font Font context.
 * @param text UTF-8 string (ASCII only, formatting codes parsed).
 * @return Width in virtual pixels (at 1x scale).
 */
float font_measure_text(const FontContext* font, const char* text);

/**
 * @brief Render text at position (virtual coordinates, 1x scale = 1 virtual pixel).
 * 
 * @param font Font context.
 * @param text UTF-8 string (ASCII only, formatting codes parsed).
 * @param x Virtual X coordinate (left baseline).
 * @param y Virtual Y coordinate (baseline).
 * @param max_width Maximum width in virtual pixels (0 = no limit).
 * @return Actual rendered width in virtual pixels.
 */
float font_render_text(FontContext* font, const char* text, float x, float y, float max_width);

/**
 * @brief Render text with shadow (offset +1, +1, darkened color * 0.25).
 * 
 * Renders shadow first, then main text on top.
 * 
 * @param font Font context.
 * @param text UTF-8 string.
 * @param x Virtual X coordinate.
 * @param y Virtual Y coordinate.
 * @param max_width Maximum width (0 = no limit).
 * @return Actual rendered width.
 */
float font_render_text_with_shadow(FontContext* font, const char* text, float x, float y, float max_width);

/* ------------------------------------------------------------------------- */
/* Text layout helpers                                                       */
/* ------------------------------------------------------------------------- */

/**
 * @brief Split text into lines at max_width, respecting formatting codes.
 * 
 * @param font Font context.
 * @param text Input text.
 * @param max_width Max width per line (virtual pixels).
 * @param out_lines Array of String255 to receive lines (caller allocated).
 * @param max_lines Maximum lines to output.
 * @return Number of lines produced, or -1 on error.
 */
int font_wrap_text(const FontContext* font, const char* text, float max_width, String255* out_lines, int max_lines);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_FONT_H */
