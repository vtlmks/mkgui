// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#ifndef _WIN32
#define _GNU_SOURCE
#endif

#include <stdint.h>
#include <stdlib.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/mman.h>
#endif

static uint32_t fail_after = UINT32_MAX;

// [=]===^=[ allocation_fails ]=================================================================[=]
static uint32_t allocation_fails(void) {
	if(fail_after != UINT32_MAX) {
		if(!fail_after) {
			return 1;

		}
		--fail_after;

	}
	return 0;

}

// [=]===^=[ checked_malloc ]===================================================================[=]
static void *checked_malloc(size_t bytes) {
	return allocation_fails() ? NULL : malloc(bytes);

}

// [=]===^=[ checked_realloc ]==================================================================[=]
static void *checked_realloc(void *memory, size_t bytes) {
	return allocation_fails() ? NULL : realloc(memory, bytes);

}

// [=]===^=[ checked_calloc ]====================================================================[=]
static void *checked_calloc(size_t count, size_t bytes) {
	return allocation_fails() ? NULL : calloc(count, bytes);

}

#ifdef _WIN32
// [=]===^=[ checked_virtual_alloc ]=============================================================[=]
static LPVOID WINAPI checked_virtual_alloc(LPVOID address, SIZE_T bytes, DWORD type, DWORD protect) {
	return allocation_fails() ? NULL : VirtualAlloc(address, bytes, type, protect);

}
#define VirtualAlloc checked_virtual_alloc
#else
// [=]===^=[ checked_mmap ]======================================================================[=]
static void *checked_mmap(void *address, size_t bytes, int protect, int flags, int descriptor, off_t offset) {
	return allocation_fails() ? MAP_FAILED : mmap(address, bytes, protect, flags, descriptor, offset);

}

// [=]===^=[ checked_mprotect ]==================================================================[=]
static int checked_mprotect(void *address, size_t bytes, int protect) {
	return allocation_fails() ? -1 : mprotect(address, bytes, protect);

}
#define mmap checked_mmap
#define mprotect checked_mprotect
#endif

#define malloc checked_malloc
#define realloc checked_realloc
#define calloc checked_calloc
#include "../mkgui.c"
#undef malloc
#undef realloc
#undef calloc
#ifdef _WIN32
#undef VirtualAlloc
#else
#undef mmap
#undef mprotect
#endif

static uint32_t failures;
static uint32_t checks;

// [=]===^=[ check ]===========================================================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		++failures;
		fprintf(stderr, "FAIL: %s\n", message);

	}
}

// [=]===^=[ capture ]==========================================================================[=]
static uint32_t capture(struct mkgui_window *win, uint32_t type) {
	struct mkgui_event event;

	for(uint32_t i = 0; i < 100; ++i) {
		if(mkgui_window_poll(win, &event) && event.type == type && event.id == 2) {
			return 1;

		}
	}
	return 0;

}

// [=]===^=[ inject ]===========================================================================[=]
static void inject(struct mkgui_window *win, uint32_t type, int32_t x, int32_t y) {
	struct mkwin_event event = {0};
	event.type = type;
	event.button = 1;
	event.x = x;
	event.y = y;
	event.popup_idx = -1;
	#ifdef _WIN32
	evq_push(win->mkwin, &event);
#else
	mkwin_deferred_push(win->mkwin, &event);
#endif

}

// [=]===^=[ check_map ]========================================================================[=]
static void check_map(struct mkgui_window *win, struct mkgui_logview_data *log, int32_t idx) {
	logview_recompute(win, log, idx);
	size_t count = log->vline_count;
	struct mkgui_logview_vline *copy = malloc(count * sizeof(*copy));

	if(copy) {
		for(size_t i = 0; i < count; ++i) {
			copy[i] = *logview_visual(log, i);

		}
		log->cached_width = -1;
		logview_recompute(win, log, idx);
		check(count == log->vline_count, "incremental wrapping matches full rebuild count");

		for(size_t i = 0; i < count && i < log->vline_count; ++i) {
			check(memcmp(copy + i, logview_visual(log, i), sizeof(*copy)) == 0, "incremental wrapping matches full rebuild rows");

		}
		free(copy);

	} else {
		check(0, "reference wrapping allocation");

	}
}

// [=]===^=[ test_history ]=====================================================================[=]
static void test_history(struct mkgui_window *win) {
	check(mkgui_logview_setup_growing(win, 2), "create growing log");
	struct mkgui_logview_data *log = find_logview_data(win, 2);
	int32_t idx = find_widget_idx(win, 2);
	char text[128];

	for(uint32_t i = 0; i < 80; ++i) {
		snprintf(text, sizeof(text), "live %u alpha beta gamma delta epsilon zeta eta theta\n", i);
		mkgui_logview_append(win, 2, text);

	}
	logview_recompute(win, log, idx);
	log->stuck_to_end = 0;
	log->scroll_y = 5 * win->row_height + 3;
	struct mkgui_logview_vline anchor = *logview_visual(log, 5);
	struct mkgui_logview_line *first = logview_get_line(log, log->line_seq_tail);
	char *stable = first->text;
	uint64_t initial_tail = log->line_seq_tail;
	log->has_selection = 1;
	log->sel_anchor_line_seq = initial_tail;
	log->sel_anchor_off = 0;
	log->sel_cursor_line_seq = initial_tail + 1;
	log->sel_cursor_off = 6;
	char before[512];
	char after[512];
	mkgui_logview_get_selection_text(win, 2, before, sizeof(before));
	mkgui_logview_append(win, 2, "\x1b[31mlive partial");
	char batch[32768];
	uint32_t used = 0;

	for(uint32_t i = 0; i < 400; ++i) {
		used += (uint32_t)snprintf(batch + used, sizeof(batch) - used, "old %u with wrapped words alpha beta gamma delta\n", i);

	}
	check(mkgui_logview_prepend_n(win, 2, batch, used, 1), "prepend history across record blocks");
	check(logview_get_line(log, initial_tail) == first && first->text == stable, "prepend preserves records and text addresses");
	check(strcmp(logview_get_line(log, log->line_seq_tail)->text, "old 0 with wrapped words alpha beta gamma delta") == 0, "history batch is oldest first");
	check(log->line_seq_tail == initial_tail - 400, "history gives earlier stable sequences");
	size_t row = (size_t)(log->scroll_y / win->row_height);
	check(logview_visual(log, row)->line_seq == anchor.line_seq && logview_visual(log, row)->src_off == anchor.src_off && log->scroll_y % win->row_height == 3, "prepend preserves viewport anchor and pixel offset");
	mkgui_logview_get_selection_text(win, 2, after, sizeof(after));
	check(strcmp(before, after) == 0, "prepend preserves selection");
	mkgui_logview_append(win, 2, " suffix\x1b[0m\n");
	struct mkgui_logview_line *last = logview_get_line(log, log->line_seq_head - 1);
	check(strcmp(last->text, "live partial suffix") == 0 && last->styles[0].fg == 0xffcc0000u, "history parser preserves live partial text and color");
	uint64_t count = mkgui_logview_get_line_count64(win, 2);
	check(!mkgui_logview_prepend(win, 2, "incomplete", 1) && count == mkgui_logview_get_line_count64(win, 2), "invalid history batch preserves transcript");
	check(!mkgui_logview_prepend(win, 2, "\x1b]unterminated\n", 1) && count == mkgui_logview_get_line_count64(win, 2), "parser mismatch preserves transcript");
	check_map(win, log, idx);
	win->rects[idx].w /= 2;
	logview_recompute(win, log, idx);
	row = (size_t)(log->scroll_y / win->row_height);
	check(logview_visual(log, row)->line_seq == anchor.line_seq, "resize anchors the same source message");
	win->rects[idx].w *= 2;
	logview_recompute(win, log, idx);
	log->scroll_y = 0;
	mkgui_logview_set_history(win, 2, 1, 10);
	check(capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "near top requests history");
	check(!capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "one history request outstanding");
	mkgui_logview_append(win, 2, "new live arrival\n");
	check(mkgui_logview_prepend(win, 2, "older response\n", 1), "history completes while live messages arrive");
	check(capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "small history batch requests more near top");
	check(mkgui_logview_prepend(win, 2, NULL, 0), "empty batch reports exhaustion");
	check(!capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "exhaustion stops history requests");
	mkgui_logview_set_history(win, 2, 1, 10);
	check(capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "history can be retried");
	mkgui_logview_set_history(win, 2, 0, 10);
	mkgui_logview_scroll_to_end(win, 2);
	mkgui_logview_append(win, 2, "follow me\n");
	logview_recompute(win, log, idx);
	check(log->scroll_y == logview_total_content_h(win, log) - (win->rects[idx].h - 2), "live arrivals follow bottom");
	check_map(win, log, idx);
	mkgui_logview_clear(win, 2);
	check(mkgui_logview_get_line_count64(win, 2) == 0 && !log->history_loading && !log->has_selection, "clear resets growing history and selection");

}

// [=]===^=[ test_resize ]======================================================================[=]
static void test_resize(struct mkgui_window *win) {
	check(mkgui_logview_setup_growing(win, 2), "create growing resize log");
	struct mkgui_logview_data *log = find_logview_data(win, 2);
	int32_t idx = find_widget_idx(win, 2);
	int32_t width = win->rects[idx].w;

	for(uint32_t i = 0; i < 80; ++i) {
		mkgui_logview_append(win, 2, "short text\n");

	}

	check(mkgui_logview_prepend(win, 2, "older text\n", 0), "prepend before fitting resize");
	log->stuck_to_end = 0;
	log->scroll_y = 5 * win->row_height + 3;
	uint64_t anchor = logview_visual(log, 5)->line_seq;
	win->rects[idx].w = width - 16;
	check_map(win, log, idx);
	check(log->vline_count == 81, "fitting resize keeps one visual row per message");
	check(logview_visual(log, (size_t)(log->scroll_y / win->row_height))->line_seq == anchor && log->scroll_y % win->row_height == 3, "fitting resize preserves viewport anchor");
	char line[514];
	memset(line, 'x', 512);
	line[512] = '\n';
	line[513] = '\0';
	mkgui_logview_append(win, 2, line);
	win->rects[idx].w = width - 32;
	check_map(win, log, idx);
	check(log->vline_count > 82, "resize includes pending live message and wraps it");
	win->rects[idx].w = 8192;
	check_map(win, log, idx);
	check(log->vline_count == 82, "widening removes wrapped continuations");
	check(mkgui_logview_prepend(win, 2, line, 0), "prepend wide history before resize");
	win->rects[idx].w = width;
	check_map(win, log, idx);
	check(log->vline_count > 83, "narrowing wraps prepended and live messages");
	win->widgets[idx].style |= MKGUI_LOGVIEW_NOWRAP;
	check_map(win, log, idx);
	check(log->vline_count == 83, "nowrap removes continuations after resize");
	win->widgets[idx].style &= ~MKGUI_LOGVIEW_NOWRAP;
	check_map(win, log, idx);
	check(log->vline_count > 83, "restoring wrapping rebuilds after nowrap");
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ test_storage ]=====================================================================[=]
static void test_storage(struct mkgui_window *win) {
	struct mkgui_logview_data *log = find_logview_data(win, 2);
	int32_t idx = find_widget_idx(win, 2);
	check(mkgui_logview_setup_growing(win, 2), "restart growing log");
	check(log->chunks->arena.committed < log->chunks->arena.reserved, "arena commits less than reservation initially");
	char line[4098];
	memset(line, 'x', sizeof(line));
	line[4096] = '\n';
	line[4097] = '\0';
	mkgui_logview_append(win, 2, line);
	struct mkgui_logview_line *first = logview_get_line(log, log->line_seq_tail);
	char *stable = first->text;

	for(uint32_t i = 0; i < 300; ++i) {
		mkgui_logview_append(win, 2, line);

	}
	check(log->chunks->next != NULL && first->text == stable, "segmented growth preserves old addresses beyond reservation");
	check(mkgui_logview_get_line_count64(win, 2) == 301, "growing storage retains every message");
	log->sel_anchor_line_seq = log->line_seq_tail;
	log->sel_cursor_line_seq = log->line_seq_tail;
	log->sel_anchor_off = 0;
	log->sel_cursor_off = 4096;
	log->has_selection = 1;
	char copy[4097];
	check(mkgui_logview_get_selection_text(win, 2, copy, sizeof(copy)) == 4096 && memcmp(copy, line, 4096) == 0, "selection preserves messages longer than old scratch buffer");
	logview_recompute(win, log, idx);
	check_map(win, log, idx);
	char colored[8192];
	uint32_t used = 0;

	for(uint32_t i = 0; i < 300; ++i) {
		used += (uint32_t)snprintf(colored + used, sizeof(colored) - used, "\x1b[38;2;%u;0;0mx", i % 256);

	}
	colored[used++] = '\n';
	mkgui_logview_append_n(win, 2, colored, used);
	struct mkgui_logview_line *styled = logview_get_line(log, log->line_seq_head - 1);
	check(styled->runs_count == 300 && styled->styles[299].start == 299 && styled->styles[299].fg == 0xff2b0000u, "growing storage retains more than 256 style spans per message");
	logview_recompute(win, log, idx);
	win->focus_id = 2;
	struct mkgui_event event = {0};
	handle_logview_key(win, &event, MKGUI_KEY_HOME, 0, NULL, 0);
	check(log->scroll_y == 0 && !log->stuck_to_end, "Home scrolls to history");
	handle_logview_key(win, &event, MKGUI_KEY_END, 0, NULL, 0);
	check(log->stuck_to_end && log->scroll_y > 0, "End resumes live following");
	size_t saved_count = log->vline_count;
	log->vline_count = (size_t)INT32_MAX / (uint32_t)win->row_height + 200;
	check(logview_total_content_h(win, log) > INT32_MAX, "content height exceeds signed 32-bit pixels");
	logview_sb_drag(win, (uint32_t)idx, log, win->rects[idx].y + win->rects[idx].h - 2, 0);
	check(log->scroll_y > INT32_MAX, "scrollbar reaches content beyond signed 32-bit pixels");
	log->vline_count = saved_count;
	mkgui_logview_setup(win, 2, 4, 64);

	for(uint32_t i = 0; i < 20; ++i) {
		mkgui_logview_append(win, 2, "https://example.org\n");

	}
	check(mkgui_logview_get_line_count(win, 2) <= 4, "bounded mode still evicts");
	check(!mkgui_logview_prepend(win, 2, "older\n", 1), "bounded mode rejects prepending");
	check_map(win, log, idx);

}

// [=]===^=[ test_history_failures ]=============================================================[=]
static void test_history_failures(struct mkgui_window *win) {
	uint32_t succeeded = 0;
	uint32_t rejected = 0;

	for(uint32_t attempt = 0; attempt < 40 && !succeeded; ++attempt) {
		check(mkgui_logview_setup_growing(win, 2), "prepare allocation failure test");
		mkgui_logview_append(win, 2, "existing message\n");
		struct mkgui_logview_data *log = find_logview_data(win, 2);
		logview_recompute(win, log, find_widget_idx(win, 2));
		uint64_t tail = log->line_seq_tail;
		char *text = logview_get_line(log, tail)->text;
		log->history_loading = 1;
		log->has_selection = 1;
		log->sel_anchor_line_seq = tail;
		log->sel_anchor_off = 0;
		log->sel_cursor_line_seq = tail;
		log->sel_cursor_off = 8;
		fail_after = attempt;
		uint32_t added = mkgui_logview_prepend(win, 2, "older one\nolder two\n", 0);
		fail_after = UINT32_MAX;

		if(added) {
			succeeded = 1;
			check(mkgui_logview_get_line_count64(win, 2) == 3 && !log->history_loading, "successful retry publishes batch and completes request");

		} else {
			++rejected;
			check(mkgui_logview_get_line_count64(win, 2) == 1 && log->line_seq_tail == tail && logview_get_line(log, tail)->text == text, "allocation failure leaves transcript unchanged");
			check(log->has_selection && log->sel_anchor_line_seq == tail && log->history_loading, "allocation failure preserves selection and pending request");
			check_map(win, log, find_widget_idx(win, 2));

		}
	}
	check(succeeded && rejected >= 5, "exercise parser, record, and wrapping allocation failures");
	fail_after = 0;
	mkgui_logview_clear(win, 2);
	fail_after = UINT32_MAX;
	check(mkgui_logview_get_line_count64(win, 2) == 0, "clear succeeds without allocating");

}

// [=]===^=[ test_links ]=======================================================================[=]
static void test_links(struct mkgui_window *win) {
	check(mkgui_logview_setup_growing(win, 2), "create link log");
	mkgui_logview_append(win, 2, "see (https://example.org/a(b)?q=123), and ircs://irc.example/#chat.\n");
	struct mkgui_logview_data *log = find_logview_data(win, 2);
	struct mkgui_logview_line *line = logview_get_line(log, log->line_seq_tail);
	check(line->link_count == 2, "links detected when message is committed");
	check(strncmp(line->text + line->links[0].start, "https://", 8) == 0 && line->text[line->links[0].end - 1] == '3', "URL excludes enclosing and trailing punctuation");
	int32_t idx = find_widget_idx(win, 2);
	logview_recompute(win, log, idx);
	int32_t x = win->rects[idx].x + sc(win, 4) + text_width(win, "see (") + 1;
	int32_t y = win->rects[idx].y + 1 + win->row_height / 2;
	inject(win, MKWIN_EV_BUTTON_PRESS, x, y);
	check(capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED), "link press keeps line click event");
	inject(win, MKWIN_EV_BUTTON_RELEASE, x, y);
	check(capture(win, MKGUI_EVENT_LOGVIEW_LINK_CLICKED), "release emits link event");
	check(mkgui_logview_get_clicked_link(win, 2) && strcmp(mkgui_logview_get_clicked_link(win, 2), "https://example.org/a(b)?q=123") == 0, "link event exposes complete URL");
	inject(win, MKWIN_EV_BUTTON_PRESS, x, y);
	capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);
	inject(win, MKWIN_EV_MOTION, x + 30, y);
	capture(win, MKGUI_EVENT_NONE);
	inject(win, MKWIN_EV_BUTTON_RELEASE, x + 30, y);
	check(!capture(win, MKGUI_EVENT_LOGVIEW_LINK_CLICKED) && log->has_selection, "drag selects URL without activation");
	mkgui_logview_clear(win, 2);
	mkgui_logview_append(win, 2, "\x1b[32mhttps://example.org/very/long/path/that/wraps/onto/several/rows\x1b[0m\n");
	win->rects[idx].w = 150;
	logview_recompute(win, log, idx);
	check(log->vline_count > 1, "URL wraps over multiple visual rows");
	log->stuck_to_end = 0;
	log->scroll_y = win->row_height;
	x = win->rects[idx].x + sc(win, 4) + 1;
	y = win->rects[idx].y + 1 + win->row_height / 2;
	inject(win, MKWIN_EV_BUTTON_PRESS, x, y);
	capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);
	inject(win, MKWIN_EV_BUTTON_RELEASE, x, y);
	check(capture(win, MKGUI_EVENT_LOGVIEW_LINK_CLICKED), "wrapped URL continuation activates");
	check(mkgui_logview_get_clicked_link(win, 2) && strcmp(mkgui_logview_get_clicked_link(win, 2), "https://example.org/very/long/path/that/wraps/onto/several/rows") == 0, "wrapped link returns the entire unstyled URL");
	mkgui_flush(win);

}

// [=]===^=[ test_selection_fonts ]=============================================================[=]
static void test_selection_fonts(struct mkgui_window *win) {
	char *text = "Plain line with no ANSI; word wrap will reflow this if the widget is narrow enough to need it. More text makes a third wrapped row.\n";
	int32_t idx = find_widget_idx(win, 2);

	for(uint32_t growing = 0; growing < 2; ++growing) {
		for(uint32_t size = 13; size <= 21; size += 8) {
			uint32_t font = mkgui_font_load(win->ctx, "monospace", (float)size, 0);
			check(font && mkgui_widget_set_font(win, 2, font), "assign selection test's independent log font");

			if(growing) {
				check(mkgui_logview_setup_growing(win, 2), "prepare growing selection test");

			} else {
				mkgui_logview_setup(win, 2, 100, 32768);

			}

			mkgui_logview_append(win, 2, text);
			layout_widgets(win);
			struct mkgui_logview_data *log = find_logview_data(win, 2);
			logview_recompute(win, log, idx);
			log->stuck_to_end = 0;
			log->scroll_y = 0;
			uint32_t row_height = (uint32_t)log->cached_row_h;
			check(log->vline_count > 1, "selection fixture wraps across visual rows");

			for(uint32_t row = 0; row < 3 && row < log->vline_count; ++row) {
				struct mkgui_logview_vline visual = *logview_visual(log, row);
				struct mkgui_logview_line *line = logview_get_line(log, visual.line_seq);
				char *source = logview_text_at(log, line);
				dirty_all(win);
				render_widgets(win);
				struct mkgui_text_layout *layout = NULL;

				for(uint32_t i = 0; i < text_cmd_count; ++i) {
					if(text_cmds[i].font->resource->id == font && text_cmds[i].layout->length == visual.len && memcmp(text_cmds[i].layout->text, source + visual.src_off, visual.len) == 0) {
						layout = text_cmds[i].layout;
						++layout->references;
						break;

					}
				}

				check(layout != NULL, "capture the layout actually used to draw the selected row");
				flush_text(win);

				if(!layout) {
					continue;

				}

				int32_t x = win->rects[idx].x + sc(win, 4) - log->scroll_x;
				int32_t y = win->rects[idx].y + 1 + (int32_t)(row * row_height + row_height / 2);
				inject(win, MKWIN_EV_BUTTON_PRESS, x, y);
				check(capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED), "begin selection through the event loop");
				check(log->sel_anchor_line_seq == visual.line_seq && log->sel_anchor_off == visual.src_off, "selection anchor matches the first character of a wrapped row");
				uint32_t last = 0;

				for(uint32_t i = 1; i < layout->stop_count; ++i) {
					uint32_t offset = layout->stops[i].offset;
					int32_t mouse_x = x + text_cursor(layout, offset);

					if(mouse_x >= win->rects[idx].x + win->rects[idx].w - win->scrollbar_w - 2) {
						break;

					}

					inject(win, MKWIN_EV_MOTION, mouse_x, y);
					capture(win, MKGUI_EVENT_NONE);
					check(log->sel_cursor_line_seq == visual.line_seq && log->sel_cursor_off == visual.src_off + offset, "drag endpoint follows each rendered character without accumulating drift");
					char selected[512];
					uint32_t copied = mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
					check(copied == offset && memcmp(selected, source + visual.src_off, offset) == 0, "copied selection matches the characters covered by the mouse");
					last = i;

				}

				for(uint32_t i = last; i > 0; --i) {
					uint32_t offset = layout->stops[i - 1].offset;
					inject(win, MKWIN_EV_MOTION, x + text_cursor(layout, offset), y);
					capture(win, MKGUI_EVENT_NONE);
					check(log->sel_cursor_off == visual.src_off + offset, "reverse drag tracks the same rendered positions");

				}

				inject(win, MKWIN_EV_BUTTON_RELEASE, x, y);
				capture(win, MKGUI_EVENT_NONE);
				text_layout_release(layout);

			}

			int32_t first_x = win->rects[idx].x + sc(win, 4);
			int32_t first_y = win->rects[idx].y + 1 + (int32_t)row_height / 2;
			inject(win, MKWIN_EV_BUTTON_PRESS, first_x, first_y);
			capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);
			inject(win, MKWIN_EV_MOTION, first_x, win->rects[idx].y + win->rects[idx].h - 3);
			capture(win, MKGUI_EVENT_NONE);
			check(log->sel_cursor_off == logview_get_line(log, log->line_seq_head - 1)->len, "drag below the last wrapped row selects exactly to the message end");
			inject(win, MKWIN_EV_BUTTON_RELEASE, first_x, first_y);
			capture(win, MKGUI_EVENT_NONE);

			for(uint32_t i = 0; i < 20; ++i) {
				mkgui_logview_append(win, 2, "Another line for drag autoscroll.\n");

			}

			logview_recompute(win, log, idx);
			log->scroll_y = 0;
			log->stuck_to_end = 0;
			int32_t x = win->rects[idx].x + sc(win, 4);
			int32_t y = win->rects[idx].y + 1 + (int32_t)row_height / 2;
			inject(win, MKWIN_EV_BUTTON_PRESS, x, y);
			capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);
			inject(win, MKWIN_EV_MOTION, x, win->rects[idx].y + win->rects[idx].h + 1);
			capture(win, MKGUI_EVENT_NONE);
			check(log->scroll_y == row_height, "drag autoscroll uses the log font's row height");
			inject(win, MKWIN_EV_BUTTON_RELEASE, x, y);
			capture(win, MKGUI_EVENT_NONE);

		}
	}

	mkgui_widget_set_font(win, 2, 0);
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ main ]=============================================================================[=]
int main(void) {
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		struct mkgui_widget widgets[] = {MKGUI_W(MKGUI_WINDOW, 1, "Logview tests", "", 0, 480, 300, 0, 0, 0), MKGUI_W(MKGUI_LOGVIEW, 2, "", "", 1, 0, 0, 0, 0, 0)};
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);

		if(win) {
			layout_widgets(win);
			test_history(win);
			test_resize(win);
			test_storage(win);
			test_history_failures(win);
			test_links(win);
			test_selection_fonts(win);
			mkgui_window_destroy(win);

		} else {
			check(0, "create test window");

		}
		mkgui_ctx_destroy(ctx);

	} else {
		check(0, "create context");

	}
	printf("logview: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;

}
