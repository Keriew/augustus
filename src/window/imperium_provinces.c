#include "imperium_provinces.h"

#include "core/encoding.h"
#include "core/string.h"
#include "game/campaign/provinces.h"
#include "game/resource.h"
#include "graphics/button.h"
#include "graphics/generic_button.h"
#include "graphics/graphics.h"
#include "graphics/image.h"
#include "graphics/lang_text.h"
#include "graphics/panel.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/input.h"
#include "translation/translation.h"
#include "window/advisors.h"

#define MAX_VISIBLE_PROVINCES 8
#define GOODS_SHOWN 3
#define ROW_HEIGHT 30
#define TABLE_Y 112

#define COLUMN_NAME 60
#define COLUMN_POPULATION 230
#define COLUMN_SOLDIERS 310
#define COLUMN_TRIBUTE 380
#define COLUMN_GOODS 440

static void button_close(const generic_button *button);

static generic_button buttons[] = {
    {256, 392, 128, 20, button_close},
};

static unsigned int focus_button_id;

static void draw_loads(int hundredths, int x, int y)
{
    // e.g. 180 -> "1.8"
    uint8_t text[16];
    int length = string_from_int(text, hundredths / 100, 0);
    text[length++] = '.';
    text[length++] = (uint8_t) ('0' + (hundredths % 100) / 10);
    text[length] = 0;
    text_draw(text, x, y, FONT_NORMAL_WHITE, 0);
}

static void draw_top_goods(const campaign_province *province, int x, int y)
{
    int shown[GOODS_SHOWN] = { RESOURCE_NONE, RESOURCE_NONE, RESOURCE_NONE };
    for (int slot = 0; slot < GOODS_SHOWN; slot++) {
        int best_amount = 0;
        for (resource_type r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            int already_shown = 0;
            for (int i = 0; i < slot; i++) {
                if (shown[i] == (int) r) {
                    already_shown = 1;
                }
            }
            int amount = campaign_provinces_goods_per_delivery(province, r);
            if (!already_shown && amount > best_amount) {
                best_amount = amount;
                shown[slot] = r;
            }
        }
        if (shown[slot] == RESOURCE_NONE) {
            break;
        }
        image_draw(resource_get_data(shown[slot])->image.icon, x, y - 4, COLOR_MASK_NONE, SCALE_NONE);
        draw_loads(best_amount, x + 28, y);
        x += 64;
    }
}

static void draw_province(const campaign_province *province, int y, int in_crisis)
{
    uint8_t name[PROVINCE_NAME_MAX];
    encoding_from_utf8(province->name, name, PROVINCE_NAME_MAX);
    text_draw_ellipsized(name, COLUMN_NAME, y, COLUMN_POPULATION - COLUMN_NAME - 8,
        in_crisis ? FONT_NORMAL_RED : FONT_NORMAL_WHITE, 0);
    text_draw_number(province->population, '@', " ", COLUMN_POPULATION, y, FONT_NORMAL_WHITE, 0);
    text_draw_number(province->soldiers, '@', " ", COLUMN_SOLDIERS, y, FONT_NORMAL_WHITE, 0);
    text_draw_number(campaign_provinces_tribute_per_delivery(province), '@', " ", COLUMN_TRIBUTE, y,
        FONT_NORMAL_WHITE, 0);
    if (in_crisis) {
        text_draw(translation_for(TR_IMPERIUM_PROVINCES_IN_CRISIS), COLUMN_GOODS, y, FONT_NORMAL_RED, 0);
    } else {
        draw_top_goods(province, COLUMN_GOODS, y);
    }
}

static void draw_foreground(void)
{
    graphics_in_dialog();

    outer_panel_draw(32, 32, 36, 25);
    image_draw(resource_get_data(RESOURCE_DENARII)->image.icon, 48, 44, COLOR_MASK_NONE, SCALE_NONE);
    text_draw_centered(translation_for(TR_IMPERIUM_PROVINCES_TITLE), 48, 46, 544, FONT_LARGE_BLACK, 0);

    inner_panel_draw(48, 80, 34, 18);

    int num_provinces = campaign_provinces_count_active();
    if (!num_provinces) {
        text_draw_multiline(translation_for(TR_IMPERIUM_PROVINCES_NONE), 64, 100, 512, 0, FONT_NORMAL_WHITE, 0);
    } else {
        text_draw(translation_for(TR_IMPERIUM_PROVINCES_NAME), COLUMN_NAME, 88, FONT_NORMAL_WHITE, 0);
        text_draw(translation_for(TR_IMPERIUM_PROVINCES_POPULATION), COLUMN_POPULATION, 88, FONT_NORMAL_WHITE, 0);
        text_draw(translation_for(TR_IMPERIUM_PROVINCES_SOLDIERS), COLUMN_SOLDIERS, 88, FONT_NORMAL_WHITE, 0);
        text_draw(translation_for(TR_IMPERIUM_PROVINCES_TRIBUTE), COLUMN_TRIBUTE, 88, FONT_NORMAL_WHITE, 0);
        text_draw(translation_for(TR_IMPERIUM_PROVINCES_GOODS), COLUMN_GOODS, 88, FONT_NORMAL_WHITE, 0);

        int crisis_scenario = campaign_provinces_crisis_scenario();
        for (int i = 0; i < num_provinces && i < MAX_VISIBLE_PROVINCES; i++) {
            const campaign_province *province = campaign_provinces_get_active(i);
            draw_province(province, TABLE_Y + i * ROW_HEIGHT, province->scenario_id == crisis_scenario);
        }
    }

    // summary: delivery interval and veterans
    int width = text_draw(translation_for(TR_IMPERIUM_PROVINCES_INTERVAL), 56, 376, FONT_NORMAL_BLACK, 0);
    width += text_draw_number(campaign_provinces_delivery_interval(), '@', " ", 56 + width, 376,
        FONT_NORMAL_BLACK, 0);
    width += text_draw(translation_for(TR_IMPERIUM_PROVINCES_VETERANS), 56 + width, 376, FONT_NORMAL_BLACK, 0);
    text_draw_number(campaign_provinces_recruits_per_delivery(), '@', " ", 56 + width, 376, FONT_NORMAL_BLACK, 0);

    button_border_draw(256, 392, 128, 20, focus_button_id == 1);
    text_draw_centered(translation_for(TR_IMPERIUM_PROVINCES_CLOSE), 256, 397, 128, FONT_NORMAL_BLACK, 0);

    graphics_reset_dialog();
}

static void handle_input(const mouse *m, const hotkeys *h)
{
    if (generic_buttons_handle_mouse(mouse_in_dialog(m), 0, 0, buttons, 1, &focus_button_id)) {
        return;
    }
    if (input_go_back_requested(m, h)) {
        window_advisors_show();
    }
}

static void button_close(const generic_button *button)
{
    window_advisors_show();
}

void window_imperium_provinces_show(void)
{
    window_type window = {
        WINDOW_IMPERIUM_PROVINCES,
        window_advisors_draw_dialog_background,
        draw_foreground,
        handle_input
    };
    window_show(&window);
}
