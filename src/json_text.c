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

/* ------------------------------------------------------------------------- */
/* JSON Text Component Parser                                                */
/* ------------------------------------------------------------------------- */

#define JSON_STR255_CAP (sizeof(((String255*)0)->data))
#define JSON_STR32767_CAP (sizeof(((String32767*)0)->data))

static void json_str_copy(char* dst, size_t cap, uint16_t* out_len, const char* src) {
    size_t n = src ? strlen(src) : 0;
    if (n >= cap) n = cap - 1;
    if (n > 0) memcpy(dst, src, n);
    dst[n] = '\0';
    if (out_len) *out_len = (uint16_t)n;
}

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

    json_str_copy(evt->value.data, JSON_STR255_CAP, &evt->value.len, value_v->str_val);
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
            json_str_copy(evt->contents.text.data, JSON_STR32767_CAP,
                          &evt->contents.text.len, val->str_val);
        }
    } else if (strcmp(action_v->str_val, "show_item") == 0) {
        evt->action = HOVER_SHOW_ITEM;
    } else if (strcmp(action_v->str_val, "show_entity") == 0) {
        evt->action = HOVER_SHOW_ENTITY;
    } else {
        return -1;
    }

    return 0;
}

static int json_text_parse_component(const struct JsonValue* obj, JsonTextComponent* comp);

static void json_text_parse_extra(const struct JsonValue* obj, JsonTextComponent* comp) {
    const struct JsonValue* extra = json_object_get(obj, "extra");
    if (!extra || extra->type != JSON_ARRAY || extra->array.count <= 0) return;

    comp->extra = calloc((size_t)extra->array.count, sizeof(JsonTextComponent));
    if (!comp->extra) return;
    comp->extra_capacity = extra->array.count;
    for (int i = 0; i < extra->array.count; i++) {
        if (json_text_parse_component(extra->array.items[i], &comp->extra[i]) != 0) {
            comp->extra_count = i;
            return;
        }
        comp->extra_count = i + 1;
    }
}

static int json_text_parse_component(const struct JsonValue* obj, JsonTextComponent* comp) {
    if (!obj) return -1;
    memset(comp, 0, sizeof(*comp));

    /* A bare JSON string is a valid text component. */
    if (JSON_IS_STRING(obj)) {
        comp->type = JSON_TEXT_STRING;
        json_str_copy(comp->text.data, JSON_STR32767_CAP, &comp->text.len, obj->str_val);
        return 0;
    }
    if (!JSON_IS_OBJECT(obj)) return -1;

    const struct JsonValue* v;

    v = json_object_get(obj, "text");
    if (v && JSON_IS_STRING(v)) {
        comp->type = JSON_TEXT_STRING;
        json_str_copy(comp->text.data, JSON_STR32767_CAP, &comp->text.len, v->str_val);
    } else if ((v = json_object_get(obj, "translate")) && JSON_IS_STRING(v)) {
        comp->type = JSON_TEXT_TRANSLATABLE;
        json_str_copy(comp->translate_key.data, JSON_STR255_CAP,
                      &comp->translate_key.len, v->str_val);

        const struct JsonValue* with = json_object_get(obj, "with");
        if (with && with->type == JSON_ARRAY && with->array.count > 0) {
            comp->with_args = calloc((size_t)with->array.count, sizeof(String255));
            if (comp->with_args) {
                comp->with_count = with->array.count;
                for (int i = 0; i < with->array.count; i++) {
                    const struct JsonValue* arg = with->array.items[i];
                    if (arg && JSON_IS_STRING(arg)) {
                        json_str_copy(comp->with_args[i].data, JSON_STR255_CAP,
                                      &comp->with_args[i].len, arg->str_val);
                    }
                }
            }
        }
    } else if (json_object_get(obj, "score")) {
        comp->type = JSON_TEXT_SCORE;
        const struct JsonValue* score = json_object_get(obj, "score");
        const struct JsonValue* name = json_object_get(score, "name");
        const struct JsonValue* objective = json_object_get(score, "objective");
        if (name && JSON_IS_STRING(name))
            json_str_copy(comp->score.name.data, JSON_STR255_CAP, &comp->score.name.len, name->str_val);
        if (objective && JSON_IS_STRING(objective))
            json_str_copy(comp->score.objective.data, JSON_STR255_CAP,
                          &comp->score.objective.len, objective->str_val);
    } else if ((v = json_object_get(obj, "selector")) && JSON_IS_STRING(v)) {
        comp->type = JSON_TEXT_SELECTOR;
        json_str_copy(comp->selector_pattern.data, JSON_STR255_CAP,
                      &comp->selector_pattern.len, v->str_val);
    } else if ((v = json_object_get(obj, "keybind")) && JSON_IS_STRING(v)) {
        comp->type = JSON_TEXT_KEYBIND;
        json_str_copy(comp->keybind.data, JSON_STR255_CAP, &comp->keybind.len, v->str_val);
    } else if ((v = json_object_get(obj, "nbt")) && JSON_IS_STRING(v)) {
        comp->type = JSON_TEXT_NBT;
        json_str_copy(comp->nbt_path.data, JSON_STR32767_CAP, &comp->nbt_path.len, v->str_val);
    } else {
        return -1;
    }

    json_text_parse_format(obj, &comp->format);

    const struct JsonValue* click = json_object_get(obj, "clickEvent");
    if (click && json_text_parse_click_event(click, &comp->click_event) == 0) {
        comp->has_click_event = true;
    }

    const struct JsonValue* hover = json_object_get(obj, "hoverEvent");
    if (hover && json_text_parse_hover_event(hover, &comp->hover_event) == 0) {
        comp->has_hover_event = true;
    }

    json_text_parse_extra(obj, comp);
    return 0;
}

static void json_text_component_destroy(JsonTextComponent* comp) {
    if (!comp) return;
    for (int i = 0; i < comp->extra_count; i++) {
        json_text_component_destroy(&comp->extra[i]);
    }
    free(comp->extra);
    free(comp->with_args);
    memset(comp, 0, sizeof(*comp));
}

/* ------------------------------------------------------------------------- */
/* JSON Text Parser API                                                      */
/* ------------------------------------------------------------------------- */

static int json_result_reserve(JsonTextParseResult* result, int needed) {
    if (needed <= result->segment_capacity) return 0;
    int cap = result->segment_capacity > 0 ? result->segment_capacity : 8;
    while (cap < needed) cap *= 2;

    JsonTextSegment* grown = realloc(result->segments, (size_t)cap * sizeof(JsonTextSegment));
    if (!grown) return -1;
    result->segments = grown;
    result->segment_capacity = cap;
    return 0;
}

static void json_text_flatten_component(const JsonTextComponent* comp,
                                        JsonTextParseResult* result,
                                        JsonTextFormat inherited_fmt) {
    if (!comp) return;

    JsonTextFormat fmt = inherited_fmt;
    if (comp->format.color.x != 0 || comp->format.color.y != 0 ||
        comp->format.color.z != 0 || comp->format.color.w != 0) {
        fmt.color = comp->format.color;
    }
    fmt.bold = fmt.bold || comp->format.bold;
    fmt.italic = fmt.italic || comp->format.italic;
    fmt.underline = fmt.underline || comp->format.underline;
    fmt.strikethrough = fmt.strikethrough || comp->format.strikethrough;
    fmt.obfuscated = fmt.obfuscated || comp->format.obfuscated;
    fmt.shadow = fmt.shadow || comp->format.shadow;

    const char* text = NULL;
    switch (comp->type) {
        case JSON_TEXT_STRING:       text = comp->text.data; break;
        case JSON_TEXT_TRANSLATABLE: text = comp->translate_key.data; break;
        case JSON_TEXT_SCORE:        text = comp->score.name.data; break;
        case JSON_TEXT_SELECTOR:     text = comp->selector_pattern.data; break;
        case JSON_TEXT_KEYBIND:      text = comp->keybind.data; break;
        case JSON_TEXT_NBT:          text = comp->nbt_path.data; break;
        default: break;
    }

    if (text && text[0] != '\0') {
        if (json_result_reserve(result, result->segment_count + 1) == 0) {
            JsonTextSegment* seg = &result->segments[result->segment_count];
            memset(seg, 0, sizeof(*seg));
            strncpy(seg->text, text, sizeof(seg->text) - 1);
            seg->text[sizeof(seg->text) - 1] = '\0';
            seg->length = (int)strlen(seg->text);
            seg->format = fmt;
            seg->has_click_event = comp->has_click_event;
            if (comp->has_click_event) seg->click_event = comp->click_event;
            seg->has_hover_event = comp->has_hover_event;
            if (comp->has_hover_event) seg->hover_event = comp->hover_event;
            result->segment_count++;
        }
    }

    for (int i = 0; i < comp->extra_count; i++) {
        json_text_flatten_component(&comp->extra[i], result, fmt);
    }
}

static struct JsonTextParseResult* json_text_parse_result_alloc(void) {
    struct JsonTextParseResult* r = calloc(1, sizeof(struct JsonTextParseResult));
    if (!r) return NULL;
    r->segment_capacity = 8;
    r->segments = calloc((size_t)r->segment_capacity, sizeof(JsonTextSegment));
    if (!r->segments) {
        free(r);
        return NULL;
    }
    return r;
}

void json_text_parse_result_free(struct JsonTextParseResult* result) {
    if (!result) return;
    free(result->segments);
    free(result);
}

int json_text_parse(const char* json, struct JsonTextParseResult** out_result) {
    if (!json || !out_result) return -1;
    *out_result = NULL;

    struct JsonValue* root = NULL;
    if (json_parse(json, &root) != 0) return -1;

    struct JsonTextParseResult* result = json_text_parse_result_alloc();
    if (!result) {
        json_value_free(root);
        return -1;
    }

    JsonTextComponent root_comp;
    memset(&root_comp, 0, sizeof(root_comp));
    if (json_text_parse_component(root, &root_comp) != 0) {
        json_text_parse_result_free(result);
        json_text_component_destroy(&root_comp);
        json_value_free(root);
        return -1;
    }

    JsonTextFormat base_fmt;
    memset(&base_fmt, 0, sizeof(base_fmt));
    base_fmt.color = (Vec4){1.0f, 1.0f, 1.0f, 1.0f};
    base_fmt.shadow = true;

    json_text_flatten_component(&root_comp, result, base_fmt);

    json_text_component_destroy(&root_comp);
    json_value_free(root);

    /* Flattening always produces at least an empty result for valid input. */
    *out_result = result;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* JSON Text Rendering                                                       */
/* ------------------------------------------------------------------------- */

static FontFormat json_format_to_font(const JsonTextFormat* src) {
    FontFormat fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.color = src->color;
    fmt.bold = src->bold;
    fmt.italic = src->italic;
    fmt.underline = src->underline;
    fmt.strikethrough = src->strikethrough;
    fmt.obfuscated = src->obfuscated;
    fmt.shadow = src->shadow;
    return fmt;
}

float json_text_render(const FontContext* font, const struct JsonTextParseResult* result,
                       float x, float y, float max_width) {
    if (!font || !result || result->segment_count == 0) return 0.0f;

    FontContext* ctx = (FontContext*)font;
    FontFormat saved = ctx->current_format;

    float cur_x = x;
    float total_width = 0.0f;

    for (int i = 0; i < result->segment_count; i++) {
        const JsonTextSegment* seg = &result->segments[i];
        if (seg->length == 0) continue;

        ctx->current_format = json_format_to_font(&seg->format);
        float w = font_render_text_with_shadow(ctx, seg->text, cur_x, y,
                                                max_width > 0 ? max_width - (cur_x - x) : 0);
        cur_x += w;
        total_width += w;

        if (max_width > 0 && cur_x - x >= max_width) break;
    }

    ctx->current_format = saved;
    return total_width;
}

float json_text_measure_width(const FontContext* font, const struct JsonTextParseResult* result) {
    if (!font || !result) return 0.0f;

    FontContext* ctx = (FontContext*)font;
    FontFormat saved = ctx->current_format;
    float total = 0.0f;

    for (int i = 0; i < result->segment_count; i++) {
        const JsonTextSegment* seg = &result->segments[i];
        if (seg->length == 0) continue;
        ctx->current_format = json_format_to_font(&seg->format);
        total += font_measure_text(ctx, seg->text);
    }

    ctx->current_format = saved;
    return total;
}

float json_text_measure_height(const FontContext* font, const struct JsonTextParseResult* result,
                               float max_width) {
    if (!font || !result) return (float)FONT_GLYPH_SIZE;

    float width = json_text_measure_width(font, result);
    int lines = 1;
    if (max_width > 0.0f) {
        lines = (int)ceilf(width / max_width);
        if (lines < 1) lines = 1;
    }
    return (float)FONT_GLYPH_SIZE * font->scale * (float)lines;
}

/* ------------------------------------------------------------------------- */
/* Utility Functions                                                         */
/* ------------------------------------------------------------------------- */

int json_text_parse_color(const char* str, Vec4* out_color) {
    if (!str || !out_color) return -1;

    if (str[0] == '#') {
        unsigned int r = 0, g = 0, b = 0, a = 255;
        size_t len = strlen(str + 1);
        int fields = 0;
        if (len >= 8) fields = sscanf(str + 1, "%02x%02x%02x%02x", &r, &g, &b, &a);
        else if (len >= 6) fields = sscanf(str + 1, "%02x%02x%02x", &r, &g, &b);
        if (fields >= 3) {
            out_color->x = (float)r / 255.0f;
            out_color->y = (float)g / 255.0f;
            out_color->z = (float)b / 255.0f;
            out_color->w = (float)a / 255.0f;
            return 0;
        }
        return -1;
    }

    if (strcmp(str, "white") == 0) { *out_color = (Vec4){1, 1, 1, 1}; return 0; }
    if (strcmp(str, "black") == 0) { *out_color = (Vec4){0, 0, 0, 1}; return 0; }
    if (strcmp(str, "red") == 0) { *out_color = (Vec4){1, 0, 0, 1}; return 0; }
    if (strcmp(str, "green") == 0) { *out_color = (Vec4){0, 1, 0, 1}; return 0; }
    if (strcmp(str, "blue") == 0) { *out_color = (Vec4){0, 0, 1, 1}; return 0; }
    if (strcmp(str, "yellow") == 0) { *out_color = (Vec4){1, 1, 0, 1}; return 0; }
    if (strcmp(str, "aqua") == 0) { *out_color = (Vec4){0, 1, 1, 1}; return 0; }
    if (strcmp(str, "gold") == 0) { *out_color = (Vec4){1, 1, 0, 1}; return 0; }
    if (strcmp(str, "gray") == 0) { *out_color = (Vec4){0.5f, 0.5f, 0.5f, 1}; return 0; }
    if (strcmp(str, "dark_gray") == 0) { *out_color = (Vec4){0.25f, 0.25f, 0.25f, 1}; return 0; }
    if (strcmp(str, "light_purple") == 0) { *out_color = (Vec4){1, 0, 1, 1}; return 0; }
    if (strcmp(str, "dark_purple") == 0) { *out_color = (Vec4){0.5f, 0, 0.5f, 1}; return 0; }
    if (strcmp(str, "dark_blue") == 0) { *out_color = (Vec4){0, 0, 0.5f, 1}; return 0; }
    if (strcmp(str, "dark_green") == 0) { *out_color = (Vec4){0, 0.5f, 0, 1}; return 0; }
    if (strcmp(str, "dark_red") == 0) { *out_color = (Vec4){0.5f, 0, 0, 1}; return 0; }
    if (strcmp(str, "dark_aqua") == 0) { *out_color = (Vec4){0, 0.5f, 0.5f, 1}; return 0; }

    return -1;
}

int json_text_resolve_translatable(const char* key, const char** args, int arg_count,
                                   char* out_buffer, size_t buffer_size) {
    (void)args;
    (void)arg_count;
    if (!key || !out_buffer || buffer_size == 0) return -1;
    strncpy(out_buffer, key, buffer_size - 1);
    out_buffer[buffer_size - 1] = '\0';
    return 0;
}

int json_text_resolve_selector(const char* pattern, String255* out_names, int max_names) {
    (void)pattern;
    (void)out_names;
    (void)max_names;
    return 0; /* Not implemented: requires a live server connection. */
}

