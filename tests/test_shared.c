// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#include <stdio.h>
#include <string.h>
#include "mkgui.h"
#include "mkguiicons_names.h"

static uint32_t checks;
static uint32_t failures;
static uint32_t canvas_calls;

// [=]===^=[ check ]============================================================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		++failures;

	}
}

// [=]===^=[ draw_canvas ]======================================================================[=]
static void draw_canvas(struct mkgui_window *win, uint32_t id, uint32_t *pixels, int32_t x, int32_t y, int32_t w, int32_t h, void *userdata) {
	int32_t width, height;
	(void)id;
	mkgui_get_window_size(win, &width, &height);

	if(w > 0 && h > 0 && x >= 0 && y >= 0 && x < width && y < height) {
		pixels[(size_t)y * (size_t)width + (size_t)x] = 0xff123456;
		++*(uint32_t *)userdata;

	}
}

// [=]===^=[ stop_timer ]=======================================================================[=]
static void stop_timer(struct mkgui_window *win, uint32_t timer_id, void *userdata) {
	++*(uint32_t *)userdata;
	mkgui_window_remove_timer(win, timer_id);
	mkgui_ctx_quit(mkgui_window_get_ctx(win));

}

// [=]===^=[ shared_cell_text ]=================================================================[=]
static const char *shared_cell_text(uint32_t row, uint32_t col, void *userdata) {
	return userdata;

}

// [=]===^=[ shared_cell_style ]================================================================[=]
static void shared_cell_style(uint32_t row, uint32_t col, struct mkgui_cell_style *style, void *userdata) {
	style->text_color = 0xffaa6633u;

}

// [=]===^=[ shared_compare ]===================================================================[=]
static int32_t shared_compare(uint32_t first, uint32_t second, uint32_t col, void *userdata) {
	return (first > second) - (first < second);

}

// [=]===^=[ shared_grid_text ]==================================================================[=]
static void shared_grid_text(uint32_t row, uint32_t col, char *buffer, uint32_t size, void *userdata) {
	snprintf(buffer, size, "%u", row);

}

// [=]===^=[ test_live_api ]====================================================================[=]
static void test_live_api(struct mkgui_window *win) {
	struct mkgui_widget list = MKGUI_W(MKGUI_LISTVIEW, 7, "", "", 2, 0, 60, MKGUI_FIXED, MKGUI_LISTVIEW_MULTI_SELECT, 0);
	struct mkgui_widget tree = MKGUI_W(MKGUI_TREELIST, 8, "", "", 2, 0, 60, MKGUI_FIXED, MKGUI_TREELIST_MULTI_SELECT, 0);
	struct mkgui_widget meter = MKGUI_W(MKGUI_METER, 9, "", "", 2, 0, 20, MKGUI_FIXED, 0, 0);
	struct mkgui_widget grid = MKGUI_W(MKGUI_GRIDVIEW, 10, "", "", 2, 0, 60, MKGUI_FIXED, 0, 0);
	struct mkgui_column columns[] = { { "Command", 200, MKGUI_CELL_TEXT } };
	struct mkgui_grid_column grid_columns[] = { { "Value", 101, MKGUI_GRID_TEXT } };
	struct mkgui_ctx *ctx = mkgui_window_get_ctx(win);
	float previous_scale = mkgui_ctx_get_scale(ctx);
	char text[1024];
	const char *cells[] = { text };
	int32_t selected[] = { 2, 0, 2 };
	struct mkgui_meter_segment segments[] = { { 25, 0xffaa2211u }, { 35, 0xff2244ccu } };

	memset(text, 'x', sizeof(text) - 1);
	text[sizeof(text) - 1] = '\0';
	check(mkgui_widget_add(win, list, 0), "shared list creation");
	check(mkgui_widget_add(win, tree, 0), "shared tree creation");
	check(mkgui_widget_add(win, meter, 0), "shared meter creation");
	check(mkgui_widget_add(win, grid, 0), "shared grid creation");
	mkgui_listview_setup(win, 7, 3, 1, columns, NULL, NULL);
	mkgui_listview_set_text_callback(win, 7, shared_cell_text, text);
	mkgui_listview_set_style_callback(win, 7, shared_cell_style, NULL);
	mkgui_listview_set_col_align(win, 7, 0, MKGUI_CELL_ALIGN_RIGHT);
	check(mkgui_listview_set_multi_sel(win, 7, selected, 3, 2), "shared bulk selection");
	mkgui_treelist_setup(win, 8, 1, columns);
	mkgui_treelist_begin_update(win, 8);
	uint32_t root = mkgui_treelist_add(win, 8, 0, cells, NULL);
	uint32_t child = mkgui_treelist_add(win, 8, root, cells, NULL);

	check(root && child && strlen(mkgui_treelist_get_cell(win, 8, root, 0)) == sizeof(text) - 1, "shared long-cell ownership");
	check(mkgui_treelist_set_cell(win, 8, child, 0, "updated"), "shared cell update");
	check(mkgui_treelist_move(win, 8, child, 0, root), "shared subtree move");
	check(mkgui_treelist_set_cell_style(win, 8, root, MKGUI_CELL_ROW, (struct mkgui_cell_style){ 0xffaa6633u, 0xff18324au }), "shared row styling");
	mkgui_treelist_set_col_align(win, 8, 0, MKGUI_CELL_ALIGN_CENTER);
	mkgui_treelist_set_compare(win, 8, shared_compare, NULL);
	mkgui_treelist_set_sort(win, 8, 0, -1);
	selected[0] = (int32_t)root;
	selected[1] = (int32_t)child;
	check(mkgui_treelist_set_multi_sel(win, 8, selected, 2, (int32_t)child), "shared tree selection");
	mkgui_treelist_end_update(win, 8);
	mkgui_ctx_set_scale(ctx, 2.0f);
	mkgui_listview_set_col_width(win, 7, 0, 101);
	mkgui_gridview_setup(win, 10, 1, 1, grid_columns, shared_grid_text, NULL);
	check(mkgui_listview_get_col_width(win, 7, 0) == 101 && mkgui_gridview_get_col_width(win, 10, 0) == 101, "shared width getters use logical pixels");
	mkgui_listview_set_col_width(win, 7, 0, mkgui_listview_get_col_width(win, 7, 0));
	mkgui_gridview_set_col_width(win, 10, 0, mkgui_gridview_get_col_width(win, 10, 0));
	check(mkgui_listview_get_col_width(win, 7, 0) == 101 && mkgui_gridview_get_col_width(win, 10, 0) == 101, "shared width getter/setter round trip");
	mkgui_ctx_set_scale(ctx, 0.75f);
	check(mkgui_listview_get_col_width(win, 7, 0) == 101 && mkgui_gridview_get_col_width(win, 10, 0) == 101, "shared widths retain logical units across scale changes");
	mkgui_ctx_set_scale(ctx, previous_scale);
	mkgui_meter_setup(win, 9, 100);
	check(mkgui_meter_set_segments(win, 9, segments, 2) && mkgui_meter_get(win, 9) == 60, "shared stacked meter");
	mkgui_window_invalidate(win);
	mkgui_ctx_wait_until(mkgui_window_get_ctx(win), mkgui_now_ns());
	check(mkgui_treelist_remove(win, 8, root) && mkgui_treelist_node_count(win, 8) == 1, "shared row removal");
	check(mkgui_widget_remove(win, 7) && mkgui_widget_remove(win, 8) && mkgui_widget_remove(win, 9) && mkgui_widget_remove(win, 10), "shared live widgets release resources");

}

// [=]===^=[ main ]=============================================================================[=]
int main(void) {
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "mkgui shared consumer test", "", 0, 400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, 2, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, 3, "Save", MKICON_SAVE, 2, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_INPUT, 4, "", "", 2, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_CANVAS, 5, "", "", 2, 0, 0, 0, 0, 1),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	check(ctx != NULL, "context creation");

	if(ctx) {
		mkgui_ctx_set_scale(ctx, 1.0f);
		mkgui_ctx_set_theme(ctx, default_theme());
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(widgets[0]), NULL, 0, 0);
		check(win != NULL, "window creation");

		if(win) {
			test_live_api(win);

			char sample[] = "caf\xc3\xa9 / \xf0\x9f\x8c\x8d";
			uint32_t length;
			check(mkgui_clipboard_set(win, sample, sizeof(sample) - 1), "write UTF-8 through shared library");
			const char *clipboard = mkgui_clipboard_get(win, &length);
			check(clipboard && length == sizeof(sample) - 1 && !strcmp(clipboard, sample), "read UTF-8 through shared library");
			check(mkgui_clipboard_set(win, "", 0), "write empty clipboard text");
			clipboard = mkgui_clipboard_get(win, NULL);
			check(clipboard && !clipboard[0], "read empty text without a length pointer");

			uint32_t timer_calls = 0;
			mkgui_input_set(win, 4, "Across the library boundary");
			check(strcmp(mkgui_input_get(win, 4), "Across the library boundary") == 0, "input storage ownership");
			check(mkgui_window_get_ctx(win) == ctx, "window context identity");
			check(mkgui_icon_at_size(win, MKICON_SAVE, 18) >= 0, "shared SVG icon rasterization");
			mkgui_canvas_set_callback(win, 5, draw_canvas, &canvas_calls);
			mkgui_window_invalidate(win);
			mkgui_ctx_wait_until(ctx, mkgui_now_ns());
			uint32_t timer_id = mkgui_window_add_timer(win, 10000000, stop_timer, &timer_calls);
			check(timer_id != 0, "timer creation");

			if(timer_id) {
				mkgui_ctx_run(ctx, NULL, NULL);
				check(timer_calls == 1, "timer callback into consumer");
				check(canvas_calls > 0, "canvas callback into consumer");

			}

			mkgui_ctx_set_scale(ctx, 2.13f);
			check(mkgui_ctx_get_scale(ctx) == 2.13f, "scale update");
			check(mkgui_icon_at_size(win, MKICON_SAVE, 18) >= 0, "SVG rerasterization after scaling");
			mkgui_ctx_set_theme(ctx, light_theme());
			check(mkgui_icon_at_size(win, MKICON_SAVE, 18) >= 0, "SVG rerasterization after theme change");
			struct mkgui_widget added = MKGUI_W(MKGUI_LABEL, 6, "Dynamic", "", 2, 0, 0, 0, 0, 0);
			check(mkgui_widget_add(win, added, 4) != 0, "dynamic widget insertion");
			check(mkgui_widget_remove(win, 6) != 0, "dynamic widget removal");
			mkgui_window_hide(win);
			check(!mkgui_window_is_visible(win), "hide window");
			mkgui_window_show(win);
			check(mkgui_window_is_visible(win), "show window");
			mkgui_window_destroy(win);

		}

		mkgui_ctx_destroy(ctx);

	}

	printf("Shared consumer: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;

}
