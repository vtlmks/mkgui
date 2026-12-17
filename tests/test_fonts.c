// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#include "../mkgui.c"

static uint32_t checks;
static uint32_t failures;

// [=]===^=[ check ]============================================================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		++failures;
		fprintf(stderr, "FAIL: %s\n", message);

	}
}

// [=]===^=[ test_layout ]======================================================================[=]
static void test_layout(struct mkgui_window *win) {
	char *samples[] = {"ASCII text", "caf\xc3\xa9", "a\xcc\x88", "\xe2\x94\x8c\xe2\x94\x80\xe2\x94\x90", "\xe4\xb8\xad\xe6\x96\x87", "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85", "abc \xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d 123", "\xf0\x9f\x98\x80", "bad \xed\xa0\x80"};

	for(size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); ++i) {
		char *text = samples[i];
		uint32_t length = (uint32_t)strlen(text);
		struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);
		check(layout != NULL, "shape Unicode sample");

		if(layout) {
			check(layout->width > 0 && layout->glyph_count > 0, "Unicode sample has glyphs and measured extent");
			check(layout->stops[0].offset == 0 && layout->stops[layout->stop_count - 1].offset == length, "caret map covers complete UTF-8 source");

			for(uint32_t j = 1; j < layout->stop_count; ++j) {
				uint32_t offset = layout->stops[j].offset;
				check(offset > layout->stops[j - 1].offset && (i + 1 == sizeof(samples) / sizeof(samples[0]) || offset == length || ((uint8_t)text[offset] & 0xc0) != 0x80), "caret stops preserve UTF-8 boundaries");

			}

			text_layout_release(layout);

		}
	}

	char *trailing[] = {"word ", "word   ", "   ", "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d   "};

	for(uint32_t i = 0; i < sizeof(trailing) / sizeof(trailing[0]); ++i) {
		uint32_t length = (uint32_t)strlen(trailing[i]);
		struct mkgui_text_layout *layout = text_layout_acquire(win->font, trailing[i], length);
		check(layout != NULL, "layout includes trailing whitespace");

		if(layout) {
			int32_t end = text_cursor(layout, length);
			check(end != text_cursor(layout, length - 1), "trailing spaces retain distinct caret positions");
			check(text_hit(layout, end) == length, "hit testing reaches the end of trailing whitespace");
			text_layout_release(layout);

		}
	}

	char *combining = "a\xcc\x88";
	check(text_character_step(win, combining, 0, 1) == 3, "right movement keeps combining sequence together");
	check(text_character_step(win, combining, 3, -1) == 0, "left movement keeps combining sequence together");
	char edit[32] = "x\xf0\x9f\x98\x80";
	struct mkgui_text_edit state = {edit, sizeof(edit), 5, 5, 5, 0};
	check(textedit_erase(win, &state, MKGUI_KEY_BACKSPACE, NULL) && strcmp(edit, "x") == 0 && state.cursor == 1, "backspace removes supplementary character as one unit");
	memcpy(edit, combining, 4);
	state.cursor = state.sel_start = state.sel_end = 3;
	check(textedit_erase(win, &state, MKGUI_KEY_BACKSPACE, NULL) && edit[0] == 0, "backspace removes complete combining sequence");
	char masked[32];
	textedit_password_mask(win, "a\xcc\x88\xf0\x9f\x98\x80", masked, sizeof(masked));
	check(strcmp(masked, "**") == 0, "password masking counts grapheme clusters");
	uint32_t length = 4096;
	char *long_text = malloc(length + 1);

	if(long_text) {
		memset(long_text, 'W', length);
		long_text[length] = '\0';
		struct mkgui_text_layout *layout = text_layout_acquire(win->font, long_text, length);
		check(layout && layout->length == length && layout->glyph_count == length, "long text survives the former text command limit");
		text_layout_release(layout);
		free(long_text);

	}
}

#ifndef _WIN32
// [=]===^=[ test_hinted_spacing ]==============================================================[=]
static void test_hinted_spacing(struct mkgui_window *win) {
	struct mkgui_text_layout *browse = text_layout_acquire(win->font, "Browse Icons", 12);
	struct mkgui_text_layout *icons = text_layout_acquire(win->font, "Icons + Text", 12);
	check(browse && icons, "shape demo labels for spacing checks");

	if(browse && icons) {
		int32_t first = text_pixel(browse->glyphs[8].x) - text_pixel(browse->glyphs[7].x);
		int32_t second = text_pixel(icons->glyphs[1].x) - text_pixel(icons->glyphs[0].x);
		check(first == second, "Ic spacing is independent of its position in the demo label");

		for(uint32_t i = 0; i < browse->glyph_count; ++i) {
			struct mkgui_text_glyph *glyph = &browse->glyphs[i];
			FT_Face face = glyph->face->native->face;
			FT_Load_Glyph(face, glyph->index, FT_LOAD_DEFAULT | (FT_IS_SCALABLE(face) ? FT_LOAD_NO_BITMAP : 0));
			check(hb_font_get_glyph_h_advance(glyph->face->shaper, glyph->index) == face->glyph->advance.x, "shaping advances match the rasterizer's hinted metrics");

		}
	}

	text_layout_release(browse);
	text_layout_release(icons);

}
#endif

// [=]===^=[ test_layout_cache ]================================================================[=]
static void test_layout_cache(struct mkgui_window *win) {
	char colliding[5][64];
	uint32_t found = 0;

	for(uint32_t candidate = 0; candidate < 100000 && found < 5; ++candidate) {
		char text[64];
		uint32_t length = (uint32_t)snprintf(text, sizeof(text), "Line %06u: text cache collision", candidate);
		uint32_t hash = 2166136261u;

		for(uint32_t i = 0; i < length; ++i) {
			hash = (hash ^ (uint8_t)text[i]) * 16777619u;

		}

		if(hash % 1024 == 0) {
			memcpy(colliding[found++], text, length + 1);

		}
	}

	check(found == 5, "prepare colliding visible lines");

	if(found != 5) {
		return;

	}

	struct mkgui_text_layout *held[4];

	for(uint32_t i = 0; i < 4; ++i) {
		held[i] = text_layout_acquire(win->font, colliding[i], (uint32_t)strlen(colliding[i]));

	}

	for(uint32_t repeat = 0; repeat < 3; ++repeat) {
		for(uint32_t i = 0; i < 4; ++i) {
			struct mkgui_text_layout *layout = text_layout_acquire(win->font, colliding[i], (uint32_t)strlen(colliding[i]));
			check(layout && layout == held[i], "colliding visible lines reuse their shaped layouts");
			text_layout_release(layout);

		}
	}

	struct mkgui_text_layout *replacement = text_layout_acquire(win->font, colliding[4], (uint32_t)strlen(colliding[4]));
	check(replacement && strcmp(replacement->text, colliding[4]) == 0, "cache eviction installs the replacement source");
	text_layout_release(replacement);

	for(uint32_t i = 0; i < 4; ++i) {
		struct mkgui_text_layout *layout = text_layout_acquire(win->font, colliding[i], (uint32_t)strlen(colliding[i]));
		check(held[i] && layout && strcmp(held[i]->text, colliding[i]) == 0 && held[i]->width == layout->width && text_cursor(held[i], held[i]->length) == text_cursor(layout, layout->length), "retained drawing commands survive cache eviction");
		text_layout_release(layout);
		text_layout_release(held[i]);

	}
}

// [=]===^=[ test_log_text ]====================================================================[=]
static void test_log_text(struct mkgui_window *win) {
	mkgui_logview_setup_growing(win, 2);
	mkgui_logview_append(win, 2, "\x1b[1m\x1b[35mbold magenta\x1b[22m normal\x1b[0m\n");
	layout_widgets(win);
	dirty_all(win);
	render_widgets(win);
	struct mkgui_logview_data *log = find_logview_data(win, 2);
	struct mkgui_logview_line *line = logview_get_line(log, log->line_seq_tail);
	check(line && logview_get_run(log, line, 0)->flags == MKGUI_FONT_BOLD, "SGR bold survives subsequent colour changes");
	struct mkgui_text_layout *layout = logview_layout(win, log, line, 0, line->len);
	check(layout && layout->style_count == 2 && layout->styles[0].flags == MKGUI_FONT_BOLD && layout->styles[1].flags == 0, "SGR 22 returns to normal font weight");

	if(layout) {
		struct mkgui_text_layout *plain = text_layout_acquire(win->font, line->text, line->len);
		check(layout->glyphs[0].face != plain->glyphs[0].face, "bold uses a separate font face");
		text_layout_release(plain);
		struct mkgui_font_image *image = font_image(win->font, layout->glyphs[0].face, layout->glyphs[0].index);
		uint32_t antialiased = 0;

		for(int32_t i = 0; i < image->glyph.width * image->glyph.height; ++i) {
			uint8_t alpha = win->font->atlas.base[image->glyph.atlas_offset + (uint32_t)i];
			antialiased += alpha > 0 && alpha < 255;

		}

		check(antialiased > 0, "bold glyph mask contains antialiased coverage");
		uint32_t coverage[64] = {0};

		for(uint32_t i = 0; i < text_cmd_count; ++i) {
			if(text_cmds[i].layout == layout) {
				for(uint32_t j = text_cmds[i].start; j < text_cmds[i].end && j < 64; ++j) {
					++coverage[j];

				}
			}
		}

		uint32_t single_pass = 1;

		for(uint32_t i = 0; i < line->len; ++i) {
			single_pass &= coverage[i] == 1;

		}

		check(single_pass, "coloured log glyphs are submitted exactly once");
		text_layout_release(layout);

	}

	flush_text(win);
	char *text = "office caf\xc3\xa9";
	layout = text_layout_acquire(win->font, text, (uint32_t)strlen(text));
	uint32_t pixels[2][128 * 64];
	memset(pixels, 0x28, sizeof(pixels));
	draw_text_sw(win->font, layout, pixels[0], 128, 4, 4, 0xffe060d0, 0, 0, 128, 64, 0, layout->length);
	draw_text_sw(win->font, layout, pixels[1], 128, 4, 4, 0xffe060d0, 0, 0, 128, 64, 0, 2);
	draw_text_sw(win->font, layout, pixels[1], 128, 4, 4, 0xffe060d0, 0, 0, 128, 64, 2, layout->length);
	check(memcmp(pixels[0], pixels[1], sizeof(pixels[0])) == 0, "partitioning a ligature preserves antialiased pixels");
	text_layout_release(layout);
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ test_native_text ]=================================================================[=]
static void test_native_text(struct mkgui_window *win) {
#ifdef _WIN32
	struct mkwin_event event;

	while(evq_pop(win->mkwin, &event)) {
	}

	SendMessageW(win->mkwin->hwnd, WM_CHAR, 0x00e9, 0);
	check(evq_pop(win->mkwin, &event) && event.text_len == 2 && strcmp(event.text, "\xc3\xa9") == 0, "WM_CHAR converts BMP input to UTF-8");
	SendMessageW(win->mkwin->hwnd, WM_CHAR, 0xd83d, 0);
	check(!evq_pop(win->mkwin, &event), "high surrogate waits for the low surrogate");
	SendMessageW(win->mkwin->hwnd, WM_CHAR, 0xde00, 0);
	check(evq_pop(win->mkwin, &event) && event.text_len == 4 && strcmp(event.text, "\xf0\x9f\x98\x80") == 0, "WM_CHAR combines supplementary input");
	SendMessageW(win->mkwin->hwnd, WM_CHAR, 0xd83d, 0);
	SendMessageW(win->mkwin->hwnd, WM_CHAR, 'a', 0);
	check(evq_pop(win->mkwin, &event) && strcmp(event.text, "\xef\xbf\xbd" "a") == 0, "unpaired surrogate preserves subsequent input");
	mkwin_set_title(win->mkwin, "caf\xc3\xa9 \xf0\x9f\x98\x80");
	WCHAR title[64];
	GetWindowTextW(win->mkwin->hwnd, title, 64);
	check(title[3] == 0x00e9 && title[5] == 0xd83d && title[6] == 0xde00, "window title preserves Unicode");
#else
	char source[210];

	for(uint32_t i = 0; i < 35; ++i) {
		memcpy(source + i * 6, "\xc3\xa9\xf0\x9f\x98\x80", 6);

	}

	struct mkwin_text_input *input = calloc(1, sizeof(*input) + sizeof(source));
	input->length = sizeof(source);
	input->keysym = 123;
	input->popup_idx = -1;
	memcpy(input->text, source, sizeof(source));
	win->mkwin->input_head = win->mkwin->input_tail = input;
	char received[sizeof(source)];
	uint32_t used = 0;
	struct mkwin_event event;

	while(mkwin_input_chunk(win->mkwin, &event)) {
		check(event.text_len > 0 && event.text_len < (int32_t)sizeof(event.text) && ((uint8_t)event.text[0] & 0xc0) != 0x80, "XIM chunks preserve UTF-8 boundaries");
		check(event.keysym == (used ? 0u : 123u) && event.popup_idx == -1, "XIM chunks preserve key metadata without repeating the key");
		memcpy(received + used, event.text, (uint32_t)event.text_len);
		used += (uint32_t)event.text_len;

	}

	check(used == sizeof(source) && memcmp(source, received, used) == 0 && !win->mkwin->input_tail, "long XIM commit is complete and releases queued storage");
#endif
}

// [=]===^=[ test_context_fonts ]===============================================================[=]
static void test_context_fonts(struct mkgui_window *win) {
	struct mkgui_widget widgets[] = {MKGUI_W(MKGUI_WINDOW, 1, "Other window", "", 0, 320, 240, 0, 0, 0), MKGUI_W(MKGUI_LABEL, 2, "Monospace", "", 1, 0, 0, 0, 0, 0)};
	struct mkgui_window *other = mkgui_window_create(win->ctx, win, widgets, 2, NULL, 320, 240);

	if(other) {
		uint32_t font = mkgui_font_load(win->ctx, "monospace", 20, 0);
		check(font != 0 && mkgui_widget_set_font(other, 2, font), "second window has an independent widget font");
		layout_widgets(other);
		render_widgets(other);
		flush_text(other);
		mkgui_window_destroy(other);
		dirty_all(win);
		render_widgets(win);
		check(text_cmd_count > 0 && text_font == win->font, "closing another window preserves rendering and the surviving window font");
		flush_text(win);

	} else {
		check(0, "create second font window");

	}
}

// [=]===^=[ test_fonts ]=======================================================================[=]
static void test_fonts(struct mkgui_window *win) {
	struct mkgui_ctx *ctx = win->ctx;
	uint32_t mono = mkgui_font_load(ctx, "monospace", 18, 0);
	uint32_t heading = mkgui_font_load(ctx, NULL, 25, MKGUI_FONT_BOLD);
	check(mono != 0 && heading != 0 && mono != heading, "load independent fonts");
	check(mkgui_font_load(ctx, "monospace", 18, 0) == mono, "share matching font resources");
	struct mkgui_font_metrics metrics;
	check(mkgui_font_get_metrics(ctx, mono, &metrics) && metrics.monospaced && metrics.cell_width > 0, "query monospace metrics");
	check(mkgui_widget_set_font(win, 2, mono), "assign logview font");
	check(mkgui_widget_set_font(win, 3, heading), "assign label font");
	check(!mkgui_widget_set_font(win, 3, UINT32_MAX), "reject unknown font handle");
	check(mkgui_widget_get_font(win, 2) == mono && mkgui_widget_get_font(win, 3) == heading, "retain independent widget font selections");
	mkgui_logview_setup_growing(win, 2);
	mkgui_logview_append(win, 2, "\x1b[32mPeter\x1b[0m: caf\xc3\xa9 a\xcc\x88 \xe2\x94\x80 https://example.org\n");
	layout_widgets(win);
	dirty_all(win);
	render_widgets(win);
	uint32_t found_mono = 0;
	uint32_t found_heading = 0;

	for(uint32_t i = 0; i < text_cmd_count; ++i) {
		found_mono |= text_cmds[i].font->resource->id == mono;
		found_heading |= text_cmds[i].font->resource->id == heading;

	}

	check(found_mono && found_heading, "queued commands preserve different font selections");
	flush_text(win);
	check(text_cmd_count == 0, "flush releases queued text layouts");
	struct mkgui_logview_data *log = find_logview_data(win, 2);
	uint32_t generation = log->measure_generation;
	check(mkgui_widget_set_font(win, 2, heading), "change font at runtime");
	logview_recompute(win, log, find_widget_idx(win, 2));
	check(log->measure_generation != generation && log->measured_font->resource->id == heading, "font changes invalidate log measurements");
	check(mkgui_widget_set_font(win, 3, 0), "restore inherited UI font");
	check(mkgui_ctx_set_font(ctx, mono), "change default UI font");
	check(win->font->resource->id == mono, "window adopts context default font");
	uint32_t count = mkgui_logview_get_line_count(win, 2);
	mkgui_ctx_set_scale(ctx, 1.5f);
	check(win->font->pixel_size == 27 && mkgui_logview_get_line_count(win, 2) == count, "scaling updates font metrics and preserves content");

}

// [=]===^=[ main ]=============================================================================[=]
int main(void) {
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		struct mkgui_widget widgets[] = {MKGUI_W(MKGUI_WINDOW, 1, "Fonts", "", 0, 640, 480, 0, 0, 0), MKGUI_W(MKGUI_COLUMN, 4, "", "", 1, 0, 0, 0, 0, 0), MKGUI_W(MKGUI_LABEL, 3, "Unicode fonts", "", 4, 0, 0, 0, 0, 0), MKGUI_W(MKGUI_LOGVIEW, 2, "", "", 4, 0, 0, 0, 0, 1)};
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 640, 480);

		if(win) {
			uint32_t pixel;
			fill_pixels(&pixel, 1, 0);

			if(blend_glyph == blend_glyph_avx2) {
				uint8_t coverage[32 * 16];
				uint32_t expected[40 * 18];
				uint32_t actual[40 * 18];

				for(uint32_t i = 0; i < sizeof(coverage); ++i) {
					coverage[i] = (uint8_t)(i * 73);

				}

				for(int32_t width = 1; width <= 32; ++width) {
					for(uint32_t i = 0; i < 40 * 18; ++i) {
						expected[i] = i * 2654435761u;

					}

					memcpy(actual, expected, sizeof(actual));
					blend_glyph_sse2(expected, 40, coverage, 32, 0, 16, 32 - width, 32, 3, 1, 0x00d5001c, 0x0000a300);
					blend_glyph_avx2(actual, 40, coverage, 32, 0, 16, 32 - width, 32, 3, 1, 0x00d5001c, 0x0000a300);
					check(!memcmp(expected, actual, sizeof(actual)), "AVX2 clipped glyphs match SSE2 including alpha and untouched pixels");

				}
			}

			test_native_text(win);
			test_layout(win);
			test_layout_cache(win);
#ifndef _WIN32
			test_hinted_spacing(win);
#endif
			test_log_text(win);
			test_context_fonts(win);
			test_fonts(win);
			mkgui_window_destroy(win);

		} else {
			check(0, "create font test window");

		}

		mkgui_ctx_destroy(ctx);

	} else {
		check(0, "create font test context");

	}

	printf("fonts: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;

}
