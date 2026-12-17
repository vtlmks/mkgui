// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#define main benchmark_main
#include "../benchmark.c"
#undef main
#include "test_frame.h"

static uint32_t checks;
static uint32_t failures;
static uint32_t random_state = 1;
static uint32_t source_pixels[64 * 64];
static uint32_t actual_pixels[97 * 61];
static uint32_t expected_pixels[97 * 61];

// [=]===^=[ check ]===========================================================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		++failures;
		fprintf(stderr, "FAIL: %s\n", message);

	}
}

// [=]===^=[ test_utf8 ]========================================================================[=]
static void test_utf8(void) {
	struct utf8_sample {
		char text[5];
		uint32_t codepoint;
		uint32_t bytes;
	};
	struct utf8_sample samples[] = {
		{"", 0, 1},
		{"A", 0x41, 1},
		{"\x7f", 0x7f, 1},
		{"\xc2\x80", 0x80, 2},
		{"\xc3\xa5", 0xe5, 2},
		{"\xdf\xbf", 0x7ff, 2},
		{"\xe0\xa0\x80", 0x800, 3},
		{"\xe2\x94\x80", 0x2500, 3},
		{"\xed\x9f\xbf", 0xd7ff, 3},
		{"\xee\x80\x80", 0xe000, 3},
		{"\xef\xbf\xbf", 0xffff, 3},
		{"\xf0\x90\x80\x80", 0x10000, 4},
		{"\xf0\x9f\x98\x80", 0x1f600, 4},
		{"\xf4\x8f\xbf\xbf", 0x10ffff, 4},
		{"\x80", 0xfffd, 1},
		{"\xc0\x80", 0xfffd, 1},
		{"\xc1\xbf", 0xfffd, 1},
		{"\xc2", 0xfffd, 1},
		{"\xe0\x9f\xbf", 0xfffd, 1},
		{"\xe2", 0xfffd, 1},
		{"\xe2\x82", 0xfffd, 1},
		{"\xed\xa0\x80", 0xfffd, 1},
		{"\xed\xbf\xbf", 0xfffd, 1},
		{"\xf0\x8f\xbf\xbf", 0xfffd, 1},
		{"\xf0\x9f\x98", 0xfffd, 1},
		{"\xf4\x90\x80\x80", 0xfffd, 1},
		{"\xf5\x80\x80\x80", 0xfffd, 1},
		{"\xff", 0xfffd, 1},
	};

	for(size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); ++i) {
		uint32_t codepoint = 0;
		uint32_t bytes = utf8_decode(samples[i].text, &codepoint);

		check(bytes == samples[i].bytes && codepoint == samples[i].codepoint, "UTF-8 decoder accepts scalar values and rejects malformed sequences");
	}
}

// [=]===^=[ next_random ]=====================================================================[=]
static uint32_t next_random(void) {
	random_state = random_state * 1664525u + 1013904223u;
	return random_state;

}

// [=]===^=[ test_square_rectangles ]==========================================================[=]
static void test_square_rectangles(void) {
	struct mkgui_rect rects[] = {
		{ 1, 1, 11, 7 }, { -2, -1, 12, 9 }, { 3, 2, 14, 10 }, { 0, 0, 13, 9 },
		{ 2, 2, 1, 1 }, { 2, 1, 1, 6 }, { 1, 2, 10, 1 }, { 2, 2, 2, 6 },
		{ 3, 1, 7, 2 }, { 2, 2, 3, 3 }, { 2, 2, 0, 3 }, { 2, 2, 4, 0 }
	};
	struct mkgui_rect clips[] = { { 0, 0, 13, 9 }, { 2, 2, 9, 5 }, { 1, 3, 1, 4 }, { 11, 2, 1, 3 }, { 1, 1, 10, 1 }, { 9, 0, 4, 9 } };
	uint32_t fill = 0xff107080;
	uint32_t border = 0xff2060a0;

	if(cpu_has_avx2) {
		for(uint32_t offset = 1; offset <= 8; ++offset) {
			for(uint32_t count = 0; count <= 65; ++count) {
				memset(actual_pixels, 0, 80 * sizeof(uint32_t));
				memset(expected_pixels, 0, 80 * sizeof(uint32_t));
				fill_pixels_sse2(expected_pixels + offset, count, fill);
				fill_pixels_avx2(actual_pixels + offset, count, fill);
				check(!memcmp(actual_pixels, expected_pixels, 80 * sizeof(uint32_t)), "AVX2 fill differs from SSE2 or overwrites adjacent pixels");

			}
		}
	}

	for(size_t i = 0; i < sizeof(clips) / sizeof(clips[0]); ++i) {
		render_clip_x1 = clips[i].x;
		render_clip_y1 = clips[i].y;
		render_clip_x2 = clips[i].x + clips[i].w;
		render_clip_y2 = clips[i].y + clips[i].h;

		for(size_t j = 0; j < sizeof(rects) / sizeof(rects[0]); ++j) {
			struct mkgui_rect r = rects[j];

			for(uint32_t framed = 0; framed < 2; ++framed) {
				memset(actual_pixels, 0, 13 * 9 * sizeof(uint32_t));
				memset(expected_pixels, 0, 13 * 9 * sizeof(uint32_t));

				for(int32_t y = render_clip_y1; y < render_clip_y2; ++y) {
					for(int32_t x = render_clip_x1; x < render_clip_x2; ++x) {
						if(x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) {
							uint32_t edge = x == r.x || x == r.x + r.w - 1 || y == r.y || y == r.y + r.h - 1;
							expected_pixels[y * 13 + x] = framed && edge ? border : fill;

						}
					}
				}

				if(framed) {
					draw_rounded_rect(actual_pixels, 13, 9, r.x, r.y, r.w, r.h, fill, border, 0);

				} else {
					draw_rounded_rect_fill(actual_pixels, 13, 9, r.x, r.y, r.w, r.h, fill, 0);

				}

				check(memcmp(actual_pixels, expected_pixels, 13 * 9 * sizeof(uint32_t)) == 0, "clipped square rectangle differs from pixel reference");

			}
		}
	}
}

// [=]===^=[ test_image_pixels ]===============================================================[=]
static void test_image_pixels(void) {
	for(uint32_t i = 0; i < sizeof(source_pixels) / sizeof(source_pixels[0]); ++i) {
		source_pixels[i] = next_random();

	}

	for(uint32_t trial = 0; trial < 500; ++trial) {
		int32_t sw = 1 + (int32_t)(next_random() % 64);
		int32_t sh = 1 + (int32_t)(next_random() % 64);
		int32_t w = 1 + (int32_t)(next_random() % 300);
		int32_t h = 1 + (int32_t)(next_random() % 140);
		int32_t x = (int32_t)(next_random() % 70) - 30;
		int32_t y = (int32_t)(next_random() % 40) - 20;

		if(trial % 5 == 0) {
			w = sw;
			h = sh;

		} else if(trial % 5 == 1) {
			w = sw;
			h = sh * 3;

		} else if(trial % 5 == 2) {
			w = sw * 3;
			h = sh * 3;

		}

		for(uint32_t i = 0; i < 97 * 61; ++i) {
			actual_pixels[i] = next_random();
			expected_pixels[i] = actual_pixels[i];

		}

		render_clip_x1 = (int32_t)(next_random() % 20);
		render_clip_y1 = (int32_t)(next_random() % 15);
		render_clip_x2 = 97 - (int32_t)(next_random() % 20);
		render_clip_y2 = 61 - (int32_t)(next_random() % 15);

		for(int32_t py = render_clip_y1; py < render_clip_y2; ++py) {
			for(int32_t px = render_clip_x1; px < render_clip_x2; ++px) {
				if(px >= x && px < x + w && py >= y && py < y + h) {
					int32_t sx = (int32_t)((int64_t)(px - x) * sw / w);
					int32_t sy = (int32_t)((int64_t)(py - y) * sh / h);
					uint32_t src = source_pixels[sy * sw + sx];

					if(src >> 24) {
						expected_pixels[py * 97 + px] = blend_pixel(expected_pixels[py * 97 + px], src, (uint8_t)(src >> 24));

					}
				}
			}
		}

		blend_image_rows = blend_image_rows_sse2;
		blend_image_row = blend_image_row_sse2;
		draw_image_pixels(actual_pixels, 97, 61, source_pixels, sw, sh, x, y, w, h, 0, 0, 97, 61);
		check(memcmp(actual_pixels, expected_pixels, sizeof(actual_pixels)) == 0, "SSE2 scaled image differs from scalar reference");

		if(cpu_has_avx2) {
			blend_image_rows = blend_image_rows_avx2;
			blend_image_row = blend_image_row_avx2;

			for(uint32_t i = 0; i < 97 * 61; ++i) {
				actual_pixels[i] = next_random();
				expected_pixels[i] = actual_pixels[i];

			}

			blend_image_rows = blend_image_rows_sse2;
			blend_image_row = blend_image_row_sse2;
			draw_image_pixels(expected_pixels, 97, 61, source_pixels, sw, sh, x, y, w, h, 0, 0, 97, 61);
			blend_image_rows = blend_image_rows_avx2;
			blend_image_row = blend_image_row_avx2;
			draw_image_pixels(actual_pixels, 97, 61, source_pixels, sw, sh, x, y, w, h, 0, 0, 97, 61);
			check(memcmp(actual_pixels, expected_pixels, sizeof(actual_pixels)) == 0, "AVX2 image differs from SSE2");

		}
	}

	for(uint32_t alpha = 0; alpha < 256; ++alpha) {
		for(uint32_t sample = 0; sample < 8; ++sample) {
			for(uint32_t i = 0; i < 256; ++i) {
				source_pixels[i] = alpha << 24 | sample * 36 | (255 - sample * 36) << 8 | (i ^ 0x55) << 16;
				actual_pixels[i] = next_random() & 0xff000000u;
				actual_pixels[i] |= i | (255 - i) << 8 | i << 16;
				expected_pixels[i] = alpha ? blend_pixel(actual_pixels[i], source_pixels[i], (uint8_t)alpha) : actual_pixels[i];

			}

			blend_image_row_sse2(actual_pixels, source_pixels, 256);
			check(memcmp(actual_pixels, expected_pixels, 256 * sizeof(uint32_t)) == 0, "SSE2 image alpha and channel rounding");

			if(cpu_has_avx2) {
				for(uint32_t i = 0; i < 256; ++i) {
					actual_pixels[i] = next_random() & 0xff000000u;
					actual_pixels[i] |= i | (255 - i) << 8 | i << 16;
					expected_pixels[i] = alpha ? blend_pixel(actual_pixels[i], source_pixels[i], (uint8_t)alpha) : actual_pixels[i];

				}

				blend_image_row_avx2(actual_pixels, source_pixels, 256);
				check(memcmp(actual_pixels, expected_pixels, 256 * sizeof(uint32_t)) == 0, "AVX2 image alpha and channel rounding");

			}
		}
	}
}

// [=]===^=[ test_damage ]=====================================================================[=]
static void test_damage(struct mkgui_ctx *ctx) {
	for(uint32_t c = 0; c < sizeof(bench_cases) / sizeof(bench_cases[0]); ++c) {
		struct bench_case *fixture = &bench_cases[c];
		uint32_t count = 0, target = 0;
		uint32_t items = fixture->data ? 64 : 16;

		if(fixture->type == MKGUI_MENU || fixture->type == MKGUI_MENUITEM || fixture->type == MKGUI_TABS || fixture->type == MKGUI_TAB || fixture->type == MKGUI_TOOLBAR || fixture->type == MKGUI_DROPDOWN || fixture->type == MKGUI_COMBOBOX) {
			items = 8;

		} else if(fixture->type == MKGUI_GROUP || fixture->type == MKGUI_PANEL || fixture->type == MKGUI_COLUMN || fixture->type == MKGUI_ROW || fixture->type == MKGUI_FORM || fixture->type == MKGUI_SPLIT_TB || fixture->type == MKGUI_SPLIT_LR) {
			items = 16;

		}

		struct mkgui_widget *widgets = bench_case_widgets(fixture, items, 640, 480, &count, &target);

		if(widgets) {
			struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, count, NULL, 640, 480);

			if(win) {
				struct bench_state state = {.win = win, .items = items, .target_idx = target};

				if(bench_case_setup(&state, fixture)) {
					dirty_all(win);
					mkgui_flush(win);
					mkwin_sync(win->mkwin);

					if(fixture->type == MKGUI_SPLIT_LR || fixture->type == MKGUI_SPLIT_TB) {
						struct mkgui_rect first = win->rects[target + 1];
						struct mkgui_rect second = win->rects[target + 2];
						check(first.w > 0 && first.h > 0 && second.w > 0 && second.h > 0, "split fixture lays out both buttons");
						check(fixture->type == MKGUI_SPLIT_LR ? first.x + first.w < second.x : first.y + first.h < second.y, "split fixture places buttons on opposite sides of the divider");

					}

					win->anim_time = 0;
					size_t size = (size_t)win->win_w * (size_t)win->win_h * sizeof(uint32_t);
					uint32_t *reference = malloc(size);

					if(reference) {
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
								win->anim_time = 0.4;

							}

							if(fixture->type == MKGUI_GROUP && style >= 3) {
								win->widgets[target].style = MKGUI_GROUP_COLLAPSIBLE | (style == 4 ? MKGUI_GROUP_COLLAPSED : 0);

							} else if(fixture->type == MKGUI_IMAGE && style >= 3) {
								win->widgets[target].style = MKGUI_IMAGE_BORDER | (style == 4 ? MKGUI_IMAGE_STRETCH : 0);

							}

							layout_widgets(win);
							win->press_id = style == 2 ? win->widgets[target].id : 0;
							win->dirty_full = 1;
							render_widgets(win);
							flush_text(win);
							memcpy(reference, win->pixels, size);
							struct mkgui_rect rect = win->rects[target];

							for(uint32_t region = 0; region < 12; ++region) {
								int32_t x = rect.x + (int32_t)(region % 4) * rect.w / 4;
								int32_t y = rect.y + (int32_t)(region / 4) * rect.h / 3;
								int32_t w = region & 1 ? 1 : 13;
								int32_t h = region & 1 ? 1 : 17;

								memcpy(win->pixels, reference, size);
								win->dirty_full = 0;
								win->dirty_count = 0;
								dirty_add(win, x, y, w, h);
								render_widgets(win);
								flush_text(win);
								uint32_t same = memcmp(reference, win->pixels, size) == 0;

								if(!same) {
									fprintf(stderr, "%s style=%u region=%u\n", fixture->name, style, region);

								}

								check(same, "partial repaint differs from full repaint");

							}
						}

						win->dirty_full = 0;
						win->dirty_count = 0;
						uint32_t widget_id = win->widgets[target].id;

						switch(fixture->type) {
							case MKGUI_INPUT: {
								mkgui_input_set(win, widget_id, "Updated input text");
								mkgui_input_select_all(win, widget_id);

							} break;

							case MKGUI_SPINBOX: {
								mkgui_spinbox_set(win, widget_id, 80);

							} break;

							case MKGUI_CHECKBOX: {
								mkgui_checkbox_set(win, widget_id, 1);

							} break;

							case MKGUI_RADIO: {
								mkgui_radio_set(win, widget_id, 1);

							} break;

							case MKGUI_TOGGLE: {
								mkgui_toggle_set(win, widget_id, 1);

							} break;

							case MKGUI_DROPDOWN: {
								mkgui_dropdown_set(win, widget_id, 1);

							} break;

							case MKGUI_COMBOBOX: {
								mkgui_combobox_set(win, widget_id, 1);

							} break;

							case MKGUI_DATEPICKER: {
								mkgui_datepicker_set(win, widget_id, 2027, 11, 20);

							} break;
						}

						render_widgets(win);
						flush_text(win);
						memcpy(reference, win->pixels, size);
						win->dirty_full = 1;
						render_widgets(win);
						flush_text(win);
						check(memcmp(reference, win->pixels, size) == 0, "value setter invalidation matches full repaint");

						if(key_desc[win->widgets[target].type]) {
							state.mode = BENCH_KEY;
							win->focus_id = win->widgets[target].id;

							for(uint32_t i = 0; i < 4; ++i) {
								bench_interact(&state);

								if(fixture->type == MKGUI_BUTTON || fixture->type == MKGUI_INPUT || fixture->type == MKGUI_CHECKBOX || fixture->type == MKGUI_RADIO || fixture->type == MKGUI_SPINBOX || fixture->type == MKGUI_TOGGLE || fixture->type == MKGUI_COMBOBOX || fixture->type == MKGUI_DROPDOWN || fixture->type == MKGUI_DATEPICKER) {
									check(!win->dirty_full, "control key handling must preserve local invalidation");

								}

								memcpy(reference, win->pixels, size);
								win->dirty_full = 1;
								render_widgets(win);
								flush_text(win);
								check(memcmp(reference, win->pixels, size) == 0, "keyboard invalidation matches full repaint");

							}
						}

						free(reference);

					} else {
						check(0, "reference allocation failed");

					}
				} else {
					check(0, "fixture setup failed");

				}

				mkgui_window_destroy(win);

			} else {
				check(0, "fixture window creation failed");

			}

			free(widgets);

		} else {
			check(0, "fixture allocation failed");

		}
	}
}

// [=]===^=[ check_lines ]=====================================================================[=]
static void check_lines(struct mkgui_window *win, uint32_t id) {
	char *text = (char *)mkgui_textarea_get(win, id);
	uint32_t count = 1;

	for(uint32_t i = 0; text[i]; ++i) {
		count += text[i] == '\n';

	}

	check(mkgui_textarea_get_line_count(win, id) == count, "line count after editing");

	for(uint32_t line = 0; line <= count; ++line) {
		mkgui_textarea_set_cursor(win, id, line, 3);
		uint32_t pos = 0, expected_line = 0;

		while(text[pos] && expected_line < line) {
			expected_line += text[pos++] == '\n';

		}

		uint32_t col = 0;

		while(col < 3 && text[pos + col] && text[pos + col] != '\n') {
			++col;

		}

		uint32_t expected_pos = pos + col;
		uint32_t start = 0;

		expected_line = 0;

		for(uint32_t i = 0; i < expected_pos; ++i) {
			if(text[i] == '\n') {
				++expected_line;
				start = i + 1;

			}
		}

		col = expected_pos - start;
		uint32_t actual_line, actual_col;

		mkgui_textarea_get_cursor(win, id, &actual_line, &actual_col);
		check(actual_line == expected_line && actual_col == col, "cursor lookup after editing");

	}
}

// [=]===^=[ test_log_wrap ]===================================================================[=]
static void test_log_wrap(struct mkgui_window *win, uint32_t id) {
	mkgui_logview_setup(win, id, 32, 16384);
	mkgui_logview_append(win, id, "alpha beta gamma delta\nwide\tspaces  here\nutf8 caf\xc3\xa9 \xe4\xb8\xad\xe6\x96\x87 here\n\n");
	struct mkgui_logview_data *log = find_logview_data(win, id);

	for(int32_t width = 1; width < 256; width += 3) {
		logview_rebuild_wrap(win, log, width + 2 + 2 * sc(win, 4) + win->scrollbar_w, 0);
		size_t count = log->vline_count;
		size_t size = (size_t)count * sizeof(*log->vlines);
		struct mkgui_logview_vline *copy = malloc(size);

		if(copy) {
			for(size_t i = 0; i < count; ++i) {
				copy[i] = *logview_visual(log, i);

			}
			log->cached_width = -1;
			logview_rebuild_wrap(win, log, width + 2 + 2 * sc(win, 4) + win->scrollbar_w, 0);
			check(log->vline_count == count, "log resize preserves row count");

			for(size_t i = 0; i < count && i < log->vline_count; ++i) {
				check(memcmp(&copy[i], logview_visual(log, i), sizeof(*copy)) == 0, "log resize reuse matches a rebuilt line map");

			}
			free(copy);

		} else {
			check(0, "log map reference allocation");

		}

		uint64_t seq = log->line_seq_tail;
		uint32_t offset = 0;

		for(size_t i = 0; i < log->vline_count; ++i) {
			struct mkgui_logview_vline *visual = logview_visual(log, i);
			struct mkgui_logview_line *line = logview_get_line(log, seq);
			char text[2048];

			snprintf(text, sizeof(text), "%s", logview_text_at(log, line));
			check(visual->line_seq == seq && visual->src_off == offset, "wrapped log preserves contiguous text");
			check(((uint8_t)text[visual->src_off] & 0xc0) != 0x80, "log wrap starts at a UTF-8 boundary");
			offset += visual->len;
			check(((uint8_t)text[offset] & 0xc0) != 0x80, "log wrap ends at a UTF-8 boundary");
			text[offset] = '\0';
			uint32_t cp;
			uint32_t bytes = utf8_decode(text + visual->src_off, &cp);

			check(text_width(win, text + visual->src_off) <= width || visual->len == bytes, "log wrap respects available width");

			if(offset == line->len) {
				++seq;
				offset = 0;

			}
		}

		check(seq == log->line_seq_head && offset == 0, "log wrap includes every line");

	}

	uint32_t generation = log->measure_generation;

	++win->glyphs['a' - MKGUI_GLYPH_FIRST].advance;
	logview_rebuild_wrap(win, log, 100, 0);
	check(log->measure_generation != generation, "log measurements follow changed glyph advances");
	--win->glyphs['a' - MKGUI_GLYPH_FIRST].advance;
	logview_rebuild_wrap(win, log, 100, 0);
	mkgui_logview_setup(win, id, 4, 4096);
	mkgui_logview_append(win, id, "a very long line that will later be evicted from this log\n");
	logview_rebuild_wrap(win, log, 2000, 0);
	mkgui_logview_append(win, id, "tiny\ntiny\ntiny\ntiny\n");
	logview_rebuild_wrap(win, log, 1000, 0);
	check(log->max_measured_width == text_width(win, "tiny"), "log width bound excludes evicted lines");
	logview_rebuild_wrap(win, log, 2000, 1);
	check(log->vline_count == 4, "log nowrap after resize reuse");
	logview_rebuild_wrap(win, log, 1000, 0);
	check(log->vline_count == 4, "log wrapping after nowrap");

}

// [=]===^=[ test_carets ]====================================================================[=]
static void test_carets(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = {
		{ .type = MKGUI_WINDOW, .id = 1, .w = 320, .h = 200 },
		{ .type = MKGUI_COLUMN, .id = 2, .parent_id = 1 },
		{ .type = MKGUI_INPUT, .id = 3, .parent_id = 2, .h = 30 },
		{ .type = MKGUI_TEXTAREA, .id = 4, .parent_id = 2 }
	};
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 0, 0);
	check(win != NULL, "create caret window");

	if(win) {
		struct mkgui_theme saved = ctx->theme;

		for(uint32_t dark = 0; dark < 2; ++dark) {
			mkgui_ctx_set_theme(ctx, dark ? default_theme() : light_theme());
			mkgui_set_focus(win, 3);
			flush_test_frame(win);
			int32_t x = win->rects[2].x + sc(win, 4);
			int32_t y = win->rects[2].y + win->rects[2].h / 2;
			check(win->pixels[y * win->win_w + x] == win->theme.text && win->pixels[y * win->win_w + x + 1] != win->theme.text, "input caret contrasts with the field");
			mkgui_set_focus(win, 4);
			check(win->dirty && !win->dirty_full, "focus change uses widget damage");
			flush_test_frame(win);
			check(win->pixels[y * win->win_w + x] == win->pixels[y * win->win_w + x + 1], "input caret disappears on blur");
			x = win->rects[3].x + sc(win, 4);
			y = win->rects[3].y + 1 + win->row_height / 2;
			check(win->pixels[y * win->win_w + x] == win->theme.text && win->pixels[y * win->win_w + x + 1] != win->theme.text, "textarea caret contrasts with the field");

		}

		mkgui_ctx_set_theme(ctx, saved);
		mkgui_window_destroy(win);

	}
}

// [=]===^=[ test_data ]=======================================================================[=]
static void test_data(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = {MKGUI_W(MKGUI_WINDOW, 1, "Test", "", 0, 640, 480, 0, 0, 0), MKGUI_W(MKGUI_TEXTAREA, 2, "", "", 1, 0, 0, 0, 0, 0), MKGUI_W(MKGUI_TREEVIEW, 3, "", "", 1, 0, 0, MKGUI_HIDDEN, 0, 0), MKGUI_W(MKGUI_LOGVIEW, 4, "", "", 1, 0, 0, MKGUI_HIDDEN, 0, 0)};
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 640, 480);

	if(win) {
		mkgui_textarea_set(win, 2, "alpha\nbeta\ngamma\n");
		check_lines(win, 2);

		for(uint32_t i = 0; i < 80; ++i) {
			uint32_t count = mkgui_textarea_get_line_count(win, 2);

			mkgui_textarea_set_cursor(win, 2, next_random() % count, next_random() % 8);
			mkgui_textarea_insert(win, 2, i % 3 ? "x" : "a\nb\n");
			check_lines(win, 2);
			win->focus_id = 2;
			struct mkgui_event event = {0};

			handle_textarea_key(win, &event, i & 1 ? MKGUI_KEY_DELETE : MKGUI_KEY_BACKSPACE, 0, "", 0);
			check_lines(win, 2);

		}

		struct mkgui_textarea_data *ta = find_textarea_data(win, 2);

		textarea_undo_push_force(ta);
		mkgui_textarea_append(win, 2, "\nappended\n");
		check_lines(win, 2);
		textarea_undo(ta);
		check_lines(win, 2);
		textarea_redo(ta);
		check_lines(win, 2);
		ta->sel_start = 0;
		ta->sel_end = ta->text_len;
		mkgui_textarea_insert(win, 2, "caf\xc3\xa9\nnew\n");
		check_lines(win, 2);
		check(strcmp(mkgui_textarea_get(win, 2), "caf\xc3\xa9\nnew\n") == 0, "replace multiline selection");
		mkgui_textarea_set(win, 2, "alpha beta\n\ncaf\xc3\xa9 \xe4\xb8\xad\xe6\x96\x87 \xf0\x9f\x98\x80\nnew\n");
		ta->scroll_x = 7;
		ta->scroll_y = win->row_height / 2;
		for(uint32_t line = 0; line < textarea_line_count(ta); ++line) {
			uint32_t start = textarea_line_offset(ta, line);
			uint32_t end = textarea_line_end(ta, start);
			int32_t base = 20 + sc(win, 4) - ta->scroll_x;
			int32_t y = 31 + (int32_t)line * win->row_height - ta->scroll_y + win->row_height / 2;

			for(uint32_t pos = start; pos < end;) {
				uint32_t next = text_character_step(win, ta->text, pos, 1);
				int32_t left = text_position_x(win, ta->text + start, end - start, pos - start);
				int32_t right = text_position_x(win, ta->text + start, end - start, next - start);

				if(right - left > 2) {
					check(textarea_hit_pos(win, ta, 20, 30, 480, base + left + 1, y) == pos, "textarea hit near shaped character start");
					check(textarea_hit_pos(win, ta, 20, 30, 480, base + right - 1, y) == next, "textarea hit near shaped character end");

				}

				pos = next;

			}

			check(textarea_hit_pos(win, ta, 20, 30, 480, base + text_width_n(win, ta->text + start, end - start) + 20, y) == end, "textarea hit beyond end of line");

		}
		check(textarea_hit_pos(win, ta, 20, 30, 480, 0, -100) == 0, "textarea hit above text");
		check(textarea_hit_pos(win, ta, 20, 30, 480, 100, 10000) == ta->text_len, "textarea hit below text");
		test_log_wrap(win, 4);
		mkgui_treeview_setup(win, 3);

		for(uint32_t i = 0; i < 4096; ++i) {
			check(mkgui_treeview_add(win, 3, i + 1, i % 8 ? i / 8 * 8 + 1 : 0, "Node") == i + 1, "large tree insertion");

		}

		struct mkgui_treeview_data *tv = find_treeview_data(win, 3);

		tv_idx_build(tv);
		check(tv_idx_find(tv, 999999) == UINT32_MAX, "missing node lookup terminates");

		for(uint32_t i = 0; i < 4096; ++i) {
			uint32_t index = tv_idx_find(tv, i + 1);

			check(index < tv->node_count && tv->nodes[index].id == i + 1, "large tree node lookup");

		}

		mkgui_treeview_clear(win, 3);
		tv_idx_build(tv);
		check(tv_idx_find(tv, 1) == UINT32_MAX, "cleared tree lookup");
		mkgui_toast_ex(win, 0, "Partial repaint notification", 60000);
		mkgui_banner_set(win, 0, "Partial repaint banner");
		mkgui_set_tooltip(win, 2, "Partial repaint tooltip");
		win->tooltip_id = 2;
		win->tooltip_start_ms = (uint32_t)(mkgui_now_ns() / 1000000ull) - 1000;
		win->tooltip_x = 200;
		win->tooltip_y = 200;
		dirty_all(win);
		mkgui_flush(win);
		size_t bytes = (size_t)win->win_w * (size_t)win->win_h * sizeof(uint32_t);
		uint32_t *reference = malloc(bytes);

		if(reference) {
			memcpy(reference, win->pixels, bytes);

			for(uint32_t i = 0; i < 8; ++i) {
				dirty_add(win, 10 + (int32_t)i * 30, 10 + (int32_t)i * 40, 11, 17);
				mkgui_flush(win);
				check(memcmp(reference, win->pixels, bytes) == 0, "partial frame preserves notifications and tooltip");

			}

			free(reference);

		} else {
			check(0, "overlay reference allocation failed");

		}

		mkgui_window_destroy(win);

	} else {
		check(0, "data window creation failed");

	}
}

// [=]===^=[ test_status_colors ]===============================================================[=]
static void test_status_colors(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = {
		{ .type = MKGUI_WINDOW, .id = 1, .w = 480, .h = 320 },
		{ .type = MKGUI_COLUMN, .id = 2, .parent_id = 1 },
		{ .type = MKGUI_SPACER, .id = 3, .parent_id = 2 },
		{ .type = MKGUI_METER, .id = 4, .parent_id = 2 },
		{ .type = MKGUI_METER, .id = 5, .parent_id = 2 },
		{ .type = MKGUI_SPACER, .id = 6, .parent_id = 2 }
	};
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 6, NULL, 0, 0);
	check(win != NULL, "create status color window");

	if(win) {
		struct mkgui_theme saved = ctx->theme;
		mkgui_meter_set(win, 4, 50);
		mkgui_meter_set(win, 5, 50);
		mkgui_meter_set_zones(win, 5, 75, 90, 0xff134567, 0xff23cd45, 0xffabcdef);

		for(uint32_t dark = 0; dark < 2; ++dark) {
			struct mkgui_theme theme = dark ? default_theme() : light_theme();
			theme.accent = 0xffaf4786;
			mkgui_ctx_set_theme(ctx, theme);

			for(uint32_t severity = MKGUI_SEVERITY_INFO; severity <= MKGUI_SEVERITY_ERROR; ++severity) {
				mkgui_banner_set(win, severity, "Banner");
				mkgui_toast_ex(win, severity, "Toast", 0);
				flush_test_frame(win);
				struct mkgui_toast_slot *toast = &win->toasts[0];
				uint32_t color = severity == MKGUI_SEVERITY_INFO ? theme.accent : theme_status_color(&theme, severity);
				uint32_t background = blend_pixel(theme.widget_bg, color, 88);
				check(win->pixels[win->win_w + 1] == background, "banner background uses theme and severity");
				check(toast->w > 0 && win->pixels[(toast->y + 1) * win->win_w + toast->x + 1] == background, "toast and banner use the same background");
				mkgui_toast_clear(win);

			}

			struct mkgui_rect meter = win->rects[3];
			struct mkgui_rect custom = win->rects[4];
			check(win->pixels[(meter.y + meter.h / 2) * win->win_w + meter.x + 2] == theme_status_color(&theme, MKGUI_SEVERITY_SUCCESS), "default meter follows theme changes");
			check(win->pixels[(custom.y + custom.h / 2) * win->win_w + custom.x + 2] == 0xff134567, "explicit meter colors survive theme changes");

		}

		mkgui_ctx_set_theme(ctx, saved);
		mkgui_window_destroy(win);

	}
}

// [=]===^=[ test_split_divider ]=============================================================[=]
static void test_split_divider(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Split divider", "", 0, 320, 240, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_SPLIT_LR, 2, "", "", 1, 0, 0, 0, 0, 0),
	};
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(widgets[0]), NULL, 320, 240);

	check(win != NULL, "split divider window creation");

	if(win) {
		for(uint32_t dark = 0; dark < 2; ++dark) {
			win->theme = dark ? default_theme() : light_theme();

			for(uint32_t scale = 1; scale <= 2; ++scale) {
				mkgui_ctx_set_scale(ctx, (float)scale);
				win->split_thick = (int32_t)scale * MKGUI_SPLIT_THICK;
				win->rects[1] = (struct mkgui_rect){20, 20, 100, 80};
				render_clip_x1 = 0;
				render_clip_y1 = 0;
				render_clip_x2 = win->win_w;
				render_clip_y2 = win->win_h;

				for(uint32_t horizontal = 0; horizontal < 2; ++horizontal) {
					win->widgets[1].type = horizontal ? MKGUI_SPLIT_TB : MKGUI_SPLIT_LR;

					for(uint32_t state = 0; state < 3; ++state) {
						win->hover_id = state == 1 ? 2 : 0;
						win->press_id = state == 2 ? 2 : 0;
						draw_rect_fill(win->pixels, win->win_w, win->win_h, 0, 0, win->win_w, win->win_h, win->theme.bg);
						render_widget(win, 1);
						uint32_t color = state ? win->theme.accent : blend_pixel(win->theme.bg, win->theme.widget_border, 100);
						uint32_t mismatches = 0;

						for(int32_t offset = 0; offset < win->split_thick; ++offset) {
							int32_t x = horizontal ? 30 : 70 + offset;
							int32_t y = horizontal ? 60 + offset : 30;
							uint32_t expected = offset == win->split_thick / 2 ? color : win->theme.bg;

							mismatches += win->pixels[y * win->win_w + x] != expected;
							check(split_bar_hit(win, 1, x, y), "entire splitter gap remains draggable");

						}

						check(mismatches == 0, "split divider is one physical pixel in both themes, orientations, scales and interaction states");
						int32_t cross = (horizontal ? 60 : 70) + win->split_thick / 2;
						int32_t center = horizontal ? 70 : 60;
						uint32_t grip_color = state ? win->theme.accent : win->theme.widget_border;
						uint32_t grip_mismatches = 0;

						for(int32_t dot = -1; dot <= 1; ++dot) {
							for(int32_t y = -(int32_t)scale; y <= (int32_t)scale; ++y) {
								for(int32_t x = -(int32_t)scale; x <= (int32_t)scale; ++x) {
									int32_t px = (horizontal ? center + dot * (int32_t)scale * 4 : cross) + x;
									int32_t py = (horizontal ? cross : center + dot * (int32_t)scale * 4) + y;

									grip_mismatches += win->pixels[py * win->win_w + px] != grip_color;

								}
							}
						}

						check(grip_mismatches == 0, "three grip dots remain symmetric about the divider at each DPI and interaction state");

						for(int32_t side = -1; side <= 1; side += 2) {
							int32_t along = center + side * (int32_t)scale * 6;
							int32_t px = horizontal ? along : cross;
							int32_t py = horizontal ? cross : along;

							check(win->pixels[py * win->win_w + px] == win->theme.bg, "divider leaves clearance around the grip");

						}

						int32_t end_x = horizontal ? 20 : cross;
						int32_t end_y = horizontal ? cross : 20;

						check(win->pixels[end_y * win->win_w + end_x] == win->theme.bg, "divider is inset from the pane edge");

					}
				}
			}
		}

		mkgui_ctx_set_scale(ctx, 1.0f);
		mkgui_window_destroy(win);

	}
}

// [=]===^=[ main ]============================================================================[=]
int main(void) {
	detect_cpu();
	test_utf8();
	test_square_rectangles();
	test_image_pixels();
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		test_damage(ctx);
		test_carets(ctx);
		test_data(ctx);
		test_status_colors(ctx);
		test_split_divider(ctx);
		mkgui_ctx_destroy(ctx);

	} else {
		check(0, "context creation failed");

	}

	printf("widget rendering: %u checks, %u failures\n", checks, failures);
	return failures != 0;

}
