// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <string.h>
#include "../mkgui.h"

static char *output_path;
static uint32_t checks;
static uint32_t failures;

// [=]===^=[ save_dialog ]======================================================================[=]
static uint32_t save_dialog(struct mkgui_window *win, const struct mkgui_file_dialog_opts *opts) {
	return 1;

}

// [=]===^=[ saved_path ]=======================================================================[=]
static const char *saved_path(struct mkgui_window *win, uint32_t index) {
	return output_path;

}

#define mkgui_dialog_save save_dialog
#define mkgui_dialog_get_path saved_path
#define main editor_main
#include "../editor.c"
#undef main
#undef mkgui_dialog_save
#undef mkgui_dialog_get_path

// [=]===^=[ check ]============================================================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		++failures;

	}
}

// [=]===^=[ main ]=============================================================================[=]
int main(int argc, char **argv) {
	editor_api = mkgui_editor_api_v8();
	ed.selected = -1;
	ed.canvas_w = 640;
	ed.canvas_h = 480;
	ed.widget_count = 21;
	ed.widgets[0].type = MKGUI_WINDOW;
	ed.widgets[0].id = 1;
	ed.widgets[1].type = MKGUI_COLUMN;
	ed.widgets[1].id = 2;
	ed.widgets[1].parent_id = 1;
	ed.widgets[2].type = MKGUI_ROW;
	ed.widgets[2].id = 3;
	ed.widgets[2].parent_id = 2;

	for(uint32_t i = 3; i < 20; ++i) {
		ed.widgets[i].type = MKGUI_SPINNER;
		ed.widgets[i].id = i + 1;
		ed.widgets[i].parent_id = 3;

	}

	ed.widgets[20].type = MKGUI_BUTTON;
	ed.widgets[20].id = 21;
	ed.widgets[20].parent_id = 2;
	snprintf(ed.widgets[20].label, sizeof(ed.widgets[20].label), "Shared preview");
	snprintf(ed.widgets[20].icon, sizeof(ed.widgets[20].icon), "%s", MKICON_SAVE);

	for(uint32_t i = 0; i < ed.widget_count; ++i) {
		snprintf(ed.widgets[i].id_name, sizeof(ed.widgets[i].id_name), "ID_WIDGET_%u", i + 1);

	}

	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, ED_WINDOW, "mkgui shared editor test", "", 0, 1200, 800, 0, 0, 0),
		MKGUI_W(MKGUI_CANVAS, ED_CANVAS_LBL, "", "", ED_WINDOW, 0, 0, 0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	check(ctx != NULL, "context creation");

	if(ctx) {
		mkgui_ctx_set_scale(ctx, 1.0f);
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(widgets[0]), NULL, 0, 0);
		check(win != NULL, "window creation");

		if(win) {
			uint32_t pixel = 0xff123456;
			uint32_t added = 0;
			char name[64];

			for(uint32_t i = 0; i < 1000; ++i) {
				snprintf(name, sizeof(name), "editor-custom-%u", i);

				if(mkgui_icon_add(name, &pixel, 1, 1) >= 0) {
					++added;

				}
			}

			check(added == 1000, "private bridge icon cache growth");
			mkgui_canvas_set_callback(win, ED_CANVAS_LBL, ed_render_canvas, NULL);
			mkgui_window_invalidate(win);
			mkgui_ctx_wait_until(ctx, mkgui_now_ns());
			check(ed.canvas_w > 640, "shared layout did not grow the editor canvas");
			check(ed_scratch.test_widgets[20].font_id == 0, "named preview button inherits the default font");
			check(win->widgets[0].type == MKGUI_WINDOW && win->widgets[0].id == ED_WINDOW, "preview did not restore the runtime widget");
			check(ed_rects[20].w > 0 && ed_rects[20].h > 0, "preview button was not laid out");

			for(uint32_t i = 3; i < 20; ++i) {
				check(ed_rects[i].w > 0 && ed_rects[i].x >= ed_rects[2].x && ed_rects[i].x + ed_rects[i].w <= ed_rects[2].x + ed_rects[2].w, "spinner escapes shared preview layout");

			}

			if(argc > 1) {
				output_path = argv[1];
				ed_generate_code(win);
				FILE *file = fopen(output_path, "r");
				check(file != NULL, "editor did not generate C source");

				if(file) {
					fclose(file);

				}
			}

			struct mkgui_widget events = { .type = MKGUI_LISTVIEW, .id = ED_EVT_LIST, .parent_id = ED_WINDOW, .style = MKGUI_LISTVIEW_MULTI_SELECT };
			struct mkgui_column column = { .label = "Event", .width = 120 };
			check(mkgui_widget_add(win, events, 0), "add event list");
			mkgui_listview_setup(win, ED_EVT_LIST, 0, 1, &column, ed_event_row_cb, NULL);
			ed.selected = 20;
			ed.widgets[20].event_mask = (1ULL << MKGUI_EVENT_CLICK) | (1ULL << MKGUI_EVENT_FOCUS);
			ed_sync_events(win);
			int32_t *selected;
			check(mkgui_listview_get_multi_sel(win, ED_EVT_LIST, &selected) == 2 && selected[0] == 0 && selected[1] == 2, "restore button events");
			check(mkgui_listview_get_selected(win, ED_EVT_LIST) == -1, "event restoration keeps the list unfocused");
			ed.widgets[20].event_mask = 0;
			ed_sync_events(win);
			check(!mkgui_listview_get_multi_sel(win, ED_EVT_LIST, NULL), "clear event selections");

			ed.selected = -1;
			ed.widget_count = 3;
			ed.canvas_w = 480;
			ed.canvas_h = 320;
			ed.widgets[2] = (struct ed_widget){ .type = MKGUI_SCROLLBAR, .id = 3, .parent_id = 2, .flags = MKGUI_FIXED, .h = 200 };
			struct mkgui_scrollbar_data *scrollbars = win->scrollbars;
			struct mkgui_meter_data *meters = win->meters;
			struct mkgui_progress_data *progress = win->progress;
			uint32_t count = win->scrollbar_count;
			uint32_t aux = win->aux_index[0];

			for(uint32_t dark = 0; dark < 2; ++dark) {
				struct mkgui_theme theme = dark ? default_theme() : light_theme();
				theme.scrollbar_thumb = 0xff804be1;
				mkgui_ctx_set_theme(ctx, theme);

				for(uint32_t vertical = 0; vertical < 2; ++vertical) {
					ed.widgets[2].flags = MKGUI_FIXED | (vertical ? MKGUI_VERTICAL : 0);
					ed.widgets[2].type = MKGUI_SCROLLBAR;
					ed_render_canvas(win, ED_CANVAS_LBL, win->pixels, 0, 0, win->win_w, win->win_h, NULL);
					struct mkgui_rect rect = ed_rects[2];
					int32_t x = rect.x + (vertical ? 2 : 0);
					int32_t y = rect.y + (vertical ? 0 : 2);
					check(win->pixels[y * win->win_w + x] == theme.scrollbar_thumb, "square scrollbar preview honors orientation and theme");
					ed.widgets[2].type = MKGUI_METER;
					ed_render_canvas(win, ED_CANVAS_LBL, win->pixels, 0, 0, win->win_w, win->win_h, NULL);
					rect = ed_rects[2];
					x = rect.x + rect.w / 4;
					y = rect.y + rect.h / 4;
					uint32_t top = win->pixels[y * win->win_w + x];
					uint32_t bottom = win->pixels[(y + rect.h / 2) * win->win_w + x];
					check((top != bottom) == vertical, "meter preview fills vertically only with MKGUI_VERTICAL");

				}

				ed.widgets[2].type = MKGUI_PROGRESS;
				ed_render_canvas(win, ED_CANVAS_LBL, win->pixels, 0, 0, win->win_w, win->win_h, NULL);
				check(win->scrollbars == scrollbars && win->scrollbar_count == count && win->meters == meters && win->progress == progress && win->aux_index[0] == aux, "preview restores runtime widget data");

			}

			mkgui_window_destroy(win);

		}

		mkgui_ctx_destroy(ctx);

	}

	printf("Shared editor: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;

}
