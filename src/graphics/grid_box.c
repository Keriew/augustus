#include "grid_box.h"

#include "core/config.h"
#include "graphics/button.h"
#include "graphics/font.h"
#include "graphics/panel.h"
#include "graphics/scrollbar.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/scroll.h"

#define NO_POSITION ((unsigned int) -1)


static unsigned int calculate_scrollable_items(const grid_box_type *grid_box)
{
    if (grid_box->num_columns == 1) {
        return grid_box->total_items;
    }
    return (grid_box->total_items + grid_box->num_columns - 1) / grid_box->num_columns;
}

void grid_box_init(grid_box_type *grid_box, unsigned int total_items)
{
    grid_box->offset_scrollbar_x = 0;
    grid_box->offset_scrollbar_y = 0;
    grid_box->total_items = total_items;
    if (grid_box->num_columns == 0) {
        grid_box->num_columns = 1;
    }
    grid_box->focused_item.is_focused = 0;
    grid_box->focused_item.index = NO_POSITION;
    scrollbar_init(&grid_box->scrollbar, 0, calculate_scrollable_items(grid_box));
}
void grid_box_set_offset_scrollbar(grid_box_type *grid_box, int offset_scrollbar_x, int offset_scrollbar_y)
{
    grid_box->offset_scrollbar_x = offset_scrollbar_x;
    grid_box->offset_scrollbar_y = offset_scrollbar_y;
}

void grid_box_update_total_items(grid_box_type *grid_box, unsigned int total_items)
{
    grid_box->total_items = total_items;
    grid_box->focused_item.is_focused = 0;
    grid_box->focused_item.index = NO_POSITION;
    scrollbar_update_total_elements(&grid_box->scrollbar, calculate_scrollable_items(grid_box));
    grid_box_request_refresh(grid_box);
}

unsigned int grid_box_get_total_items(const grid_box_type *grid_box)
{
    return grid_box->total_items;
}

void grid_box_show_index(grid_box_type *grid_box, unsigned int index)
{
    if (index >= grid_box->total_items) {
        return;
    }
    scrollbar_type *scrollbar = &grid_box->scrollbar;
    if (index >= grid_box->total_items) {
        scrollbar_reset(scrollbar, calculate_scrollable_items(grid_box) - scrollbar->elements_in_view + 1);
    } else {
        scrollbar_reset(scrollbar, index / grid_box->num_columns);
    }
}

unsigned int grid_box_get_scroll_position(const grid_box_type *grid_box)
{
    return grid_box->scrollbar.scroll_position;
}

void grid_box_request_refresh(grid_box_type *grid_box)
{
    grid_box->refresh_requested = 1;
}

int grid_box_has_scrollbar(const grid_box_type *grid_box)
{
    return grid_box->width > 2 * BLOCK_SIZE && (!grid_box->extend_to_hidden_scrollbar ||
    calculate_scrollable_items(grid_box) > grid_box->scrollbar.elements_in_view);
}

static void draw_scrollbar(grid_box_type *grid_box)
{
    int legacy = config_get(CONFIG_UI_SCROLL_LEGACY_SCROLLBAR);
    int arrow_height = legacy ? LEGACY_SCROLL_BUTTON_HEIGHT : SCROLL_BUTTON_SIDE;
    int arrow_width = legacy ? LEGACY_SCROLL_BUTTON_WIDTH : SCROLL_BUTTON_SIDE;
    scrollbar_type *scrollbar = &grid_box->scrollbar;
    scrollbar->x = grid_box->x + grid_box->width - arrow_height + grid_box->offset_scrollbar_x;
    scrollbar->y = grid_box->y + grid_box->offset_scrollbar_y;
    scrollbar->on_scroll_callback = window_request_refresh;
    scrollbar->has_y_margin = 1;
    scrollbar->dot_padding = legacy ? (grid_box->decorate_scrollbar ? 8 : 0) : 0;

    scrollbar->length = grid_box->height;
    int scrollable_height_pixels = scrollbar->length;
    if (grid_box->draw_inner_panel) {
        scrollable_height_pixels -= BLOCK_SIZE;
    }
    scrollbar->scrollable_width = grid_box->width - arrow_width;
    scrollbar->elements_in_view = scrollable_height_pixels / grid_box->item_height;

    scrollbar_update_total_elements(scrollbar, calculate_scrollable_items(grid_box));

    if (grid_box->decorate_scrollbar && grid_box->total_items > scrollbar->elements_in_view) {
        scrollbar->decorate_scrollbar = 1; // panel drawing moved to the scrollbar directly
    }
    scrollbar_draw(&grid_box->scrollbar);
}

unsigned int grid_box_get_usable_width(const grid_box_type *grid_box)
{
    int legacy = config_get(CONFIG_UI_SCROLL_LEGACY_SCROLLBAR);
    int arrow_width = legacy ? LEGACY_SCROLL_BUTTON_WIDTH : SCROLL_BUTTON_SIDE;
    return grid_box_has_scrollbar(grid_box) ? grid_box->width - arrow_width : grid_box->width;
}

void grid_box_draw(grid_box_type *grid_box)
{
    draw_scrollbar(grid_box);

    if (!grid_box->refresh_requested) {
        return;
    }
    grid_box->refresh_requested = 0;

    unsigned int width = grid_box_get_usable_width(grid_box);
    unsigned int inner_padding = 0;

    if (grid_box->draw_inner_panel) {
        inner_padding = BLOCK_SIZE;
        inner_panel_draw(grid_box->x, grid_box->y, width / BLOCK_SIZE, grid_box->height / BLOCK_SIZE);
    }
    width = (width - inner_padding) / grid_box->num_columns;

    if (!grid_box->draw_item) {
        return;
    }
    grid_box_item item = {
        .y = grid_box->y + (inner_padding + grid_box->item_margin.vertical) / 2,
        .width = width - grid_box->item_margin.horizontal,
        .height = grid_box->item_height - grid_box->item_margin.vertical,
        .is_focused = 0,
        .mouse.x = NO_POSITION,
        .mouse.y = NO_POSITION
    };

    unsigned int elements_in_view = grid_box->scrollbar.elements_in_view * grid_box->num_columns;
    unsigned int index = grid_box->scrollbar.scroll_position * grid_box->num_columns;

    for (unsigned int i = 0; i < elements_in_view; i++) {
        if (index >= grid_box->total_items) {
            break;
        }
        if (grid_box->focused_item.index == index) {
            grid_box->draw_item(&grid_box->focused_item);
        } else {
            item.x = grid_box->x + (inner_padding + grid_box->item_margin.horizontal) / 2 +
                width * (i % grid_box->num_columns);
            item.index = index;
            item.position = i;
            grid_box->draw_item(&item);
        }
        if (i % grid_box->num_columns == grid_box->num_columns - 1) {
            item.y += grid_box->item_height;
        }
        index++;
    }
}

void grid_box_set_bounds(grid_box_type *grid_box, int new_x, int new_y, unsigned int new_width, unsigned int new_height)
{
    //Compare against the existing values, if no change, do nothing
    if (new_x != grid_box->x || new_y != grid_box->y || new_width != grid_box->width || new_height != grid_box->height) {
        // Overwrite with the new dims
        grid_box->x = new_x;
        grid_box->y = new_y;
        grid_box->width = new_width;
        grid_box->height = new_height;
        scrollbar_update_total_elements(&grid_box->scrollbar, calculate_scrollable_items(grid_box));
        // Tell the grid‐box to redraw itself with the new bounds.
        grid_box_request_refresh(grid_box);
    }
}

static int set_focused_item(grid_box_type *grid_box, unsigned int position, unsigned int mouse_x, unsigned int mouse_y)
{
    unsigned int old_x = grid_box->focused_item.index != NO_POSITION ? grid_box->focused_item.mouse.x : NO_POSITION;
    unsigned int old_y = grid_box->focused_item.index != NO_POSITION ? grid_box->focused_item.mouse.y : NO_POSITION;
    unsigned int old_index = grid_box->focused_item.index;

    grid_box->focused_item.index = position + grid_box->scrollbar.scroll_position * grid_box->num_columns;
    grid_box->focused_item.mouse.x = mouse_x - grid_box->item_margin.horizontal / 2;
    grid_box->focused_item.mouse.y = mouse_y - grid_box->item_margin.vertical / 2;

    if (grid_box->focused_item.index != old_index) {
        unsigned int inner_padding = grid_box->draw_inner_panel ? BLOCK_SIZE : 0;
        unsigned int width = (grid_box_get_usable_width(grid_box) - inner_padding) / grid_box->num_columns;
        grid_box->focused_item.width = width - grid_box->item_margin.horizontal;
        grid_box->focused_item.height = grid_box->item_height - grid_box->item_margin.vertical;
        grid_box->focused_item.position = position;
        grid_box->focused_item.x = grid_box->x + (inner_padding + grid_box->item_margin.horizontal) / 2 +
            width * (position % grid_box->num_columns);
        grid_box->focused_item.y = grid_box->y + (inner_padding + grid_box->item_margin.vertical) / 2 +
            grid_box->item_height * (position / grid_box->num_columns);
        grid_box->focused_item.is_focused = 1;

        return 1;
    }

    return mouse_x != old_x || mouse_y != old_y;
}


static int determine_focus(grid_box_type *grid_box, int x, int y)
{
    unsigned int inner_padding = grid_box->draw_inner_panel ? BLOCK_SIZE / 2 : 0;
    unsigned int width = grid_box_get_usable_width(grid_box);
    unsigned int old_index = grid_box->focused_item.index;
    if (x < (int) (grid_box->x + inner_padding) || x >= (int) (grid_box->x + width - inner_padding) ||
        y < (int) (grid_box->y + inner_padding) || y >= (int) (grid_box->y + grid_box->height - inner_padding)) {
        grid_box->focused_item.index = NO_POSITION;
        grid_box->focused_item.is_focused = 0;
        return old_index != NO_POSITION;
    }
    unsigned int mouse_x = x - grid_box->x - inner_padding;
    unsigned int mouse_y = y - grid_box->y;
    // Limit mouse_y to usable height
    unsigned int max_visible_rows = grid_box->scrollbar.elements_in_view;
    unsigned int usable_height = max_visible_rows * grid_box->item_height;

    if (mouse_y > usable_height || mouse_x > width) {
        grid_box->focused_item.index = NO_POSITION;
        grid_box->focused_item.is_focused = 0;
        return old_index != NO_POSITION;
    }

    unsigned int position = mouse_y / grid_box->item_height * grid_box->num_columns;
    unsigned int item_width = (width - inner_padding * 2) / grid_box->num_columns;
    position += mouse_x / item_width;


    if (position + grid_box->scrollbar.scroll_position * grid_box->num_columns >= grid_box->total_items) {
        grid_box->focused_item.index = NO_POSITION;
        grid_box->focused_item.is_focused = 0;
        return old_index != NO_POSITION;
    }

    mouse_x %= item_width;
    mouse_y %= grid_box->item_height;

    if (mouse_x < (unsigned int) grid_box->item_margin.horizontal / 2 ||
        mouse_x >= item_width - grid_box->item_margin.horizontal + grid_box->item_margin.horizontal / 2 ||
        mouse_y < (unsigned int) grid_box->item_margin.vertical / 2 ||
        mouse_y >= grid_box->item_height - grid_box->item_margin.vertical + grid_box->item_margin.vertical / 2) {
        grid_box->focused_item.index = NO_POSITION;
        grid_box->focused_item.is_focused = 0;
        return old_index != NO_POSITION;
    }

    return set_focused_item(grid_box, position, mouse_x, mouse_y);
}

int grid_box_handle_input(grid_box_type *grid_box, const mouse *m, int in_dialog)
{
    scrollbar_type *scrollbar = &grid_box->scrollbar;

    if (scrollbar_handle_mouse(scrollbar, m, in_dialog)) {
        grid_box_request_refresh(grid_box);
        return 1;
    }
    if (determine_focus(grid_box, m->x, m->y)) {
        grid_box_request_refresh(grid_box);
    }

    if (m->right.went_up && grid_box->focused_item.index != NO_POSITION && grid_box->on_right_click) {
        grid_box->on_right_click(&grid_box->focused_item);
        return 1;
    }

    if (!m->left.went_up || grid_box->focused_item.index == NO_POSITION) {
        return 0;
    }

    if (grid_box->on_click) {
        grid_box->on_click(&grid_box->focused_item);
    }

    return 1;
}

void grid_box_handle_tooltip(const grid_box_type *grid_box, tooltip_context *c)
{
    if (!grid_box->handle_tooltip || grid_box->focused_item.index == NO_POSITION) {
        return;
    }
    grid_box->handle_tooltip(&grid_box->focused_item, c);
}
