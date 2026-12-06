#ifndef CELLULAR_CRAFT_JSON_TEXT_H
#define CELLULAR_CRAFT_JSON_TEXT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "font.h"
#include "protocol_26_3.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file json_text.h
 * @brief Minecraft JSON text component parsing and rendering.
 * 
 * Supports Minecraft's JSON text component format:
 * - Text with color, bold, italic, underline, strikethrough, obfuscated
 * - Click events (open_url, run_command, suggest_command, change_page)
 * - Hover events (show_text, show_item, show_entity)
 * - Translatable text with arguments
 * - Extra siblings array
 * - Selector (@p, @a, @e, @r, @s)
 * 
 * References:
 * - https://minecraft.wiki/w/Raw_JSON_text_format
 * - Protocol 777 (Minecraft 26.3)
 */

#define JSON_TEXT_MAX_DEPTH 32
#define JSON_TEXT_MAX_LENGTH 32767

/* JSON Text component types */
typedef enum JsonTextType {
    JSON_TEXT_STRING = 0,        /* Plain string */
    JSON_TEXT_TRANSLATABLE = 1,  /* Translatable key with args */
    JSON_TEXT_SCORE = 2,         /* Score component */
    JSON_TEXT_SELECTOR = 3,      /* Selector (@p, @a, @e, @r, @s) */
    JSON_TEXT_KEYBIND = 4,       /* Keybind display */
    JSON_TEXT_NBT = 5,           /* NBT data */
} JsonTextType;

/* Click event actions */
typedef enum JsonClickAction {
    CLICK_NONE = 0,
    CLICK_OPEN_URL = 1,
    CLICK_RUN_COMMAND = 2,
    CLICK_SUGGEST_COMMAND = 3,
    CLICK_CHANGE_PAGE = 4,
    CLICK_COPY_TO_CLIPBOARD = 5,
} JsonClickAction;

/* Hover event actions */
typedef enum JsonHoverAction {
    HOVER_NONE = 0,
    HOVER_SHOW_TEXT = 1,
    HOVER_SHOW_ITEM = 2,
    HOVER_SHOW_ENTITY = 3,
} JsonHoverAction;

/* Text formatting flags (mirrors FontFormat) */
typedef struct JsonTextFormat {
    Vec4 color;
    bool bold;
    bool italic;
    bool underline;
    bool strikethrough;
    bool obfuscated;
    bool shadow;  /* Shadow enabled */
} JsonTextFormat;

/* Click event */
typedef struct JsonClickEvent {
    JsonClickAction action;
    String255 value;  /* URL, command, or page number */
} JsonClickEvent;

/* Hover event */
typedef struct JsonHoverEvent {
    JsonHoverAction action;
    /* Union of possible hover contents */
    struct {
        String32767 text;           /* For show_text */
        struct {                    /* For show_item */
            String255 id;           /* Item ID */
            int32_t count;          /* Count */
            String32767 tag;        /* NBT tag */
        } item;
        struct {                    /* For show_entity */
            String255 type;         /* Entity type */
            UUID16 UUID16;              /* Entity UUID16 */
            String32767 name;       /* Custom name */
        } entity;
    } contents;
} JsonHoverEvent;

/* JSON Text Component */
typedef struct JsonTextComponent {
    JsonTextType type;
    
    /* For string type */
    String32767 text;
    
    /* For translatable type */
    String255 translate_key;
    String255* with_args;      /* Array of arguments */
    int with_count;
    
    /* For score type */
    struct {
        String255 name;       /* Score holder */
        String255 objective;  /* Objective name */
        String32767 value;    /* Optional resolved value */
    } score;
    
    /* For selector type */
    String255 selector_pattern;
    
    /* For keybind */
    String255 keybind;
    
    /* For NBT */
    String32767 nbt_path;
    String255 nbt_block_entity;
    String255 nbt_entity;
    String255 nbt_storage;
    String255 nbt_path_str;
    bool nbt_interpret;
    
    /* Formatting */
    JsonTextFormat format;
    
    /* Events */
    JsonClickEvent click_event;
    bool has_click_event;
    JsonHoverEvent hover_event;
    bool has_hover_event;
    
    /* Extra siblings */
    struct JsonTextComponent* extra;
    int extra_count;
    int extra_capacity;
} JsonTextComponent;

/* Parsed text segment for rendering */
typedef struct JsonTextSegment {
    char text[256];
    int length;
    JsonTextFormat format;
    bool has_click_event;
    JsonClickEvent click_event;
    bool has_hover_event;
    JsonHoverEvent hover_event;
} JsonTextSegment;

/* Parsed text result */
typedef struct JsonTextParseResult {
    JsonTextSegment* segments;
    int segment_count;
    int segment_capacity;
    int total_width;  /* In virtual pixels at 1x scale */
    int total_height; /* In virtual pixels at 1x scale (for wrapped) */
} JsonTextParseResult;

/* ------------------------------------------------------------------------- */
/* JSON Text Parser                                                          */
/* ------------------------------------------------------------------------- */

/**
 * @brief Parse JSON text component from string.
 * 
 * Parses Minecraft JSON text component format into internal representation.
 * Handles all component types, formatting, events, and extra siblings.
 * 
 * @param json JSON string (null-terminated).
 * @param out_result Pointer to receive parse result (caller must free).
 * @return 0 on success, non-zero on error.
 */
int json_text_parse(const char* json, struct JsonTextParseResult** out_result);

/**
 * @brief Free parse result and all segments.
 * @param result Parse result to free.
 */
void json_text_parse_result_free(struct JsonTextParseResult* result);

/**
 * @brief Render parsed JSON text using font context.
 * 
 * Renders all segments with proper formatting, shadows, and click/hover events.
 * 
 * @param font Font context.
 * @param result Parsed text result.
 * @param x Virtual X coordinate.
 * @param y Virtual Y coordinate.
 * @param max_width Maximum width (0 = no limit).
 * @return Total rendered width in virtual pixels.
 */
float json_text_render(const FontContext* font, const struct JsonTextParseResult* result,
                        float x, float y, float max_width);

/**
 * @brief Measure JSON text width.
 * @param font Font context.
 * @param result Parsed text result.
 * @return Total width in virtual pixels.
 */
float json_text_measure_width(const FontContext* font, const struct JsonTextParseResult* result);

/**
 * @brief Measure JSON text height (for wrapped text).
 * @param font Font context.
 * @param result Parsed text result.
 * @param max_width Maximum width for wrapping.
 * @return Height in virtual pixels.
 */
float json_text_measure_height(const FontContext* font, const struct JsonTextParseResult* result,
                                float max_width);

/* ------------------------------------------------------------------------- */
/* Utility Functions                                                         */
/* ------------------------------------------------------------------------- */

/**
 * @brief Parse color from string (hex, named, or RGB).
 * 
 * Supports: "#RRGGBB", "#RRGGBBAA", "red", "blue", "rgb(r,g,b)", "rgba(r,g,b,a)"
 * 
 * @param str Color string.
 * @param out_color Output color.
 * @return 0 on success, -1 on error.
 */
int json_text_parse_color(const char* str, Vec4* out_color);

/**
 * @brief Resolve translatable key to localized string.
 * 
 * Looks up translation key in language files (not implemented - returns key).
 * 
 * @param key Translation key.
 * @param args Arguments array (for %s, %d, etc.).
 * @param arg_count Number of arguments.
 * @param out_buffer Output buffer.
 * @param buffer_size Buffer size.
 * @return 0 on success, -1 on error.
 */
int json_text_resolve_translatable(const char* key, const char** args, int arg_count,
                                    char* out_buffer, size_t buffer_size);

/**
 * @brief Resolve selector to entity list (stub).
 * @param pattern Selector pattern (@p, @a, @e, @r, @s, @e[...]).
 * @param out_names Array to receive entity names.
 * @param max_names Maximum names to return.
 * @return Number of names resolved.
 */
int json_text_resolve_selector(const char* pattern, String255* out_names, int max_names);

/* ------------------------------------------------------------------------- */
/* Simple JSON Parser (for embedded use)                                     */
/* ------------------------------------------------------------------------- */

/* JSON value types */
typedef enum JsonValueType {
    JSON_NULL = 0,
    JSON_BOOL,
    JSON_NUMBER,
    JSON_STRING,
    JSON_ARRAY,
    JSON_OBJECT,
} JsonValueType;

/* Forward declaration */
struct JsonValue;

/* JSON value structure */
typedef struct JsonValue {
    JsonValueType type;
    union {
        bool bool_val;
        double num_val;
        char* str_val;
        struct {
            struct JsonValue** items;
            int count;
            int capacity;
        } array;
        struct {
            char** keys;
            struct JsonValue** values;
            int count;
            int capacity;
        } object;
    };
} JsonValue;

/**
 * @brief Parse JSON string into value tree.
 * @param json JSON string.
 * @param out_value Output value (caller must free with json_value_free).
 * @return 0 on success, non-zero on error.
 */
int json_parse(const char* json, struct JsonValue** out_value);

/**
 * @brief Free JSON value tree.
 * @param value Value to free.
 */
void json_value_free(struct JsonValue* value);

/**
 * @brief Get object member by key.
 * @param obj Object value.
 * @param key Member key.
 * @return Member value or NULL if not found.
 */
struct JsonValue* json_object_get(const struct JsonValue* obj, const char* key);

/**
 * @brief Get array element by index.
 * @param arr Array value.
 * @param index Element index.
 * @return Element value or NULL if out of bounds.
 */
struct JsonValue* json_array_get(const struct JsonValue* arr, int index);

/* Helper macros for type checking */
#define JSON_IS_STRING(v) ((v) && (v)->type == JSON_STRING)
#define JSON_IS_NUMBER(v) ((v) && (v)->type == JSON_NUMBER)
#define JSON_IS_BOOL(v) ((v) && (v)->type == JSON_BOOL)
#define JSON_IS_ARRAY(v) ((v) && (v)->type == JSON_ARRAY)
#define JSON_IS_OBJECT(v) ((v) && (v)->type == JSON_OBJECT)

/* Type-safe getters */
static inline const char* json_get_string(const struct JsonValue* v) {
    return JSON_IS_STRING(v) ? v->str_val : NULL;
}

static inline double json_get_number(const struct JsonValue* v) {
    return JSON_IS_NUMBER(v) ? v->num_val : 0.0;
}

static inline bool json_get_bool(const struct JsonValue* v) {
    return JSON_IS_BOOL(v) ? v->bool_val : false;
}

static inline int json_array_size(const struct JsonValue* v) {
    return JSON_IS_ARRAY(v) ? v->array.count : 0;
}

static inline struct JsonValue* json_array_get_idx(const struct JsonValue* v, int idx) {
    return JSON_IS_ARRAY(v) && idx >= 0 && idx < v->array.count ? v->array.items[idx] : NULL;
}

static inline struct JsonValue* json_object_get_key(const struct JsonValue* v, const char* key) {
    if (!JSON_IS_OBJECT(v)) return NULL;
    for (int i = 0; v->object.count > i; i++) {
        if (strcmp(v->object.keys[i], key) == 0) return v->object.values[i];
    }
    return NULL;
}

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_JSON_TEXT_H */
