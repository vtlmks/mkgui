// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#define _GNU_SOURCE
#define main mkguibench_main
#include "../benchmark.c"
#undef main

enum { CHROME = 228, ORDER = 11, CELLS = 3000, COLUMNS = 62, WARMUP = 32, INPUTS = 50, FRAMES = 450, BATCHES = 5 };

static uint32_t colors[360];
static int32_t highlighted = -1;

// [=]===^=[ process_ns ]======================================================================[=]
static uint64_t process_ns(void) {
	struct timespec ts;

	if(clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts)) {
		perror("process clock");
		exit(1);

	}

	return (uint64_t)ts.tv_sec * 1000000000 + (uint64_t)ts.tv_nsec;

}

// [=]===^=[ add_control ]=====================================================================[=]
static uint32_t add_control(struct mkgui_widget *widgets, uint32_t *count, uint32_t parent, uint32_t type, char *text, int32_t width, int32_t height) {
	uint32_t idx = bench_add_widget(widgets, count, type, parent);
	struct mkgui_widget *w = &widgets[idx];
	w->w = width;
	w->h = height;
	w->flags = width || height ? MKGUI_FIXED : 0;
	snprintf(w->label, sizeof(w->label), "%s", text);
	return w->id;

}

// [=]===^=[ render_number ]===================================================================[=]
static void render_number(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_rect r = win->rects[idx];
	fill_rounded_rect(win, r.x, r.y, r.w, r.h, colors[win->widgets[idx].style >> 8], 3);
	render_label(win, idx);

}

// [=]===^=[ highlight_row ]===================================================================[=]
static void highlight_row(uint32_t row, uint32_t column, struct mkgui_cell_style *style, void *userdata) {
	if(column == MKGUI_CELL_ROW && (int32_t)row == highlighted) {
		style->background = 0xff5078ac;

	}
}

// [=]===^=[ drain_events ]====================================================================[=]
static void drain_events(struct mkgui_window *win) {
	struct mkgui_event event;

	while(mkgui_window_poll(win, &event)) {
		if(event.type == MKGUI_EVENT_CLOSE) {
			fprintf(stderr, "window closed during benchmark\n");
			exit(1);

		}
	}
}

// [=]===^=[ measure_input ]===================================================================[=]
static void measure_input(struct bench_state *state, uint32_t list, uint32_t wheel) {
	struct mkgui_window *win = state->win;
	struct mkwin_window *native = win->mkwin;
	uint32_t target = state->target_idx;
	struct mkgui_listview_data *lv = list ? find_listv_data_at(win, target) : NULL;
	struct mkgui_rect first = win->rects[target];
	int32_t header = list && lv->header_height ? lv->header_height : win->row_height;
	int32_t x = first.x + first.w / 2;
	int32_t top = list ? first.y + 1 + header + 3 * win->row_height : first.y;
	int32_t stride = list ? win->row_height : win->rects[target + ORDER].y - top;
	int32_t sample_x = list ? first.x + 3 : win->rects[target - 2].x + 3;
	uint32_t old_pixel = 0;
	uint64_t calls = 0;
	int32_t initial_scroll = list ? lv->scroll_y : 0;
	uint64_t last = mkgui_now_ns();
	printf("input=%s", wheel ? "wheel" : "hover");

	for(uint32_t i = 0; i < WARMUP + INPUTS; ++i) {
		int32_t y = top + (list ? win->row_height : first.h) / 2 + (int32_t)(i % 2) * stride;
		int32_t old_scroll = list ? lv->scroll_y : 0;
		XEvent event = { 0 };

		if(wheel) {
			event.xbutton = (XButtonEvent){ .type = ButtonPress, .display = native->dpy, .window = native->win, .root = DefaultRootWindow(native->dpy), .x = x, .y = y, .button = Button4, .same_screen = True };

		} else {
			event.xmotion = (XMotionEvent){ .type = MotionNotify, .display = native->dpy, .window = native->win, .root = DefaultRootWindow(native->dpy), .x = x, .y = y, .same_screen = True };

		}

		uint64_t now = mkgui_now_ns();

		if(now < last + 6944444) {
			mkwin_sleep_ns(last + 6944444 - now);

		}

		state->callbacks = 0;
		last = mkgui_now_ns();

		if(!XSendEvent(native->dpy, native->win, False, wheel ? ButtonPressMask : PointerMotionMask, &event)) {
			fprintf(stderr, "XSendEvent failed\n");
			exit(1);

		}

		XFlush(native->dpy);

		do {
			mkwin_wait(native, 100000000);
			drain_events(win);

			if(mkgui_now_ns() - last > 1000000000) {
				fprintf(stderr, "input timeout at %d,%d\n", x, y);
				exit(1);

			}
		} while(wheel ? lv->scroll_y == old_scroll : win->mouse_x != x || win->mouse_y != y);

		if(list && !wheel) {
			int32_t row = listview_row_hit(win, target, x, y);
			dirty_selection(win, target, highlighted, row, header, win->row_height, lv->scroll_y, lv->scroll_y);
			highlighted = row;

		} else if(!list) {
			int32_t row = find_widget_idx(win, win->hover_id);

			if(row < CHROME || (row - CHROME) % ORDER != 2) {
				fprintf(stderr, "unexpected order hit %d at %d,%d\n", row, x, y);
				exit(1);

			}

			row -= 2;

			if(highlighted >= 0) {
				win->widgets[highlighted].style = 0;
				dirty_widget(win, (uint32_t)highlighted);

			}

			win->widgets[row].style = MKGUI_PANEL_SUNKEN;
			dirty_widget(win, (uint32_t)row);
			highlighted = row;

		}

		mkgui_flush(win);
		mkwin_sync(native);
		uint64_t elapsed = mkgui_now_ns() - last;
		gpu_readback(win->gpu, win->pixels);
		size_t offset = (size_t)(top + stride / 2) * (size_t)win->win_w + (size_t)sample_x;
		uint32_t pixel = win->pixels[offset];

		if(wheel) {
			for(uint32_t p = 1; p < 230; ++p) {
				pixel = pixel * 16777619u ^ win->pixels[offset + p];

			}
		}

		if(!native->gl.gpu_frame || (i && old_pixel == pixel) || (wheel && (lv->scroll_y >= old_scroll || !state->callbacks))) {
			fprintf(stderr, "no rendered input response at iteration %u, scroll=%d pixel=%08x\n", i, old_scroll, pixel);
			exit(1);

		}

		old_pixel = pixel;

		if(i >= WARMUP) {
			calls += state->callbacks;
			printf(" %.3f", (double)elapsed / 1000.0);

		}
	}

	printf("\n");

	if(list) {
		printf("callbacks=%.2f start_scroll=%d end_scroll=%d\n", (double)calls / INPUTS, initial_scroll, lv->scroll_y);

	}

}

// [=]===^=[ main ]============================================================================[=]
int main(int argc, char **argv) {
	if(argc != 2) {
		fprintf(stderr, "expected settings, idle, small, large, list, all or one\n");
		return 1;

	}

	uint32_t idle = !strcmp(argv[1], "idle");
	uint32_t settings = idle || !strcmp(argv[1], "settings");
	uint32_t list = !strcmp(argv[1], "list");
	uint32_t rows = !strcmp(argv[1], "small") ? 300 : !strcmp(argv[1], "large") ? 3000 : 0;
	uint32_t animate = !strcmp(argv[1], "all") ? CELLS : !strcmp(argv[1], "one") ? 1 : 0;
	uint32_t width = settings ? 360 : animate ? 1000 : 1280;
	uint32_t height = settings ? 260 : 800;
	uint32_t count = 0;
	struct bench_state state = { .items = 1000000 };
	struct bench_case fixture = { "listview", MKGUI_LISTVIEW, 1, 0 };
	struct mkgui_widget *widgets;

	if(settings) {
		widgets = calloc(9, sizeof(*widgets));

		if(widgets) {
			add_control(widgets, &count, 0, MKGUI_WINDOW, "Settings", 0, 0);
			add_control(widgets, &count, 1, MKGUI_COLUMN, "", 0, 0);
			add_control(widgets, &count, 2, MKGUI_LABEL, "Settings", 0, 28);
			add_control(widgets, &count, 2, MKGUI_ROW, "", 0, 26);
			add_control(widgets, &count, 4, MKGUI_LABEL, "Name", 70, 0);
			add_control(widgets, &count, 4, MKGUI_INPUT, "Cube", 0, 0);
			add_control(widgets, &count, 2, MKGUI_CHECKBOX, "Shadows", 0, 22);
			add_control(widgets, &count, 2, MKGUI_PROGRESS, "", 0, 20);
			add_control(widgets, &count, 2, MKGUI_BUTTON, "Apply", 0, 24);

		}
	} else if(animate) {
		widgets = bench_widgets_create(BENCH_TEXT, CELLS, COLUMNS, width, height, &count, &state.target_idx);

		if(widgets) {
			render_desc[MKGUI_LABEL].fn = render_number;

			for(uint32_t h = 0; h < 360; ++h) {
				uint32_t rgb = 0xff000000;

				for(uint32_t c = 0; c < 3; ++c) {
					float phase = fmodf((float)h / 60.0f + (float)(c * 4), 6.0f);
					float factor = fminf(1, fmaxf(0, fabsf(phase - 3) - 1));
					rgb |= (uint32_t)roundf(255 * 0.75f * (0.45f + 0.55f * factor)) << (16 - 8 * c);

				}

				colors[h] = rgb;

			}

			for(uint32_t i = 2; i < count; ++i) {
				struct mkgui_widget *w = &widgets[i];
				w->flags = MKGUI_FIXED;
				w->h = 14;

				if(w->type == MKGUI_LABEL) {
					w->flags |= MKGUI_ALIGN_CENTER;
					w->w = 14;

				}
			}
		}
	} else if(list) {
		widgets = bench_case_widgets(&fixture, state.items, width, height, &count, &state.target_idx);

	} else if(rows) {
		widgets = calloc(CHROME + ORDER * rows, sizeof(*widgets));

		if(widgets) {
			char *nav[] = { "Overview", "Orders", "Products", "Customers", "Revenue", "Reports", "Messages", "Team", "Settings" };
			char *titles[] = { "Revenue", "Orders", "Customers", "Conversion" };
			char *values[] = { "$62,840", "1,738", "923", "4.6%" };
			char *filters[] = { "Paid", "Pending", "Refunded", "Failed" };
			add_control(widgets, &count, 0, MKGUI_WINDOW, "Orders", 0, 0);
			add_control(widgets, &count, 1, MKGUI_ROW, "", 0, 0);
			uint32_t side = add_control(widgets, &count, 2, MKGUI_COLUMN, "", 240, 0);
			add_control(widgets, &count, side, MKGUI_LABEL, "Analytics", 0, 64);

			for(uint32_t i = 0; i < 9; ++i) {
				add_control(widgets, &count, side, MKGUI_BUTTON, nav[i], 0, 40);

			}

			add_control(widgets, &count, side, MKGUI_LABEL, "Alex Morgan", 0, 32);
			uint32_t body = add_control(widgets, &count, 2, MKGUI_COLUMN, "", 0, 0);
			uint32_t top = add_control(widgets, &count, body, MKGUI_ROW, "", 0, 64);
			add_control(widgets, &count, top, MKGUI_LABEL, "Overview", 0, 0);
			add_control(widgets, &count, top, MKGUI_INPUT, "Search", 280, 36);
			add_control(widgets, &count, top, MKGUI_TOGGLE, "Live", 90, 32);
			add_control(widgets, &count, top, MKGUI_BUTTON, "Export", 96, 36);
			add_control(widgets, &count, top, MKGUI_LABEL, "AM", 36, 0);
			uint32_t page = add_control(widgets, &count, body, MKGUI_COLUMN, "", 1000, 700);
			widgets[page - 1].flags = MKGUI_SCROLL;
			uint32_t cards = add_control(widgets, &count, page, MKGUI_ROW, "", 0, 112);

			for(uint32_t i = 0; i < 4; ++i) {
				uint32_t card = add_control(widgets, &count, cards, MKGUI_PANEL, "", 0, 0);
				add_control(widgets, &count, card, MKGUI_LABEL, titles[i], 0, 22);
				add_control(widgets, &count, card, MKGUI_LABEL, values[i], 0, 28);
				add_control(widgets, &count, card, MKGUI_LABEL, "+12% this month", 0, 22);

			}

			uint32_t middle = add_control(widgets, &count, page, MKGUI_ROW, "", 0, 320);
			uint32_t chart = add_control(widgets, &count, middle, MKGUI_COLUMN, "", 700, 320);
			add_control(widgets, &count, chart, MKGUI_LABEL, "Revenue by day", 0, 32);
			uint32_t bars = add_control(widgets, &count, chart, MKGUI_ROW, "", 0, 0);

			for(uint32_t i = 0; i < 56; ++i) {
				uint32_t bar = add_control(widgets, &count, bars, MKGUI_COLUMN, "", 0, 0);
				widgets[bar - 1].w = 5;
				add_control(widgets, &count, bar, MKGUI_SPACER, "", 0, 0);
				uint32_t fill = add_control(widgets, &count, bar, MKGUI_PANEL, "", 0, 40 + (int32_t)(i * 73 % 210));
				widgets[fill - 1].style = MKGUI_PANEL_SUNKEN;

			}

			uint32_t box = add_control(widgets, &count, middle, MKGUI_COLUMN, "", 240, 0);
			add_control(widgets, &count, box, MKGUI_LABEL, "Status", 0, 28);

			for(uint32_t i = 0; i < 4; ++i) {
				add_control(widgets, &count, box, MKGUI_CHECKBOX, filters[i], 0, 28);

			}

			add_control(widgets, &count, box, MKGUI_BUTTON, "Reset", 0, 32);
			uint32_t header = add_control(widgets, &count, page, MKGUI_ROW, "", 0, 44);
			char *columns[] = { "Order", "Initials", "Customer", "Status", "Progress", "Done", "Currency", "Amount", "Region" };

			for(uint32_t i = 0; i < 9; ++i) {
				add_control(widgets, &count, header, MKGUI_LABEL, columns[i], 0, 0);

			}

			state.target_idx = count + 2;

			for(uint32_t i = 0; i < rows; ++i) {
				uint32_t panel = add_control(widgets, &count, page, MKGUI_PANEL, "", 0, 52);
				uint32_t line = add_control(widgets, &count, panel, MKGUI_ROW, "", 0, 0);
				char number[24], percent[24], amount[24];
				snprintf(number, sizeof(number), "#%u", 10000 + i);
				snprintf(percent, sizeof(percent), "%u%%", i % 101);
				snprintf(amount, sizeof(amount), "$%u.00", 30 + i * 19 % 1000);
				add_control(widgets, &count, line, MKGUI_BUTTON, number, 0, 0);
				add_control(widgets, &count, line, MKGUI_LABEL, "AM", 0, 0);
				add_control(widgets, &count, line, MKGUI_LABEL, "Alex Morgan", 0, 0);
				add_control(widgets, &count, line, MKGUI_LABEL, filters[i % 4], 0, 0);
				add_control(widgets, &count, line, MKGUI_PROGRESS, "", 0, 0);
				add_control(widgets, &count, line, MKGUI_LABEL, percent, 0, 0);
				add_control(widgets, &count, line, MKGUI_LABEL, "USD", 0, 0);
				add_control(widgets, &count, line, MKGUI_LABEL, amount, 0, 0);
				add_control(widgets, &count, line, MKGUI_LABEL, "North", 0, 0);

			}
		}
	} else {
		fprintf(stderr, "unknown workload %s\n", argv[1]);
		return 1;

	}

	if(!widgets) {
		perror("widget allocation");
		return 1;

	}

	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		if(animate && !mkgui_ctx_set_font(ctx, mkgui_font_load(ctx, NULL, 8, 0))) {
			fprintf(stderr, "grid font failed\n");
			mkgui_ctx_destroy(ctx);
			free(widgets);
			return 1;

		}

		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, count, "mkgui response benchmark", (int32_t)width, (int32_t)height);

		if(win) {
			free(widgets);
			state.win = win;

			if(settings) {
				mkgui_input_set(win, 6, "Cube");
				mkgui_checkbox_set(win, 7, 1);
				mkgui_progress_setup(win, 8, 100);
				mkgui_progress_set(win, 8, 36);

			} else if(list) {
				bench_case_setup(&state, &fixture);
				mkgui_listview_set_style_callback(win, 2, highlight_row, NULL);

			} else if(rows) {
				for(uint32_t i = 0; i < rows; ++i) {
					uint32_t id = CHROME + i * ORDER + 7;
					mkgui_progress_setup(win, id, 100);
					mkgui_progress_set(win, id, (int32_t)(i % 101));

				}
			} else {
				win->box_gap = 2;
				win->box_pad = 2;
				win->theme.bg = 0xff303030;
				win->theme.text = 0xffffffff;

			}

			XEvent map;

			do {
				XWindowEvent(win->mkwin->dpy, win->mkwin->win, StructureNotifyMask, &map);

			} while(map.type != MapNotify);

			mkgui_flush(win);
			mkwin_sync(win->mkwin);
			uint64_t ready = mkgui_now_ns();
			uint64_t cpu = process_ns();

			if(!win->mkwin->gl.gpu_frame || !win->gpu->mapped || !win->gpu->retain_enabled) {
				fprintf(stderr, "unexpected renderer\n");
				mkgui_ctx_destroy(ctx);
				return 1;

			}

			printf("ready=%llu cpu=%llu gl=%d.%d widgets=%u visible=%u\n", (unsigned long long)ready, (unsigned long long)cpu, win->mkwin->gl.version_major, win->mkwin->gl.version_minor, count, win->visible_count);
			drain_events(win);
			mkgui_flush(win);
			mkwin_sync(win->mkwin);
			struct bench_visibility coverage = bench_visibility_count(win);
			printf("width=%d height=%d full=%u clipped=%u culled=%u\n", win->win_w, win->win_h, coverage.full, coverage.clipped, coverage.culled);

			if(win->win_w != (int32_t)width || win->win_h != (int32_t)height || (animate && coverage.full != CELLS) || (rows && count != CHROME + ORDER * rows)) {
				fprintf(stderr, "unexpected layout\n");
				mkgui_ctx_destroy(ctx);
				return 1;

			}

			if(idle) {
				uint64_t start = mkgui_now_ns();
				uint64_t until = start + 60000000000ull;
				uint64_t before = process_ns();
				uint32_t waits = 0;

				do {
					drain_events(win);
					mkgui_ctx_wait_until(ctx, until);
					++waits;

				} while(mkgui_now_ns() < until);

				uint64_t used = process_ns() - before;
				printf("idle_ms=%.6f cpu_ms=%.6f waits=%u\n", (double)(mkgui_now_ns() - start) / 1e6, (double)used / 1e6, waits);

			} else if(rows || list) {
				if(list) {
					mkgui_listview_scroll_to(win, 2, 999999);
					mkgui_flush(win);
					mkwin_sync(win->mkwin);

				}

				measure_input(&state, list, 0);

				if(list) {
					highlighted = -1;
					dirty_widget(win, state.target_idx);
					mkgui_flush(win);
					mkwin_sync(win->mkwin);
					measure_input(&state, list, 1);

				}
			} else if(animate) {
				for(uint32_t batch = 0; batch <= BATCHES; ++batch) {
					uint32_t frames = batch ? FRAMES : WARMUP;
					state.layout_us = 0;
					state.render_us = 0;
					state.blit_us = 0;
					uint64_t before = process_ns();
					uint64_t start = mkgui_now_ns();

					for(uint32_t frame = 0; frame < frames; ++frame) {
						uint32_t tick = batch ? WARMUP + (batch - 1) * FRAMES + frame : frame;

						for(uint32_t i = 0; i < (tick ? animate : CELLS); ++i) {
							uint32_t idx = 3 + i + i / COLUMNS;
							char label[8];
							snprintf(label, sizeof(label), "%u", (13 * i + tick) % 1000);
							win->widgets[idx].style = ((7 * i + 3 * tick) % 360) << 8;
							mkgui_label_set(win, idx + 1, label);

						}

						bench_frame_flush(&state);

					}

					mkwin_sync(win->mkwin);
					double elapsed = (double)(mkgui_now_ns() - start) / frames / 1000;
					double used = (double)(process_ns() - before) / frames / 1000;

					if(!win->mkwin->gl.gpu_frame || win->visible_count != count || win->win_w != (int32_t)width || win->win_h != (int32_t)height) {
						fprintf(stderr, "invalid grid frame, visible=%u expected=%u\n", win->visible_count, count);
						mkgui_ctx_destroy(ctx);
						return 1;

					}

					if(batch) {
						printf("wall_us=%.3f cpu_us=%.3f layout_us=%.3f render_us=%.3f blit_us=%.3f\n", elapsed, used, state.layout_us / frames, state.render_us / frames, state.blit_us / frames);

					}
				}

				gpu_readback(win->gpu, win->pixels);

				for(uint32_t i = 0; i < CELLS; ++i) {
					struct mkgui_rect r = win->rects[3 + i + i / COLUMNS];
					uint32_t tick = i < animate ? WARMUP + FRAMES * BATCHES - 1 : 0;
					uint32_t expected = colors[(7 * i + 3 * tick) % 360];
					uint32_t pixel = win->pixels[(size_t)(r.y + 1) * width + (size_t)r.x + 5];

					if(r.w != 14 || r.h != 14 || pixel != expected) {
						fprintf(stderr, "cell %u size %dx%d expected %08x got %08x\n", i, r.w, r.h, expected, pixel);
						mkgui_ctx_destroy(ctx);
						return 1;

					}
				}
			}

			FILE *memory = fopen("/proc/self/smaps_rollup", "r");

			if(memory) {
				char line[256];
				uint32_t rss = 0, pss = 0;

				while(fgets(line, sizeof(line), memory)) {
					if(sscanf(line, "Rss: %u", &rss) == 1) {
						continue;

					}

					if(sscanf(line, "Pss: %u", &pss) == 1) {
						break;

					}
				}

				fclose(memory);
				printf("rss_kib=%u pss_kib=%u\n", rss, pss);
				mkgui_ctx_destroy(ctx);
				return !rss || !pss;

			} else {
				perror("smaps_rollup");

			}

			mkgui_ctx_destroy(ctx);
			return 1;

		} else {
			fprintf(stderr, "window creation failed\n");

		}

		mkgui_ctx_destroy(ctx);

	} else {
		fprintf(stderr, "context creation failed\n");

	}

	free(widgets);
	return 1;

}
