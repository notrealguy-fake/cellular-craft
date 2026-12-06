#include "json_text.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>

/* ------------------------------------------------------------------------- */
/* JSON Parser Implementation                                                */
/* ------------------------------------------------------------------------- */

#define JSON_PARSE_STACK_MAX 128

typedef struct JsonParser {
    const char* json;
    size_t pos;
    size_t len;
    int depth;
    char error[256];
} JsonParser;

static void json_parser_init(JsonParser* p, const char* json) {
    p->json = json;
    p->pos = 0;
    p->len = strlen(json);
    p->depth = 0;
    p->error[0] = '\0';
}

static void json_set_error(JsonParser* p, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(p->error, sizeof(p->error), fmt, args);
    va_end(args);
}

static void json_skip_whitespace(JsonParser* p) {
    while (p->pos < p->len && isspace((unsigned char)p->json[p->pos])) {
        p->pos++;
    }
}

static int json_parse_value(JsonParser* p, struct JsonValue** out_val);

static struct JsonValue* json_value_alloc(JsonValueType type) {
    struct JsonValue* v = calloc(1, sizeof(struct JsonValue));
    if (!v) return NULL;
    v->type = type;
    return v;
}

static void json_value_free_array(struct JsonValue* v) {
    for (int i = 0; i < v->array.count; i++) {
        json_value_free(v->array.items[i]);
    }
    free(v->array.items);
}

static void json_value_free_object(struct JsonValue* v) {
    for (int i = 0; i < v->object.count; i++) {
        free(v->object.keys[i]);
        json_value_free(v->object.values[i]);
    }
    free(v->object.keys);
    free(v->object.values);
}

void json_value_free(struct JsonValue* v) {
    if (!v) return;
    switch (v->type) {
        case JSON_STRING:
            free(v->str_val);
            break;
        case JSON_ARRAY:
            json_value_free_array(v);
            break;
        case JSON_OBJECT:
            json_value_free_object(v);
            break;
        default:
            break;
    }
    free(v);
}

static int json_parse_string(JsonParser* p, char** out_str) {
    if (p->pos >= p->len || p->json[p->pos] != '"') return -1;
    p->pos++; /* Skip opening quote */
    
    size_t start = p->pos;
    size_t len = 0;
    char* str = malloc(p->len + 1);
    if (!str) return -1;
    
    while (p->pos < p->len) {
        char c = p->json[p->pos++];
        if (c == '"') {
            str[len] = '\0';
            *out_str = str;
            return 0;
        }
        if (c == '\\') {
            if (p->pos >= p->len) { free(str); return -1; }
            char esc = p->json[p->pos++];
            switch (esc) {
                case '"': str[len++] = '"'; break;
                case '\\': str[len++] = '\\'; break;
                case '/': str[len++] = '/'; break;
                case 'b': str[len++] = '\b'; break;
                case 'f': str[len++] = '\f'; break;
                case 'n': str[len++] = '\n'; break;
                case 'r': str[len++] = '\r'; break;
                case 't': str[len++] = '\t'; break;
                case 'u': /* Unicode escape - simplified */
                    p->pos += 4; /* Skip 4 hex digits */
                    str[len++] = '?'; break;
                default: str[len++] = esc; break;
            }
        } else {
            str[len++] = c;
        }
    }
    free(str);
    return -1;
}

static int json_parse_number(JsonParser* p, double* out_num) {
    char buf[64];
    int i = 0;
    while (p->pos < p->len && i < 63) {
        char c = p->json[p->pos];
        if (isdigit(c) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') {
            buf[i++] = p->json[p->pos++];
        } else break;
    }
    buf[i] = '\0';
    if (i == 0) return -1;
    char* end;
    double val = strtod(buf, &end);
    *out_num = val;
    return (end == buf + strlen(buf)) ? 0 : -1;
}

static int json_parse_object(JsonParser* p, struct JsonValue** out_val) {
    if (p->pos >= p->len || p->json[p->pos] != '{') return -1;
    p->pos++; /* Skip '{' */
    
    struct JsonValue* obj = json_value_alloc(JSON_OBJECT);
    if (!obj) return -1;
    
    obj->object.capacity = 8;
    obj->object.keys = calloc(8, sizeof(char*));
    obj->object.values = calloc(8, sizeof(struct JsonValue*));
    
    while (p->pos < p->len) {
        json_skip_whitespace(p);
        if (p->pos >= p->len) { json_value_free(*out_val); return -1; }
        
        if (p->json[p->pos] == '}') {
            p->pos++;
            break;
        }
        
        if (p->json[p->pos] != '"') { json_value_free(*out_val); return -1; }
        
        char* key = NULL;
        if (json_parse_string(p, &obj->object.keys[obj->object.count]) != 0) {
            json_value_free(obj);
            return -1;
        }
        
        json_skip_whitespace(p);
        if (p->pos >= p->len || p->json[p->pos] != ':') {
            json_value_free(*out_val); return -1;
        }
        p->pos++; /* Skip ':' */
        
        json_skip_whitespace(p);
        
        struct JsonValue* val = NULL;
        if (json_parse_value(p, &obj->object.values[obj->object.count]) != 0) {
            json_value_free(*out_val);
            return -1;
        }
        
        obj->object.count++;
        
        if (obj->object.count >= obj->object.capacity) {
            int new_cap = obj->object.capacity * 2;
            char** new_keys = realloc(obj->object.keys, new_cap * sizeof(char*));
            struct JsonValue** new_vals = realloc(obj->object.values, new_cap * sizeof(struct JsonValue*));
            if (!new_keys || !new_vals) { json_value_free(obj); return -1; }
            obj->object.keys = new_keys;
            obj->object.values = new_vals;
            obj->object.capacity = new_cap;
        }
        
        json_skip_whitespace(p);
        if (p->pos >= p->len) { json_value_free(obj); return -1; }
        if (p->json[p->pos] == '}') {
            p->pos++;
            break;
        }
        if (p->json[p->pos] != ',') { json_value_free(obj); return -1; }
        p->pos++;
    }
    
    *out_val = obj;
    return 0;
}

static int json_parse_array(JsonParser* p, struct JsonValue** out_val) {
    if (p->pos >= p->len || p->json[p->pos] != '[') return -1;
    p->pos++; /* Skip '[' */
    
    struct JsonValue* arr = json_value_alloc(JSON_ARRAY);
    if (!arr) return -1;
    
    arr->array.capacity = 8;
    arr->array.items = calloc(8, sizeof(struct JsonValue*));
    
    while (p->pos < p->len) {
        json_skip_whitespace(p);
        if (p->pos >= p->len) { json_value_free(arr); return -1; }
        
        if (p->json[p->pos] == ']') {
            p->pos++;
            break;
        }
        
        struct JsonValue* elem = NULL;
        if (json_parse_value(p, &arr->array.items[arr->array.count]) != 0) {
            json_value_free(arr);
            return -1;
        }
        arr->array.count++;
        
        if (arr->array.count >= arr->array.capacity) {
            int new_cap = arr->array.capacity * 2;
            struct JsonValue** new_items = realloc(arr->array.items, new_cap * sizeof(struct JsonValue*));
            if (!new_items) { json_value_free(arr); return -1; }
            arr->array.items = new_items;
            arr->array.capacity = new_cap;
        }
        
        json_skip_whitespace(p);
        if (p->pos >= p->len) { json_value_free(arr); return -1; }
        if (p->json[p->pos] == ']') {
            p->pos++;
            break;
        }
        if (p->json[p->pos] != ',') { json_value_free(arr); return -1; }
        p->pos++;
    }
    
    *out_val = arr;
    return 0;
}

static int json_parse_value(JsonParser* p, struct JsonValue** out_val) {
    json_skip_whitespace(p);
    if (p->pos >= p->len) return -1;
    
    char c = p->json[p->pos];
    
    if (c == '"') {
        char* str = NULL;
        if (json_parse_string(p, &str) != 0) return -1;
        struct JsonValue* v = json_value_alloc(JSON_STRING);
        v->str_val = str;
        *out_val = v;
        return 0;
    }
    
    if (c == 't' && p->pos + 3 < p->len && strncmp(p->json + p->pos, "true", 4) == 0) {
        p->pos += 4;
        struct JsonValue* v = json_value_alloc(JSON_BOOL);
        v->bool_val = true;
        *out_val = v;
        return 0;
    }
    
    if (c == 'f' && p->pos + 4 < p->len && strncmp(p->json + p->pos, "false", 5) == 0) {
        p->pos += 5;
        struct JsonValue* v = json_value_alloc(JSON_BOOL);
        v->bool_val = false;
        *out_val = v;
        return 0;
    }
    
    if (c == 'n' && p->pos + 3 < p->len && strncmp(p->json + p->pos, "null", 4) == 0) {
        p->pos += 4;
        struct JsonValue* v = json_value_alloc(JSON_NULL);
        *out_val = v;
        return 0;
    }
    
    if (c == '-' || isdigit(c)) {
        double num;
        if (json_parse_number(p, &num) != 0) return -1;
        struct JsonValue* v = json_value_alloc(JSON_NUMBER);
        v->num_val = num;
        *out_val = v;
        return 0;
    }
    
    if (c == '[') {
        return json_parse_array(p, out_val);
    }
    
    if (c == '{') {
        return json_parse_object(p, out_val);
    }
    
    return -1;
}

int json_parse(const char* json, struct JsonValue** out_value) {
    if (!json || !out_value) return -1;
    
    JsonParser parser;
    json_parser_init(&parser, json);
    
    struct JsonValue* val = NULL;
    int result = json_parse_value(&parser, &val);
    
    json_skip_whitespace(&parser);
    if (result != 0 || parser.pos != parser.len) {
        if (val) json_value_free(val);
        return -1;
    }
    
    *out_value = val;
    return 0;
}

void json_value_free(struct JsonValue* v) {
    if (!v) return;
    switch (v->type) {
        case JSON_STRING:
            free(v->str_val);
            break;
        case JSON_ARRAY:
            for (int i = 0; i < v->array.count; i++) {
                json_value_free(v->array.items[i]);
            }
            free(v->array.items);
            break;
        case JSON_OBJECT:
            for (int i = 0; i < v->object.count; i++) {
                free(v->object.keys[i]);
                json_value_free(v->object.values[i]);
            }
            free(v->object.keys);
            free(v->object.values);
            break;
        default:
            break;
    }
    free(v);
}

struct JsonValue* json_object_get(const struct JsonValue* obj, const char* key) {
    if (!obj || obj->type != JSON_OBJECT || !key) return NULL;
    for (int i = 0; i < obj->object.count; i++) {
        if (strcmp(obj->object.keys[i], key) == 0) {
            return obj->object.values[i];
        }
    }
    return NULL;
}

struct JsonValue* json_array_get(const struct JsonValue* arr, int index) {
    if (!arr || arr->type != JSON_ARRAY) return NULL;
    if (index < 0 || index >= arr->array.count) return NULL;
    return arr->array.items[index];
}

/* ------------------------------------------------------------------------- */
/* JSON Text Component Parser                                                */
/* ------------------------------------------------------------------------- */

static int json_text_parse_format(const struct JsonValue* obj, JsonTextFormat* fmt) {
    if (!obj || obj->type != JSON_OBJECT) return -1;
    
    const struct JsonValue* v;
    
    v = json_object_get(obj, "color");
    if (v && JSON_IS_STRING(v)) {
        json_text_parse_color(v->str_val, &fmt->color);
    }
    
    v = json_object_get(obj, "bold");
    if (v && JSON_IS_BOOL(v)) fmt->bold = v->bool_val;
    
    v = json_object_get(obj, "italic");
    if (v && JSON_IS_BOOL(v)) fmt->italic = v->bool_val;
    
    v = json_object_get(obj, "underlined");
    if (v && JSON_IS_BOOL(v)) fmt->underline = v->bool_val;
    
    v = json_object_get(obj, "strikethrough");
    if (v && JSON_IS_BOOL(v)) fmt->strikethrough = v->bool_val;
    
    v = json_object_get(obj, "obfuscated");
    if (v && JSON_IS_BOOL(v)) fmt->obfuscated = v->bool_val;
    
    v = json_object_get(obj, "shadow");
    if (v && JSON_IS_BOOL(v)) fmt->shadow = v->bool_val;
    
    return 0;
}

static int json_text_parse_click_event(const struct JsonValue* obj, JsonClickEvent* evt) {
    if (!obj || obj->type != JSON_OBJECT) return -1;
    
    const struct JsonValue* action_v = json_object_get(obj, "action");
    const struct JsonValue* value_v = json_object_get(obj, "value");
    
    if (!action_v || !JSON_IS_STRING(action_v)) return -1;
    if (!value_v || !JSON_IS_STRING(value_v)) return -1;
    
    if (strcmp(action_v->str_val, "open_url") == 0) evt->action = CLICK_OPEN_URL;
    else if (strcmp(action_v->str_val, "run_command") == 0) evt->action = CLICK_RUN_COMMAND;
    else if (strcmp(action_v->str_val, "suggest_command") == 0) evt->action = CLICK_SUGGEST_COMMAND;
    else if (strcmp(action_v->str_val, "change_page") == 0) evt->action = CLICK_CHANGE_PAGE;
    else if (strcmp(action_v->str_val, "copy_to_clipboard") == 0) evt->action = CLICK_COPY_TO_CLIPBOARD;
    else return -1;
    
    strncpy(evt->value.data, value_v->str_val, MAX_STRING_255);
    evt->value.data[MAX_STRING_255] = '\0';
    evt->value.len = (uint16_t)strlen(value_v->str_val);
    
    return 0;
}

static int json_text_parse_hover_event(const struct JsonValue* obj, JsonHoverEvent* evt) {
    if (!obj || obj->type != JSON_OBJECT) return -1;
    
    const struct JsonValue* action_v = json_object_get(obj, "action");
    const struct JsonValue* contents_v = json_object_get(obj, "contents");
    const struct JsonValue* value_v = json_object_get(obj, "value"); /* Legacy */
    
    if (!action_v || !JSON_IS_STRING(action_v)) return -1;
    
    if (strcmp(action_v->str_val, "show_text") == 0) {
        evt->action = HOVER_SHOW_TEXT;
        const struct JsonValue* val = contents_v ? contents_v : value_v;
        if (val && JSON_IS_STRING(val)) {
            strncpy(evt->contents.text.data, val->str_val, MAX_STRING_32767);
            evt->contents.text.len = (uint16_t)strlen(val->str_val);
            evt->contents.text.data[evt->contents.text.len] = '\0';
        }
    } else if (strcmp(action_v->str_val, "show_item") == 0) {
        evt->action = HOVER_SHOW_ITEM;
        /* Parse item data - simplified */
    } else if (strcmp(action_v->str_val, "show_entity") == 0) {
        evt->action = HOVER_SHOW_ENTITY;
        /* Parse entity data - simplified */
    } else {
        return -1;
    }
    
    return 0;
}

static int json_text_parse_component(const struct JsonValue* obj, JsonTextComponent* comp) {
    if (!obj || obj->type != JSON_OBJECT) return -1;
    
    memset(comp, 0, sizeof(JsonTextComponent));
    
    const struct JsonValue* v;
    
    /* Type detection */
    v = json_object_get(obj, "text");
    if (v && JSON_IS_STRING(v)) {
        comp->type = JSON_TEXT_STRING;
        strncpy(comp->text.data, v->str_val, MAX_STRING_32767);
        comp->text.len = (uint16_t)strlen(v->str_val);
    } else {
        v = json_object_get(obj, "translate");
        if (v && JSON_IS_STRING(v)) {
            comp->type = JSON_TEXT_TRANSLATABLE;
            strncpy(comp->translate_key.data, v->str_val, MAX_STRING_255);
            comp->translate_key.len = (uint16_t)strlen(v->str_val);
            
            const struct JsonValue* with = json_object_get(obj, "with");
            if (with && with->type == JSON_ARRAY) {
                comp->with_count = with->array.count;
                comp->with_args = malloc(comp->with_count * sizeof(String255));
                for (int i = 0; i < with->array.count; i++) {
                    const struct JsonValue* arg = with->array.items[i];
                    if (JSON_IS_STRING(with->array.items[i])) {
                        strncpy(comp->with_args[i].data, with->array.items[i]->str_val, MAX_STRING_255);
                        comp->with_args[i].len = (uint16_t)strlen(with->array.items[i]->str_val);
                    }
                }
            }
        } else {
            v = json_object_get(obj, "score");
            if (v) {
                comp->type = JSON_TEXT_SCORE;
                /* Parse score object */
            } else {
                v = json_object_get(obj, "selector");
                if (v && JSON_IS_STRING(v)) {
                    comp->type = JSON_TEXT_SELECTOR;
                    strncpy(comp->selector_pattern.data, v->str_val, MAX_STRING_255);
                    comp->selector_pattern.len = (uint16_t)strlen(v->str_val);
                } else {
                    v = json_object_get(obj, "keybind");
                    if (v && JSON_IS_STRING(v)) {
                        comp->type = JSON_TEXT_KEYBIND;
                        strncpy(comp->keybind.data, v->str_val, MAX_STRING_255);
                        comp->keybind.len = (uint16_t)strlen(v->str_val);
                    } else {
                        v = json_object_get(obj, "nbt");
                        if (v && JSON_IS_STRING(v)) {
                            comp->type = JSON_TEXT_NBT;
                            strncpy(comp->nbt_path.data, v->str_val, MAX_STRING_32767);
                            comp->nbt_path.len = (uint16_t)strlen(v->str_val);
                        } else {
                            return -1; /* Unknown type */
                        }
                    }
                }
            }
        }
        
        /* Parse formatting */
        json_text_parse_format(obj, &comp->format);
        
        /* Click event */
        const struct JsonValue* click = json_object_get(obj, "clickEvent");
        if (click) {
            json_text_parse_click_event(click, &comp->click_event);
            comp->has_click_event = true;
        }
        
        /* Hover event */
        const struct JsonValue* hover = json_object_get(obj, "hoverEvent");
        if (hover) {
            json_text_parse_hover_event(hover, &comp->hover_event);
            comp->has_hover_event = true;
        }
        
        /* Extra siblings */
        const struct JsonValue* extra = json_object_get(obj, "extra");
        if (extra && extra->type == JSON_ARRAY) {
            comp->extra_count = extra->array.count;
            comp->extra = malloc(extra->array.count * sizeof(JsonTextComponent));
            comp->extra_capacity = extra->array.count;
            for (int i = 0; i < extra->array.count; i++) {
                json_text_parse_component(extra->array.items[i], &comp->extra[i]);
            }
        }
        
        return 0;
    }
}

/* ------------------------------------------------------------------------- */
/* JSON Text Parser API                                                      */
/* ------------------------------------------------------------------------- */

struct JsonTextParseResult {
    JsonTextSegment* segments;
    int segment_count;
    int segment_capacity;
    int total_width;
    int total_height;
};

struct JsonTextParseResult* json_text_parse_result_alloc(void) {
    struct JsonTextParseResult* r = calloc(1, sizeof(struct JsonTextParseResult));
    r->segment_capacity = 32;
    r->segments = calloc(r->segment_capacity, sizeof(JsonTextSegment));
    return r;
}

void json_text_parse_result_free(struct JsonTextParseResult* result) {
    if (!result) return;
    free(result->segments);
    free(result);
}

int json_text_parse(const char* json, struct JsonTextParseResult** out_result) {
    if (!json || !out_result) return -1;
    
    struct JsonValue* root = NULL;
    if (json_parse(json, &root) != 0) return -1;
    
    struct JsonTextParseResult* result = json_text_parse_result_alloc();
    if (!result) {
        json_value_free(root);
        return -1;
    }
    
    JsonTextComponent root_comp = {0};
    if (json_text_parse_component(root, &root) != 0) {
        json_text_parse_result_free(result);
        json_value_free(root);
        return -1;
    }
    
    json_value_free(root);
    *out_result = result;
    return 0;
}

void json_text_parse_result_free(struct JsonTextParseResult* result) {
    if (!result) return;
    for (int i = 0; i < result->segment_count; i++) {
        JsonTextSegment* seg = &result->segments[i];
        if (seg->has_click_event) {
            /* click_event has no dynamic memory */
        }
        if (seg->has_hover_event) {
            /* hover_event has no dynamic memory in simplified version */
        }
    }
    free(result->segments);
    free(result);
}

/* ------------------------------------------------------------------------- */
/* JSON Text Rendering                                                       */
/* ------------------------------------------------------------------------- */

static void json_text_flatten_component(const JsonTextComponent* comp, 
                                         struct JsonTextParseResult* result,
                                         JsonTextFormat inherited_fmt) {
    JsonTextFormat fmt = inherited_fmt;
    
    /* Apply component's own format */
    if (comp->format.color.x != 0 || comp->format.color.y != 0 || 
        comp->format.color.z != 0 || comp->format.color.w != 0) {
        fmt.color = comp->format.color;
    }
    fmt.bold = fmt.bold || comp->format.bold;
    fmt.italic = fmt.italic || comp->format.italic;
    fmt.underline = fmt.underline || comp->format.underline;
    fmt.strikethrough = fmt.strikethrough || comp->format.strikethrough;
    fmt.obfuscated = fmt.obfuscated || comp->format.obfuscated;
    
    char text_buffer[32768];
    int text_len = 0;
    
    if (comp->type == JSON_TEXT_STRING) {
        strncpy(text_buffer, comp->text.data, sizeof(text_buffer) - 1);
        text_buffer[comp->text.len] = '\0';
        text_len = comp->text.len;
    } else if (comp->type == JSON_TEXT_TRANSLATABLE) {
        /* For now, just use the key as text */
        strncpy(text_buffer, comp->translate_key.data, sizeof(text_buffer) - 1);
        text_buffer[comp->translate_key.len] = '\0';
        text_len = comp->translate_key.len;
    } else {
        text_len = 0;
    }
    
    if (text_len > 0) {
        if (result->segment_count >= result->segment_capacity) {
            result->segment_capacity *= 2;
            result->segments = realloc(result->segments, result->segment_capacity * sizeof(JsonTextSegment));
        }
        
        JsonTextSegment* seg = &result->segments[result->segment_count++];
        memset(seg, 0, sizeof(JsonTextSegment));
        
        strncpy(seg->text, text_buffer, sizeof(seg->text) - 1);
        seg->length = strlen(text_buffer);
        seg->format = fmt;
        
        if (result->has_click_event) {
            seg->has_click_event = true;
            seg->click_event = result->click_event;
        }
        if (result->has_hover_event) {
            seg->has_hover_event = true;
            seg->hover_event = result->hover_event;
        }
        
        result->segment_count++;
    }
    
    /* Process extra siblings */
    for (int i = 0; i < comp->extra_count; i++) {
        json_text_flatten_component(&comp->extra[i], result, fmt);
    }
}

int json_text_parse(const char* json, struct JsonTextParseResult** out_result) {
    if (!json || !out_result) return -1;
    
    struct JsonValue* root = NULL;
    if (json_parse(json, &root) != 0) return -1;
    
    struct JsonTextParseResult* result = calloc(1, sizeof(struct JsonTextParseResult));
    result->segment_capacity = 32;
    result->segments = calloc(32, sizeof(JsonTextSegment));
    
    JsonTextComponent root_comp = {0};
    if (json_text_parse_component(root, &root_comp) != 0) {
        free(result->segments);
        free(result);
        json_value_free(root_comp.extra);
        return -1;
    }
    
    JsonTextFormat base_fmt = {0};
    base_fmt.color = (Vec4){1,1,1,1};
    base_fmt.shadow = true;
    
    json_text_flatten_component(&root_comp, result, base_fmt);
    
    json_value_free(root_comp.extra);
    free(root_comp.extra);
    
    *out_result = result;
    return 0;
}

void json_text_parse_result_free(struct JsonTextParseResult* result) {
    if (!result) return;
    free(result->segments);
    free(result);
}

float json_text_render(const FontContext* font, const struct JsonTextParseResult* result,
                        float x, float y, float max_width) {
    if (!font || !result || result->segment_count == 0) return 0.0f;
    
    float cur_x = x;
    float cur_y = y;
    float total_width = 0.0f;
    
    for (int i = 0; i < result->segment_count; i++) {
        const JsonTextSegment* seg = &result->segments[i];
        if (seg->length == 0) continue;
        
        /* Apply format */
        font->current_format = seg->format;
        
        /* Render text */
        float w = font_render_text_with_shadow((FontContext*)font, seg->text, cur_x, cur_y, max_width > 0 ? max_width - (cur_x - x) : 0);
        
        if (w < 0) break;
        
        cur_x += w;
        total_width += w;
        
        if (max_width > 0 && cur_x - x >= max_width) break;
    }
    
    return total_width;
}

float json_text_measure_width(const FontContext* font, const struct JsonTextParseResult* result) {
    if (!font || !result) return 0.0f;
    
    float total = 0.0f;
    for (int i = 0; i < result->segment_count; i++) {
        const JsonTextSegment* seg = &result->segments[i];
        if (seg->length == 0) continue;
        
        for (int i = 0; i < seg->length; i++) {
            float adv = font_get_glyph_advance(NULL, seg->text[i], false);
            if (result->segments[i].format.italic) adv *= (1.0f + ITALIC_SHEAR);
            total += adv;
        }
    }
    return total;
}

float json_text_measure_height(const FontContext* font, const struct JsonTextParseResult* result,
                                float max_width) {
    if (!font || !result) return FONT_GLYPH_SIZE;
    
    float height = FONT_GLYPH_SIZE;
    float cur_width = 0.0f;
    int lines = 1;
    
    for (int i = 0; i < result->segment_count; i++) {
        const JsonTextSegment* seg = &result->segments[i];
        for (int j = 0; j < seg->length; j++) {
            float adv = font_get_glyph_advance(NULL, seg->text[j], false);
            if (cur_width + adv > max_width) {
                lines++;
                cur_width = 0;
            }
            cur_width += adv;
        }
    }
    
    return height * lines;
}

/* ------------------------------------------------------------------------- */
/* Utility Functions                                                         */
/* ------------------------------------------------------------------------- */

int json_text_parse_color(const char* str, Vec4* out_color) {
    if (!str || !out_color) return -1;
    
    if (str[0] == '#') {
        /* Hex color */
        unsigned int r, g, b, a = 255;
        if (sscanf(str + 1, "%02x%02x%02x%02x", &r, &g, &b, &a) >= 3) {
            out_color->x = r / 255.0f;
            out_color->y = g / 255.0f;
            out_color->z = b / 255.0f;
            out_color->w = a / 255.0f;
            return 0;
        }
        if (sscanf(str + 1, "%02x%02x%02x", &r, &g, &b) == 3) {
            out_color->x = r / 255.0f;
            out_color->y = g / 255.0f;
            out_color->z = b / 255.0f;
            out_color->w = 1.0f;
            return 0;
        }
        return -1;
    }
    
    /* Named colors - simplified */
    if (strcmp(str, "white") == 0) { *out_color = (Vec4){1,1,1,1}; return 0; }
    if (strcmp(str, "black") == 0) { *out_color = (Vec4){0,0,0,1}; return 0; }
    if (strcmp(str, "red") == 0) { *out_color = (Vec4){1,0,0,1}; return 0; }
    if (strcmp(str, "green") == 0) { *out_color = (Vec4){0,1,0,1}; return 0; }
    if (strcmp(str, "blue") == 0) { *out_color = (Vec4){0,0,1,1}; return 0; }
    if (strcmp(str, "yellow") == 0) { *out_color = (Vec4){1,1,0,1}; return 0; }
    if (strcmp(str, "aqua") == 0 || strcmp(str, "aqua") == 0) { *out_color = (Vec4){0,1,1,1}; return 0; }
    if (strcmp(str, "gold") == 0) { *out_color = (Vec4){1,1,0,1}; return 0; }
    if (strcmp(str, "gray") == 0) { *out_color = (Vec4){0.5,0.5,0.5,1}; return 0; }
    if (strcmp(str, "dark_gray") == 0) { *out_color = (Vec4){0.25,0.25,0.25,1}; return 0; }
    if (strcmp(str, "light_purple") == 0) { *out_color = (Vec4){1,0,1,1}; return 0; }
    if (strcmp(str, "dark_purple") == 0) { *out_color = (Vec4){0.5,0,0.5,1}; return 0; }
    if (strcmp(str, "dark_blue") == 0) { *out_color = (Vec4){0,0,0.5,1}; return 0; }
    if (strcmp(str, "dark_green") == 0) { *out_color = (Vec4){0,0.5,0,1}; return 0; }
    if (strcmp(str, "dark_red") == 0) { *out_color = (Vec4){0.5,0,0,1}; return 0; }
    if (strcmp(str, "dark_aqua") == 0) { *out_color = (Vec4){0,0.5,0.5,1}; return 0; }
    
    return -1;
}

int json_text_resolve_translatable(const char* key, const char** args, int arg_count,
                                    char* out_buffer, size_t buffer_size) {
    /* Simplified - just return the key for now */
    if (!key || !out_buffer || buffer_size == 0) return -1;
    strncpy(out_buffer, key, buffer_size - 1);
    out_buffer[buffer_size - 1] = '\0';
    return 0;
}

int json_text_resolve_selector(const char* pattern, String255* out_names, int max_names) {
    (void)pattern; (void)out_names; (void)max_names;
    return 0; /* Not implemented */
}

/* ------------------------------------------------------------------------- */
/* JSON Parser (simplified for protocol)                                     */
/* ------------------------------------------------------------------------- */

static void json_skip_whitespace(JsonParser* p) {
    while (p->pos < p->len && isspace((unsigned char)p->json[p->pos])) {
        p->pos++;
    }
}

int json_parse(const char* json, struct JsonValue** out_value) {
    if (!json || !out_value) return -1;
    
    JsonParser parser;
    parser.json = json;
    parser.pos = 0;
    parser.len = strlen(json);
    parser.depth = 0;
    
    int result = json_parse_value(&parser, out_value);
    json_skip_whitespace(&parser);
    if (result != 0 || parser.pos != parser.len) {
        return -1;
    }
    return 0;
}

int json_parse_value(JsonParser* p, struct JsonValue** out_val) {
    json_skip_whitespace(p);
    if (p->pos >= p->len) return -1;
    
    char c = p->json[p->pos];
    
    if (c == '"') {
        char* str = NULL;
        if (json_parse_string(p, &str) != 0) return -1;
        struct JsonValue* v = calloc(1, sizeof(struct JsonValue));
        v->type = JSON_STRING;
        v->str_val = str;
        *out_val = v;
        return 0;
    }
    
    if (c == 't' && p->pos + 3 < p->len && strncmp(p->json + p->pos, "true", 4) == 0) {
        p->pos += 4;
        struct JsonValue* v = calloc(1, sizeof(struct JsonValue));
        v->type = JSON_BOOL;
        v->bool_val = true;
        *out_val = v;
        return 0;
    }
    
    if (c == 'f' && p->pos + 4 < p->len && strncmp(p->json + p->pos, "false", 5) == 0) {
        p->pos += 5;
        struct JsonValue* v = calloc(1, sizeof(struct JsonValue));
        v->type = JSON_BOOL;
        v->bool_val = false;
        *out_val = v;
        return 0;
    }
    
    if (c == 'n' && p->pos + 3 < p->len && strncmp(p->json + p->pos, "null", 4) == 0) {
        p->pos += 4;
        struct JsonValue* v = calloc(1, sizeof(struct JsonValue));
        v->type = JSON_NULL;
        *out_val = v;
        return 0;
    }
    
    if (c == '-' || isdigit(c)) {
        double num;
        if (json_parse_number(p, &num) != 0) return -1;
        struct JsonValue* v = calloc(1, sizeof(struct JsonValue));
        v->type = JSON_NUMBER;
        v->num_val = num;
        *out_val = v;
        return 0;
    }
    
    if (c == '[') {
        return json_parse_array(p, out_val);
    }
    
    if (c == '{') {
        return json_parse_object(p, out_val);
    }
    
    return -1;
}