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
static uint32_t test_runs;
static char *temporary_directory;
static char *legacy_project;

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
			++test_runs;
			return 0;

		}

		check(win->widget_count == ed.widget_count, "Test retains every project widget");

		for(uint32_t i = 1; i < ed.widget_count; ++i) {
			check(win->rects[i].x == ed_rects[i].x - ed_win_x && win->rects[i].y == ed_rects[i].y - ed_win_y && win->rects[i].w == ed_rects[i].w && win->rects[i].h == ed_rects[i].h, "Test and canvas rectangles match");

		}

		uint32_t mismatches = 0;
		uint32_t gpu_pixels = phase == 9 && win->gpu && editor_api->gpu_readback;

		if(gpu_pixels) {
			editor_api->gpu_readback(win->gpu, win->pixels);

		}

		for(int32_t y = 20; phase == 9 && y < 460; ++y) {
			for(int32_t x = 20; x < 180; ++x) {
				uint32_t actual = win->pixels[y * win->win_w + x];
				uint32_t expected = editor_window->pixels[(y + ed_win_y) * editor_window->win_w + x + ed_win_x];
				uint32_t different = actual != expected;

				if(gpu_pixels) {
					different = 0;

					for(uint32_t shift = 0; shift < 24; shift += 8) {
						int32_t delta = (int32_t)((actual >> shift) & 255) - (int32_t)((expected >> shift) & 255);

						if(delta < -2 || delta > 2) {
							different = 1;

						}
					}
				}

				if(different) {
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
			ed_add_widget(MKGUI_COLUMN, 0, 0);
			ed_add_widget(MKGUI_BUTTON, 0, 0);
			ed.widgets[2].parent_id = 4;
			ed.widgets[2].w = 0;
			ed.widgets[2].h = 0;
			ed_add_widget(MKGUI_ROW, 0, 0);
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
			check(strstr(mkgui_statusbar_get(win, ED_STATUSBAR, 0), "Added ID_BUTTON_5 to ID_ROW_4") != NULL, "placement identifies the new widget and its parent");

		} break;

		case 5: {
			win->press_id = ED_CANVAS_LBL;
			win->mouse_x = ed_rects[3].x + ed_rects[3].w / 2;
			win->mouse_y = ed_rects[3].y + ed_rects[3].h / 2;

		} break;

		case 6: {
			check(ed.widget_count == 6 && ed.widgets[5].parent_id == 4 && ed.selected == 5, "ordinary placement parents to the clicked container and selects the control");
			check(ed_rects[5].w > 0 && ed_rects[5].h > 0, "ordinary placement is visible before saving");
			check(strstr(mkgui_statusbar_get(win, ED_STATUSBAR, 0), "Added ID_BUTTON_6 to ID_ROW_4") != NULL, "repeated placement updates the status bar");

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

		case 9: {
			ed_clear_undo();
			memset(&ed, 0, sizeof(ed));
			ed.canvas_w = 640;
			ed.canvas_h = 480;
			ed.grid_size = 8;
			ed.next_id = 1;
			ed.selected = -1;
			uint32_t types[] = {MKGUI_WINDOW, MKGUI_COLUMN, MKGUI_BUTTON, MKGUI_BUTTON, MKGUI_SPLIT_LR, MKGUI_SPLIT_TB};

			for(uint32_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
				ed_add_widget(types[i], 0, 0);
				ed.widgets[i].parent_id = i > 1 ? 2 : i;
				ed.widgets[i].w = 0;
				ed.widgets[i].h = 0;

			}

			ed.placement_type = MKGUI_BUTTON;
			ed_sync_tree(win);
			ed_sync_props(win);

		} break;

		case 10:
		case 12:
		case 14:
		case 16: {
			uint32_t current = phase - 1;
			int32_t split = ed_find_widget(current < 14 ? 5 : 6);
			struct mkgui_rect rect = ed_rects[split];

			win->press_id = ED_CANVAS_LBL;
			win->mouse_x = rect.x + rect.w * (current == 12 ? 3 : 1) / 4;
			win->mouse_y = rect.y + rect.h * (current == 16 ? 3 : 1) / 4;

		} break;

		case 11:
		case 13:
		case 15:
		case 17: {
			uint32_t current = phase - 1;
			uint32_t id = 7 + (current - 11) / 2;
			uint32_t regions[] = {MKGUI_REGION_LEFT, MKGUI_REGION_RIGHT, MKGUI_REGION_TOP, MKGUI_REGION_BOTTOM};
			int32_t child = ed_find_widget(id);

			check(child >= 0, "split placement creates a widget");

			if(child >= 0) {
				check(ed.widgets[child].parent_id == (current < 15 ? 5u : 6u), "split placement retains the clicked split as parent");
				check((ed.widgets[child].flags & regions[id - 7]) != 0, "split placement assigns the clicked pane");
				check(ed_rects[child].w > 0 && ed_rects[child].h > 0, "split child is visible immediately");

			}

		} break;

		case 18: {
			ed.selected = ed_find_widget(5);
			win->press_id = ED_CANVAS_LBL;
			win->press_mod = MKGUI_MOD_CONTROL;
			win->mouse_x = ed_win_x - 8;
			win->mouse_y = ed_win_y - 8;

		} break;

		case 19: {
			int32_t child = ed_find_widget(11);

			check(child >= 0 && ed.widgets[child].parent_id == 5 && (ed.widgets[child].flags & MKGUI_REGION_LEFT), "Ctrl placement targets a selected split outside the canvas");
			check(ed.selected == ed_find_widget(5), "Ctrl placement keeps the split selected");
			ed.selected = -1;
			ed.placement_type = 0;

		} break;

		case 20: {
			test_polls = 0;
			event->type = MKGUI_EVENT_CLICK;
			event->id = ED_TB_TEST;
			return 1;

		}

		case 21: {
			char path[MKGUI_PATH_MAX];
			snprintf(path, sizeof(path), "%s/legacy-split.mkgui", temporary_directory);
			FILE *file = fopen(path, "w");

			check(file != NULL, "legacy split fixture opens");

			if(file) {
				uint32_t types[] = {MKGUI_WINDOW, MKGUI_COLUMN, MKGUI_BUTTON, MKGUI_BUTTON, MKGUI_SPLIT_LR, MKGUI_SPLIT_TB, MKGUI_BUTTON, MKGUI_BUTTON, MKGUI_BUTTON};
				uint32_t parents[] = {0, 1, 2, 2, 2, 5, 6, 6, 5};

				fprintf(file, "[mkgui 1]\ncanvas 640 480\ngrid 8\nnext_id 10\n");

				for(uint32_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
					fprintf(file, "\n[widget %u]\ntype %u\nid %u\nparent %u\npos %u %u\nsize 0 0\nflags 0x00000000\n", i, types[i], i + 1, parents[i], i == 8 ? 500 : 100, i == 7 ? 450 : 100);

				}

				check(fclose(file) == 0, "legacy split fixture closes");
				ed_load_file(win, legacy_project ? legacy_project : path);
				check(ed.widget_count == (legacy_project ? 10u : 9u), "legacy split project loads");
				ed.selected = -1;

			}

		} break;

		case 22: {
			for(uint32_t i = 0; i < ed.widget_count; ++i) {
				int32_t parent = ed_find_widget(ed.widgets[i].parent_id);

				if(parent >= 0 && (ed.widgets[parent].type == MKGUI_SPLIT_LR || ed.widgets[parent].type == MKGUI_SPLIT_TB)) {
					uint32_t region = ed.widgets[parent].type == MKGUI_SPLIT_LR ? (ed.widgets[i].x < 320 ? MKGUI_REGION_LEFT : MKGUI_REGION_RIGHT) : (ed.widgets[i].y < 300 ? MKGUI_REGION_TOP : MKGUI_REGION_BOTTOM);

					check((ed.widgets[i].flags & region) != 0, "legacy split child recovers its pane from its saved position");
					check(ed_rects[i].w > 0 && ed_rects[i].h > 0, "legacy split child is visible after loading");

				}
			}

			test_polls = 0;
			event->type = MKGUI_EVENT_CLICK;
			event->id = ED_TB_TEST;
			return 1;

		}

		default: {
			check(test_runs == 3 && test_polls >= 2, "all three projects render in Test before it closes");
			event->type = MKGUI_EVENT_CLOSE;
			return 1;

		}
	}

	return 0;

}

// [=]===^=[ main ]================================================[=]
int main(int argc, char **argv) {
	if(argc != 2 && argc != 3) {
		return 1;

	}

	temporary_directory = argv[1];
	legacy_project = argc == 3 ? argv[2] : NULL;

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
