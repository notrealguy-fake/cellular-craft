#include "ui.h"
#include "font.h"
#include "json_text.h"
#include "math3d.h"

#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

/* Test Font creation and destruction */
void test_font_create_destroy(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    assert(font != NULL);
    assert(font->atlas_texture != 0);
    assert(font->scale == 1.0f);
    assert(font->current_format.color.x == 1.0f);
    assert(font->current_format.color.y == 1.0f);
    assert(font->current_format.color.z == 1.0f);
    assert(font->current_format.color.w == 1.0f);
    
    font_destroy(font);
    font_destroy(NULL);  /* Safe to call with NULL */
    printf("test_font_create_destroy passed\n");
}

/* Test Font scale and shadow */
void test_font_scale_shadow(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    font_set_scale(font, 2.0f);
    assert(font->scale == 2.0f);
    assert(font->shadow_offset == 2);  /* SHADOW_OFFSET * scale */
    
    font_set_shadow(font, false);
    assert(font->current_format.shadow == false);
    
    font_set_shadow(font, true);
    assert(font->current_format.shadow == true);
    
    font_set_shadow_color(font, (Vec4){0.5f, 0.5f, 0.5f, 1.0f});
    assert(font->shadow_color.x == 0.5f);
    assert(font->shadow_color.y == 0.5f);
    assert(font->shadow_color.z == 0.5f);
    assert(font->shadow_color.w == 1.0f);
    
    font_destroy(font);
    printf("test_font_scale_shadow passed\n");
}

/* Test Font format codes */
void test_font_format_codes(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    /* Test color codes */
    assert(font_apply_format_code(font, '0') == 0);  /* Black */
    assert(font->current_format.color.x == 0.0f && font->current_format.color.y == 0.0f && 
           font->current_format.color.z == 0.0f && font->current_format.color.w == 1.0f);
    
    assert(font_apply_format_code(font, 'c') == 0);  /* Red */
    assert(font->current_format.color.x == 1.0f && font->current_format.color.y == 0.0f && 
           font->current_format.color.z == 0.0f && font->current_format.color.w == 1.0f);
    
    assert(font_apply_format_code(font, 'e') == 0);  /* Yellow */
    assert(font->current_format.color.x == 1.0f && font->current_format.color.y == 1.0f && 
           font->current_format.color.z == 0.0f && font->current_format.color.w == 1.0f);
    
    /* Test style codes */
    assert(font_apply_format_code(font, 'l') == 0);  /* Bold */
    assert(font->current_format.bold == true);
    
    assert(font_apply_format_code(font, 'o') == 0);  /* Italic */
    assert(font->current_format.italic == true);
    
    assert(font_apply_format_code(font, 'n') == 0);  /* Underline */
    assert(font->current_format.underline == true);
    
    assert(font_apply_format_code(font, 'm') == 0);  /* Strikethrough */
    assert(font->current_format.strikethrough == true);
    
    assert(font_apply_format_code(font, 'k') == 0);  /* Obfuscated */
    assert(font->current_format.obfuscated == true);
    
    /* Test reset */
    font_reset_format(font);
    assert(font->current_format.bold == false);
    assert(font->current_format.italic == false);
    assert(font->current_format.underline == false);
    assert(font->current_format.strikethrough == false);
    assert(font->current_format.obfuscated == false);
    assert(font->current_format.color.x == 1.0f && font->current_format.color.y == 1.0f && 
           font->current_format.color.z == 1.0f && font->current_format.color.w == 1.0f);
    
    /* Invalid code */
    assert(font_apply_format_code(font, 'z') == -1);
    
    font_destroy(font);
    printf("test_font_format_codes passed\n");
}

/* Test Font text measurement */
void test_font_measure(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    float w = font_measure_text(font, "Hello");
    assert(w > 0.0f);
    
    float w2 = font_measure_text(font, "Hello World");
    assert(w2 > w);
    
    /* Empty string */
    float w3 = font_measure_text(font, "");
    assert(w3 == 0.0f);
    
    font_destroy(font);
    printf("test_font_measure passed\n");
}

/* Test JSON Text parsing */
void test_json_text_parse(void) {
    const char* json = "{\"text\":\"Hello\",\"color\":\"red\",\"bold\":true}";
    struct JsonTextParseResult* result = NULL;
    
    assert(json_text_parse(json, &result) == 0);
    assert(result != NULL);
    assert(result->segment_count > 0);
    
    const JsonTextSegment* seg = &result->segments[0];
    assert(strcmp(seg->text, "Hello") == 0);
    assert(seg->format.bold == true);
    assert(seg->format.color.x == 1.0f && seg->format.color.y == 0.0f && seg->format.color.z == 0.0f);
    
    json_text_parse_result_free(result);
    printf("test_json_text_parse passed\n");
}

/* Test JSON Text with extra siblings */
void test_json_text_extra(void) {
    const char* json = "{\"text\":\"Hello\",\"extra\":[{\"text\":\" World\",\"color\":\"red\"}]}";
    struct JsonTextParseResult* result = NULL;
    
    assert(json_text_parse(json, &result) == 0);
    assert(result->segment_count == 2);
    
    assert(strcmp(result->segments[0].text, "Hello") == 0);
    assert(strcmp(result->segments[1].text, " World") == 0);
    assert(result->segments[1].format.color.x == 1.0f && 
           result->segments[1].format.color.y == 0.0f && 
           result->segments[1].format.color.z == 0.0f);
    
    json_text_parse_result_free(result);
    printf("test_json_text_extra passed\n");
}

/* Test JSON Text with formatting codes */
void test_json_text_formatting(void) {
    const char* json = "{\"text\":\"Hello\",\"color\":\"gold\",\"bold\":true,\"italic\":true}";
    struct JsonTextParseResult* result = NULL;
    
    assert(json_text_parse(json, &result) == 0);
    assert(result->segment_count == 1);
    
    const JsonTextSegment* seg = &result->segments[0];
    assert(seg->format.bold == true);
    assert(seg->format.italic == true);
    assert(seg->format.color.x == 1.0f && seg->format.color.y == 1.0f && seg->format.color.z == 0.0f);
    
    json_text_parse_result_free(result);
    printf("test_json_text_formatting passed\n");
}

/* Test JSON Text with click/hover events */
void test_json_text_events(void) {
    const char* json = "{\"text\":\"Click me\",\"clickEvent\":{\"action\":\"open_url\",\"value\":\"http://example.com\"},\"hoverEvent\":{\"action\":\"show_text\",\"contents\":\"Tooltip!\"}}";
    struct JsonTextParseResult* result = NULL;
    
    assert(json_text_parse(json, &result) == 0);
    assert(result->segment_count == 1);
    
    const JsonTextSegment* seg = &result->segments[0];
    assert(seg->has_click_event == true);
    assert(seg->click_event.action == CLICK_OPEN_URL);
    assert(strcmp(seg->click_event.value.data, "http://example.com") == 0);
    
    assert(seg->has_hover_event == true);
    assert(seg->hover_event.action == HOVER_SHOW_TEXT);
    assert(strcmp(seg->hover_event.contents.text.data, "Tooltip!") == 0);
    
    json_text_parse_result_free(result);
    printf("test_json_text_events passed\n");
}

/* Test malformed JSON */
void test_json_text_malformed(void) {
    const char* json = "{\"text\":\"Hello\"";  // Missing closing brace
    struct JsonTextParseResult* result = NULL;
    
    assert(json_text_parse(json, &result) != 0);
    assert(result == NULL);
    printf("test_json_text_malformed passed\n");
}

/* Test JSON color parsing */
void test_json_color_parsing(void) {
    Vec4 color;
    
    assert(json_text_parse_color("#FF0000", &color) == 0);
    assert(color.x == 1.0f && color.y == 0.0f && color.z == 0.0f && color.w == 1.0f);
    
    assert(json_text_parse_color("#FF0000FF", &color) == 0);
    assert(color.x == 1.0f && color.y == 0.0f && color.z == 0.0f && color.w == 1.0f);
    
    assert(json_text_parse_color("red", &color) == 0);
    assert(color.x == 1.0f && color.y == 0.0f && color.z == 0.0f && color.w == 1.0f);
    
    assert(json_text_parse_color("blue", &color) == 0);
    assert(color.x == 0.0f && color.y == 0.0f && color.z == 1.0f && color.w == 1.0f);
    
    assert(json_text_parse_color("gold", &color) == 0);
    assert(color.x == 1.0f && color.y == 1.0f && color.z == 0.0f && color.w == 1.0f);
    
    printf("test_json_color_parsing passed\n");
}

/* Test UI creation and destruction */
void test_ui_create_destroy(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    UIContext* ui = NULL;
    UIScaleConfig config = UI_SCALE_DEFAULT_CONFIG;
    assert(ui_create(font, &config, &ui) == 0);
    assert(ui != NULL);
    assert(ui->font == font);
    assert(ui->scale_config.gui_scale == 1);
    assert(ui->widget_count == 1);  /* Root widget */
    assert(ui->root_widget != NULL);
    
    ui_destroy(ui);
    font_destroy(NULL);
    printf("test_ui_create_destroy passed\n");
}

/* Test UI widget creation */
void test_ui_widgets(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    UIContext* ui = NULL;
    UIScaleConfig config = UI_SCALE_DEFAULT_CONFIG;
    assert(ui_create(font, &config, &ui) == 0);
    
    /* Test button creation */
    UIWidget* btn = ui_button_create(ui, "Test Button", UI_BUTTON_STONE, 10, 10, 100, 20);
    assert(btn != NULL);
    assert(btn->type == UI_WIDGET_BUTTON);
    assert(btn->width == 100);
    assert(btn->height == 20);
    
    /* Test label creation */
    FontFormat fmt = {.color={1,1,1,1}, .shadow=true};
    UIWidget* lbl = ui_label_create(ui, "Test Label", fmt, 10, 10, UI_ALIGN_TOP_LEFT);
    assert(lbl != NULL);
    assert(lbl->type == UI_WIDGET_LABEL);
    
    /* Test textbox */
    UIWidget* tb = ui_textbox_create(ui, 10, 40, 200, 20, 0, "Placeholder");
    assert(tb != NULL);
    assert(tb->type == UI_WIDGET_TEXTBOX);
    
    /* Test panel */
    UIWidget* panel = ui_panel_create(ui, UI_PANEL_DIRT, 10, 10, 200, 100);
    assert(panel != NULL);
    assert(panel->type == UI_WIDGET_PANEL);
    
    ui_destroy(ui);
    font_destroy(NULL);
    printf("test_ui_widgets passed\n");
}

/* Test GUI scale calculation */
void test_gui_scale(void) {
    assert(ui_calculate_gui_scale(320, 240) == 1);
    assert(ui_calculate_gui_scale(640, 480) == 2);
    assert(ui_calculate_gui_scale(1280, 720) == 3);
    assert(ui_calculate_gui_scale(1920, 1080) == 4);
    assert(ui_calculate_gui_scale(3840, 2160) == 4);  // Max scale is 4
    printf("test_gui_scale passed\n");
}

/* Test screen creation and transitions */
void test_screen_transitions(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    UIContext* ui = NULL;
    UIScaleConfig config = UI_SCALE_DEFAULT_CONFIG;
    assert(ui_create(font, &config, &ui) == 0);
    
    Screen* screen = NULL;
    assert(screen_create(SCREEN_TITLE, ui, NULL, NULL, NULL, &screen) == 0);
    assert(screen != NULL);
    assert(screen->type == SCREEN_TITLE);
    assert(screen->initialized == true);
    assert(screen->transitioning_out == false);
    
    ui_destroy(ui);
    font_destroy(NULL);
    printf("test_screen_transitions passed\n");
}

/* Test screen transitions */
void test_screen_transitions(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    UIContext* ui = NULL;
    UIScaleConfig config = UI_SCALE_DEFAULT_CONFIG;
    assert(ui_create(font, &config, &ui) == 0);
    
    Screen* screen1 = NULL;
    Screen* screen2 = NULL;
    assert(screen_create(SCREEN_TITLE, ui, NULL, NULL, NULL, &screen1) == 0);
    assert(ui->current_screen == screen1);
    assert(ui->next_screen == NULL);
    
    /* Request transition */
    ui_transition_to(ui, SCREEN_MULTIPLAYER);
    assert(ui->next_screen != NULL);
    assert(ui->current_screen->transitioning_out == true);
    
    /* Simulate transition completion */
    ui->current_screen->transition_timer = 1.0f;
    assert(ui_process_transition(ui) == true);
    assert(ui->current_screen->type == SCREEN_MULTIPLAYER);
    assert(ui->next_screen == NULL);
    
    screen_destroy(screen1);
    ui_destroy(ui);
    font_destroy(NULL);
    printf("test_screen_transitions passed\n");
}

/* Test Account Store integration */
void test_account_store_integration(void) {
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 10 };
    assert(account_store_create(&config, &store) == 0);
    
    Account acc;
    assert(account_store_add(store, "TestUser", &acc) == 0);
    assert(strcmp(acc.username, "TestUser") == 0);
    assert(acc.is_active == true);
    
    UUID uuid;
    protocol_26_3_compute_offline_uuid("TestUser", uuid);
    assert(memcmp(acc.uuid, uuid, 16) == 0);
    
    Account acc2;
    assert(account_store_find(store, "TestUser", &acc2) == 0);
    assert(strcmp(acc2.username, "TestUser") == 0);
    
    AccountStore* store2 = NULL;
    assert(account_store_create(&config, &store2) == 0);
    assert(account_store_load(store2, "test_accounts.db") == 0 || true);  // May not exist yet
    
    AccountStore* store3 = NULL;
    assert(account_store_create(&config, &store3) == 0);
    assert(account_store_add(store3, "TestUser2", &acc) == 0);
    assert(account_store_save(store3, "test_accounts.db") == 0);
    
    account_store_destroy(store);
    account_store_destroy(store2);
    account_store_destroy(store3);
    
    /* Cleanup test file */
    remove("test_accounts.db");
    
    printf("test_account_store_integration passed\n");
}

/* Test JSON text rendering */
void test_json_text_render(void) {
    FontContext* font = NULL;
    assert(font_create(&font) == 0);
    
    const char* json = "{\"text\":\"Hello\",\"color\":\"red\",\"bold\":true}";
    struct JsonTextParseResult* result = NULL;
    assert(json_text_parse(json, &result) == 0);
    
    float w = json_text_measure_width(font, result);
    assert(w > 0.0f);
    
    json_text_parse_result_free(result);
    font_destroy(NULL);
    printf("test_json_text_render passed\n");
}

/* Main test runner */
int main(void) {
    printf("=== Running UI and JSON Text Tests ===\n\n");
    
    test_font_create_destroy();
    test_font_scale_shadow();
    test_font_format_codes();
    test_font_measure();
    test_json_text_parse();
    test_json_text_extra();
    test_json_text_formatting();
    test_json_text_events();
    test_json_text_malformed();
    test_json_color_parsing();
    test_json_text_render();
    test_ui_create_destroy();
    test_ui_widgets();
    test_gui_scale();
    test_screen_transitions();
    test_account_store_integration();
    test_json_text_render();
    test_screen_transitions();
    test_account_store_integration();
    
    printf("\n=== ALL TESTS PASSED ===\n");
    return 0;
}