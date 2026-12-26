#include "select_decision.h"

#include "graphics/graphics.h"
#include "graphics/grid_box.h"
#include "graphics/lang_text.h"
#include "graphics/panel.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/input.h"
#include "scenario/event/controller.h"
#include "window/editor/map.h"


static void draw_decision(const grid_box_item *item);
static void button_decision(const grid_box_item *item);
static void get_decision_tooltip(const grid_box_item *item, tooltip_context *c);

static grid_box_type decision_buttons = {
    .x = 32,
    .y = 96,
    .width = 40 * BLOCK_SIZE,
    .height = 28 * BLOCK_SIZE,
    .item_height = 30,
    .item_margin.vertical = 2,
    .item_margin.horizontal = 8,
    .extend_to_hidden_scrollbar = 1,
    .on_click = button_decision,
    .draw_item = draw_decision,
    .handle_tooltip = get_decision_tooltip
};

static struct {
    void (*callback)(int);
} data;

static void init(void (*callback)(int))
{
    data.callback = callback;
    scenario_decision_fill_from_actions();
    grid_box_init(&decision_buttons, scenario_decision_count() - 1); // subtract 1 since index 0 is reserved
}

static void close(void)
{
    window_go_back();
}

static void draw_background(void)
{
    window_editor_map_draw_all();
}

static void draw_decision(const grid_box_item *item)
{
    scenario_decision_t *decision = scenario_decision_get(item->index + 1);

    large_label_draw(item->x, item->y, item->width / BLOCK_SIZE, item->is_focused);
    if (item->is_focused) {
        button_border_draw(item->x, item->y, (item->width / BLOCK_SIZE) * 16, item->height, 1);
    }

    const uint8_t *text = 0;
    if (!decision || !(text = scenario_text_get_text(decision->text_ids[0]))) {
        text = translation_for(TR_SELECT_DECISION_NOT_FOUND);
    }

    text_draw_ellipsized(text, item->x + 16, item->y + 8, item->width - 2 * 16, FONT_NORMAL_PLAIN, COLOR_BLACK);
}

static void draw_foreground(void)
{
    graphics_in_dialog();

    outer_panel_draw(16, 16, 42, 33);

    grid_box_request_refresh(&decision_buttons);
    grid_box_draw(&decision_buttons);

    lang_text_draw_centered(13, 3, 48, BLOCK_SIZE * 32, 38 * BLOCK_SIZE, FONT_NORMAL_BLACK);

    graphics_reset_dialog();
}

static void handle_input(const mouse *m, const hotkeys *h)
{
    const mouse *m_dialog = mouse_in_dialog(m);

    grid_box_handle_input(&decision_buttons, m_dialog, 1);

    if (input_go_back_requested(m, h)) {
        close();
    }
}

static void button_decision(const grid_box_item *item)
{
    scenario_decision_t *decision = scenario_decision_get(item->index + 1);
    if (!decision || !scenario_text_get_text(decision->text_ids[0])) {
        return;
    }
    data.callback(decision->text_ids[0]); // the parameter holds the text index of the stem since it's singular and not reassigned contrary to the decision id (which is reassigned)
    close();
}

static void get_decision_tooltip(const grid_box_item *item, tooltip_context *c)
{
    scenario_decision_t *decision = scenario_decision_get(item->index + 1);
    if (!decision) {
        return;
    }

    const uint8_t *text = scenario_text_get_text(decision->text_ids[0]);
    if (!text) {
        return;
    }
    if (text_get_width(text, FONT_NORMAL_PLAIN) > 36 * BLOCK_SIZE) {
        c->precomposed_text = text;
    }
}

static void get_tooltip(tooltip_context *c)
{
    grid_box_handle_tooltip(&decision_buttons, c);
}

void window_editor_select_decision_show(void (*callback)(int))
{
    init(callback);
    window_type window = {
        WINDOW_EDITOR_SELECT_DECISION,
        draw_background,
        draw_foreground,
        handle_input,
        get_tooltip
    };
    window_show(&window);
}
