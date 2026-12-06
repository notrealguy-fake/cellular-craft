#include "font.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>

/* Platform-specific OpenGL includes */
#if defined(_WIN32)
    #include <windows.h>
    #include <glad/gl.h>
#else
    #include <glad/gl.h>
#endif

/* ------------------------------------------------------------------------- */
/* Embedded 8x8 Bitmap Font (ASCII 32-126)                                   */
/* Each glyph is 8x8 pixels, 1 bit per pixel (1 = foreground)              */
/* Generated from standard 8x8 Minecraft-style font                         */
/* ------------------------------------------------------------------------- */

static const uint8_t FONT_BITMAP[FONT_GLYPH_COUNT][8] = {
    /* 0x20 ' ' (space) */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* 0x21 '!' */
    {0x18, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x18, 0x00},
    /* 0x22 '"' */
    {0x6C, 0x6C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* 0x23 '#' */
    {0x18, 0x7E, 0x18, 0x7E, 0x18, 0x7E, 0x18, 0x00},
    /* 0x24 '$' */
    {0x3C, 0x7E, 0x60, 0x3C, 0x06, 0x7E, 0x3C, 0x00},
    /* 0x25 '%' */
    {0x66, 0x6C, 0x18, 0x30, 0x60, 0xC6, 0xC6, 0x00},
    /* 0x26 '&' */
    {0x3C, 0x66, 0x6E, 0x3E, 0x06, 0x66, 0x3C, 0x00},
    /* 0x27 ''' */
    {0x18, 0x3C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* 0x28 '(' */
    {0x0C, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0C, 0x00},
    /* 0x29 ')' */
    {0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00},
    /* 0x2A '*' */
    {0x00, 0x18, 0x3C, 0x3C, 0x3C, 0x18, 0x00, 0x00},
    /* 0x2B '+' */
    {0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00},
    /* 0x2C ',' */
    {0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x10, 0x20},
    /* 0x2D '-' */
    {0x00, 0x00, 0x00, 0x7E, 0x7E, 0x00, 0x00, 0x00},
    /* 0x2E '.' */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00},
    /* 0x2F '/' */
    {0x00, 0x02, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0},

    /* 0x30 '0' */
    {0x3C, 0x66, 0xC6, 0xC6, 0xD6, 0xF6, 0x7C, 0x00},
    /* 0x31 '1' */
    {0x18, 0x38, 0x78, 0x18, 0x18, 0x18, 0x7E, 0x00},
    /* 0x32 '2' */
    {0x3C, 0x66, 0x06, 0x0C, 0x18, 0x30, 0x7E, 0x00},
    /* 0x33 '3' */
    {0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00},
    /* 0x34 '4' */
    {0x0C, 0x1C, 0x3C, 0x6C, 0xFE, 0x0C, 0xFE, 0x00},
    /* 0x35 '5' */
    {0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00},
    /* 0x36 '6' */
    {0x1C, 0x30, 0x60, 0x7C, 0xC6, 0xC6, 0x7C, 0x00},
    /* 0x37 '7' */
    {0xFE, 0xC6, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x00},
    /* 0x38 '8' */
    {0x3C, 0x66, 0x3C, 0x66, 0x66, 0x66, 0x3C, 0x00},
    /* 0x39 '9' */
    {0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00},

    /* 0x3A ':' */
    {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x00},
    /* 0x3B ';' */
    {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x20},
    /* 0x3C '<' */
    {0x06, 0x0C, 0x18, 0x30, 0x18, 0x0C, 0x06, 0x00},
    /* 0x3D '=' */
    {0x00, 0x00, 0x7E, 0x00, 0x7E, 0x00, 0x00, 0x00},
    /* 0x3E '>' */
    {0x60, 0x30, 0x18, 0x0C, 0x18, 0x30, 0x60, 0x00},
    /* 0x3F '?' */
    {0x3C, 0x66, 0x06, 0x1C, 0x18, 0x00, 0x18, 0x00},

    /* 0x40 '@' */
    {0x3C, 0x66, 0xDE, 0xDE, 0xDE, 0xC0, 0x3C, 0x00},
    /* 0x41 'A' */
    {0x18, 0x3C, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x00},
    /* 0x42 'B' */
    {0x7C, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x7C, 0x00},
    /* 0x43 'C' */
    {0x3C, 0x66, 0x60, 0x60, 0x60, 0x60, 0x3C, 0x00},
    /* 0x44 'D' */
    {0x78, 0x6C, 0x66, 0x66, 0x66, 0x6C, 0x78, 0x00},
    /* 0x45 'E' */
    {0x7E, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x7E, 0x00},
    /* 0x46 'F' */
    {0x7E, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x60, 0x00},
    /* 0x47 'G' */
    {0x3C, 0x66, 0x60, 0x6E, 0x66, 0x66, 0x3E, 0x00},
    /* 0x48 'H' */
    {0x66, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00},
    /* 0x49 'I' */
    {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00},
    /* 0x4A 'J' */
    {0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0x6C, 0x38, 0x00},

    /* 0x4B 'K' */
    {0x66, 0x6C, 0x78, 0x70, 0x78, 0x6C, 0x66, 0x00},
    /* 0x4C 'L' */
    {0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x7E, 0x00},
    /* 0x4D 'M' */
    {0x66, 0xEE, 0xFE, 0xFE, 0xD6, 0xD6, 0xC6, 0x00},
    /* 0x4E 'N' */
    {0x66, 0xE6, 0xF6, 0xDE, 0xCE, 0xC6, 0x66, 0x00},
    /* 0x4F 'O' */
    {0x3C, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00},
    /* 0x50 'P' */
    {0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x00},
    /* 0x51 'Q' */
    {0x3C, 0x66, 0x66, 0x66, 0x6E, 0x6C, 0x3C, 0x00},
    /* 0x52 'R' */
    {0x7C, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0x66, 0x00},
    /* 0x53 'S' */
    {0x3C, 0x66, 0x60, 0x3C, 0x06, 0x66, 0x3C, 0x00},
    /* 0x54 'T' */
    {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},

    /* 0x55 'U' */
    {0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00},
    /* 0x56 'V' */
    {0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x18, 0x00},
    /* 0x57 'W' */
    {0x66, 0x66, 0x66, 0xD6, 0xD6, 0xFE, 0x6C, 0x00},
    /* 0x58 'X' */
    {0x66, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x66, 0x00},
    /* 0x59 'Y' */
    {0x66, 0x66, 0x3C, 0x18, 0x18, 0x18, 0x18, 0x00},
    /* 0x5A 'Z' */
    {0xFE, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xFE, 0x00},
    /* 0x5B '[' */
    {0x3C, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3C, 0x00},
    /* 0x5C '\' */
    {0x00, 0x80, 0xC0, 0x60, 0x30, 0x18, 0x0C, 0x06},
    /* 0x5D ']' */
    {0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3C, 0x00},
    /* 0x5E '^' */
    {0x18, 0x3C, 0x66, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* 0x5F '_' */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0xFE},

    /* 0x60 '`' */
    {0x0C, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* 0x61 'a' */
    {0x00, 0x00, 0x3C, 0x06, 0x3E, 0x66, 0x3E, 0x00},
    /* 0x62 'b' */
    {0x60, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00},
    /* 0x63 'c' */
    {0x00, 0x00, 0x3C, 0x66, 0x60, 0x60, 0x3C, 0x00},
    /* 0x64 'd' */
    {0x06, 0x06, 0x3E, 0x66, 0x66, 0x66, 0x3E, 0x00},
    /* 0x65 'e' */
    {0x00, 0x00, 0x3C, 0x66, 0x7E, 0x60, 0x3C, 0x00},
    /* 0x66 'f' */
    {0x1C, 0x30, 0x30, 0x7C, 0x30, 0x30, 0x30, 0x00},
    /* 0x67 'g' */
    {0x00, 0x00, 0x3C, 0x66, 0x66, 0x3E, 0x06, 0x3C},
    /* 0x68 'h' */
    {0x60, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00},
    /* 0x69 'i' */
    {0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x3C, 0x00},
    /* 0x6A 'j' */
    {0x0C, 0x00, 0x1C, 0x0C, 0x0C, 0x0C, 0x6C, 0x38},

    /* 0x6B 'k' */
    {0x60, 0x60, 0x6C, 0x78, 0x6C, 0x6C, 0x66, 0x00},
    /* 0x6C 'l' */
    {0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00},
    /* 0x6D 'm' */
    {0x00, 0x00, 0xEC, 0xFE, 0xD6, 0xD6, 0xC6, 0x00},
    /* 0x6E 'n' */
    {0x00, 0x00, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00},
    /* 0x6F 'o' */
    {0x00, 0x00, 0x3C, 0x66, 0x66, 0x66, 0x3C, 0x00},
    /* 0x70 'p' */
    {0x00, 0x00, 0x7C, 0x66, 0x66, 0x7C, 0x60, 0xF0},
    /* 0x71 'q' */
    {0x00, 0x00, 0x3E, 0x66, 0x66, 0x3E, 0x06, 0x0E},
    /* 0x72 'r' */
    {0x00, 0x00, 0x7C, 0x66, 0x60, 0x60, 0x60, 0x00},
    /* 0x73 's' */
    {0x00, 0x00, 0x3C, 0x66, 0x3C, 0x06, 0x3C, 0x00},
    /* 0x74 't' */
    {0x18, 0x18, 0x7C, 0x18, 0x18, 0x18, 0x1C, 0x00},

    /* 0x75 'u' */
    {0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x3E, 0x00},
    /* 0x76 'v' */
    {0x00, 0x00, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00},
    /* 0x77 'w' */
    {0x00, 0x00, 0x66, 0xD6, 0xD6, 0xFE, 0x6C, 0x00},
    /* 0x78 'x' */
    {0x00, 0x00, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x00},
    /* 0x79 'y' */
    {0x00, 0x00, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38},
    /* 0x7A 'z' */
    {0x00, 0x00, 0xFE, 0x0C, 0x18, 0x30, 0xFE, 0x00},
    /* 0x7B '{' */
    {0x0C, 0x18, 0x18, 0x30, 0x18, 0x18, 0x30, 0x00},
    /* 0x7C '|' */
    {0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},
    /* 0x7D '}' */
    {0x30, 0x18, 0x18, 0x0C, 0x18, 0x18, 0x0C, 0x00},
    /* 0x7E '~' */
    {0x00, 0x00, 0x7C, 0x82, 0x82, 0x00, 0x00, 0x00},
    /* 0x7F DEL */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
};

/* Default glyph advance widths (proportional spacing) */
const uint8_t FONT_DEFAULT_ADVANCES[FONT_GLYPH_COUNT] = {
    /* 0x20-0x2F */ 4, 4, 4, 6, 7, 7, 7, 4, 4, 4, 6, 6, 4, 6, 4, 4,
    /* 0x30-0x3F */ 7, 5, 7, 7, 7, 7, 7, 7, 7, 7, 4, 4, 4, 6, 4, 6,
    /* 0x40-0x4F */ 7, 7, 7, 7, 7, 7, 7, 7, 5, 5, 7, 7, 7, 7, 7, 7,
    /* 0x50-0x5F */ 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 4, 4, 4, 6, 4, 6,
    /* 0x60-0x6F */ 4, 6, 6, 6, 6, 6, 6, 6, 4, 5, 6, 6, 4, 7, 6, 6,
    /* 0x70-0x7F */ 6, 6, 7, 6, 6, 6, 6, 5, 4, 6, 6, 4, 4, 6, 4, 4,
};

/* Minecraft color codes (§0-§f) */
static const Vec4 MC_COLORS[16] = {
    {0.00f, 0.00f, 0.00f, 1.0f},  /* §0 Black */
    {0.00f, 0.00f, 0.66f, 1.0f},  /* §1 Dark Blue */
    {0.00f, 0.66f, 0.00f, 1.0f},  /* §2 Dark Green */
    {0.00f, 0.66f, 0.66f, 1.0f},  /* §3 Dark Aqua */
    {0.66f, 0.00f, 0.00f, 1.0f},  /* §4 Dark Red */
    {0.66f, 0.00f, 0.66f, 1.0f},  /* §5 Dark Purple */
    {1.00f, 0.66f, 0.00f, 1.0f},  /* §6 Gold */
    {0.80f, 0.80f, 0.80f, 1.0f},  /* §7 Gray */
    {0.40f, 0.40f, 0.40f, 1.0f},  /* §8 Dark Gray */
    {0.20f, 0.20f, 1.00f, 1.0f},  /* §9 Blue */
    {0.20f, 1.00f, 0.20f, 1.0f},  /* §a Green */
    {0.20f, 1.00f, 1.00f, 1.0f},  /* §b Aqua */
    {1.00f, 0.20f, 0.20f, 1.0f},  /* §c Red */
    {1.00f, 0.20f, 1.00f, 1.0f},  /* §d Light Purple */
    {1.00f, 1.00f, 0.20f, 1.0f},  /* §e Yellow */
    {1.00f, 1.00f, 1.00f, 1.0f},  /* §f White */
};

/* Bold style offset (+1 pixel right) */
#define BOLD_OFFSET 1

/* Italic shear factor (0.25 = 14 degrees approx) */
#define ITALIC_SHEAR 0.25f

/* Shadow offset (1 pixel at 1x scale) */
#define SHADOW_OFFSET 1

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static void font_generate_atlas(FontContext* font) {
    /* Create 256x128 texture atlas (16x16 glyphs, 8x8 each) */
    uint8_t* atlas_data = calloc(FONT_TEXTURE_WIDTH * FONT_TEXTURE_HEIGHT, 1);
    if (!atlas_data) return;

    for (int gy = 0; gy < FONT_GLYPH_ROWS; gy++) {
        for (int gx = 0; gx < FONT_GLYPH_COLS; gx++) {
            int glyph_idx = gy * FONT_GLYPH_COLS + gx;
            if (glyph_idx >= FONT_GLYPH_COUNT) continue;
            
            const uint8_t* glyph = FONT_BITMAP[glyph_idx];
            for (int y = 0; y < FONT_GLYPH_SIZE; y++) {
                for (int x = 0; x < FONT_GLYPH_SIZE; x++) {
                    int tx = gx * FONT_GLYPH_SIZE + x;
                    int ty = gy * FONT_GLYPH_SIZE + y;
                    uint8_t bit = (glyph[y] >> (7 - x)) & 1;
                    atlas_data[(ty * FONT_TEXTURE_WIDTH + tx)] = bit ? 0xFF : 0x00;
                }
            }
        }
    }

    glGenTextures(1, &font->atlas_texture);
    glBindTexture(GL_TEXTURE_2D, font->atlas_texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, FONT_TEXTURE_WIDTH, FONT_TEXTURE_HEIGHT, 0,
                 GL_RED, GL_UNSIGNED_BYTE, atlas_data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    
    free(atlas_data);
}

static void font_init_glyph_info(FontContext* font) {
    for (int i = 0; i < FONT_GLYPH_COUNT; i++) {
        font->glyphs[i].advance = FONT_DEFAULT_ADVANCES[i];
        font->glyphs[i].x = (i % FONT_GLYPH_COLS) * FONT_GLYPH_SIZE;
        font->glyphs[i].y = (i / FONT_GLYPH_COLS) * FONT_GLYPH_SIZE;
        font->glyphs[i].valid = true;
    }
}

static void font_compute_shadow_color(FontContext* font, const Vec4* base, Vec4* out) {
    *out = (Vec4){
        base->x * 0.25f,
        base->y * 0.25f,
        base->z * 0.25f,
        base->w
    };
}

static float font_get_glyph_advance(const FontContext* font, char c, bool bold) {
    if (c < FONT_FIRST_GLYPH || c > FONT_LAST_GLYPH) return 4.0f * font->scale;
    const GlyphInfo* g = &font->glyphs[c - FONT_FIRST_GLYPH];
    float adv = g->advance;
    if (bold) adv += BOLD_OFFSET;
    return adv * font->scale;
}

static float font_get_text_width_internal(const FontContext* font, const char* text, bool apply_format) {
    float width = 0.0f;
    FontFormat fmt = font->current_format;
    bool bold = fmt.bold;
    bool italic = fmt.italic;
    
    for (const char* p = text; *p; p++) {
        char c = *p;
        if (apply_format && c == 0xC2) { /* UTF-8 § prefix (0xC2A7) */
            /* Skip next byte and apply format - simplified */
            p++;
            continue;
        }
        if (c == 0xA7) { /* § character */
            p++;
            if (*p) font_apply_format_code((FontContext*)font, *p);
            continue;
        }
        float adv = font_get_glyph_advance(font, c, fmt.bold);
        if (fmt.italic) adv *= (1.0f + ITALIC_SHEAR);
        width += adv;
    }
    return width;
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

int font_create(FontContext** out_font) {
    if (!out_font) return -1;
    
    FontContext* font = calloc(1, sizeof(FontContext));
    if (!font) return -1;
    
    font->scale = 1.0f;
    font->shadow_offset = SHADOW_OFFSET;
    font->shadow_color = (Vec4){0.0f, 0.0f, 0.0f, 0.25f};
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
    
    font_init_glyph_info(font);
    font_generate_atlas(font);
    
    *out_font = font;
    return 0;
}

void font_destroy(FontContext* font) {
    if (!font) return;
    if (font->atlas_texture) {
        glDeleteTextures(1, &font->atlas_texture);
        font->atlas_texture = 0;
    }
    free(font);
}

void font_set_scale(FontContext* font, float scale) {
    if (!font) return;
    font->scale = scale;
    font->shadow_offset = (int)(SHADOW_OFFSET * scale);
}

void font_set_shadow(FontContext* font, bool enabled) {
    if (font) font->current_format.shadow = enabled;
}

void font_set_shadow_color(FontContext* font, Vec4 color) {
    if (font) font->shadow_color = color;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

int font_apply_format_code(FontContext* font, char code) {
    if (!font) return -1;
    
    FontFormat* fmt = &font->current_format;
    
    /* Color codes 0-9, a-f */
    if (code >= '0' && code <= '9') {
        fmt->color = MC_COLORS[code - '0'];
    } else if (code >= 'a' && code <= 'f') {
        fmt->color = MC_COLORS[code - 'a' + 10];
    } else if (code == 'r') { /* Reset */
        font_reset_format(font);
    } else if (code == 'l') { /* Bold */
        fmt->bold = true;
    } else if (code == 'o') { /* Italic */
        fmt->italic = true;
    } else if (code == 'n') { /* Underline */
        fmt->underline = true;
    } else if (code == 'm') { /* Strikethrough */
        fmt->strikethrough = true;
    } else if (code == 'k') { /* Obfuscated */
        fmt->obfuscated = true;
    } else {
        return -1; /* Unknown code */
    }
    return 0;
}

FontFormat font_get_format(const FontContext* font) {
    return font ? font->current_format : (FontFormat){0};
}

float font_measure_text(const FontContext* font, const char* text) {
    if (!font || !text) return 0.0f;
    return font_get_text_width_internal(font, text, true);
}

FontFormat font_get_format(const FontContext* font) {
    return font ? font->current_format : (FontFormat){0};
}

float font_render_text(FontContext* font, const char* text, float x, float y, float max_width) {
    if (!font || !text) return 0.0f;
    
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, font->atlas_texture);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    float cur_x = x;
    float cur_y = y;
    FontFormat fmt = font->current_format;
    
    glColor4f(fmt.color.x, fmt.color.y, fmt.color.z, fmt.color.w);
    
    for (const char* p = text; *p; p++) {
        char c = *p;
        if (c == 0xC2) { /* UTF-8 § (0xC2A7) - skip next byte */
            p++;
            continue;
        }
        if (c == 0xA7) { /* § character */
            p++;
            if (*p) font_apply_format_code((FontContext*)font, *p);
            continue;
        }
        
        if (c < FONT_FIRST_GLYPH || c > FONT_LAST_GLYPH) {
            c = '?';
        }
        
        const GlyphInfo* g = &font->glyphs[c - FONT_FIRST_GLYPH];
        if (!g->valid) continue;
        
        float adv = font_get_glyph_advance((FontContext*)font, *p, fmt.bold);
        if (fmt.italic) adv *= (1.0f + ITALIC_SHEAR);
        
        if (max_width > 0 && cur_x + adv > x + max_width) {
            break;
        }
        
        /* Calculate UV coordinates */
        float u0 = g->x / (float)FONT_TEXTURE_WIDTH;
        float v0 = g->y / (float)FONT_TEXTURE_HEIGHT;
        float u1 = (g->x + FONT_GLYPH_SIZE) / (float)FONT_TEXTURE_WIDTH;
        float v1 = (g->y + FONT_GLYPH_SIZE) / (float)FONT_TEXTURE_HEIGHT;
        
        float gx = cur_x;
        float gy = cur_y;
        float gw = FONT_GLYPH_SIZE * font->scale;
        float gh = FONT_GLYPH_SIZE * font->scale;
        
        /* Apply italic shear */
        float shear = 0.0f;
        if (font->current_format.italic) {
            shear = ITALIC_SHEAR * FONT_GLYPH_SIZE * font->scale;
        }
        
        glBegin(GL_QUADS);
        glTexCoord2f(u0, v1); glVertex2f(gx, gy + gh);
        glTexCoord2f(u1, v1); glVertex2f(gx + gw + shear, gy + gh);
        glTexCoord2f(u1, v0); glVertex2f(gx + gw, gy);
        glTexCoord2f(u0, v0); glVertex2f(gx + shear, gy);
        glEnd();
        
        /* Bold: render again offset by 1 pixel */
        if (font->current_format.bold) {
            glBegin(GL_QUADS);
            glTexCoord2f(u0, v1); glVertex2f(gx + font->scale, gy + gh);
            glTexCoord2f(u1, v1); glVertex2f(gx + gw + shear + font->scale, gy + gh);
            glTexCoord2f(u1, v0); glVertex2f(gx + gw + font->scale, gy);
            glTexCoord2f(u0, v0); glVertex2f(gx + shear + font->scale, gy);
            glEnd();
        }
        
        /* Underline */
        if (font->current_format.underline) {
            glBegin(GL_LINES);
            glVertex2f(cur_x, cur_y - 1);
            glVertex2f(cur_x + adv, cur_y - 1);
            glEnd();
        }
        
        /* Strikethrough */
        if (font->current_format.strikethrough) {
            glBegin(GL_LINES);
            glVertex2f(cur_x, cur_y + FONT_GLYPH_SIZE * font->scale / 2);
            glVertex2f(cur_x + adv, cur_y + FONT_GLYPH_SIZE * font->scale / 2);
            glEnd();
        }
        
        cur_x += adv;
    }
    
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    
    return cur_x - x;
}

float font_render_text_with_shadow(FontContext* font, const char* text, float x, float y, float max_width) {
    if (!font || !text) return 0.0f;
    if (!font->current_format.shadow) {
        return font_render_text(font, text, x, y, max_width);
    }
    
    /* Render shadow first */
    FontFormat saved_fmt = font->current_format;
    Vec4 saved_color = font->current_format.color;
    
    font->current_format.color = font->shadow_color;
    font->current_format.shadow = false;
    font_render_text(font, text, x + font->shadow_offset, y - font->shadow_offset, max_width);
    
    /* Restore and render main text */
    font->current_format = saved_fmt;
    return font_render_text(font, text, x, y, max_width);
}

/* Text wrapping implementation */
int font_wrap_text(const FontContext* font, const char* text, float max_width, String255* out_lines, int max_lines) {
    if (!font || !text || !out_lines || max_lines <= 0) return -1;
    
    int line_count = 0;
    const char* line_start = text;
    const char* last_break = text;
    float line_width = 0.0f;
    
    for (const char* p = text; *p; p++) {
        char c = *p;
        if (c == 0xC2) { p++; continue; } /* Skip UTF-8 § prefix */
        if (c == 0xA7) { p++; continue; } /* Skip format code */
        
        float adv = font_get_glyph_advance((FontContext*)font, c, false);
        if (line_width + adv > max_width) {
            if (p == text) { /* Single char too wide */
                last_break = p + 1;
            }
            
            if (last_break > text) {
                size_t len = last_break - text;
                if (len >= 255) len = 254;
                memcpy(out_lines[line_count].data, text, len);
                out_lines[line_count].data[len] = '\0';
                out_lines[line_count].len = (uint16_t)len;
                line_count++;
                if (line_count >= max_lines) return line_count;
                
                text = last_break;
                p = last_break - 1;
                line_width = 0;
                last_break = text;
                continue;
            }
        }
        
        if (c == ' ') last_break = p + 1;
        float adv = font_get_glyph_advance((FontContext*)font, c, false);
        line_width += adv;
    }
    
    /* Last line */
    if (text < text + strlen(text)) {
        size_t len = strlen(text);
        if (len >= 255) len = 254;
        memcpy(out_lines[line_count].data, text, len);
        out_lines[line_count].data[len] = '\0';
        out_lines[line_count].len = (uint16_t)len;
        line_count++;
    }
    
    return line_count;
}

/* ------------------------------------------------------------------------- */
/* Format code parsing (public API)                                          */
/* ------------------------------------------------------------------------- */

int font_apply_format_code(FontContext* font, char code) {
    if (!font) return -1;
    
    FontFormat* fmt = &font->current_format;
    
    if (code >= '0' && code <= '9') {
        fmt->color = MC_COLORS[code - '0'];
    } else if (code >= 'a' && code <= 'f') {
        fmt->color = MC_COLORS[code - 'a' + 10];
    } else if (code == 'r') {
        font_reset_format(font);
    } else if (code == 'l') {
        fmt->bold = true;
    } else if (code == 'o') {
        fmt->italic = true;
    } else if (code == 'n') {
        fmt->underline = true;
    } else if (code == 'm') {
        fmt->strikethrough = true;
    } else if (code == 'k') {
        fmt->obfuscated = true;
    } else {
        return -1;
    }
    return 0;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

void font_set_scale(FontContext* font, float scale) {
    if (!font) return;
    font->scale = scale;
    font->shadow_offset = (int)(SHADOW_OFFSET * scale);
}

void font_set_shadow(FontContext* font, bool enabled) {
    if (font) font->current_format.shadow = enabled;
}

void font_set_shadow_color(FontContext* font, Vec4 color) {
    if (font) font->shadow_color = color;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

FontFormat font_get_format(const FontContext* font) {
    return font ? font->current_format : (FontFormat){0};
}

void font_set_scale(FontContext* font, float scale) {
    if (!font) return;
    font->scale = scale;
    font->shadow_offset = (int)(SHADOW_OFFSET * scale);
}

void font_set_shadow(FontContext* font, bool enabled) {
    if (font) font->current_format.shadow = enabled;
}

void font_set_shadow_color(FontContext* font, Vec4 color) {
    if (font) font->shadow_color = color;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

float font_measure_text(const FontContext* font, const char* text) {
    if (!font || !text) return 0.0f;
    return font_get_text_width_internal(font, text, true);
}

FontFormat font_get_format(const FontContext* font) {
    return font ? font->current_format : (FontFormat){0};
}

void font_set_scale(FontContext* font, float scale) {
    if (!font) return;
    font->scale = scale;
    font->shadow_offset = (int)(SHADOW_OFFSET * scale);
}

void font_set_shadow(FontContext* font, bool enabled) {
    if (font) font->current_format.shadow = enabled;
}

void font_set_shadow_color(FontContext* font, Vec4 color) {
    if (font) font->shadow_color = color;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

float font_measure_text(const FontContext* font, const char* text) {
    if (!font || !text) return 0.0f;
    return font_get_text_width_internal(font, text, true);
}

FontFormat font_get_format(const FontContext* font) {
    return font ? font->current_format : (FontFormat){0};
}

void font_set_scale(FontContext* font, float scale) {
    if (!font) return;
    font->scale = scale;
    font->shadow_offset = (int)(SHADOW_OFFSET * scale);
}

void font_set_shadow(FontContext* font, bool enabled) {
    if (font) font->current_format.shadow = enabled;
}

void font_set_shadow_color(FontContext* font, Vec4 color) {
    if (font) font->shadow_color = color;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

float font_measure_text(const FontContext* font, const char* text) {
    if (!font || !text) return 0.0f;
    return font_get_text_width_internal(font, text, true);
}

FontFormat font_get_format(const FontContext* font) {
    return font ? font->current_format : (FontFormat){0};
}

void font_set_scale(FontContext* font, float scale) {
    if (!font) return;
    font->scale = scale;
    font->shadow_offset = (int)(SHADOW_OFFSET * scale);
}

void font_set_shadow(FontContext* font, bool enabled) {
    if (font) font->current_format.shadow = enabled;
}

void font_set_shadow_color(FontContext* font, Vec4 color) {
    if (font) font->shadow_color = color;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

float font_measure_text(const FontContext* font, const char* text) {
    if (!font || !text) return 0.0f;
    return font_get_text_width_internal(font, text, true);
}

FontFormat font_get_format(const FontContext* font) {
    return font ? font->current_format : (FontFormat){0};
}

void font_set_scale(FontContext* font, float scale) {
    if (!font) return;
    font->scale = scale;
    font->shadow_offset = (int)(SHADOW_OFFSET * scale);
}

void font_set_shadow(FontContext* font, bool enabled) {
    if (font) font->current_format.shadow = enabled;
}

void font_set_shadow_color(FontContext* font, Vec4 color) {
    if (font) font->shadow_color = color;
}

void font_reset_format(FontContext* font) {
    if (!font) return;
    font->current_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .bold = false,
        .italic = false,
        .underline = false,
        .strikethrough = false,
        .shadow = true,
        .obfuscated = false
    };
}

float font_measure_text(const FontContext* font, const char* text) {
    if (!font || !text) return 0.0f;
    return font_get_text_width_internal(font, text, true);
}

/* ------------------------------------------------------------------------- */
/* Text layout helpers                                                       */
/* ------------------------------------------------------------------------- */

int font_wrap_text(const FontContext* font, const char* text, float max_width, String255* out_lines, int max_lines) {
    if (!font || !text || !out_lines || max_lines <= 0) return -1;
    
    int line_count = 0;
    const char* line_start = text;
    const char* last_break = text;
    float line_width = 0.0f;
    
    for (const char* p = text; *p; p++) {
        char c = *p;
        if (c == 0xC2) { p++; continue; } /* Skip UTF-8 § prefix */
        if (c == 0xA7) { p++; continue; } /* Skip format code */
        
        float adv = font_get_glyph_advance((FontContext*)font, c, false);
        if (line_width + adv > max_width) {
            if (p == text) { /* Single char too wide */
                last_break = p + 1;
            }
            
            if (last_break > text) {
                size_t len = last_break - text;
                if (len >= 255) len = 254;
                memcpy(out_lines[line_count].data, text, len);
                out_lines[line_count].data[len] = '\0';
                out_lines[line_count].len = (uint16_t)len;
                line_count++;
                if (line_count >= max_lines) return line_count;
                
                text = last_break;
                p = last_break - 1;
                line_width = 0;
                last_break = text;
                continue;
            }
        }
        
        if (c == ' ') last_break = p + 1;
        float adv = font_get_glyph_advance((FontContext*)font, c, false);
        line_width += adv;
    }
    
    /* Last line */
    if (text < text + strlen(text)) {
        size_t len = strlen(text);
        if (len >= 255) len = 254;
        memcpy(out_lines[line_count].data, text, len);
        out_lines[line_count].data[len] = '\0';
        out_lines[line_count].len = (uint16_t)len;
        line_count++;
    }
    
    return line_count;
}

int font_wrap_text(const FontContext* font, const char* text, float max_width, String255* out_lines, int max_lines) {
    if (!font || !text || !out_lines || max_lines <= 0) return -1;
    
    int line_count = 0;
    const char* line_start = text;
    const char* last_break = text;
    float line_width = 0.0f;
    
    for (const char* p = text; *p; p++) {
        char c = *p;
        if (c == 0xC2) { p++; continue; } /* Skip UTF-8 § prefix */
        if (c == 0xA7) { p++; continue; } /* Skip format code */
        
        float adv = font_get_glyph_advance((FontContext*)font, c, false);
        if (line_width + adv > max_width) {
            if (p == text) { /* Single char too wide */
                last_break = p + 1;
            }
            
            if (last_break > text) {
                size_t len = last_break - text;
                if (len >= 255) len = 254;
                memcpy(out_lines[line_count].data, text, len);
                out_lines[line_count].data[len] = '\0';
                out_lines[line_count].len = (uint16_t)len;
                line_count++;
                if (line_count >= max_lines) return line_count;
                
                text = last_break;
                p = last_break - 1;
                line_width = 0;
                last_break = text;
                continue;
            }
        }
        
        if (c == ' ') last_break = p + 1;
        float adv = font_get_glyph_advance((FontContext*)font, c, false);
        line_width += adv;
    }
    
    /* Last line */
    if (text < text + strlen(text)) {
        size_t len = strlen(text);
        if (len >= 255) len = 254;
        memcpy(out_lines[line_count].data, text, len);
        out_lines[line_count].data[len] = '\0';
        out_lines[line_count].len = (uint16_t)len;
        line_count++;
    }
    
    return line_count;
}