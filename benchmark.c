// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#include "mkgui.c"
#include <errno.h>

enum bench_mode {
	BENCH_LAYOUT,
	BENCH_RENDER,
	BENCH_DIRTY,
	BENCH_PARTIAL,
	BENCH_FRAME,
	BENCH_PRESENT,
	BENCH_KEY,
	BENCH_EDIT,
	BENCH_SCROLL,
	BENCH_EXPAND,
	BENCH_RESIZE,
	BENCH_POPUP,
	BENCH_HIT,
};

enum bench_workload {
	BENCH_FILL,
	BENCH_BUTTONS,
	BENCH_TEXT,
	BENCH_MIXED,
};

struct bench_state {
	struct mkgui_window *win;
	uint32_t mode;
	uint32_t target_idx;
	double acquire_us;
	double layout_us;
	double render_us;
	double blit_us;
	uint32_t items;
	uint32_t step;
	uint64_t damage_pixels;
	uint64_t callbacks;
	uint64_t handled;
	int32_t width;
	int32_t height;
};

#include "benchmark_widgets.c"

// [=]===^=[ bench_parse_u32 ]====================================[=]
static uint32_t bench_parse_u32(char *text, uint32_t min_value, uint32_t max_value, uint32_t *out) {
	char *end = NULL;

	errno = 0;
	unsigned long value = strtoul(text, &end, 10);

	if(errno != 0 || end == text || *end != '\0' || value < min_value || value > max_value) {
		return 0;

	}

	*out = (uint32_t)value;
	return 1;

}

// [=]===^=[ bench_widgets_create ]===============================[=]
static struct mkgui_widget *bench_widgets_create(uint32_t workload, uint32_t item_count, uint32_t width, uint32_t height, uint32_t *widget_count, uint32_t *target_idx) {
	uint32_t row_count = workload == BENCH_FILL ? 0 : (item_count + 7) / 8;
	size_t total = 1 + (workload == BENCH_FILL ? 0 : 1 + (size_t)row_count + item_count);

	if(total > MKGUI_VM_MAX_WIDGETS) {
		return NULL;

	}

	struct mkgui_widget *widgets = (struct mkgui_widget *)calloc(total, sizeof(struct mkgui_widget));

	if(!widgets) {
		return NULL;

	}

	widgets[0].type = MKGUI_WINDOW;
	widgets[0].id = 1;
	widgets[0].w = (int32_t)width;
	widgets[0].h = (int32_t)height;
	memcpy(widgets[0].label, "mkgui benchmark", 16);
	uint32_t idx = 1;

	if(workload != BENCH_FILL) {
		widgets[idx].type = MKGUI_VBOX;
		widgets[idx].id = idx + 1;
		widgets[idx].parent_id = 1;
		++idx;
		uint32_t item = 0;

		for(uint32_t row = 0; row < row_count; ++row) {
			uint32_t row_id = idx + 1;
			widgets[idx].type = MKGUI_HBOX;
			widgets[idx].id = row_id;
			widgets[idx].parent_id = 2;
			++idx;

			for(uint32_t col = 0; col < 8 && item < item_count; ++col) {
				struct mkgui_widget *widget = &widgets[idx];
				widget->id = idx + 1;
				widget->parent_id = row_id;

				if(workload == BENCH_BUTTONS) {
					widget->type = MKGUI_BUTTON;

				} else if(workload == BENCH_TEXT) {
					widget->type = MKGUI_LABEL;

				} else {
					switch(item % 6) {
						case 0: {
							widget->type = MKGUI_BUTTON;

						} break;

						case 1: {
							widget->type = MKGUI_LABEL;

						} break;

						case 2: {
							widget->type = MKGUI_CHECKBOX;

						} break;

						case 3: {
							widget->type = MKGUI_PROGRESS;

						} break;

						case 4: {
							widget->type = MKGUI_INPUT;

						} break;

						case 5: {
							widget->type = MKGUI_SLIDER;

						} break;
					}
				}

				snprintf(widget->label, sizeof(widget->label), "item %u", item);

				if(item == 0) {
					*target_idx = idx;

				}

				++idx;
				++item;

			}
		}
	}

	*widget_count = idx;
	return widgets;

}

// [=]===^=[ bench_run_iteration ]================================[=]
static void bench_run_iteration(struct bench_state *state) {
	struct mkgui_window *win = state->win;

	if(state->mode >= BENCH_KEY) {
		bench_interact(state);
		return;

	}

	if(win->widgets[state->target_idx].type == MKGUI_SPINNER) {
		win->anim_time = (double)(state->step++ % 3600) / (3600.0 * MKGUI_SPINNER_SPEED);

	}

	switch(state->mode) {
		case BENCH_LAYOUT: {
			layout_widgets(win);

		} break;

		case BENCH_RENDER: {
			state->damage_pixels += (uint64_t)(uint32_t)win->win_w * (uint32_t)win->win_h;
			win->dirty_full = 1;
			render_widgets(win);
			flush_text(win);
			win->dirty_full = 0;

		} break;

		case BENCH_DIRTY:
		case BENCH_PARTIAL: {
			win->dirty = 0;
			win->dirty_full = 0;
			win->dirty_count = 0;

			if(state->mode == BENCH_PARTIAL) {
				struct mkgui_rect *rect = &win->rects[state->target_idx];
				int32_t w = rect->w / 2 < 64 ? rect->w / 2 : 64;
				int32_t h = rect->h / 2 < 16 ? rect->h / 2 : 16;

				dirty_add(win, rect->x + rect->w / 4, rect->y + rect->h / 4, w > 0 ? w : 1, h > 0 ? h : 1);

			} else {
				dirty_widget(win, state->target_idx);

			}

			for(uint32_t i = 0; i < win->dirty_count; ++i) {
				state->damage_pixels += (uint64_t)(uint32_t)win->dirty_rects[i].w * (uint32_t)win->dirty_rects[i].h;

			}

			render_widgets(win);
			flush_text(win);
			win->dirty = 0;
			win->dirty_count = 0;

		} break;

		case BENCH_FRAME: {
			state->damage_pixels += (uint64_t)(uint32_t)win->win_w * (uint32_t)win->win_h;
			dirty_all(win);
			mkgui_flush(win);
			state->acquire_us += win->perf_acquire_us;
			state->layout_us += win->perf_layout_us;
			state->render_us += win->perf_render_us;
			state->blit_us += win->perf_blit_us;

		} break;

		case BENCH_PRESENT: {
			mkwin_present(win->mkwin);

		} break;
	}
}

// [=]===^=[ main ]================================================[=]
int main(int argc, char **argv) {
	if(argc == 2 && strcmp(argv[1], "--list") == 0) {
		for(uint32_t i = 0; i < sizeof(bench_cases) / sizeof(bench_cases[0]); ++i) {
			printf("%s type=%u data=%u variant=%u\n", bench_cases[i].name, bench_cases[i].type, bench_cases[i].data, bench_cases[i].variant);

		}

		return 0;

	}

	if(argc != 7) {
		fprintf(stderr, "usage: %s <layout|render|dirty|partial|frame|present|key|edit|scroll|expand|resize|popup|hit> <workload> <items> <width> <height> <iterations>\n", argv[0]);
		return 1;

	}

	uint32_t mode;

	if(strcmp(argv[1], "layout") == 0) {
		mode = BENCH_LAYOUT;

	} else if(strcmp(argv[1], "render") == 0) {
		mode = BENCH_RENDER;

	} else if(strcmp(argv[1], "dirty") == 0) {
		mode = BENCH_DIRTY;

	} else if(strcmp(argv[1], "partial") == 0) {
		mode = BENCH_PARTIAL;

	} else if(strcmp(argv[1], "frame") == 0) {
		mode = BENCH_FRAME;

	} else if(strcmp(argv[1], "present") == 0) {
		mode = BENCH_PRESENT;

	} else if(strcmp(argv[1], "key") == 0) {
		mode = BENCH_KEY;

	} else if(strcmp(argv[1], "edit") == 0) {
		mode = BENCH_EDIT;

	} else if(strcmp(argv[1], "scroll") == 0) {
		mode = BENCH_SCROLL;

	} else if(strcmp(argv[1], "expand") == 0) {
		mode = BENCH_EXPAND;

	} else if(strcmp(argv[1], "resize") == 0) {
		mode = BENCH_RESIZE;

	} else if(strcmp(argv[1], "popup") == 0) {
		mode = BENCH_POPUP;

	} else if(strcmp(argv[1], "hit") == 0) {
		mode = BENCH_HIT;

	} else {
		fprintf(stderr, "invalid mode: %s\n", argv[1]);
		return 1;

	}

	uint32_t workload = UINT32_MAX;
	struct bench_case *fixture = NULL;

	if(strcmp(argv[2], "fill") == 0) {
		workload = BENCH_FILL;

	} else if(strcmp(argv[2], "buttons") == 0) {
		workload = BENCH_BUTTONS;

	} else if(strcmp(argv[2], "text") == 0) {
		workload = BENCH_TEXT;

	} else if(strcmp(argv[2], "mixed") == 0) {
		workload = BENCH_MIXED;

	} else {
		for(uint32_t i = 0; i < sizeof(bench_cases) / sizeof(bench_cases[0]); ++i) {
			if(strcmp(argv[2], bench_cases[i].name) == 0) {
				fixture = &bench_cases[i];
				workload = BENCH_MIXED + 1;
				break;

			}
		}
	}

	if(workload == UINT32_MAX) {
		fprintf(stderr, "invalid workload: %s; use --list\n", argv[2]);
		return 1;

	}

	uint32_t item_count;
	uint32_t width;
	uint32_t height;
	uint32_t iterations;

	if(!bench_parse_u32(argv[3], 0, 1000000, &item_count) || !bench_parse_u32(argv[4], 64, 16384, &width) || !bench_parse_u32(argv[5], 64, 16384, &height) || !bench_parse_u32(argv[6], 1, UINT32_MAX, &iterations)) {
		fprintf(stderr, "invalid numeric argument\n");
		return 1;

	}

	if(workload != BENCH_FILL && item_count == 0) {
		fprintf(stderr, "non-fill workloads require at least one item\n");
		return 1;

	}

	if((fixture && !bench_case_valid(fixture, mode, item_count)) || (!fixture && mode >= BENCH_KEY)) {
		fprintf(stderr, "unsupported mode/count for workload\n");
		return 1;

	}

	char *state_name = getenv("MKGUI_BENCH_STATE");

	if(!state_name) {
		state_name = "normal";

	}

	if((strcmp(state_name, "normal") != 0 && strcmp(state_name, "disabled") != 0 && strcmp(state_name, "pressed") != 0) || (mode >= BENCH_KEY && strcmp(state_name, "normal") != 0)) {
		fprintf(stderr, "invalid state or interaction with non-normal state\n");
		return 1;

	}

	uint64_t setup_start_cpu_ns = bench_cpu_ns();
	uint32_t widget_count = 0;
	uint32_t target_idx = 0;
	uint32_t result = 1;
	struct mkgui_widget *widgets = fixture ? bench_case_widgets(fixture, item_count, width, height, &widget_count, &target_idx) : bench_widgets_create(workload, item_count, width, height, &widget_count, &target_idx);

	if(widgets) {
		struct mkgui_ctx *ctx = mkgui_ctx_create();

		if(ctx) {
			struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, widget_count, NULL, (int32_t)width, (int32_t)height);

			if(win) {
				struct bench_state state = {0};

				state.win = win;
				state.mode = mode;
				state.target_idx = target_idx;
				state.acquire_us = 0.0;
				state.layout_us = 0.0;
				state.render_us = 0.0;
				state.blit_us = 0.0;
				state.items = item_count;
				state.width = win->win_w;
				state.height = win->win_h;

				if(!fixture || bench_case_setup(&state, fixture)) {
					if(strcmp(state_name, "disabled") == 0) {
						for(uint32_t i = 0; i < win->widget_count; ++i) {
							win->widgets[i].flags |= MKGUI_DISABLED;

						}
					} else if(strcmp(state_name, "pressed") == 0) {
						win->press_id = win->widgets[target_idx].id;

					}

					dirty_all(win);
					mkgui_flush(win);
					layout_widgets(win);
					mkwin_sync(win->mkwin);

					uint64_t setup_cpu_ns = bench_cpu_ns() - setup_start_cpu_ns;
					uint32_t visible_widgets = 0;

					for(uint32_t i = 0; i < win->widget_count; ++i) {
						if(widget_visible(win, i) && win->rects[i].w > 0 && win->rects[i].h > 0 && win->rects[i].x < win->win_w && win->rects[i].y < win->win_h && win->rects[i].x + win->rects[i].w > 0 && win->rects[i].y + win->rects[i].h > 0) {
							++visible_widgets;

						}
					}

					for(uint32_t i = 0; i < 32; ++i) {
						bench_run_iteration(&state);

					}

					state.acquire_us = 0.0;
					state.layout_us = 0.0;
					state.render_us = 0.0;
					state.blit_us = 0.0;

					state.callbacks = 0;
					state.handled = 0;
					state.damage_pixels = 0;
					state.step = 0;

					if(mode == BENCH_PRESENT || mode == BENCH_FRAME || mode == BENCH_POPUP) {
						mkwin_sync(win->mkwin);

					}

					uint64_t start_cpu_ns = bench_cpu_ns();
					uint64_t start_ns = mkgui_now_ns();

					for(uint32_t i = 0; i < iterations; ++i) {
						bench_run_iteration(&state);

					}

					uint64_t drain_start_ns = mkgui_now_ns();

					if(mode == BENCH_PRESENT || mode == BENCH_FRAME || mode == BENCH_POPUP) {
						mkwin_sync(win->mkwin);

					}

					uint64_t end_ns = mkgui_now_ns();
					uint64_t cpu_ns = bench_cpu_ns() - start_cpu_ns;
					uint64_t drain_ns = mode == BENCH_PRESENT || mode == BENCH_FRAME || mode == BENCH_POPUP ? end_ns - drain_start_ns : 0;
					uint64_t elapsed_ns = end_ns - start_ns;
					uint64_t checksum = 1469598103934665603ull;
					size_t pixel_count = (size_t)win->win_w * (size_t)win->win_h;

					for(size_t i = 0; i < pixel_count; i += 64) {
						checksum ^= win->pixels[i];
						checksum *= 1099511628211ull;

					}

					uint64_t units;
					char *unit_name;

					if(mode == BENCH_LAYOUT) {
						units = widget_count;
						unit_name = "widget";

					} else if(mode >= BENCH_KEY) {
						units = 1;
						unit_name = "operation";

					} else if(mode == BENCH_DIRTY || mode == BENCH_PARTIAL) {
						units = state.damage_pixels / iterations;
						unit_name = "dirty_pixel";

					} else {
						units = pixel_count;
						unit_name = "pixel";

					}

					double ns_iteration = (double)elapsed_ns / iterations;
					double ns_unit = units > 0 ? ns_iteration / (double)units : 0.0;
					double minimum_gbps = mode == BENCH_LAYOUT || mode >= BENCH_KEY ? 0.0 : (double)units * 4.0 / ns_iteration;
					double buffer_acquire_us = mode == BENCH_FRAME ? state.acquire_us / iterations : 0.0;
					double drain_us = (double)drain_ns / iterations / 1000.0;
					double layout_us = mode == BENCH_FRAME ? state.layout_us / iterations : 0.0;
					double render_us = mode == BENCH_FRAME ? state.render_us / iterations : 0.0;
					double blit_submit_us = mode == BENCH_FRAME ? state.blit_us / iterations : 0.0;
					printf("mode=%s workload=%s items=%u widgets=%u width=%d height=%d iterations=%u total_ns=%llu ns_iteration=%.3f unit=%s ns_unit=%.6f minimum_gbps=%.3f buffer_acquire_us=%.3f drain_us=%.3f layout_us=%.3f render_us=%.3f blit_submit_us=%.3f checksum=%016llx cpu_ns_iteration=%.3f callbacks_iteration=%.3f damage_pixels=%.3f handled=%llu target_w=%d target_h=%d visible_widgets=%u state=%s setup_cpu_us=%.3f\n", argv[1], argv[2], item_count, widget_count, win->win_w, win->win_h, iterations, (unsigned long long)elapsed_ns, ns_iteration, unit_name, ns_unit, minimum_gbps, buffer_acquire_us, drain_us, layout_us, render_us, blit_submit_us, (unsigned long long)checksum, (double)cpu_ns / iterations, (double)state.callbacks / iterations, (double)state.damage_pixels / iterations, (unsigned long long)state.handled, win->rects[target_idx].w, win->rects[target_idx].h, visible_widgets, state_name, (double)setup_cpu_ns / 1000.0);

					if(win->rects[target_idx].w <= 0 || win->rects[target_idx].h <= 0 || (mode == BENCH_POPUP && state.handled != iterations)) {
						fprintf(stderr, "empty target or failed popup creation\n");

					} else {
						result = 0;

					}
				} else {
					fprintf(stderr, "workload setup failed\n");

				}

				mkgui_window_destroy(win);

			} else {
				fprintf(stderr, "window creation failed\n");

			}

			mkgui_ctx_destroy(ctx);

		} else {
			fprintf(stderr, "context creation failed\n");

		}

		free(widgets);

	} else {
		fprintf(stderr, "widget allocation failed\n");

	}

	return (int)result;

}
