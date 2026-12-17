// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#define main benchmark_main
#include "../benchmark.c"
#undef main

#ifdef MKWIN_OPENGL

static uint32_t failures;
static uint32_t comparisons;
static uint32_t gpu_frames;
static char live_cell_text[1024];

// [=]===^=[ gpu_cell_text ]====================================================================[=]
static const char *gpu_cell_text(uint32_t row, uint32_t col, void *userdata) {
	return col == 0 ? live_cell_text : "12.75";

}

// [=]===^=[ gpu_cell_style ]===================================================================[=]
static void gpu_cell_style(uint32_t row, uint32_t col, struct mkgui_cell_style *style, void *userdata) {
	if(col == MKGUI_CELL_ROW) {
		style->text_color = 0xffdd7733u;
		style->background = 0xff18324au;

	} else if(col == 1) {
		style->text_color = 0xff55dd99u;
		style->background = 0xff432156u;

	}
}

// [=]===^=[ gpu_compare ]=====================================================================[=]
static void gpu_compare(uint32_t *actual, uint32_t *expected, size_t count, char *name, uint32_t style) {
	uint32_t different = 0;
	uint32_t maximum = 0;
	size_t first = 0;

	++comparisons;

	for(size_t i = 0; i < count; ++i) {
		uint32_t distance = 0;

		for(uint32_t shift = 0; shift < 24; shift += 8) {
			int32_t delta = (int32_t)((actual[i] >> shift) & 255) - (int32_t)((expected[i] >> shift) & 255);
			uint32_t magnitude = (uint32_t)(delta < 0 ? -delta : delta);

			distance = magnitude > distance ? magnitude : distance;

		}

		if(distance > maximum) {
			maximum = distance;

		}

		if(distance > 2) {
			if(!different) {
				first = i;

			}

			++different;

		}
	}

	if(different) {
		fprintf(stderr, "FAIL: GPU %s style=%u: %u pixels differ, maximum=%u, pixel=%zu actual=%08x expected=%08x\n", name, style, different, maximum, first, actual[first], expected[first]);
		++failures;

	}
}

// [=]===^=[ gpu_fixture ]=====================================================================[=]
static void gpu_fixture(struct mkgui_ctx *ctx, struct bench_case *fixture) {
	uint32_t count = 0;
	uint32_t target = 0;
	uint32_t items = fixture->data ? 64 : 8;
	struct mkgui_widget *widgets = bench_case_widgets(fixture, items, 640, 480, &count, &target);

	if(widgets) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, count, NULL, 640, 480);

		if(win) {
			if(!gpu_frames) {
				struct mkwin_gl_binding previous;

				if(mkwin_gl_bind(&win->mkwin->gl, &previous)) {
					fprintf(stderr, "GPU context: %s, profile=0x%x, renderer=%s\n", glGetString(GL_VERSION), (uint32_t)win->mkwin->gl.profile, glGetString(GL_RENDERER));
					mkwin_gl_restore(&win->mkwin->gl, &previous);

				}
			}

			struct bench_state state = { .win = win, .items = items, .target_idx = target };

			if(bench_case_setup(&state, fixture)) {
				layout_widgets(win);

				size_t pixels = (size_t)win->win_w * (size_t)win->win_h;
				uint32_t *actual = malloc(pixels * sizeof(*actual));

				if(actual) {
					for(uint32_t style = 0; style < 5; ++style) {
						for(uint32_t i = 0; i < win->widget_count; ++i) {
							win->widgets[i].flags &= ~MKGUI_DISABLED;

							if(style == 1) {
								win->widgets[i].flags |= MKGUI_DISABLED;

							}
						}

						if(fixture->type == MKGUI_SLIDER) {
							win->widgets[target].style = style >= 3 ? MKGUI_SLIDER_MIXER : 0;
							win->widgets[target].flags = (win->widgets[target].flags & ~MKGUI_VERTICAL) | (style == 4 ? MKGUI_VERTICAL : 0);
							mkgui_slider_set_meter(win, win->widgets[target].id, 0.7f, 0.4f, 0xff00ff00, 0xff0000ff);

						} else if(fixture->type == MKGUI_PROGRESS) {
							win->widgets[target].style = style >= 3 ? MKGUI_PROGRESS_SHIMMER : 0;

						} else if(fixture->type == MKGUI_IMAGE && style >= 3) {
							win->widgets[target].style = MKGUI_IMAGE_BORDER | (style == 4 ? MKGUI_IMAGE_STRETCH : 0);

						} else if(fixture->type == MKGUI_METER && style) {
							struct mkgui_meter_segment segments[] = { { style * 9, 0xffdd7733u }, { 0, 0xff778899u }, { 33, 0xff4488ccu }, { style == 4 ? UINT32_MAX : 12, 0xff66bb44u } };

							mkgui_meter_set_segments(win, win->widgets[target].id, segments, 4);
							win->widgets[target].flags |= style & 1 ? MKGUI_VERTICAL : 0;
							win->widgets[target].style |= MKGUI_METER_TEXT;

						} else if(fixture->type == MKGUI_TREELIST && style) {
							struct mkgui_cell_style colors = { 0xffdd7733u, 0xff18324au };

							mkgui_treelist_set_cell_style(win, win->widgets[target].id, 1, MKGUI_CELL_ROW, colors);
							mkgui_treelist_set_cell_style(win, win->widgets[target].id, 2, 1, (struct mkgui_cell_style){ 0xff55dd99u, 0xff432156u });
							mkgui_treelist_set_col_align(win, win->widgets[target].id, 1, style & 1 ? MKGUI_CELL_ALIGN_CENTER : MKGUI_CELL_ALIGN_RIGHT);
							mkgui_treelist_set_cell(win, win->widgets[target].id, 2, 1, "1234.5678");
							mkgui_treelist_set_cell(win, win->widgets[target].id, 1, 0, live_cell_text);

						} else if(fixture->type == MKGUI_LISTVIEW && style) {
							mkgui_listview_set_col_align(win, win->widgets[target].id, 1, style & 1 ? MKGUI_CELL_ALIGN_CENTER : MKGUI_CELL_ALIGN_RIGHT);
							mkgui_listview_set_text_callback(win, win->widgets[target].id, gpu_cell_text, NULL);
							mkgui_listview_set_style_callback(win, win->widgets[target].id, gpu_cell_style, NULL);

						}

						win->anim_time = style * 0.13;
						win->press_id = style == 2 ? win->widgets[target].id : 0;
						win->hover_id = style == 3 ? win->widgets[target].id : 0;
						dirty_all(win);
						mkgui_flush(win);

						if(win->mkwin->gl.gpu_frame && win->gpu) {
							gpu_readback(win->gpu, actual);
							++gpu_frames;

						} else {
							memcpy(actual, win->pixels, pixels * sizeof(*actual));

						}

						dirty_all(win);
						render_widgets(win);
						flush_text(win);
						gpu_compare(actual, win->pixels, pixels, fixture->name, style);
						win->dirty = 0;
						win->dirty_full = 0;
						win->dirty_count = 0;

						struct mkgui_rect *rect = &win->rects[target];

						dirty_add(win, rect->x + rect->w / 4, rect->y + rect->h / 4, 13, 17);
						mkgui_flush(win);

						if(win->mkwin->gl.gpu_frame && win->gpu) {
							gpu_readback(win->gpu, actual);
							gpu_compare(actual, win->pixels, pixels, fixture->name, style + 10);

						}
					}

					if(fixture->type == MKGUI_LISTVIEW) {
						uint32_t id = win->widgets[target].id;
						mkgui_listview_set_text_callback(win, id, NULL, NULL);
						mkgui_listview_set_style_callback(win, id, NULL, NULL);
						mkgui_flush(win);

						for(uint32_t i = 0; i < 4; ++i) {
							state.callbacks = 0;
							mkgui_listview_scroll_to(win, id, i & 1 ? 0 : 24);
							mkgui_flush(win);

							if(!win->mkwin->gl.gpu_frame || !state.callbacks || state.callbacks > 24) {
								fprintf(stderr, "FAIL: GPU list scroll used %llu callbacks, GPU %u\n", (unsigned long long)state.callbacks, win->mkwin->gl.gpu_frame);
								++failures;

							} else {
								gpu_readback(win->gpu, actual);
								++gpu_frames;
								dirty_all(win);
								render_widgets(win);
								flush_text(win);
								gpu_compare(actual, win->pixels, pixels, "scroll copy", i);
								win->dirty = 0;
								win->dirty_full = 0;
								win->dirty_count = 0;

							}
						}
					}

					free(actual);

				} else {
					++failures;

				}
			} else {
				fprintf(stderr, "FAIL: setup %s\n", fixture->name);
				++failures;

			}

			mkgui_window_destroy(win);

		} else {
			++failures;

		}

		free(widgets);

	} else {
		++failures;

	}
}

// [=]===^=[ gpu_window_compare ]==============================================================[=]
static void gpu_window_compare(struct mkgui_window *win, char *name, uint32_t state) {
	size_t count = (size_t)win->win_w * (size_t)win->win_h;
	uint32_t *actual = malloc(count * sizeof(*actual));

	if(actual) {
		if(win->gpu && win->mkwin->gl.gpu_frame) {
			gpu_readback(win->gpu, actual);

		} else {
			memcpy(actual, win->pixels, count * sizeof(*actual));

		}

		dirty_all(win);
		render_widgets(win);
		flush_text(win);
		gpu_compare(actual, win->pixels, count, name, state);
		free(actual);

	} else {
		++failures;

	}
}

// [=]===^=[ flush_text_popup ]================================================================[=]
static void flush_text_popup(struct mkgui_window *win, struct mkgui_popup *p) {
	flush_text_to(win, p->pixels, p->w, p->h, p->x, p->y);

	if(gpu_active && gpu_active == p->gpu) {
		gpu_end(p->gpu);

	}
}

// [=]===^=[ gpu_check_caller ]=================================================================[=]
static void gpu_check_caller(struct mkwin_gl_surface *surface, char *operation) {
	GLint viewport[4] = { 0 };
#ifdef _WIN32
	uint32_t restored = wglGetCurrentContext() == surface->context && wglGetCurrentDC() == surface->dc;
#else
	uint32_t restored = glXGetCurrentDisplay() == surface->display && glXGetCurrentContext() == surface->context && glXGetCurrentDrawable() == surface->window && glXGetCurrentReadDrawable() == surface->window;
#endif
	++comparisons;

	if(restored) {
		glGetIntegerv(GL_VIEWPORT, viewport);

	}

	if(!restored || viewport[0] != 3 || viewport[1] != 5 || viewport[2] != 17 || viewport[3] != 19) {
		fprintf(stderr, "FAIL: %s changed the application context or viewport\n", operation);
		++failures;

	}
}

// [=]===^=[ gpu_lifecycle ]===================================================================[=]
static void gpu_lifecycle(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = {
		{ .type = MKGUI_WINDOW, .id = 1, .w = 640, .h = 480 },
		{ .type = MKGUI_COLUMN, .id = 2, .parent_id = 1 },
		{ .type = MKGUI_LABEL, .id = 3, .parent_id = 2, .label = "Retained GPU text" },
		{ .type = MKGUI_IMAGE, .id = 4, .parent_id = 2, .h = 96, .style = MKGUI_IMAGE_STRETCH },
		{ .type = MKGUI_BUTTON, .id = 5, .parent_id = 2, .h = 30, .label = "Resource replacement" },
		{ .type = MKGUI_DROPDOWN, .id = 6, .parent_id = 2, .h = 30 },
		{ .type = MKGUI_CANVAS, .id = 7, .parent_id = 2, .h = 48 },
		{ .type = MKGUI_METER, .id = 8, .parent_id = 2, .h = 36 }
	};

	struct mkgui_window *first = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(*widgets), NULL, 640, 480);

	if(first) {
		struct mkgui_window *second = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(*widgets), NULL, 640, 480);

		if(second) {
			uint32_t pixels[8 * 8];
			const char *choices[] = { "First", "Second", "Third" };

			mkgui_dropdown_setup(first, 6, choices, 3);
			mkgui_flush(second);
			mkgui_meter_setup(first, 8, 100);
			struct mkgui_meter_segment segments[] = { { 20, 0xffaa2211u }, { 80, 0xff2244ccu } };
			mkgui_meter_set_segments(first, 8, segments, 2);
			mkgui_flush(first);
			gpu_window_compare(first, "stacked meter initial", 0);
			segments[0].value = 80;
			segments[1].value = 20;
			mkgui_meter_set_segments(first, 8, segments, 2);
			mkgui_flush(first);
			gpu_window_compare(first, "stacked meter redistribution", 1);
			segments[0].color = 0xff11bb33u;
			mkgui_meter_set_segments(first, 8, segments, 2);
			mkgui_flush(first);
			gpu_window_compare(first, "stacked meter recolor", 2);

			for(uint32_t state = 0; state < 4; ++state) {
				for(uint32_t i = 0; i < 8 * 8; ++i) {
					pixels[i] = 0xff000000u | (state * 53u << 16) | (i * 3u << 8) | 0x37u;

				}

				mkgui_image_set(first, 4, pixels, 8, 8);
				mkgui_icon_add("gpu-test-icon", pixels, 8, 8);
				mkgui_set_icon(first, 5, "gpu-test-icon");
				mkgui_label_set(first, 3, state & 1 ? "Mixed \xce\xa9 \xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xe4\xb8\xad" : "Retained GPU text");
				mkgui_flush(first);
				gpu_window_compare(first, "resource replacement", state);

			}

			struct mkwin_gl_binding previous;

			if(mkwin_gl_bind(&second->mkwin->gl, &previous)) {
				struct bench_state offscreen = { .win = first, .mode = BENCH_RENDER };
				glViewport(3, 5, 17, 19);
				dirty_all(first);
				mkgui_flush(first);
				gpu_check_caller(&second->mkwin->gl, "GPU frame");
				bench_run_iteration(&offscreen);
				gpu_check_caller(&second->mkwin->gl, "offscreen draw");
				mkwin_gl_restore(&second->mkwin->gl, &previous);

			} else {
				++failures;

			}

			for(uint32_t state = 0; state < 4; ++state) {
				int32_t width = state & 1 ? 513 : 739;
				int32_t height = state & 1 ? 389 : 521;

				mkwin_resize(first->mkwin, width, height);
				mkwin_flush(first->mkwin);

				for(uint32_t attempt = 0; attempt < 200; ++attempt) {
					struct mkwin_event event;

					mkwin_wait(first->mkwin, 1000000);

					while(mkwin_poll(first->mkwin, &event)) {
					}

					if(first->win_w == width && first->win_h == height) {
						break;

					}
				}

				++comparisons;

				if(first->win_w != width || first->win_h != height) {
					fprintf(stderr, "FAIL: GPU native resize\n");
					++failures;

				}

				dirty_all(first);
				mkgui_flush(first);
				gpu_window_compare(first, "resize", state);

			}

			mkgui_flush(first);
			dropdown_open_popup(first, 6);

			if(first->popup_count) {
				struct mkgui_popup *popup = &first->popups[0];
				size_t count = (size_t)popup->w * (size_t)popup->h;
				uint32_t *actual = malloc(count * sizeof(*actual));

				if(actual && popup->gpu) {
					gpu_readback(popup->gpu, actual);
					first->gpu_enabled = 0;
					render_dropdown_popup(first, popup, find_dropdown_data(first, 6), -1);
					flush_text_popup(first, popup);
					first->gpu_enabled = 1;
					gpu_compare(actual, popup->pixels, count, "popup", 0);
					first->gpu_enabled = 0;
					render_dropdown_popup(first, popup, find_dropdown_data(first, 6), 0);
					flush_text_popup(first, popup);
					mkwin_popup_present(popup->mkwin);
					mkwin_sync(first->mkwin);
					gpu_readback(popup->gpu, actual);
					gpu_compare(actual, popup->pixels, count, "popup software transition", 0);
					first->gpu_enabled = 1;
					render_dropdown_popup(first, popup, find_dropdown_data(first, 6), 1);
					flush_text_popup(first, popup);
					gpu_readback(popup->gpu, actual);
					first->gpu_enabled = 0;
					render_dropdown_popup(first, popup, find_dropdown_data(first, 6), 1);
					flush_text_popup(first, popup);
					gpu_compare(actual, popup->pixels, count, "popup GPU resumption", 0);
					first->gpu_enabled = 1;
					popup->hover_item = 2;
					popup->dirty = 1;

					if(mkwin_gl_bind(&second->mkwin->gl, &previous)) {
						glViewport(3, 5, 17, 19);
						mkgui_flush(first);
						gpu_check_caller(&second->mkwin->gl, "popup presentation");
						mkwin_gl_restore(&second->mkwin->gl, &previous);

					} else {
						++failures;

					}

					gpu_readback(popup->gpu, actual);
					first->gpu_enabled = 0;
					render_dropdown_popup(first, popup, find_dropdown_data(first, 6), 2);
					flush_text_popup(first, popup);
					gpu_compare(actual, popup->pixels, count, "popup hover with a clean parent", 0);
					first->gpu_enabled = 1;

				} else {
					++failures;

				}

				free(actual);
				popup_destroy_all(first);

			} else {
				++failures;

			}

			struct bench_state state = { .win = first };

			mkgui_canvas_set_callback(first, 7, bench_canvas, &state);
			dirty_all(first);
			mkgui_flush(first);
			++comparisons;

			if(first->mkwin->gl.gpu_frame) {
				fprintf(stderr, "FAIL: CPU canvas callback did not select software rendering\n");
				++failures;

			}

			gpu_window_compare(first, "canvas callback", 0);
			mkgui_canvas_set_callback(first, 7, NULL, NULL);
			dirty_all(first);
			mkgui_flush(first);
			gpu_window_compare(first, "GPU resumption", 0);
			mkgui_window_destroy(second);

		} else {
			++failures;

		}

		mkgui_window_destroy(first);

	} else {
		++failures;

	}
}

// [=]===^=[ gpu_retention ]===================================================================[=]
static void gpu_retention(struct mkgui_ctx *ctx, uint32_t limited) {
	uint32_t count, target;
	struct mkgui_widget *widgets = bench_widgets_create(BENCH_MIXED, 928, 32, 1920, 1080, &count, &target);

	if(widgets) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, count, NULL, 1920, 1080);

		if(win) {
			mkgui_flush(win);

			if(win->gpu && win->gpu->retaining) {
				size_t size = (size_t)win->win_w * (size_t)win->win_h * sizeof(uint32_t);
				uint32_t *expected = malloc(size);

				if(expected) {
					uint64_t epoch = win->gpu->retain_epoch;

					if(limited) {
						win->gpu->stores->capacity = 512;
						win->gpu->stores->used = 512;
						win->gpu->stored_primitives = 512;

					}

					for(uint32_t step = 0; step < 96; ++step) {
						if(step < 12) {
							struct mkgui_progress_data *progress = &win->progress[step % win->progress_count];

							progress->value = (int32_t)step + 30;

						} else if(step < 24) {
							for(uint32_t i = 0; i < win->widget_count; ++i) {
								win->widgets[i].flags ^= MKGUI_DISABLED;

							}
						} else if(step == 24) {
							mkgui_input_set(win, win->inputs[0].widget_id, "New retained text");
							win->focus_id = win->inputs[0].widget_id;
							win->inputs[0].sel_start = 1;
							win->inputs[0].sel_end = 7;

						} else if(step == 25) {
							win->hover_id = win->widgets[target].id;
							win->press_id = win->widgets[target].id;

						} else if(step == 26) {
							win->widgets[target].flags |= MKGUI_HIDDEN;
							win->layout_dirty = 1;

						} else if(step == 27) {
							win->widgets[target].flags &= ~MKGUI_HIDDEN;
							win->layout_dirty = 1;
							win->widgets[target].margin_l += 3;

						} else if(step == 28) {
							win->theme.widget_bg ^= 0x030303;

						}

						if(step >= 32 && step < 64) {
							int32_t width = step & 1 ? 1904 : 1920;
							int32_t height = step & 1 ? 1072 : 1080;

							mkwin_resize(win->mkwin, width, height);
							mkwin_flush(win->mkwin);

							for(uint32_t attempt = 0; attempt < 200; ++attempt) {
								struct mkwin_event event;

								while(mkwin_poll(win->mkwin, &event)) {
								}

								if(win->win_w == width && win->win_h == height) {
									break;

								}

								mkwin_wait(win->mkwin, 1000000);

							}

							++comparisons;

							if(win->win_w != width || win->win_h != height) {
								fprintf(stderr, "FAIL: retained native resize step=%u\n", step);
								++failures;

							}

							size = (size_t)win->win_w * (size_t)win->win_h * sizeof(uint32_t);

						}

						dirty_all(win);
						mkgui_flush(win);
						gpu_readback(win->gpu, expected);

						if(step > 70 && win->gpu->frame_generated) {
							fprintf(stderr, "FAIL: unchanged retained frame generated new commands\n");
							++failures;

						}

						if(step & 1) {
							struct mkgui_rect *rect = &win->rects[target];

							dirty_add(win, rect->x + rect->w / 2, rect->y + rect->h / 2, rect->w, rect->h);
							dirty_add(win, win->win_w - 11, win->win_h - 13, 32, 32);

							if(step % 4 == 1) {
								dirty_add(win, 0, 0, win->win_w * 3 / 4, win->win_h * 3 / 4);

							}
							mkgui_flush(win);
							gpu_readback(win->gpu, win->pixels);
							++comparisons;

							if(memcmp(expected, win->pixels, size)) {
								fprintf(stderr, "FAIL: retained partial repaint step=%u limited=%u\n", step, limited);
								++failures;

							}
						}

						dirty_all(win);
						mkgui_flush(win);
						gpu_readback(win->gpu, win->pixels);
						++comparisons;

						if(memcmp(expected, win->pixels, size)) {
							size_t pixel = 0;

							while(expected[pixel] == win->pixels[pixel]) {
								++pixel;

							}

							fprintf(stderr, "FAIL: retained replay step=%u limited=%u pixel=%zu expected=%08x actual=%08x\n", step, limited, pixel, expected[pixel], win->pixels[pixel]);
							++failures;

						}

						if(step < 32) {
							++win->gpu->retain_epoch;
							dirty_all(win);
							mkgui_flush(win);
							gpu_readback(win->gpu, win->pixels);
							++comparisons;

							if(memcmp(expected, win->pixels, size)) {
								fprintf(stderr, "FAIL: retained versus rebuilt step=%u limited=%u\n", step, limited);
								++failures;

							}
						}
					}

					++comparisons;

					if(win->gpu->retain_epoch <= epoch || (limited && !win->gpu->stores->next)) {
						fprintf(stderr, "FAIL: retained storage recycling/growth was not exercised\n");
						++failures;

					}

					free(expected);

				} else {
					++failures;

				}
			}

			mkgui_window_destroy(win);

		} else {
			++failures;

		}

		free(widgets);

	} else {
		++failures;

	}
}

// [=]===^=[ main ]============================================================================[=]
int main(void) {
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		memset(live_cell_text, 'x', sizeof(live_cell_text) - 1);

		for(uint32_t i = 0; i < sizeof(bench_cases) / sizeof(*bench_cases); ++i) {
			gpu_fixture(ctx, &bench_cases[i]);

		}

		gpu_lifecycle(ctx);
		gpu_retention(ctx, 0);
		gpu_retention(ctx, 1);
		mkgui_ctx_destroy(ctx);

	} else {
		++failures;

	}

	if(!gpu_frames) {
		fprintf(stderr, "FAIL: GPU renderer was never selected; use MKGUI_RENDER=gpu\n");
		++failures;

	}

	fprintf(stderr, "GPU rendering: %u comparisons, %u GPU frames, %u failures\n", comparisons, gpu_frames, failures);
	return failures ? 1 : 0;

}

#else

// [=]===^=[ main ]============================================================================[=]
int main(void) {
	fprintf(stderr, "GPU rendering test requires MKWIN_OPENGL\n");
	return 1;

}

#endif
