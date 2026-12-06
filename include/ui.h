#ifndef CELLULAR_CRAFT_UI_H
#define CELLULAR_CRAFT_UI_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "font.h"
#include "math3d.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file ui.h
 * @brief Vanilla Minecraft-style 2D UI widgets and rendering.
 *
 * Features:
 * - GUI Scale (1x, 2x, 3x, 4x) based on framebuffer resolution
 * - Vanilla widgets: Button, TextBox, Label, Panel, Slider
 * - Dirt/Deep-Slate tiled menu background
 * - Minecraft stone/slate button style with bevels
 * - Focus navigation (Tab/Shift+Tab)
 * - No hidden globals; all state in UIContext.
 */

#define UI_MAX_WIDGETS 256
#define UI_MAX_TEXT_LENGTH 256
#define MAX_STRING_255 255

/* ------------------------------------------------------------------------- */
/* UI Types                                                                  */
/* ------------------------------------------------------------------------- */

/* Widget types */
typedef enum UIWidgetType {
    UI_WIDGET_NONE = 0,
    UI_WIDGET_BUTTON,
    UI_WIDGET_LABEL,
    UI_WIDGET_TEXTBOX,
    UI_WIDGET_PANEL,
    UI_WIDGET_SLIDER,
    UI_WIDGET_CHECKBOX,
    UI_WIDGET_SCROLL_PANEL,
} UIWidgetType;

/* Widget alignment */
typedef enum UIAlign {
    UI_ALIGN_TOP_LEFT = 0,
    UI_ALIGN_TOP_CENTER,
    UI_ALIGN_TOP_RIGHT,
    UI_ALIGN_MIDDLE_LEFT,
    UI_ALIGN_CENTER,
    UI_ALIGN_MIDDLE_RIGHT,
    UI_ALIGN_BOTTOM_LEFT,
    UI_ALIGN_BOTTOM_CENTER,
    UI_ALIGN_BOTTOM_RIGHT,
} UIAlign;

/* Widget state flags */
typedef enum UIWidgetFlags {
    UI_WIDGET_VISIBLE = 1 << 0,
    UI_WIDGET_ENABLED = 1 << 1,
    UI_WIDGET_FOCUSED = 1 << 2,
    UI_WIDGET_HOVERED = 1 << 3,
    UI_WIDGET_PRESSED = 1 << 4,
} UIWidgetFlags;

/* Button styles */
typedef enum UIButtonStyle {
    UI_BUTTON_STONE = 0,      /* Standard stone button */
    UI_BUTTON_SLATE = 1,      /* Slate/deep slate variant */
    UI_BUTTON_GREEN = 2,      /* Green/confirm */
    UI_BUTTON_RED = 3,        /* Red/danger */
    UI_BUTTON_SMALL = 4,      /* Small/compact */
    UI_BUTTON_ICON = 5,       /* Icon-only square button */
} UIButtonStyle;

/* TextBox behavior */
typedef enum UITextBoxFlags {
    UI_TEXTBOX_NONE = 0,
    UI_TEXTBOX_NUMERIC = 1 << 0,      /* Only digits */
    UI_TEXTBOX_PASSWORD = 1 << 1,     /* Mask with * */
    UI_TEXTBOX_MULTILINE = 1 << 2,    /* Multi-line */
    UI_TEXTBOX_READONLY = 1 << 3,     /* Read-only */
    UI_TEXTBOX_CENTERED = 1 << 4,     /* Center text */
} UITextBoxFlags;

/* Panel background styles */
typedef enum UIPanelStyle {
    UI_PANEL_NONE = 0,           /* No background */
    UI_PANEL_DIRT = 1,           /* Dirt texture */
    UI_PANEL_DEEP_SLATE = 2,     /* Deep slate texture */
    UI_PANEL_STONE = 3,          /* Stone texture */
    UI_PANEL_TRANSLUCENT = 4,    /* Semi-transparent dark */
    UI_PANEL_CUSTOM = 5,         /* Custom texture */
} UIPanelStyle;

/* Scroll panel flags */
typedef enum UIScrollFlags {
    UI_SCROLL_NONE = 0,
    UI_SCROLL_VERTICAL = 1 << 0,
    UI_SCROLL_HORIZONTAL = 1 << 1,
    UI_SCROLL_BOTH = (1 << 0) | (1 << 1),
} UIScrollFlags;

/* Base widget structure */
typedef struct UIWidget {
    UIWidgetType type;
    uint32_t flags;
    UIAlign align;
    float x, y;                  /* Virtual coordinates (unscaled) */
    float width, height;         /* Virtual size */
    float min_width, min_height; /* Minimum size constraints */
    float max_width, max_height; /* Maximum size constraints */
    int32_t id;                  /* Widget ID (for callbacks) */
    void* data;                  /* Type-specific data */
    struct UIWidget* parent;     /* Parent widget */
    struct UIWidget* first_child;
    struct UIWidget* next_sibling;
    struct UIWidget* prev_sibling;
    /* Callbacks */
    void (*on_click)(struct UIWidget* widget, void* user_data);
    void (*on_hover)(struct UIWidget* widget, bool hovered, void* user_data);
    void (*on_focus)(struct UIWidget* widget, bool focused, void* user_data);
    void (*on_value_change)(struct UIWidget* widget, void* user_data);
    void* user_data;
} UIWidget;

/* Button widget data */
typedef struct UIButtonData {
    UIButtonStyle style;
    String255 label;
    FontFormat label_format;
} UIButtonData;

/* Label data */
typedef struct UILabelData {
    String32767 text;
    FontFormat format;
    UIAlign text_align;
    bool word_wrap;
} UILabelData;

/* TextBox data */
typedef struct UITextBoxData {
    char buffer[UI_MAX_TEXT_LENGTH + 1];
    uint16_t length;
    uint16_t cursor_pos;
    uint16_t scroll_offset;
    uint32_t flags;
    float blink_timer;
    bool cursor_visible;
    int32_t max_length;
    char placeholder[64];
    FontFormat placeholder_format;
} UITextBoxData;

/* Panel data */
typedef struct UIPanelData {
    UIPanelStyle style;
    Vec4 bg_color;
    float border_width;
    Vec4 border_color;
    bool tile_background;
} UIPanelData;

/* Slider data */
typedef struct UISliderData {
    float value;
    float min_value;
    float max_value;
    float step;
    bool horizontal;
    String255 prefix;
    String255 suffix;
    FontFormat label_format;
} UISliderData;

/* Checkbox data */
typedef struct UICheckboxData {
    bool checked;
    String255 label;
    FontFormat label_format;
    bool label_right;
} UICheckboxData;

/* Scroll panel data */
typedef struct UIScrollPanelData {
    UIScrollFlags scroll_flags;
    float content_width;
    float content_height;
    float scroll_x;
    float scroll_y;
    float scroll_speed;
    bool auto_hide_scrollbar;
} UIScrollPanelData;

/* ------------------------------------------------------------------------- */
/* UI Context                                                                */
/* ------------------------------------------------------------------------- */

#define UI_MAX_WIDGETS 256
#define UI_MAX_FOCUS_STACK 32

/* Focus stack for Tab navigation */
typedef struct UIFocusStack {
    UIWidget* widgets[UI_MAX_FOCUS_STACK];
    int count;
} UIFocusStack;

/* UI scaling configuration */
typedef struct UIScaleConfig {
    float base_width;      /* Target virtual width (e.g., 320) */
    float base_height;     /* Target virtual height (e.g., 240) */
    int gui_scale;         /* Current GUI scale (1-4) */
    int min_scale;
    int max_scale;
    bool auto_scale;
} UIScaleConfig;

extern const UIScaleConfig UI_SCALE_DEFAULT_CONFIG;

/* Background texture for menus */
typedef struct UIBackground {
    GLuint dirt_texture;
    GLuint deep_slate_texture;
    GLuint stone_texture;
    float tile_size;       /* Virtual tile size */
    float animation_timer; /* For animated backgrounds */
} UIBackground;

/* UI Context - owns all UI state */
typedef struct UIContext {
    FontContext* font;
    UIScaleConfig scale_config;
    UIBackground background;
    UIWidget* widgets[UI_MAX_WIDGETS];
    int widget_count;
    UIWidget* root_widget;
    UIWidget* focused_widget;
    UIWidget* hovered_widget;
    UIWidget* pressed_widget;
    UIFocusStack focus_stack;
    int next_widget_id;
    /* Input state */
    float mouse_x, mouse_y;      /* Virtual coordinates */
    float mouse_dx, mouse_dy;    /* Delta since last frame */
    bool mouse_left_down;
    bool mouse_right_down;
    bool key_states[512];
    bool key_pressed[512];
    bool key_released[512];
    /* Screen management */
    struct Screen* current_screen;
    struct Screen* next_screen;
    /* Time */
    float time;
    float dt;
    /* Tooltip */
    String32767 tooltip_text;
    float tooltip_timer;
    float tooltip_x, tooltip_y;
} UIContext;

/* ------------------------------------------------------------------------- */
/* Widget Creation                                                           */
/* ------------------------------------------------------------------------- */

UIWidget* ui_widget_create(UIWidgetType type, UIContext* ctx);
void ui_widget_destroy(UIWidget* widget);
int ui_widget_add_child(UIWidget* parent, UIWidget* child);
void ui_widget_remove_child(UIWidget* parent, UIWidget* child);

/* Button */
UIWidget* ui_button_create(UIContext* ctx, const char* label, UIButtonStyle style,
                            float x, float y, float width, float height,
                            void (*on_click)(UIWidget*, void*), void* user_data);
void ui_button_set_label(UIWidget* button, const char* label);
void ui_button_set_style(UIWidget* button, UIButtonStyle style);

/* Label */
UIWidget* ui_label_create(UIContext* ctx, const char* text, FontFormat format,
                           float x, float y, UIAlign align);
void ui_label_set_text(UIWidget* label, const char* text);
void ui_label_set_format(UIWidget* label, FontFormat format);

/* TextBox */
UIWidget* ui_textbox_create(UIContext* ctx, float x, float y, float width, float height,
                             uint32_t flags, const char* placeholder);
void ui_textbox_set_text(UIWidget* textbox, const char* text);
const char* ui_textbox_get_text(const UIWidget* textbox);
void ui_textbox_set_max_length(UIWidget* textbox, int32_t max_len);
void ui_textbox_set_placeholder(UIWidget* textbox, const char* placeholder);

/* Panel */
UIWidget* ui_panel_create(UIContext* ctx, UIPanelStyle style, float x, float y,
                           float width, float height);
void ui_panel_set_style(UIWidget* panel, UIPanelStyle style);
void ui_panel_set_background_color(UIWidget* panel, Vec4 color);
void ui_panel_set_border(UIWidget* panel, float width, Vec4 color);

/* Slider */
UIWidget* ui_slider_create(UIContext* ctx, float x, float y, float width, float height,
                            float min, float max, float step, float initial,
                            bool horizontal);
void ui_slider_set_value(UIWidget* slider, float value);
float ui_slider_get_value(const UIWidget* slider);

/* Checkbox */
UIWidget* ui_checkbox_create(UIContext* ctx, const char* label, bool initial,
                              float x, float y, bool label_right);
void ui_checkbox_set_checked(UIWidget* checkbox, bool checked);
bool ui_checkbox_is_checked(const UIWidget* checkbox);

/* Panel */
UIWidget* ui_panel_create(UIContext* ctx, UIPanelStyle style, float x, float y,
                           float width, float height);

/* Scroll Panel */
UIWidget* ui_scroll_panel_create(UIContext* ctx, float x, float y,
                                  float width, float height,
                                  UIScrollFlags flags);
void ui_scroll_panel_add_child(UIWidget* panel, UIWidget* child);
void ui_scroll_panel_set_content_size(UIWidget* panel, float width, float height);
void ui_scroll_panel_set_scroll(UIWidget* panel, float x, float y);

/* ------------------------------------------------------------------------- */
/* Layout Helpers                                                            */
/* ------------------------------------------------------------------------- */

/* Calculate widget position based on alignment within parent */
void ui_widget_calculate_position(UIWidget* widget, float parent_width, float parent_height,
                                   float* out_x, float* out_y);

/* Apply constraints (min/max size) */
void ui_widget_apply_constraints(UIWidget* widget);

/* Center widget within parent */
void ui_widget_center(UIWidget* widget, float parent_width, float parent_height);

/* ------------------------------------------------------------------------- */
/* UI Context Management                                                     */
/* ------------------------------------------------------------------------- */

int ui_create(FontContext* font, const UIScaleConfig* config, UIContext** out_ui);
void ui_destroy(UIContext* ui);

/* Update UI state (call once per frame) */
void ui_update(UIContext* ui, float dt);

/* Render UI (call after 3D world render) */
void ui_render(UIContext* ui);

/* Handle input events */
void ui_handle_mouse_move(UIContext* ui, float x, float y);
void ui_handle_mouse_button(UIContext* ui, int button, int action);
void ui_handle_key(UIContext* ui, int key, int scancode, int action, int mods);
void ui_handle_char(UIContext* ui, uint32_t codepoint);
void ui_handle_scroll(UIContext* ui, float xoffset, float yoffset);

/* Focus management */
void ui_focus_widget(UIContext* ui, UIWidget* widget);
void ui_clear_focus(UIContext* ui);
UIWidget* ui_get_focused_widget(const UIContext* ui);
void ui_build_focus_stack(UIContext* ui);

/* Tooltip */
void ui_set_tooltip(UIContext* ui, const char* text, float x, float y);
void ui_clear_tooltip(UIContext* ui);

/* Screen transition */
void ui_set_screen(UIContext* ui, struct Screen* screen);

/* ------------------------------------------------------------------------- */
/* Virtual to Screen Coordinate Conversion                                   */
/* ------------------------------------------------------------------------- */

/* Convert virtual coordinates to screen pixels (with GUI scale) */
void ui_virtual_to_screen(const UIContext* ui, float vx, float vy, int* out_x, int* out_y);

/* Convert screen pixels to virtual coordinates */
void ui_screen_to_virtual(const UIContext* ui, int sx, int sy, float* out_vx, float* out_vy);

/* Get current GUI scale factor */
float ui_get_gui_scale(const UIContext* ui);

/* Get virtual resolution */
void ui_get_virtual_resolution(const UIContext* ui, float* out_width, float* out_height);

/* ------------------------------------------------------------------------- */
/* Background Rendering                                                      */
/* ------------------------------------------------------------------------- */

/* Render dirt/deep slate tiled background */
void ui_render_background(const UIContext* ui);

/* Render panel background */
void ui_render_panel_background(const UIContext* ui, const UIWidget* panel);

/* ------------------------------------------------------------------------- */
/* Widget Hit Testing                                                        */
/* ------------------------------------------------------------------------- */

bool ui_widget_contains_point(const UIWidget* widget, float x, float y);
UIWidget* ui_find_widget_at(const UIContext* ui, float x, float y);

/* ------------------------------------------------------------------------- */
/* Built-in Widget Drawing (for custom rendering)                            */
/* ------------------------------------------------------------------------- */

/* Draw Minecraft-style stone button */
void ui_draw_button_stone(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled);

/* Draw slate/deep slate button */
void ui_draw_button_slate(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled);

/* Draw green button */
void ui_draw_button_green(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled);

/* Draw red button */
void ui_draw_button_red(float x, float y, float w, float h,
                         bool hovered, bool pressed, bool disabled);

/* Draw small button */
void ui_draw_button_small(float x, float y, float w, float h,
                           bool hovered, bool pressed, bool disabled);

/* Draw text box background */
void ui_draw_textbox_background(float x, float y, float w, float h,
                                 bool focused, bool disabled);

/* Draw panel background (dirt, deep slate, stone) */
void ui_draw_panel_background(float x, float y, float w, float h,
                               UIPanelStyle style, float alpha);

/* Draw slider track and thumb */
void ui_draw_slider(float x, float y, float w, float h,
                     float value, float min, float max, bool horizontal,
                     bool hovered, bool dragging);

/* Draw checkbox */
void ui_draw_checkbox(float x, float y, float size,
                       bool checked, bool hovered, bool disabled);

/* Draw scrollbar */
void ui_draw_scrollbar(float x, float y, float w, float h,
                        float scroll, float content_size, float view_size,
                        bool vertical, bool hovered);

/* ------------------------------------------------------------------------- */
/* GUI Scale Calculation                                                     */
/* ------------------------------------------------------------------------- */

/**
 * @brief Calculate optimal GUI scale based on framebuffer resolution.
 * 
 * Matches Minecraft's GuiScale behavior:
 * - 1x for < 640px width
 * - 2x for 640-1279px
 * - 3x for 1280-1919px
 * - 4x for >= 1920px
 * 
 * @param width Framebuffer width in pixels.
 * @param height Framebuffer height in pixels.
 * @return GUI scale (1-4).
 */
int ui_calculate_gui_scale(int width, int height);

/* ------------------------------------------------------------------------- */
/* Virtual to Screen Coordinates                                             */
/* ------------------------------------------------------------------------- */

static inline void ui_virtual_to_screen(const UIContext* ui, float vx, float vy,
                                         int* out_x, int* out_y) {
    float scale = ui_get_gui_scale((UIContext*)ui);
    *out_x = (int)(vx * scale);
    *out_y = (int)(vy * scale);
}

static inline void ui_screen_to_virtual(const UIContext* ui, int sx, int sy,
                                         float* out_vx, float* out_vy) {
    float scale = ui_get_gui_scale((UIContext*)ui);
    *out_vx = sx / scale;
    *out_vy = sy / scale;
}

static inline float ui_get_gui_scale(const UIContext* ui) {
    return (float)ui->scale_config.gui_scale;
}

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_UI_H */
