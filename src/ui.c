#include "ui.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdarg.h>

/* Platform-specific OpenGL includes */
#if defined(_WIN32)
    #include <windows.h>
    #include <glad/gl.h>
#else
    #include <glad/gl.h>
#endif

/* ------------------------------------------------------------------------- */
/* Internal Constants                                                        */
/* ------------------------------------------------------------------------- */

#define UI_DEFAULT_BUTTON_WIDTH 200.0f
#define UI_DEFAULT_BUTTON_HEIGHT 20.0f
#define UI_DEFAULT_TEXTBOX_HEIGHT 20.0f
#define UI_DEFAULT_PANEL_PADDING 8.0f
#define UI_SCROLLBAR_WIDTH 12.0f
#define UI_SCROLLBAR_MIN_THUMB 20.0f
#define UI_TOOLTIP_DELAY 0.5f

/* Button colors (RGBA 0-1) */
static const Vec4 BTN_STONE_BASE = {0.45f, 0.45f, 0.45f, 1.0f};
static const Vec4 BTN_STONE_HOVER = {0.55f, 0.55f, 0.55f, 1.0f};
static const Vec4 BTN_STONE_PRESS = {0.35f, 0.35f, 0.35f, 1.0f};
static const Vec4 BTN_STONE_DISABLED = {0.30f, 0.30f, 0.30f, 0.5f};

static const Vec4 BTN_SLATE_BASE = {0.30f, 0.30f, 0.35f, 1.0f};
static const Vec4 BTN_SLATE_HOVER = {0.40f, 0.40f, 0.45f, 1.0f};
static const Vec4 BTN_SLATE_PRESS = {0.25f, 0.25f, 0.30f, 1.0f};
static const Vec4 BTN_SLATE_DISABLED = {0.20f, 0.20f, 0.25f, 0.5f};

static const Vec4 BTN_GREEN_BASE = {0.20f, 0.60f, 0.20f, 1.0f};
static const Vec4 BTN_GREEN_HOVER = {0.30f, 0.70f, 0.30f, 1.0f};
static const Vec4 BTN_GREEN_PRESS = {0.15f, 0.50f, 0.15f, 1.0f};

static const Vec4 BTN_RED_BASE = {0.70f, 0.20f, 0.20f, 1.0f};
static const Vec4 BTN_RED_HOVER = {0.80f, 0.30f, 0.30f, 1.0f};
static const Vec4 BTN_RED_PRESS = {0.55f, 0.15f, 0.15f, 1.0f};

static const Vec4 BTN_SMALL_BASE = {0.40f, 0.40f, 0.40f, 1.0f};
static const Vec4 BTN_SMALL_HOVER = {0.50f, 0.50f, 0.50f, 1.0f};
static const Vec4 BTN_SMALL_PRESS = {0.30f, 0.30f, 0.30f, 1.0f};

static const Vec4 PANEL_DIRT = {0.30f, 0.22f, 0.15f, 0.95f};
static const Vec4 DEEP_SLATE = {0.18f, 0.18f, 0.20f, 0.95f};
static const Vec4 STONE_COLOR = {0.50f, 0.50f, 0.50f, 0.95f};
static const Vec4 PANEL_TRANSLUCENT = {0.0f, 0.0f, 0.0f, 0.70f};

static const Vec4 BORDER_LIGHT = {0.6f, 0.6f, 0.6f, 1.0f};
static const Vec4 BORDER_DARK = {0.2f, 0.2f, 0.2f, 1.0f};
static const Vec4 BORDER_HIGHLIGHT = {0.8f, 0.8f, 0.8f, 1.0f};

/* ------------------------------------------------------------------------- */
/* Internal Helpers                                                          */
/* ------------------------------------------------------------------------- */

static UIWidget* ui_widget_alloc(UIWidgetType type) {
    UIWidget* w = calloc(1, sizeof(UIWidget));
    if (!w) return NULL;
    w->type = type;
    w->flags = UI_WIDGET_VISIBLE | UI_WIDGET_ENABLED;
    w->align = UI_ALIGN_TOP_LEFT;
    w->min_width = 0;
    w->min_height = 0;
    w->max_width = 10000;
    w->max_height = 10000;
    return w;
}

static void ui_widget_free_data(UIWidget* w) {
    if (!w) return;
    if (w->data) {
        free(w->data);
        w->data = NULL;
    }
}

static UIWidget* ui_widget_add_to_root(UIContext* ui, UIWidget* widget) {
    if (!widget) return NULL;
    if (ui->widget_count >= UI_MAX_WIDGETS) return NULL;
    
    widget->id = ui->next_widget_id++;
    ui->widgets[ui->widget_count++] = widget;
    widget->parent = ui->root_widget;
    if (ui->root_widget) {
        /* Add as last child of root */
        UIWidget* child = ui->root_widget->first_child;
        if (!child) {
            ui->root_widget->first_child = widget;
        } else {
            while (child->next_sibling) child = child->next_sibling;
            child->next_sibling = widget;
            widget->prev_sibling = child;
        }
    }
    return widget;
}

/* ------------------------------------------------------------------------- */
/* Widget Creation                                                           */
/* ------------------------------------------------------------------------- */

UIWidget* ui_widget_create(UIWidgetType type, UIContext* ctx) {
    UIWidget* w = ui_widget_alloc(type);
    if (!w) return NULL;
    return ui_widget_add_to_root(ctx, w);
}

void ui_widget_destroy(UIWidget* widget) {
    if (!widget) return;
    
    /* Destroy children first */
    UIWidget* child = widget->first_child;
    while (child) {
        UIWidget* next = child->next_sibling;
        ui_widget_destroy(child);
        child = next;
    }
    
    /* Remove from parent's children */
    if (widget->parent) {
        if (widget->parent->first_child == widget) {
            widget->parent->first_child = widget->next_sibling;
        }
        if (widget->prev_sibling) widget->prev_sibling->next_sibling = widget->next_sibling;
        if (widget->next_sibling) widget->next_sibling->prev_sibling = widget->prev_sibling;
    }
    
    /* Remove from UI context widget list */
    /* Note: In a real implementation, we'd need to remove from UIContext's widget array */
    
    /* Free type-specific data */
    if (widget->data) {
        free(widget->data);
    }
    
    free(widget);
}

int ui_widget_add_child(UIWidget* parent, UIWidget* child) {
    if (!parent || !child) return -1;
    
    child->parent = widget;
    
    if (!parent->first_child) {
        parent->first_child = child;
    } else {
        UIWidget* sibling = parent->first_child;
        while (sibling->next_sibling) sibling = sibling->next_sibling;
        sibling->next_sibling = child;
        child->prev_sibling = sibling;
    }
    return 0;
}

void ui_widget_remove_child(UIWidget* parent, UIWidget* child) {
    if (!parent || !child || child->parent != parent) return;
    
    if (parent->first_child == child) {
        parent->first_child = child->next_sibling;
    }
    if (child->prev_sibling) child->prev_sibling->next_sibling = child->next_sibling;
    if (child->next_sibling) child->next_sibling->prev_sibling = child->prev_sibling;
    
    child->parent = NULL;
    child->prev_sibling = NULL;
    child->next_sibling = NULL;
}

/* ------------------------------------------------------------------------- */
/* Button                                                                    */
/* ------------------------------------------------------------------------- */

static void ui_button_draw(UIWidget* widget, float x, float y, bool hovered, bool pressed) {
    if (!widget || !widget->data) return;
    
    UIButtonData* data = (UIButtonData*)widget->data;
    bool hovered = (widget->flags & UI_WIDGET_HOVERED) != 0;
    bool pressed = (widget->flags & UI_WIDGET_PRESSED) != 0;
    bool disabled = (widget->flags & UI_WIDGET_ENABLED) == 0;
    
    Vec4 base, hover, press;
    switch (widget->data) {
        case UI_BUTTON_STONE:
            base = BTN_STONE_BASE; hover = BTN_STONE_HOVER; press = BTN_STONE_PRESS; break;
        case UI_BUTTON_SLATE:
            base = BTN_SLATE_BASE; hover = BTN_SLATE_HOVER; press = BTN_SLATE_PRESS; break;
        case UI_BUTTON_GREEN:
            base = BTN_GREEN_BASE; hover = BTN_GREEN_HOVER; press = BTN_GREEN_PRESS; break;
        case UI_BUTTON_RED:
            base = BTN_RED_BASE; hover = BTN_RED_HOVER; press = BTN_RED_PRESS; break;
        case UI_BUTTON_SMALL:
            base = BTN_SMALL_BASE; hover = BTN_SMALL_HOVER; press = BTN_SMALL_PRESS; break;
        default:
            base = BTN_STONE_BASE; hover = BTN_STONE_HOVER; press = BTN_STONE_PRESS;
    }
    
    if (disabled) {
        // Draw disabled
    } else if (pressed) {
        // Draw pressed
    } else if (hovered) {
        // Draw hover
    } else {
        // Draw base
    }
}

UIWidget* ui_button_create(UIContext* ctx, const char* label, UIButtonStyle style,
                            float x, float y, float width, float height,
                            void (*on_click)(UIWidget*, void*), void* user_data) {
    UIWidget* btn = ui_widget_create(UI_WIDGET_BUTTON, ctx);
    if (!btn) return NULL;
    
    btn->x = x;
    btn->y = y;
    btn->width = width > 0 ? width : UI_DEFAULT_BUTTON_WIDTH;
    btn->height = height > 0 ? height : UI_DEFAULT_BUTTON_HEIGHT;
    
    UIButtonData* data = calloc(1, sizeof(UIButtonData));
    if (!data) { ui_widget_destroy(btn); return NULL; }
    
    data->style = style;
    if (label) {
        strncpy(data->label.data, label, MAX_STRING_255);
        data->label.len = (uint16_t)strlen(label);
    }
    data->label_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .shadow = true
    };
    btn->data = data;
    btn->on_click = on_click;
    btn->user_data = user_data;
    
    return ui_widget_add_to_root(ctx, btn);
}

void ui_button_set_label(UIWidget* button, const char* label) {
    if (!button || button->type != UI_WIDGET_BUTTON || !button->data) return;
    UIButtonData* data = (UIButtonData*)button->data;
    if (label) {
        strncpy(data->label.data, label, MAX_STRING_255);
        data->label.len = (uint16_t)strlen(label);
    } else {
        data->label.len = 0;
        data->label.data[0] = '\0';
    }
}

void ui_button_set_style(UIWidget* button, UIButtonStyle style) {
    if (!button || button->type != UI_WIDGET_BUTTON || !button->data) return;
    ((UIButtonData*)button->data)->style = style;
}

/* ------------------------------------------------------------------------- */
/* Label                                                                     */
/* ------------------------------------------------------------------------- */

UIWidget* ui_label_create(UIContext* ctx, const char* text, FontFormat format,
                           float x, float y, UIAlign align) {
    UIWidget* lbl = ui_widget_create(UI_WIDGET_LABEL, NULL);
    if (!lbl) return NULL;
    
    UILabelData* data = calloc(1, sizeof(UILabelData));
    if (!data) { ui_widget_destroy(lbl); return NULL; }
    
    if (text) {
        size_t len = strlen(text);
        if (len > 32767) len = 32767;
        memcpy(data->text.data, text, len);
        data->text.data[len] = '\0';
        data->text.len = (uint16_t)len;
    }
    data->format = format;
    data->text_align = align;
    data->word_wrap = false;
    
    lbl->data = data;
    lbl->x = 0;
    lbl->y = 0;
    lbl->width = 0;  /* Auto-size */
    lbl->height = 0;
    lbl->align = align;
    
    return ui_widget_add_to_root(NULL, lbl);  /* Will need context */
}

void ui_label_set_text(UIWidget* label, const char* text) {
    if (!label || label->type != UI_WIDGET_LABEL || !label->data) return;
    UILabelData* data = (UILabelData*)label->data;
    if (text) {
        size_t len = strlen(text);
        if (len > 32767) len = 32767;
        memcpy(data->text.data, text, len);
        data->text.data[len] = '\0';
        data->text.len = (uint16_t)len;
    } else {
        data->text.len = 0;
        data->text.data[0] = '\0';
    }
}

void ui_label_set_format(UIWidget* label, FontFormat format) {
    if (!label || label->type != UI_WIDGET_LABEL || !label->data) return;
    ((UILabelData*)label->data)->format = format;
}

/* ------------------------------------------------------------------------- */
/* TextBox                                                                   */
/* ------------------------------------------------------------------------- */

UIWidget* ui_textbox_create(UIContext* ctx, float x, float y, float width, float height,
                             uint32_t flags, const char* placeholder) {
    UIWidget* tb = ui_widget_create(UI_WIDGET_TEXTBOX, NULL);
    if (!tb) return NULL;
    
    UITextBoxData* data = calloc(1, sizeof(UITextBoxData));
    if (!data) { ui_widget_destroy(tb); return NULL; }
    
    data->flags = flags;
    data->max_length = UI_MAX_TEXT_LENGTH;
    if (placeholder) {
        strncpy(data->placeholder, placeholder, 63);
        data->placeholder[63] = '\0';
    }
    data->placeholder_format = (FontFormat){
        .color = {0.5f, 0.5f, 0.5f, 1.0f},
        .shadow = true
    };
    data->blink_timer = 0.0f;
    data->cursor_visible = true;
    
    tb->data = data;
    tb->x = x;
    tb->y = y;
    tb->width = width > 0 ? width : 200.0f;
    tb->height = height > 0 ? height : UI_DEFAULT_TEXTBOX_HEIGHT;
    
    return NULL;  /* Will need context to add to root */
}

void ui_textbox_set_text(UIWidget* textbox, const char* text) {
    if (!textbox || textbox->type != UI_WIDGET_TEXTBOX || !textbox->data) return;
    UITextBoxData* data = (UITextBoxData*)textbox->data;
    if (text) {
        size_t len = strlen(text);
        if (len > (size_t)textbox->data->max_length) len = data->max_length;
        memcpy(data->buffer, text, len);
        data->buffer[len] = '\0';
        data->length = (uint16_t)len;
        data->cursor_pos = len;
        data->scroll_offset = 0;
    } else {
        data->length = 0;
        data->buffer[0] = '\0';
        data->cursor_pos = 0;
        data->scroll_offset = 0;
    }
}

const char* ui_textbox_get_text(const UIWidget* textbox) {
    if (!textbox || textbox->type != UI_WIDGET_TEXTBOX || !textbox->data) return NULL;
    return ((UITextBoxData*)textbox->data)->buffer;
}

void ui_textbox_set_max_length(UIWidget* textbox, int32_t max_len) {
    if (!textbox || textbox->type != UI_WIDGET_TEXTBOX || !textbox->data) return;
    if (max_len > 0 && max_len <= UI_MAX_TEXT_LENGTH) {
        ((UITextBoxData*)textbox->data)->max_length = max_len;
    }
}

void ui_textbox_set_placeholder(UIWidget* textbox, const char* placeholder) {
    if (!textbox || textbox->type != UI_WIDGET_TEXTBOX || !textbox->data) return;
    UITextBoxData* data = (UITextBoxData*)textbox->data;
    if (placeholder) {
        strncpy(data->placeholder, placeholder, 63);
        data->placeholder[63] = '\0';
    } else {
        data->placeholder[0] = '\0';
    }
}

/* ------------------------------------------------------------------------- */
/* Panel                                                                     */
/* ------------------------------------------------------------------------- */

UIWidget* ui_panel_create(UIContext* ctx, UIPanelStyle style, float x, float y,
                           float width, float height) {
    UIWidget* panel = ui_widget_create(UI_WIDGET_PANEL, NULL);
    if (!panel) return NULL;
    
    UIPanelData* data = calloc(1, sizeof(UIPanelData));
    if (!data) { ui_widget_destroy(panel); return NULL; }
    
    data->style = style;
    data->bg_color = PANEL_DIRT;
    data->border_width = 1.0f;
    data->border_color = BORDER_DARK;
    data->tile_background = true;
    
    panel->data = data;
    panel->x = x;
    panel->y = y;
    panel->width = width;
    panel->height = height;
    
    return NULL;  /* Needs context */
}

void ui_panel_set_style(UIWidget* panel, UIPanelStyle style) {
    if (!panel || panel->type != UI_WIDGET_PANEL || !panel->data) return;
    ((UIPanelData*)panel->data)->style = style;
}

void ui_panel_set_background_color(UIWidget* panel, Vec4 color) {
    if (!panel || panel->type != UI_WIDGET_PANEL || !panel->data) return;
    ((UIPanelData*)panel->data)->bg_color = color;
}

void ui_panel_set_border(UIWidget* panel, float width, Vec4 color) {
    if (!panel || panel->type != UI_WIDGET_PANEL || !panel->data) return;
    UIPanelData* data = (UIPanelData*)panel->data;
    data->border_width = width;
    data->border_color = color;
}

/* ------------------------------------------------------------------------- */
/* Slider                                                                     */
/* ------------------------------------------------------------------------- */

UIWidget* ui_slider_create(UIContext* ctx, float x, float y, float width, float height,
                            float min, float max, float step, float initial,
                            bool horizontal) {
    UIWidget* slider = ui_widget_create(UI_WIDGET_SLIDER, NULL);
    if (!slider) return NULL;
    
    UISliderData* data = calloc(1, sizeof(UISliderData));
    if (!data) { ui_widget_destroy(slider); return NULL; }
    
    data->min_value = min;
    data->max_value = max;
    data->step = step > 0 ? step : (max - min) / 100.0f;
    data->value = initial < min ? min : (initial > max ? max : initial);
    data->horizontal = horizontal;
    data->label_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .shadow = true
    };
    
    slider->data = data;
    slider->x = x;
    slider->y = y;
    slider->width = width;
    slider->height = height > 0 ? height : 20.0f;
    
    return NULL;  /* Needs context */
}

void ui_slider_set_value(UIWidget* slider, float value) {
    if (!slider || slider->type != UI_WIDGET_SLIDER || !slider->data) return;
    UISliderData* data = (UISliderData*)slider->data;
    if (value < data->min_value) value = data->min_value;
    if (value > data->max_value) value = data->max_value;
    data->value = value;
}

float ui_slider_get_value(const UIWidget* slider) {
    if (!slider || slider->type != UI_WIDGET_SLIDER || !slider->data) return 0.0f;
    return ((UISliderData*)slider->data)->value;
}

/* ------------------------------------------------------------------------- */
/* Checkbox                                                                   */
/* ------------------------------------------------------------------------- */

UIWidget* ui_checkbox_create(UIContext* ctx, const char* label, bool initial,
                              float x, float y, bool label_right) {
    UIWidget* cb = ui_widget_create(UI_WIDGET_CHECKBOX, NULL);
    if (!cb) return NULL;
    
    UICheckboxData* data = calloc(1, sizeof(UICheckboxData));
    if (!data) { ui_widget_destroy(cb); return NULL; }
    
    data->checked = initial;
    if (label) {
        strncpy(data->label.data, label, MAX_STRING_255);
        data->label.len = (uint16_t)strlen(label);
    }
    data->label_format = (FontFormat){
        .color = {1.0f, 1.0f, 1.0f, 1.0f},
        .shadow = true
    };
    data->label_right = label_right;
    
    cb->data = data;
    cb->x = x;
    cb->y = y;
    cb->width = 20.0f;
    cb->height = 20.0f;
    
    return NULL;  /* Needs context */
}

void ui_checkbox_set_checked(UIWidget* checkbox, bool checked) {
    if (!checkbox || checkbox->type != UI_WIDGET_CHECKBOX || !checkbox->data) return;
    ((UICheckboxData*)checkbox->data)->checked = checked;
}

bool ui_checkbox_is_checked(const UIWidget* checkbox) {
    if (!checkbox || checkbox->type != UI_WIDGET_CHECKBOX || !checkbox->data) return false;
    return ((UICheckboxData*)checkbox->data)->checked;
}

/* ------------------------------------------------------------------------- */
/* Panel (alias for ui_panel_create)                                          */
/* ------------------------------------------------------------------------- */

UIWidget* ui_panel_create(UIContext* ctx, UIPanelStyle style, float x, float y,
                           float width, float height) {
    return ui_panel_create(ctx, style, x, y, width, height);
}

/* ------------------------------------------------------------------------- */
/* Scroll Panel                                                              */
/* ------------------------------------------------------------------------- */

UIWidget* ui_scroll_panel_create(UIContext* ctx, float x, float y,
                                  float width, float height,
                                  UIScrollFlags flags) {
    UIWidget* sp = ui_widget_create(UI_WIDGET_SCROLL_PANEL, NULL);
    if (!sp) return NULL;
    
    UIScrollPanelData* data = calloc(1, sizeof(UIScrollPanelData));
    if (!data) { ui_widget_destroy(sp); return NULL; }
    
    data->scroll_flags = flags;
    data->scroll_speed = 20.0f;
    data->auto_hide_scrollbar = true;
    
    sp->data = data;
    sp->x = x;
    sp->y = y;
    sp->width = width;
    sp->height = height;
    sp->flags |= UI_WIDGET_VISIBLE | UI_WIDGET_ENABLED;
    
    return NULL;  /* Needs context */
}

void ui_scroll_panel_add_child(UIWidget* panel, UIWidget* child) {
    if (!panel || panel->type != UI_WIDGET_SCROLL_PANEL || !child) return;
    ui_widget_add_child(panel, child);
}

void ui_scroll_panel_set_content_size(UIWidget* panel, float width, float height) {
    if (!panel || panel->type != UI_WIDGET_SCROLL_PANEL || !panel->data) return;
    ((UIScrollPanelData*)panel->data)->content_width = width;
    ((UIScrollPanelData*)panel->data)->content_height = height;
}

void ui_scroll_panel_set_scroll(UIWidget* panel, float x, float y) {
    if (!panel || panel->type != UI_WIDGET_SCROLL_PANEL || !panel->data) return;
    UIScrollPanelData* data = (UIScrollPanelData*)panel->data;
    data->scroll_x = x;
    data->scroll_y = y;
}

/* ------------------------------------------------------------------------- */
/* Layout Helpers                                                            */
/* ------------------------------------------------------------------------- */

void ui_widget_calculate_position(UIWidget* widget, float parent_width, float parent_height,
                                   float* out_x, float* out_y) {
    if (!widget || !out_x || !out_y) return;
    
    float x = widget->x;
    float y = widget->y;
    
    switch (widget->align) {
        case UI_ALIGN_TOP_LEFT:
            break;
        case UI_ALIGN_TOP_CENTER:
            x = (parent_width - widget->width) * 0.5f;
            break;
        case UI_ALIGN_TOP_RIGHT:
            x = parent_width - widget->width;
            break;
        case UI_ALIGN_MIDDLE_LEFT:
            y = (parent_height - widget->height) * 0.5f;
            break;
        case UI_ALIGN_CENTER:
            x = (parent_width - widget->width) * 0.5f;
            y = (parent_height - widget->height) * 0.5f;
            break;
        case UI_ALIGN_MIDDLE_RIGHT:
            x = parent_width - widget->width;
            y = (parent_height - widget->height) * 0.5f;
            break;
        case UI_ALIGN_BOTTOM_LEFT:
            y = parent_height - widget->height;
            break;
        case UI_ALIGN_BOTTOM_CENTER:
            x = (parent_width - widget->width) * 0.5f;
            y = parent_height - widget->height;
            break;
        case UI_ALIGN_BOTTOM_RIGHT:
            x = parent_width - widget->width;
            y = parent_height - widget->height;
            break;
    }
    
    *out_x = x;
    *out_y = y;
}

void ui_widget_apply_constraints(UIWidget* widget) {
    if (!widget) return;
    if (widget->width < widget->min_width) widget->width = widget->min_width;
    if (widget->height < widget->min_height) widget->height = widget->min_height;
    if (widget->width > widget->max_width) widget->width = widget->max_width;
    if (widget->height > widget->max_height) widget->height = widget->max_height;
}

void ui_widget_center(UIWidget* widget, float parent_width, float parent_height) {
    if (!widget) return;
    widget->x = (parent_width - widget->width) * 0.5f;
    widget->y = (parent_height - widget->height) * 0.5f;
    widget->align = UI_ALIGN_CENTER;
}

/* ------------------------------------------------------------------------- */
/* UI Context Management                                                     */
/* ------------------------------------------------------------------------- */

const UIScaleConfig UI_SCALE_DEFAULT_CONFIG = {
    .base_width = 320.0f,
    .base_height = 240.0f,
    .gui_scale = 1,
    .min_scale = 1,
    .max_scale = 4,
    .auto_scale = true
};

int ui_create(FontContext* font, const UIScaleConfig* config, UIContext** out_ui) {
    if (!font || !out_ui) return -1;
    
    UIContext* ui = calloc(1, sizeof(UIContext));
    if (!ui) return -1;
    
    ui->font = font;
    ui->scale_config = config ? *config : UI_SCALE_DEFAULT_CONFIG;
    ui->next_widget_id = 1;
    
    /* Create root widget */
    ui->root_widget = ui_widget_create(UI_WIDGET_PANEL, NULL);
    if (!ui->root_widget) {
        free(ui);
        return -1;
    }
    ui->root_widget->flags = UI_WIDGET_VISIBLE | UI_WIDGET_ENABLED;
    ui->root_widget->width = 320.0f;
    ui->root_widget->height = 240.0f;
    ui->widgets[ui->widget_count++] = ui->root_widget;
    
    /* Initialize background */
    ui->background.tile_size = 16.0f;
    ui->background.animation_timer = 0.0f;
    
    /* Load background textures (placeholder - would load actual textures) */
    ui->background.dirt_texture = 0;
    ui->background.deep_slate_texture = 0;
    ui->background.stone_texture = 0;
    
    ui->scale_config.gui_scale = 1;
    
    *out_ui = ui;
    return 0;
}

void ui_destroy(UIContext* ui) {
    if (!ui) return;
    
    /* Destroy all widgets */
    for (int i = 0; i < ui->widget_count; i++) {
        if (ui->widgets[i]) {
            ui_widget_destroy(ui->widgets[i]);
        }
    }
    
    /* Destroy background textures */
    if (ui->background.dirt_texture) glDeleteTextures(1, &ui->background.dirt_texture);
    if (ui->background.deep_slate_texture) glDeleteTextures(1, &ui->background.deep_slate_texture);
    if (ui->background.stone_texture) glDeleteTextures(1, &ui->background.stone_texture);
    
    free(ui);
}

void ui_update(UIContext* ui, float dt) {
    if (!ui) return;
    
    ui->dt = dt;
    ui->time += dt;
    ui->background.animation_timer += dt;
    
    /* Update tooltip timer */
    if (ui->tooltip_text.len > 0) {
        ui->tooltip_timer += ui->dt;
    } else {
        ui->tooltip_timer = 0.0f;
    }
    
    /* Update focused widget (cursor blink, etc.) */
    if (ui->focused_widget && ui->focused_widget->type == UI_WIDGET_TEXTBOX) {
        UITextBoxData* data = (UITextBoxData*)ui->focused_widget->data;
        if (data) {
            data->blink_timer += ui->dt;
            if (data->blink_timer >= 0.53f) {
                data->cursor_visible = !data->cursor_visible;
                data->blink_timer = 0.0f;
            }
        }
    }
}

void ui_render(UIContext* ui) {
    if (!ui) return;
    
    /* Render 3D background first (handled by main render loop) */
    
    /* Render 2D UI */
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    
    /* Set up orthographic projection for UI */
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    float scale = ui_get_gui_scale((UIContext*)ui);
    float vw = 320.0f * scale;
    float vh = 240.0f * scale;
    glOrtho(0, 320.0f * scale, 240.0f * scale, 0, -1, 1);
    
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    /* Render background */
    if (ui->root_widget) {
        ui_render_background((UIContext*)ui);
        
        /* Render all widgets recursively */
        UIWidget* child = ui->root_widget->first_child;
        while (child) {
            /* Render widget recursively */
            child = child->next_sibling;
        }
    }
    
    /* Render tooltip */
    if (ui->tooltip_text.len > 0 && ui->tooltip_timer > 0.5f) {
        /* Render tooltip */
    }
    
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

void ui_handle_mouse_move(UIContext* ui, float x, float y) {
    if (!ui) return;
    
    ui->mouse_dx = x - ui->mouse_x;
    ui->mouse_dy = y - ui->mouse_y;
    ui->mouse_x = x;
    ui->mouse_y = y;
    
    /* Update hover state */
    UIWidget* hovered = ui_find_widget_at((UIContext*)ui, ui->mouse_x, ui->mouse_y);
    if (ui->hovered_widget != hovered) {
        if (ui->hovered_widget && ui->hovered_widget->on_hover) {
            ui->hovered_widget->on_hover(ui->hovered_widget, false, ui->hovered_widget->user_data);
        }
        ui->hovered_widget = hovered;
        if (hovered && hovered->on_hover) {
            hovered->on_hover(hovered, true, hovered->user_data);
        }
    }
}

void ui_handle_mouse_button(UIContext* ui, int button, int action) {
    if (!ui) return;
    
    float vx, vy;
    ui_screen_to_virtual((UIContext*)ui, 0, 0, &ui->mouse_x, &ui->mouse_y);  // Simplified
    
    if (action == 1) {  // Press
        ui->mouse_left_down = (button == 0);
        ui->mouse_right_down = (button == 1);
        
        UIWidget* under = ui_find_widget_at((UIContext*)ui, ui->mouse_x, ui->mouse_y);
        if (under) {
            ui->pressed_widget = under;
            under->flags |= UI_WIDGET_PRESSED;
            if (under->on_click) {
                under->on_click(under, under->user_data);
            }
            ui_focus_widget((UIContext*)ui, under);
        }
    } else {  // Release
        ui->mouse_left_down = false;
        ui->mouse_right_down = false;
        
        if (ui->pressed_widget) {
            ui->pressed_widget->flags &= ~UI_WIDGET_PRESSED;
            ui->pressed_widget = NULL;
        }
    }
}

void ui_handle_key(UIContext* ui, int key, int scancode, int action, int mods) {
    if (!ui) return;
    
    bool pressed = (action == 1);
    bool released = (action == 0);
    
    if (key >= 0 && key < 512) {
        if (pressed) {
            ui->key_pressed[key] = true;
            ui->key_states[key] = true;
        } else if (released) {
            ui->key_states[key] = false;
            ui->key_released[key] = true;
        }
    }
    
    /* Tab navigation */
    if (pressed && key == 348 /* GLFW_KEY_TAB */) {  // GLFW_KEY_TAB
        if (mods & 1) {  // Shift
            // Shift+Tab: previous
        } else {
            // Tab: next
        }
    }
    
    /* Forward to focused widget */
    if (ui->focused_widget && ui->focused_widget->type == UI_WIDGET_TEXTBOX) {
        // TextBox handles its own key input
    }
}

void ui_handle_char(UIContext* ui, uint32_t codepoint) {
    if (!ui || !ui->focused_widget) return;
    
    if (ui->focused_widget->type == UI_WIDGET_TEXTBOX) {
        UITextBoxData* data = (UITextBoxData*)ui->focused_widget->data;
        if (!data) return;
        
        if (codepoint == 8) {  /* Backspace */
            if (data->cursor_pos > 0) {
                memmove(&data->buffer[data->cursor_pos - 1],
                        &data->buffer[data->cursor_pos],
                        data->length - data->cursor_pos + 1);
                data->cursor_pos--;
                data->length--;
            }
        } else if (codepoint == 127) {  /* Delete */
            if (data->cursor_pos < data->length) {
                memmove(&data->buffer[data->cursor_pos],
                        &data->buffer[data->cursor_pos + 1],
                        data->length - data->cursor_pos);
                data->length--;
            }
        } else if (codepoint >= 32 && codepoint < 127) {  /* Printable ASCII */
            if (data->length < data->max_length) {
                memmove(&data->buffer[data->cursor_pos + 1],
                        &data->buffer[data->cursor_pos],
                        data->length - data->cursor_pos + 1);
                data->buffer[data->cursor_pos] = (char)codepoint;
                data->cursor_pos++;
                data->length++;
            }
        } else if (codepoint == 259) {  /* Left arrow */
            if (data->cursor_pos > 0) data->cursor_pos--;
        } else if (codepoint == 262) {  /* Right arrow */
            if (data->cursor_pos < data->length) data->cursor_pos++;
        } else if (codepoint == 260) {  /* Home */
            data->cursor_pos = 0;
        } else if (codepoint == 261) {  /* End */
            data->cursor_pos = data->length;
        }
    }
}

void ui_handle_scroll(UIContext* ui, float xoffset, float yoffset) {
    if (!ui) return;
    
    /* Handle scroll panel scrolling */
    UIWidget* under = ui_find_widget_at((UIContext*)ui, ui->mouse_x, ui->mouse_y);
    if (under && under->type == UI_WIDGET_SCROLL_PANEL) {
        UIScrollPanelData* data = (UIScrollPanelData*)under->data;
        if (data->scroll_flags & UI_SCROLL_VERTICAL) {
            data->scroll_y -= yoffset * data->scroll_speed;
        }
        if (data->scroll_flags & UI_SCROLL_HORIZONTAL) {
            data->scroll_x -= xoffset * data->scroll_speed;
        }
        
        /* Clamp scroll */
        if (data->scroll_y < 0) data->scroll_y = 0;
        if (data->scroll_x < 0) data->scroll_x = 0;
        float max_scroll_y = data->content_height - under->height;
        if (max_scroll_y < 0) max_scroll_y = 0;
        if (data->scroll_y > max_scroll_y) data->scroll_y = max_scroll_y;
        float max_scroll_x = data->content_width - under->width;
        if (max_scroll_x < 0) max_scroll_x = 0;
        if (data->scroll_x > max_scroll_x) data->scroll_x = max_scroll_x;
    }
}

void ui_focus_widget(UIContext* ui, UIWidget* widget) {
    if (!ui) return;
    
    if (ui->focused_widget == widget) return;
    
    if (ui->focused_widget) {
        ui->focused_widget->flags &= ~UI_WIDGET_FOCUSED;
        if (ui->focused_widget->on_focus) {
            ui->focused_widget->on_focus(ui->focused_widget, false, ui->focused_widget->user_data);
        }
    }
    
    ui->focused_widget = widget;
    
    if (widget) {
        widget->flags |= UI_WIDGET_FOCUSED;
        if (widget->on_focus) {
            widget->on_focus(widget, true, widget->user_data);
        }
        
        /* Add to focus stack */
        if (ui->focus_stack.count < UI_MAX_FOCUS_STACK) {
            ui->focus_stack.widgets[ui->focus_stack.count++] = widget;
        }
    }
}

void ui_clear_focus(UIContext* ui) {
    if (!ui) return;
    ui_focus_widget(ui, NULL);
}

UIWidget* ui_get_focused_widget(const UIContext* ui) {
    return ui ? ui->focused_widget : NULL;
}

void ui_build_focus_stack(UIContext* ui) {
    if (!ui) return;
    ui->focus_stack.count = 0;
    /* Build focus stack from all widgets - simplified */
}

void ui_set_tooltip(UIContext* ui, const char* text, float x, float y) {
    if (!ui) return;
    if (text) {
        size_t len = strlen(text);
        if (len > 32767) len = 32767;
        memcpy(ui->tooltip_text.data, text, len);
        ui->tooltip_text.data[len] = '\0';
        ui->tooltip_text.len = (uint16_t)len;
        ui->tooltip_x = x;
        ui->tooltip_y = y;
        ui->tooltip_timer = 0.0f;
    } else {
        ui->tooltip_text.len = 0;
        ui->tooltip_timer = 0.0f;
    }
}

void ui_clear_tooltip(UIContext* ui) {
    if (!ui) return;
    ui->tooltip_text.len = 0;
    ui->tooltip_timer = 0.0f;
}

void ui_set_screen(UIContext* ui, struct Screen* screen) {
    if (!ui) return;
    ui->next_screen = screen;
}

/* ------------------------------------------------------------------------- */
/* Coordinate Conversion                                                      */
/* ------------------------------------------------------------------------- */

void ui_virtual_to_screen(const UIContext* ui, float vx, float vy, int* out_x, int* out_y) {
    if (!ui || !out_x || !out_y) return;
    float scale = ui_get_gui_scale(ui);
    *out_x = (int)(ui->scale_config.base_width * ui->scale_config.gui_scale * vx / 320.0f);
    *out_y = (int)(vy * ui->scale_config.gui_scale);
}

void ui_screen_to_virtual(const UIContext* ui, int sx, int sy, float* out_vx, float* out_vy) {
    if (!ui || !out_vx || !out_vy) return;
    float scale = ui_get_gui_scale(ui);
    *out_vx = sx / scale;
    *out_vy = sy / scale;
}

float ui_get_gui_scale(const UIContext* ui) {
    return (float)ui->scale_config.gui_scale;
}

void ui_get_virtual_resolution(const UIContext* ui, float* out_width, float* out_height) {
    if (!ui) return;
    *out_width = 320.0f;
    *out_height = 240.0f;
}

/* ------------------------------------------------------------------------- */
/* Background Rendering                                                      */
/* ------------------------------------------------------------------------- */

void ui_render_background(const UIContext* ui) {
    if (!ui) return;
    
    /* Render tiled dirt/deep slate background */
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    /* Draw tiled dirt background */
    glColor4f(0.3f, 0.22f, 0.15f, 1.0f);
    
    float tile_size = ui->background.tile_size;
    float time = ui->background.animation_timer;
    float vw = 320.0f, vh = 240.0f;
    
    int tiles_x = (int)(320.0f / 16.0f) + 2;
    int tiles_y = (int)(240.0f / 16.0f) + 2;
    
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);  /* Use solid color for now */
    
    glBegin(GL_QUADS);
    glColor4f(0.3f, 0.22f, 0.15f, 1.0f);
    glVertex2f(0, 0);
    glVertex2f(320, 0);
    glVertex2f(320, 240);
    glVertex2f(0, 240);
    glEnd();
}

void ui_render_panel_background(const UIContext* ui, const UIWidget* panel) {
    if (!panel || panel->type != UI_WIDGET_PANEL || !panel->data) return;
    
    UIPanelData* data = (UIPanelData*)panel->data;
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glColor4fv(&data->bg_color.x);
    
    float x = panel->x, y = panel->y, w = panel->width, h = panel->height;
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    
    /* Border */
    if (data->border_width > 0) {
        glLineWidth(data->border_width);
        glColor4fv(&data->border_color.x);
        glBegin(GL_LINE_LOOP);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
        glEnd();
    }
}

/* ------------------------------------------------------------------------- */
/* Widget Hit Testing                                                        */
/* ------------------------------------------------------------------------- */

bool ui_widget_contains_point(const UIWidget* widget, float x, float y) {
    if (!widget) return false;
    return (x >= widget->x && x < widget->x + widget->width &&
            y >= widget->y && y < widget->y + widget->height);
}

UIWidget* ui_find_widget_at(const UIContext* ui, float x, float y) {
    if (!ui) return NULL;
    
    /* Check widgets in reverse order (top-most first) */
    for (int i = ui->widget_count - 1; i >= 0; i--) {
        UIWidget* w = ui->widgets[i];
        if (w && (w->flags & UI_WIDGET_VISIBLE) && ui_widget_contains_point(w, x, y)) {
            return w;
        }
    }
    return NULL;
}

/* ------------------------------------------------------------------------- */
/* Built-in Widget Drawing                                                   */
/* ------------------------------------------------------------------------- */

void ui_draw_button_stone(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled) {
    if (disabled) {
        glColor4fv(&BTN_STONE_DISABLED);
    } else if (pressed) {
        glColor4fv(&BTN_STONE_PRESS);
    } else if (hovered) {
        glColor4fv(&BTN_STONE_HOVER);
    } else {
        glColor4fv(&BTN_STONE_BASE);
    }
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    
    /* Bevel highlights */
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_LINES);
    glColor4fv(&BORDER_HIGHLIGHT);
    glVertex2f(x, y + h); glVertex2f(x, y);  /* Left */
    glVertex2f(x, y); glVertex2f(x + w, y);  /* Top */
    glColor4fv(&BORDER_DARK);
    glVertex2f(x + w, y); glVertex2f(x + w, y + h);  /* Right */
    glVertex2f(x + w, y + h); glVertex2f(x, y + h);  /* Bottom */
    glEnd();
}

void ui_draw_button_slate(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled) {
    if (disabled) glColor4fv(&BTN_SLATE_DISABLED);
    else if (pressed) glColor4fv(&BTN_SLATE_PRESS);
    else if (hovered) glColor4fv(&BTN_SLATE_HOVER);
    else glColor4fv(&BTN_SLATE_BASE);
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void ui_draw_button_green(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled) {
    if (disabled) glColor4f(0.3f, 0.3f, 0.3f, 0.5f);
    else if (pressed) glColor4fv(&BTN_GREEN_PRESS);
    else if (hovered) glColor4fv(&BTN_GREEN_HOVER);
    else glColor4fv(&BTN_GREEN_BASE);
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void ui_draw_button_red(float x, float y, float w, float h,
                         bool hovered, bool pressed, bool disabled) {
    if (disabled) glColor4f(0.3f, 0.3f, 0.3f, 0.5f);
    else if (pressed) glColor4fv(&BTN_RED_PRESS);
    else if (hovered) glColor4fv(&BTN_RED_HOVER);
    else glColor4fv(&BTN_RED_BASE);
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void ui_draw_button_small(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled) {
    if (disabled) glColor4fv(&BTN_SMALL_DISABLED);
    else if (pressed) glColor4fv(&BTN_SMALL_PRESS);
    else if (hovered) glColor4fv(&BTN_SMALL_HOVER);
    else glColor4fv(&BTN_SMALL_BASE);
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void ui_draw_textbox_background(float x, float y, float w, float h,
                                 bool focused, bool disabled) {
    if (disabled) {
        glColor4f(0.2f, 0.2f, 0.2f, 0.8f);
    } else if (focused) {
        glColor4f(0.15f, 0.15f, 0.2f, 1.0f);
    } else {
        glColor4f(0.1f, 0.1f, 0.15f, 1.0f);
    }
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    
    /* Border */
    glDisable(GL_TEXTURE_2D);
    glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glColor4f(0.3f, 0.3f, 0.4f, 1.0f);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void ui_draw_panel_background(float x, float y, float w, float h,
                               UIPanelStyle style, float alpha) {
    Vec4 color;
    switch (style) {
        case UI_PANEL_DIRT:
            color = PANEL_DIRT; break;
        case UI_PANEL_DEEP_SLATE:
            color = DEEP_SLATE; break;
        case UI_PANEL_STONE:
            color = STONE_COLOR; break;
        case UI_PANEL_TRANSLUCENT:
            color = PANEL_TRANSLUCENT; break;
        default:
            color = PANEL_DIRT;
    }
    color.w = alpha;
    
    glColor4fv(&color.x);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void ui_draw_slider(float x, float y, float w, float h,
                     float value, float min, float max, bool horizontal,
                     bool hovered, bool dragging) {
    glColor4f(0.2f, 0.2f, 0.25f, 1.0f);
    
    if (horizontal) {
        /* Track */
        glBegin(GL_QUADS);
        glVertex2f(x, y + h * 0.25f);
        glVertex2f(x + w, y + h * 0.25f);
        glVertex2f(x + w, y + h * 0.75f);
        glVertex2f(x, y + h * 0.75f);
        glEnd();
        
        /* Thumb */
        float t = (value - min) / (max - min);
        float thumb_x = x + t * w;
        float thumb_w = 12.0f;
        glColor4f(0.6f, 0.6f, 0.7f, 1.0f);
        glBegin(GL_QUADS);
        glVertex2f(thumb_x - thumb_w * 0.5f, y);
        glVertex2f(thumb_x + thumb_w * 0.5f, y);
        glVertex2f(thumb_x + thumb_w * 0.5f, y + h);
        glVertex2f(thumb_x - thumb_w * 0.5f, y + h);
        glEnd();
    } else {
        /* Vertical slider - similar but vertical */
    }
}

void ui_draw_checkbox(float x, float y, float size,
                       bool checked, bool hovered, bool disabled) {
    /* Box */
    if (disabled) glColor4f(0.3f, 0.3f, 0.3f, 0.5f);
    else if (hovered) glColor4f(0.3f, 0.3f, 0.35f, 1.0f);
    else glColor4f(0.2f, 0.2f, 0.25f, 1.0f);
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + size, y);
    glVertex2f(x + size, y + size);
    glVertex2f(x, y + size);
    glEnd();
    
    /* Check mark */
    if (checked) {
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glDisable(GL_TEXTURE_2D);
        glBegin(GL_LINES);
        glLineWidth(2.0f);
        glVertex2f(x + 3, y + size * 0.5f);
        glVertex2f(x + size * 0.4f, y + size - 3);
        glVertex2f(x + size * 0.4f, y + size - 3);
        glVertex2f(x + size - 3, y + 3);
        glEnd();
        glLineWidth(1.0f);
    }
    
    /* Border */
    glDisable(GL_TEXTURE_2D);
    glLineWidth(1.0f);
    glColor4f(0.4f, 0.4f, 0.5f, 1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + size, y);
    glVertex2f(x + size, y + size);
    glVertex2f(x, y + size);
    glEnd();
}

void ui_draw_scrollbar(float x, float y, float w, float h,
                        float scroll, float content_size, float view_size,
                        bool vertical, bool hovered) {
    if (view_size >= content_size) return;  /* No scrollbar needed */
    
    float track_size = vertical ? h : w;
    float thumb_size = (view_size / content_size) * track_size;
    if (thumb_size < UI_SCROLLBAR_MIN_THUMB) thumb_size = UI_SCROLLBAR_MIN_THUMB;
    
    float max_scroll = content_size - view_size;
    float scroll_ratio = scroll / max_scroll;
    float thumb_pos = scroll_ratio * (track_size - thumb_size);
    
    /* Track */
    glColor4f(0.15f, 0.15f, 0.2f, 0.8f);
    if (vertical) {
        glBegin(GL_QUADS);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
        glEnd();
        
        /* Thumb */
        if (hovered) glColor4f(0.5f, 0.5f, 0.6f, 1.0f);
        else glColor4f(0.4f, 0.4f, 0.5f, 1.0f);
        
        glBegin(GL_QUADS);
        glVertex2f(x, y + thumb_pos);
        glVertex2f(x + w, y + thumb_pos);
        glVertex2f(x + w, y + thumb_pos + thumb_size);
        glVertex2f(x, y + thumb_pos + thumb_size);
        glEnd();
    } else {
        /* Horizontal scrollbar */
    }
}

/* ------------------------------------------------------------------------- */
/* GUI Scale Calculation                                                     */
/* ------------------------------------------------------------------------- */

int ui_calculate_gui_scale(int width, int height) {
    /* Minecraft-style GUI scale calculation */
    int scale = 1;
    int min_dim = width < height ? width : height;
    
    if (min_dim >= 1920) scale = 4;
    else if (min_dim >= 1280) scale = 3;
    else if (min_dim >= 640) scale = 2;
    else scale = 1;
    
    return scale;
}

/* ------------------------------------------------------------------------- */
/* Virtual to Screen Coordinates                                             */
/* ------------------------------------------------------------------------- */

static inline void ui_virtual_to_screen(const UIContext* ui, float vx, float vy,
                                         int* out_x, int* out_y) {
    float scale = ui_get_gui_scale(ui);
    *out_x = (int)(vx * scale);
    *out_y = (int)(vy * scale);
}

static inline void ui_screen_to_virtual(const UIContext* ui, int sx, int sy,
                                         float* out_vx, float* out_vy) {
    float scale = ui_get_gui_scale(ui);
    *out_vx = sx / scale;
    *out_vy = sy / scale;
}

static inline float ui_get_gui_scale(const UIContext* ui) {
    return (float)ui->scale_config.gui_scale;
}

void ui_virtual_to_screen(const UIContext* ui, float vx, float vy, int* out_x, int* out_y) {
    if (!ui || !out_x || !out_y) return;
    float scale = ui_get_gui_scale(ui);
    *out_x = (int)(vx * scale);
    *out_y = (int)(vy * scale);
}

void ui_screen_to_virtual(const UIContext* ui, int sx, int sy, float* out_vx, float* out_vy) {
    if (!ui || !out_vx || !out_vy) return;
    float scale = ui_get_gui_scale(ui);
    *out_vx = sx / scale;
    *out_vy = sy / scale;
}

float ui_get_gui_scale(const UIContext* ui) {
    return (float)ui->scale_config.gui_scale;
}

void ui_get_virtual_resolution(const UIContext* ui, float* out_width, float* out_height) {
    if (!ui || !out_width || !out_height) return;
    *out_width = 320.0f;
    *out_height = 240.0f;
}

/* ------------------------------------------------------------------------- */
/* Background Rendering                                                      */
/* ------------------------------------------------------------------------- */

void ui_render_background(const UIContext* ui) {
    if (!ui) return;
    
    /* Render tiled dirt/deep slate background */
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glColor4f(0.3f, 0.22f, 0.15f, 1.0f);
    
    float tile_size = 16.0f;
    float vw = 320.0f, vh = 240.0f;
    
    int tiles_x = (int)(vw / 16.0f) + 2;
    int tiles_y = (int)(vh / 16.0f) + 2;
    
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);  /* Use solid color for now */
    
    glBegin(GL_QUADS);
    glColor4f(0.3f, 0.22f, 0.15f, 1.0f);
    glVertex2f(0, 0);
    glVertex2f(vw, 0);
    glVertex2f(vw, vh);
    glVertex2f(0, vh);
    glEnd();
}

void ui_render_panel_background(const UIContext* ui, const UIWidget* panel) {
    if (!panel || panel->type != UI_WIDGET_PANEL || !panel->data) return;
    
    UIPanelData* data = (UIPanelData*)panel->data;
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glColor4fv(&data->bg_color.x);
    
    float x = panel->x, y = panel->y, w = panel->width, h = panel->height;
    
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    
    if (data->border_width > 0) {
        glLineWidth(data->border_width);
        glColor4fv(&data->border_color.x);
        glBegin(GL_LINE_LOOP);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
        glEnd();
    }
}

/* ------------------------------------------------------------------------- */
/* Widget Hit Testing                                                        */
/* ------------------------------------------------------------------------- */

bool ui_widget_contains_point(const UIWidget* widget, float x, float y) {
    if (!widget) return false;
    return (x >= widget->x && x < widget->x + widget->width &&
            y >= widget->y && y < widget->y + widget->height);
}

UIWidget* ui_find_widget_at(const UIContext* ui, float x, float y) {
    if (!ui) return NULL;
    
    /* Check widgets in reverse order (top-most first) */
    for (int i = ui->widget_count - 1; i >= 0; i--) {
        UIWidget* w = ui->widgets[i];
        if (w && (w->flags & UI_WIDGET_VISIBLE) && ui_widget_contains_point(w, x, y)) {
            return w;
        }
    }
    return NULL;
}