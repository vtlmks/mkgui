// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#define _POSIX_C_SOURCE 200809L
#include "../mkgui_editor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t (*poll_step)(struct mkgui_window *, struct mkgui_event *);

// [=]===^=[ placement_poll ]======================================[=]
static uint32_t placement_poll(struct mkgui_window *win, struct mkgui_event *event) {
	return poll_step(win, event);

}

// [=]===^=[ placement_wait ]======================================[=]
static void placement_wait(struct mkgui_ctx *ctx) {
	mkgui_ctx_wait_until(ctx, mkgui_now_ns());

}

#define mkgui_window_poll placement_poll
#define mkgui_ctx_wait placement_wait
#define main editor_main
#include "../editor.c"
#undef main
#undef mkgui_ctx_wait
#undef mkgui_window_poll

static struct mkgui_window *editor_window;
static uint32_t phase;
static uint32_t checks;
static uint32_t failures;
static uint32_t test_polls;

// [=]===^=[ check ]===============================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		++failures;

	}
}

// [=]===^=[ drive_editor ]========================================[=]
static uint32_t drive_editor(struct mkgui_window *win, struct mkgui_event *event) {
	memset(event, 0, sizeof(*event));

	if(editor_window && win != editor_window) {
		if(test_polls++ == 0) {
			mkgui_window_hide(win);
			return 0;

		}

		check(win->widget_count == ed.widget_count, "Test retains every project widget");

		for(uint32_t i = 1; i < ed.widget_count; ++i) {
			check(win->rects[i].x == ed_rects[i].x - ed_win_x && win->rects[i].y == ed_rects[i].y - ed_win_y && win->rects[i].w == ed_rects[i].w && win->rects[i].h == ed_rects[i].h, "Test and canvas rectangles match with a forward parent reference");

		}

		uint32_t mismatches = 0;

		for(int32_t y = 20; y < 460; ++y) {
			for(int32_t x = 20; x < 180; ++x) {
				if(win->pixels[y * win->win_w + x] != editor_window->pixels[(y + ed_win_y) * editor_window->win_w + x + ed_win_x]) {
					++mismatches;

				}
			}
		}

		check(mismatches == 0, "overlapping buttons keep identical text in canvas and Test");
		event->type = MKGUI_EVENT_CLOSE;
		return 1;

	}

	editor_window = win;
	win->press_id = 0;
	win->press_mod = 0;

	switch(phase++) {
		case 0: {
			mkgui_window_hide(win);
			mkgui_ctx_set_scale(mkgui_window_get_ctx(win), 1.0f);
			ed_clear_undo();
			memset(&ed, 0, sizeof(ed));
			ed.canvas_w = 640;
			ed.canvas_h = 480;
			ed.grid_size = 8;
			ed.next_id = 1;
			ed.selected = -1;
			ed_add_widget(MKGUI_WINDOW, 0, 0);
			ed_add_widget(MKGUI_VBOX, 0, 0);
			ed_add_widget(MKGUI_BUTTON, 0, 0);
			ed.widgets[2].parent_id = 4;
			ed.widgets[2].w = 0;
			ed.widgets[2].h = 0;
			ed_add_widget(MKGUI_HBOX, 0, 0);
			ed.widgets[3].parent_id = 2;
			ed.selected = 3;
			ed.placement_type = MKGUI_BUTTON;
			ed_sync_tree(win);
			ed_sync_props(win);

		} break;

		case 1: {
			win->press_id = ED_CANVAS_LBL;
			win->mouse_x = ed_win_x + ed.canvas_w + 8;
			win->mouse_y = ed_win_y + ed.canvas_h / 2;

		} break;

		case 2: {
			check(ed.widget_count == 4 && ed.selected == 3, "workspace click creates no widget and preserves selection");
			check(strstr(mkgui_statusbar_get(win, ED_STATUSBAR, 0), "inside the designed window") != NULL, "workspace click explains where placement is allowed");

		} break;

		case 3: {
			win->press_id = ED_CANVAS_LBL;
			win->press_mod = MKGUI_MOD_CONTROL;
			win->mouse_x = ed_win_x + ed.canvas_w + 8;
			win->mouse_y = ed_win_y + ed.canvas_h / 2;

		} break;

		case 4: {
			check(ed.widget_count == 5 && ed.widgets[4].parent_id == 4 && ed.selected == 3, "Ctrl placement retains the selected container outside the designed window");
			check(ed_rects[4].w > 0 && ed_rects[4].h > 0, "added control is laid out immediately before saving");
			check(strstr(mkgui_statusbar_get(win, ED_STATUSBAR, 0), "Added ID_BUTTON_5 to ID_HBOX_4") != NULL, "placement identifies the new widget and its parent");

		} break;

		case 5: {
			win->press_id = ED_CANVAS_LBL;
			win->mouse_x = ed_rects[3].x + ed_rects[3].w / 2;
			win->mouse_y = ed_rects[3].y + ed_rects[3].h / 2;

		} break;

		case 6: {
			check(ed.widget_count == 6 && ed.widgets[5].parent_id == 4 && ed.selected == 5, "ordinary placement parents to the clicked container and selects the control");
			check(ed_rects[5].w > 0 && ed_rects[5].h > 0, "ordinary placement is visible before saving");
			check(strstr(mkgui_statusbar_get(win, ED_STATUSBAR, 0), "Added ID_BUTTON_6 to ID_HBOX_4") != NULL, "repeated placement updates the status bar");

		} break;

		case 7: {
			ed_add_widget(MKGUI_BUTTON, 0, 0);
			snprintf(ed.widgets[6].label, sizeof(ed.widgets[6].label), "Overlay");
			ed.selected = -1;
			ed.placement_type = 0;
			ed_sync_tree(win);
			ed_sync_props(win);

		} break;

		case 8: {
			event->type = MKGUI_EVENT_CLICK;
			event->id = ED_TB_TEST;
			return 1;

		}

		default: {
			check(test_polls >= 2, "Test renders before it closes");
			event->type = MKGUI_EVENT_CLOSE;
			return 1;

		}
	}

	return 0;

}

// [=]===^=[ main ]================================================[=]
int main(int argc, char **argv) {
	if(argc != 2) {
		return 1;

	}

#ifdef _WIN32
	check(_putenv_s("APPDATA", argv[1]) == 0, "temporary editor configuration");
#else
	check(setenv("XDG_CONFIG_HOME", argv[1], 1) == 0, "temporary editor configuration");
#endif
	poll_step = drive_editor;

	int status = editor_main();

	check(status == 0, "editor exits normally");
	printf("Editor placement: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;

}
