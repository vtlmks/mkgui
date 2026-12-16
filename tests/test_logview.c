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

// [=]===^=[ inject_key ]==================================================================[=]
static void inject_key(struct mkgui_window *win, uint32_t modifiers, uint32_t keysym) {
	struct mkwin_event event = {0};
	event.type = MKWIN_EV_KEY;
	event.keysym = keysym;
	event.keymod = modifiers;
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
	mkgui_logview_set_history(win, 2, 1, 10);
	check(win->history_count == 1, "repeated history setup counts the log once");
	check(capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "near top requests history");
	check(!win->history_count, "pending request suspends history polling");
	check(!capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "one history request outstanding");
	mkgui_logview_append(win, 2, "new live arrival\n");
	check(mkgui_logview_prepend(win, 2, "older response\n", 1), "history completes while live messages arrive");
	check(capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "small history batch requests more near top");
	check(mkgui_logview_prepend(win, 2, NULL, 0), "empty batch reports exhaustion");
	check(!capture(win, MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST), "exhaustion stops history requests");
	check(!win->history_count, "exhausted history leaves no ready views");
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

// [=]===^=[ test_selection_bidi ]==============================================================[=]
static void test_selection_bidi(struct mkgui_window *win) {
	char *samples[] = {"abc \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 xyz", "abc \xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d xyz", "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85", "UTF-8: caf\xc3\xa9, a\xcc\x88, \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85, \xf0\x9f\x98\x80"};
	int32_t idx = find_widget_idx(win, 2);

	for(uint32_t growing = 0; growing < 2; ++growing) {
		for(uint32_t mono = 0; mono < 2; ++mono) {
			uint32_t font = mono ? mkgui_font_load(win->ctx, "monospace", 13.0f, 0) : 0;
			check(mkgui_widget_set_font(win, 2, font), "set bidirectional selection font");
			__attribute__((cleanup(font_scope_leave)))
			struct mkgui_font_scope scope = font_scope_for_id(win, 2);

			for(uint32_t sample = 0; sample < sizeof(samples) / sizeof(samples[0]); ++sample) {
				if(growing) {
					check(mkgui_logview_setup_growing(win, 2), "prepare growing bidirectional selection");

				} else {
					mkgui_logview_setup(win, 2, 100, 32768);

				}

				mkgui_logview_append(win, 2, samples[sample]);
				mkgui_logview_append(win, 2, "\n");
				layout_widgets(win);
				struct mkgui_logview_data *log = find_logview_data(win, 2);
				logview_recompute(win, log, idx);
				log->scroll_y = 0;
				struct mkgui_logview_line *line = logview_get_line(log, log->line_seq_tail);
				struct mkgui_text_layout *layout = logview_layout(win, log, line, 0, line->len);
				check(layout != NULL, "shape bidirectional selection line");

				if(!layout) {
					continue;

				}

				uint32_t start = sample == 2 ? 0 : sample == 3 ? 19 : 4;
				uint32_t end = start + 8;
				int32_t left = text_pixel(layout->stops[text_stop_index(layout, end)].before) + 1;
				int32_t right = text_pixel(layout->stops[text_stop_index(layout, start)].after) - 1;
				check(left < right, "RTL run has reversed logical edges");
				check(text_hit(layout, left) == end && text_hit(layout, right) == start, "hit testing uses the RTL side of both run boundaries");
				int32_t x = win->rects[idx].x + sc(win, 4);
				int32_t y = win->rects[idx].y + 1 + win->row_height / 2;

				for(uint32_t reverse = 0; reverse < 2; ++reverse) {
					int32_t anchor = reverse ? right : left;
					int32_t cursor = reverse ? left : right;
					inject(win, MKWIN_EV_BUTTON_PRESS, x + anchor, y);
					check(capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED), "begin RTL selection through the event loop");
					inject(win, MKWIN_EV_MOTION, x + cursor, y);
					capture(win, MKGUI_EVENT_NONE);
					check(log->sel_anchor_off == (reverse ? start : end) && log->sel_cursor_off == (reverse ? end : start), "RTL drag tracks the word from either visual direction");
					char selected[64];
					uint32_t copied = mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
					check(copied == end - start && memcmp(selected, samples[sample] + start, copied) == 0, "RTL selection copies the word in logical UTF-8 order");
					uint32_t position = 0;
					int32_t span_left = 0;
					int32_t span_right = 0;
					check(text_span_next(layout, start, end, &position, &span_left, &span_right) && span_left <= left && span_right >= right, "RTL selection highlight covers the dragged word");
					check(!text_span_next(layout, start, end, &position, &span_left, &span_right), "RTL word highlight excludes adjacent LTR text");
					inject(win, MKWIN_EV_BUTTON_RELEASE, x + cursor, y);
					capture(win, MKGUI_EVENT_NONE);

				}

				uint32_t middle = text_stop_index(layout, start) + 2;
				uint32_t anchor_offset = layout->stops[middle].offset;
				int32_t anchor_x = text_pixel(layout->stops[middle].after);
				int32_t margin = mono ? 2 : 1;

				for(int32_t direction = -1; direction <= 1; direction += 2) {
					int32_t edge = direction < 0 ? left - 1 : right + 1;
					inject(win, MKWIN_EV_BUTTON_PRESS, x + anchor_x, y);
					capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);

					for(int32_t cursor = anchor_x + direction; direction < 0 ? cursor >= edge - margin : cursor <= edge + margin; cursor += direction) {
						inject(win, MKWIN_EV_MOTION, x + cursor, y);
						capture(win, MKGUI_EVENT_NONE);
						check(log->sel_anchor_off == anchor_offset && log->sel_cursor_off >= start && log->sel_cursor_off <= end, "drag from the middle retains the RTL run through its boundary");

						if(log->has_selection) {
							uint32_t lo = log->sel_cursor_off < anchor_offset ? log->sel_cursor_off : anchor_offset;
							uint32_t hi = log->sel_cursor_off > anchor_offset ? log->sel_cursor_off : anchor_offset;
							uint32_t position = 0;
							int32_t span_left = 0;
							int32_t span_right = 0;
							check(text_span_next(layout, lo, hi, &position, &span_left, &span_right), "partial RTL drag has a visible highlight");
							check(direction < 0 ? span_right >= anchor_x - 1 && span_right <= anchor_x + 1 && span_left < anchor_x : span_left >= anchor_x - 1 && span_left <= anchor_x + 1 && span_right > anchor_x, "partial RTL highlight stays on the dragged side of its anchor");
							char selected[64];
							uint32_t copied = mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
							check(copied == hi - lo && memcmp(selected, samples[sample] + lo, copied) == 0, "partial RTL copy matches the highlighted logical text");

						}
					}

					check(log->sel_cursor_off == (direction < 0 ? end : start), "RTL boundary keeps the caret approached from inside the word");
					dirty_all(win);
					render_widgets(win);
					flush_text(win);

					for(int32_t pixel = left; pixel <= right; ++pixel) {
						if(abs(pixel - anchor_x) > 1) {
							uint32_t selected = win->pixels[(size_t)(win->rects[idx].y + 1) * (uint32_t)win->win_w + (uint32_t)(x + pixel)] == win->theme.selection;
							check(selected == (direction < 0 ? pixel < anchor_x : pixel > anchor_x), "rendered RTL highlight stays between the anchor and the approached word edge");

						}
					}

					inject(win, MKWIN_EV_MOTION, x + anchor_x, y);
					capture(win, MKGUI_EVENT_NONE);
					check(!log->has_selection && log->sel_cursor_off == anchor_offset, "returning to the RTL anchor clears the selection");
					inject(win, MKWIN_EV_BUTTON_RELEASE, x + edge, y);
					capture(win, MKGUI_EVENT_NONE);

				}

				for(int32_t padding = -1; padding <= margin; ++padding) {
					for(uint32_t reverse = 0; reverse < 2; ++reverse) {
						int32_t anchor = reverse ? right + 1 + padding : left - 1 - padding;
						int32_t cursor = reverse ? left : right;
						inject(win, MKWIN_EV_BUTTON_PRESS, x + anchor, y);
						capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);
						inject(win, MKWIN_EV_MOTION, x + cursor, y);
						capture(win, MKGUI_EVENT_NONE);
						check(log->sel_anchor_off == (reverse ? start : end) && log->sel_cursor_off == (reverse ? end : start), "starting at either RTL boundary follows the initial drag direction");
						char selected[64];
						uint32_t copied = mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
						check(copied == end - start && memcmp(selected, samples[sample] + start, copied) == 0, "boundary-anchored drag copies the full RTL word");
						inject(win, MKWIN_EV_BUTTON_RELEASE, x + cursor, y);
						capture(win, MKGUI_EVENT_NONE);

					}
				}

				text_layout_release(layout);

			}
		}
	}

	mkgui_widget_set_font(win, 2, 0);
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ test_selection_visual ]============================================================[=]
static void test_selection_visual(struct mkgui_window *win) {
	int32_t idx = find_widget_idx(win, 2);
	int32_t width = win->rects[idx].w;
	char *text = "A \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85, B";
	char *expected[] = {" \xd9\x85", "\xd8\xb3,", " \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85,", " \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85,", " \xd9\x85", "\xd8\xb3,"};

	for(uint32_t growing = 0; growing < 2; ++growing) {
		for(uint32_t mono = 0; mono < 2; ++mono) {
			uint32_t font = mono ? mkgui_font_load(win->ctx, "monospace", 13.0f, 0) : 0;
			mkgui_widget_set_font(win, 2, font);
			__attribute__((cleanup(font_scope_leave)))
			struct mkgui_font_scope scope = font_scope_for_id(win, 2);

			if(growing) {
				check(mkgui_logview_setup_growing(win, 2), "prepare growing visual selection");

			} else {
				mkgui_logview_setup(win, 2, 100, 32768);

			}

			mkgui_logview_append(win, 2, "A \x1b[32m\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85\x1b[0m, B\n");
			layout_widgets(win);
			struct mkgui_logview_data *log = find_logview_data(win, 2);
			logview_recompute(win, log, idx);
			struct mkgui_logview_line *line = logview_get_line(log, log->line_seq_tail);
			struct mkgui_text_layout *layout = logview_layout(win, log, line, 0, line->len);
			check(layout != NULL, "shape mixed-direction visual selection");

			if(!layout) {
				continue;

			}

			int32_t space = text_pixel(layout->stops[text_stop_index(layout, 1)].after);
			int32_t comma = text_pixel(layout->stops[text_stop_index(layout, 11)].before);
			int32_t left_letter = text_pixel(layout->stops[text_stop_index(layout, 8)].after);
			int32_t right_letter = text_pixel(layout->stops[text_stop_index(layout, 4)].before);
			int32_t anchors[] = {space, comma, space, comma, left_letter, right_letter};
			int32_t cursors[] = {left_letter, right_letter, comma, space, space, comma};
			int32_t x = win->rects[idx].x + sc(win, 4);
			int32_t y = win->rects[idx].y + 1 + win->row_height / 2;

			for(uint32_t sample = 0; sample < sizeof(expected) / sizeof(expected[0]); ++sample) {
				inject(win, MKWIN_EV_BUTTON_PRESS, x + anchors[sample], y);
				capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);
				inject(win, MKWIN_EV_MOTION, x + cursors[sample], y);
				capture(win, MKGUI_EVENT_NONE);
				inject(win, MKWIN_EV_BUTTON_RELEASE, x + cursors[sample], y);
				capture(win, MKGUI_EVENT_NONE);
				char selected[64];
				uint32_t length = mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
				check(length == strlen(expected[sample]) && strcmp(selected, expected[sample]) == 0, "mixed-direction drag copies only the visible characters between its endpoints");
				dirty_all(win);
				render_widgets(win);
				uint32_t coverage[64] = {0};

				for(uint32_t command = 0; command < text_cmd_count; ++command) {
					if(text_cmds[command].layout == layout) {
						for(uint32_t byte = text_cmds[command].start; byte < text_cmds[command].end; ++byte) {
							++coverage[byte];

						}
					}
				}

				for(uint32_t byte = 0; byte < line->len; ++byte) {
					check(coverage[byte] == 1, "disjoint selection partitions ANSI foreground text without gaps or double blending");

				}

				flush_text(win);
				int32_t left = anchors[sample] < cursors[sample] ? anchors[sample] : cursors[sample];
				int32_t right = anchors[sample] > cursors[sample] ? anchors[sample] : cursors[sample];

				for(int32_t pixel = 0; pixel < layout->width; ++pixel) {
					if(abs(pixel - left) > 1 && abs(pixel - right) > 1) {
						uint32_t highlighted = win->pixels[(size_t)(win->rects[idx].y + 1) * (uint32_t)win->win_w + (uint32_t)(x + pixel)] == win->theme.selection;
						check(highlighted == (pixel > left && pixel < right), "space and comma selection paints the dragged side of the RTL word");

					}
				}

				inject_key(win, MKGUI_MOD_CONTROL, 'c');
				capture(win, MKGUI_EVENT_NONE);
				uint32_t clipboard_length;
				char *clipboard = mkwin_clipboard_get(win->mkwin, &clipboard_length);
				check(clipboard && clipboard_length == length && strcmp(clipboard, expected[sample]) == 0, "Ctrl+C exports the same disjoint visual selection");
				free(clipboard);

				if(sample == 0) {
					check(mkgui_logview_get_selection_text(win, 2, selected, 3) == 1 && strcmp(selected, " ") == 0, "small copy buffers never split a selected UTF-8 character");

				}
			}

			inject_key(win, MKGUI_MOD_CONTROL, 'a');
			capture(win, MKGUI_EVENT_NONE);
			char selected[64];
			mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
			check(strcmp(selected, text) == 0, "Ctrl+A replaces a disjoint selection with the full source text");
			inject(win, MKWIN_EV_BUTTON_PRESS, x + space, y);
			capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);
			inject(win, MKWIN_EV_MOTION, x + left_letter, y);
			capture(win, MKGUI_EVENT_NONE);
			inject(win, MKWIN_EV_BUTTON_RELEASE, x + left_letter, y);
			capture(win, MKGUI_EVENT_NONE);
			win->rects[idx].w = 36;
			logview_recompute(win, log, idx);
			dirty_all(win);
			render_widgets(win);
			flush_text(win);
			mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
			check(strcmp(selected, expected[0]) == 0, "reflow preserves disjoint selected source spans");
			uint32_t larger = mkgui_font_load(win->ctx, "monospace", 21.0f, 0);
			mkgui_widget_set_font(win, 2, larger);
			logview_recompute(win, log, idx);
			mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
			check(strcmp(selected, expected[0]) == 0, "font changes preserve disjoint selected source spans");

			if(growing) {
				check(mkgui_logview_prepend(win, 2, "Older history\n", 1), "prepend while a disjoint selection is retained");
				mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
				check(strcmp(selected, expected[0]) == 0, "history loading preserves disjoint selected source spans");

			}

			text_layout_release(layout);
			win->rects[idx].w = width;

		}
	}

	mkgui_widget_set_font(win, 2, 0);
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ test_wrap_cache ]=================================================================[=]
static void test_wrap_cache(struct mkgui_window *win) {
	int32_t idx = find_widget_idx(win, 2);
	int32_t width = win->rects[idx].w;
	uint32_t fonts[] = {0, mkgui_font_load(win->ctx, "monospace", 17.0f, 0)};
	char *text = "A \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85, \x1b[1moffice AV\x1b[0m a\xcc\x88 \xf0\x9f\x98\x80 words WWWWWWWWWWWWWWWWWWW end.\n";

	for(uint32_t growing = 0; growing < 2; ++growing) {
		if(growing) {
			check(mkgui_logview_setup_growing(win, 2), "prepare growing wrap cache");

		} else {
			mkgui_logview_setup(win, 2, 3, 32768);

		}

		mkgui_logview_append(win, 2, text);
		struct mkgui_logview_data *log = find_logview_data(win, 2);

		for(uint32_t font = 0; font < 2; ++font) {
			mkgui_widget_set_font(win, 2, fonts[font]);
			__attribute__((cleanup(font_scope_leave)))
			struct mkgui_font_scope scope = font_scope_for_id(win, 2);

			for(int32_t target = 100; target < 400; target += 19) {
				logview_rebuild_wrap(win, log, target, 0);
				struct mkgui_logview_line *line = logview_get_line(log, log->line_seq_tail);
				check(!log->failed && line->wrap_off != 0, "wrapped message retains compact metrics");
				check(log->wrap_used <= MKGUI_LOGVIEW_WRAP_BYTES && log->wrap_arena.committed <= MKGUI_LOGVIEW_WRAP_BYTES, "wrapping cache respects its committed memory limit");
				struct mkgui_logview_wrap *cached = (struct mkgui_logview_wrap *)(log->wrap_arena.base + line->wrap_off - 1);
				struct mkgui_text_layout *layout = logview_layout(win, log, line, 0, line->len);
				check(layout && cached->count == layout->stop_count, "cached grapheme count matches native shaping after font changes");

				if(layout && cached->count == layout->stop_count) {
					for(uint32_t stop = 0; stop < cached->count; ++stop) {
						struct mkgui_logview_metric expected = logview_wrap_metric(NULL, layout, stop);
						check(cached->metrics[stop].offset == expected.offset && cached->metrics[stop].advance == expected.advance && logview_wrap_break(cached, NULL, stop) == logview_wrap_break(NULL, layout, stop), "cached UTF-8 offsets, advances and breaks match native shaping");

					}
				}

				text_layout_release(layout);

				for(uint32_t row = 0; row < 4; ++row) {
					struct mkgui_logview_width *entry = &cached->widths[row];

					if(entry->end > entry->start) {
						layout = logview_layout(win, log, line, entry->start, entry->end - entry->start);
						check(layout && layout->width == entry->width, "cached row width preserves boundary shaping context");
						text_layout_release(layout);

					}
				}
			}
		}

		mkgui_widget_set_font(win, 2, 0);
	}

	win->rects[idx].w = 160;
	uint32_t succeeded = 0;
	uint32_t rejected = 0;

	for(uint32_t attempt = 0; attempt < 64 && !succeeded; ++attempt) {
		check(mkgui_logview_setup_growing(win, 2), "prepare wrapped history allocation failures");
		mkgui_logview_append(win, 2, "short\n");
		struct mkgui_logview_data *log = find_logview_data(win, 2);
		logview_recompute(win, log, idx);
		uint64_t tail = log->line_seq_tail;
		check(!log->wrap_arena.base, "fitting messages need no wrapping cache");
		fail_after = attempt;
		uint32_t added = mkgui_logview_prepend(win, 2, text, 0);
		fail_after = UINT32_MAX;

		if(added) {
			++succeeded;
			check(log->wrap_arena.base && log->wrap_used && logview_get_line(log, log->line_seq_tail)->wrap_off, "prepending can create and transfer the first wrapping cache");
			uint32_t used = log->wrap_used;
			check(mkgui_logview_prepend(win, 2, text, 0) && log->wrap_used > used, "later history shares the existing wrapping cache arena");

		} else {
			++rejected;
			check(log->line_seq_tail == tail && mkgui_logview_get_line_count64(win, 2) == 1 && strcmp(logview_get_line(log, tail)->text, "short") == 0, "wrapped history allocation failure preserves the published transcript");

		}

		check_map(win, log, idx);

	}

	check(succeeded && rejected, "exercise wrapped history rollback and retry");

	mkgui_logview_setup(win, 2, 3, 32768);
	win->rects[idx].w = 160;

	for(uint32_t i = 0; i < 3; ++i) {
		mkgui_logview_append(win, 2, text);
		logview_recompute(win, find_logview_data(win, 2), idx);

	}

	struct mkgui_logview_data *log = find_logview_data(win, 2);
	log->wrap_used = MKGUI_LOGVIEW_WRAP_BYTES;
	mkgui_logview_append(win, 2, "New words for an uncached message while the cache is full.\n");
	logview_recompute(win, log, idx);
	check(!log->failed && !logview_get_line(log, log->line_seq_head - 1)->wrap_off, "a full wrapping cache falls back to native layout");
	check_map(win, log, idx);
	mkgui_logview_append(win, 2, text);
	mkgui_logview_append(win, 2, text);
	logview_recompute(win, log, idx);
	check(!log->failed && log->wrap_used < MKGUI_LOGVIEW_WRAP_BYTES && logview_get_line(log, log->line_seq_tail)->wrap_off != 0, "bounded eviction reclaims the cache after its cached messages expire");
	check_map(win, log, idx);

	for(uint32_t allowance = 0; allowance < 2; ++allowance) {
		mkgui_logview_clear(win, 2);
		mkgui_logview_append(win, 2, "Line 012345: representative text for editing and scrolling.\n");
		logview_recompute(win, log, idx);
		struct mkgui_logview_line *line = logview_get_line(log, log->line_seq_tail);
		uint32_t runs = line->runs_count;
		line->runs_count = 0;
		line->wrap_off = 0;
		vm_arena_destroy(&log->wrap_arena);
		log->wrap_used = 0;
		log->cached_width = -1;
		fail_after = allowance;
		logview_rebuild_wrap(win, log, 160, 0);
		fail_after = UINT32_MAX;
		line->runs_count = runs;
		check(!log->failed && !line->wrap_off, "cache reservation or commit failure preserves native wrapping");
		check_map(win, log, idx);

	}

	win->rects[idx].w = width;
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ test_wrap_intervals ]=============================================================[=]
static void test_wrap_intervals(struct mkgui_window *win) {
	char *samples[] = {"Line 012345: representative text for editing and scrolling. More words for wrapping.\n", "A \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85, \xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d 123 a\xcc\x88 office \xf0\x9f\x98\x80 more words.\n", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW \x1b[1mAV office\x1b[0m end \x1b[3mwords\x1b[0m.\n"};
	uint32_t reused = 0;

	for(uint32_t growing = 0; growing < 2; ++growing) {
		for(uint32_t sample = 0; sample < sizeof(samples) / sizeof(samples[0]); ++sample) {
			if(growing) {
				check(mkgui_logview_setup_growing(win, 2), "prepare growing interval test");

			} else {
				mkgui_logview_setup(win, 2, 100, 32768);

			}

			mkgui_logview_append(win, 2, samples[sample]);
			struct mkgui_logview_data *log = find_logview_data(win, 2);

			for(int32_t width = 60; width < 460; width += 11) {
				log->cached_width = -1;
				logview_rebuild_wrap(win, log, width, 0);
				int32_t padding = width - logview_wrap_width(win, width);
				int32_t probes[] = {width - 16, width - 1, width + 1, width + 16, (int32_t)((log->wrap_min_width + 63) / 64) + padding, (int32_t)(log->wrap_max_width < 1000 * 64 ? log->wrap_max_width / 64 : 1000) + padding};

				for(uint32_t probe = 0; probe < sizeof(probes) / sizeof(probes[0]); ++probe) {
					int32_t target = probes[probe];
					int64_t avail = (int64_t)logview_wrap_width(win, target) * 64;
					uint32_t reuse = log->cached_width > 0 && avail > 0 && avail >= log->wrap_min_width && avail <= log->wrap_max_width;

					if(reuse) {
						fail_after = 0;
						++reused;

					}

					logview_rebuild_wrap(win, log, target, 0);
					fail_after = UINT32_MAX;
					check(!log->failed, "width inside a stable wrap interval needs no allocation");
					struct mkgui_logview_vline expected[512];
					size_t count = log->vline_count;
					check(count <= 512, "interval fixture fits its visual row snapshot");

					if(count <= 512) {
						for(size_t row = 0; row < count; ++row) {
							expected[row] = *logview_visual(log, row);

						}

						log->cached_width = -1;
						logview_rebuild_wrap(win, log, target, 0);
						check(log->vline_count == count, "cached reflow matches cold visual row count");

						for(size_t row = 0; row < count && row < log->vline_count; ++row) {
							struct mkgui_logview_vline *actual = logview_visual(log, row);
							check(actual->line_seq == expected[row].line_seq && actual->src_off == expected[row].src_off && actual->len == expected[row].len, "cached reflow matches cold UTF-8 row boundaries");

						}
					}
				}
			}
		}
	}

	check(reused > 0, "exercise stable intervals with allocation failures enabled");
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ test_selection_visual_rows ]=======================================================[=]
static void test_selection_visual_rows(struct mkgui_window *win) {
	int32_t idx = find_widget_idx(win, 2);
	int32_t width = win->rects[idx].w;
	uint32_t font = mkgui_font_load(win->ctx, "monospace", 13.0f, 0);
	mkgui_widget_set_font(win, 2, font);
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope scope = font_scope_for_id(win, 2);
	char *row = "A \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85, B";

	for(uint32_t growing = 0; growing < 2; ++growing) {
		for(uint32_t wrapped = 0; wrapped < 2; ++wrapped) {
			if(growing) {
				check(mkgui_logview_setup_growing(win, 2), "prepare growing multirow visual selection");

			} else {
				mkgui_logview_setup(win, 2, 100, 32768);

			}

			mkgui_logview_append(win, 2, row);
			mkgui_logview_append(win, 2, wrapped ? " " : "\nmiddle\n");
			mkgui_logview_append(win, 2, row);
			mkgui_logview_append(win, 2, "\n");
			layout_widgets(win);

			if(wrapped) {
				win->rects[idx].w = text_width_n(win, "A \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85, B ", 14) + 2 + sc(win, 8) + win->scrollbar_w;

			}

			struct mkgui_logview_data *log = find_logview_data(win, 2);
			logview_recompute(win, log, idx);
			check(log->vline_count == (wrapped ? 2u : 3u), "multirow fixture retains the expected visual row boundaries");
			struct mkgui_logview_vline *first = logview_visual(log, 0);
			struct mkgui_logview_vline *last = logview_visual(log, log->vline_count - 1);
			struct mkgui_text_layout *top = logview_layout(win, log, logview_get_line(log, first->line_seq), first->src_off, first->len);
			struct mkgui_text_layout *bottom = logview_layout(win, log, logview_get_line(log, last->line_seq), last->src_off, last->len);
			check(top && bottom, "shape both visual selection endpoints");

			if(top && bottom) {
				int32_t anchor = text_pixel(top->stops[text_stop_index(top, 8)].after);
				int32_t cursor = text_pixel(bottom->stops[text_stop_index(bottom, 4)].before);
				int32_t x = win->rects[idx].x + sc(win, 4);
				int32_t y = win->rects[idx].y + 1 + win->row_height / 2;
				int32_t last_y = y + (int32_t)(log->vline_count - 1) * win->row_height;
				char *expected = wrapped ? "\xd8\xb3\xd9\x84\xd8\xa7, B A \xd9\x84\xd8\xa7\xd9\x85" : "\xd8\xb3\xd9\x84\xd8\xa7, B\nmiddle\nA \xd9\x84\xd8\xa7\xd9\x85";

				for(uint32_t reverse = 0; reverse < 2; ++reverse) {
					inject(win, MKWIN_EV_BUTTON_PRESS, x + (reverse ? cursor : anchor), reverse ? last_y : y);
					capture(win, MKGUI_EVENT_LOGVIEW_LINE_CLICKED);

					if(!growing && !wrapped && !reverse) {
						for(uint32_t allowance = 1; allowance <= 3; allowance += 2) {
							fail_after = allowance;
							logview_select_visual(win, log, log->vline_count - 1, cursor);
							fail_after = UINT32_MAX;
							check(!log->has_selection && !log->sel_edge_count, "selection allocation failure never publishes partial source spans");

						}
					}

					inject(win, MKWIN_EV_MOTION, x + (reverse ? anchor : cursor), reverse ? y : last_y);
					capture(win, MKGUI_EVENT_NONE);
					inject(win, MKWIN_EV_BUTTON_RELEASE, x + (reverse ? anchor : cursor), reverse ? y : last_y);
					capture(win, MKGUI_EVENT_NONE);
					char selected[256];
					mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
					check(strcmp(selected, expected) == 0, "visual endpoint ranges compose with complete intervening rows in either drag direction");
					check(log->sel_edge_count == 2 && log->sel_edges[0].selected.count == 2 && log->sel_edges[1].selected.count == 2, "both boundary rows retain their independent disjoint source spans");
					win->rects[idx].w = width;
					logview_recompute(win, log, idx);
					mkgui_logview_get_selection_text(win, 2, selected, sizeof(selected));
					check(strcmp(selected, expected) == 0, "multirow visual selection survives reflow");

					if(wrapped && !reverse) {
						win->rects[idx].w = text_width_n(win, "A \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85, B ", 14) + 2 + sc(win, 8) + win->scrollbar_w;
						logview_recompute(win, log, idx);

					}
				}
			}

			text_layout_release(top);
			text_layout_release(bottom);
			win->rects[idx].w = width;

		}
	}

	mkgui_widget_set_font(win, 2, 0);
	mkgui_logview_clear(win, 2);

}

// [=]===^=[ test_notes_visual_selection ]=====================================================[=]
static void test_notes_visual_selection(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = { { .type = MKGUI_WINDOW, .id = 1, .w = 480, .h = 240 }, { .type = MKGUI_TEXTAREA, .id = 2, .parent_id = 1 } };
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);
	check(win != NULL, "create Notes textarea");

	if(win) {
		char sample[] = "Multilingual rendering\n\nThai\n\u0e22\u0e34\u0e19\u0e14\u0e35\u0e15\u0e49\u0e2d\u0e19\u0e23\u0e31\u0e1a\u0e17\u0e38\u0e01\u0e04\u0e19\n\nChinese\n\u6b22\u8fce\u5927\u5bb6\uff01\n\nJapanese\n\u7686\u3055\u3093\u3001\u3088\u3046\u3053\u305d\uff01\n\nArabic\n\u0623\u064e\u0647\u0652\u0644\u064b\u0627 \u0648\u064e\u0633\u064e\u0647\u0652\u0644\u064b\u0627 \u0628\u0650\u0643\u064f\u0645\u0652\n\nHindi\n\u0906\u092a \u0938\u092d\u0940 \u0915\u093e \u0938\u094d\u0935\u093e\u0917\u0924 \u0939\u0948\u0964\n\nHebrew\n\u05d1\u05b0\u05bc\u05e8\u05d5\u05bc\u05db\u05b4\u05d9\u05dd \u05d4\u05b7\u05d1\u05b8\u05bc\u05d0\u05b4\u05d9\u05dd";
		char prefix[] = "\u0623\u064e\u0647\u0652\u0644\u064b\u0627 ";
		char expected[] = "bic\n\u0648\u064e\u0633\u064e\u0647\u0652\u0644\u064b\u0627 \u0628\u0650\u0643\u064f\u0645\u0652";
		char phrase[] = "\u0623\u064e\u0647\u0652\u0644\u064b\u0627 \u0648\u064e\u0633\u064e\u0647\u0652\u0644\u064b\u0627 \u0628\u0650\u0643\u064f\u0645\u0652";
		char selected[128];
		char remaining[sizeof(sample)];
		char *heading = strstr(sample, "Arabic");
		char *after = heading + 7 + strlen(phrase);
		size_t before = (size_t)(heading - sample) + 3;
		memcpy(remaining, sample, before);
		memcpy(remaining + before, prefix, sizeof(prefix) - 1);
		strcpy(remaining + before + sizeof(prefix) - 1, after);
		layout_widgets(win);
		mkgui_set_focus(win, 2);
		mkgui_clipboard_set(win, sample, sizeof(sample) - 1);
		inject_key(win, MKGUI_MOD_CONTROL, 'v');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED), "paste multilingual sample");
		struct mkgui_textarea_data *ta = find_textarea_data(win, 2);
		struct mkgui_rect rect = win->rects[find_widget_idx(win, 2)];
		uint32_t line = textarea_pos_to_line(ta, (uint32_t)(heading - sample));
		mkgui_textarea_set_cursor(win, 2, line, 0);
		int32_t base = rect.x + sc(win, 4) - ta->scroll_x;
		int32_t top = rect.y + 1 + (int32_t)line * win->row_height - ta->scroll_y;
		int32_t heading_x = base + text_position_x(win, "Arabic", 6, 3);
		int32_t word_x = base + text_position_x(win, phrase, sizeof(phrase) - 1, sizeof(prefix) - 1);
		int32_t y = top + win->row_height / 2;

		for(uint32_t reverse = 0; reverse < 2; ++reverse) {
			mkgui_textarea_set_cursor(win, 2, line, 0);
			inject(win, MKWIN_EV_BUTTON_PRESS, reverse ? heading_x : word_x, reverse ? y : y + win->row_height);
			capture(win, MKGUI_EVENT_NONE);
			inject(win, MKWIN_EV_MOTION, reverse ? word_x : base, y + win->row_height);
			capture(win, MKGUI_EVENT_NONE);
			inject(win, MKWIN_EV_MOTION, reverse ? word_x : heading_x, reverse ? y + win->row_height : y);
			capture(win, MKGUI_EVENT_NONE);
			inject(win, MKWIN_EV_BUTTON_RELEASE, reverse ? word_x : heading_x, reverse ? y + win->row_height : y);
			capture(win, MKGUI_EVENT_NONE);
			uint32_t length = mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
			check(length == sizeof(expected) - 1 && !strcmp(selected, expected), "either drag direction selects heading suffix and visual left side of Arabic");
			dirty_all(win);
			render_widgets(win);
			flush_text(win);
			int32_t width = text_width_n(win, phrase, sizeof(phrase) - 1);

			for(int32_t x = 1; x < width; ++x) {
				if(abs(base + x - word_x) > 1) {
					uint32_t pixel = win->pixels[(size_t)(top + win->row_height) * (uint32_t)win->win_w + (uint32_t)(base + x)];
					check((pixel == win->theme.selection) == (base + x < word_x), "Arabic highlight stays on the dragged side");

				}
			}

			inject_key(win, MKGUI_MOD_CONTROL, 'c');
			capture(win, MKGUI_EVENT_NONE);
			const char *clipboard = mkgui_clipboard_get(win, NULL);
			check(clipboard && !strcmp(clipboard, expected), "copy exports exactly the highlighted text");
			inject_key(win, MKGUI_MOD_CONTROL, 'x');
			check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED) && !strcmp(ta->text, remaining), "cut leaves the unselected Arabic prefix");
			inject_key(win, MKGUI_MOD_CONTROL, 'z');
			check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED) && !strcmp(ta->text, sample), "undo restores the multilingual document");
			mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
			check(!strcmp(selected, expected), "undo restores both selected source spans");

		}

		struct mkgui_event event = { 0 };
		uint32_t position = ta->undo_pos;
		uint32_t count = ta->undo_count;
		uint32_t last = ta->undo_last_ms;

		for(uint32_t allowance = 0; allowance < 2; ++allowance) {
			fail_after = allowance;
			uint32_t changed = handle_textarea_key(win, &event, MKGUI_KEY_DELETE, 0, "", 0);
			fail_after = UINT32_MAX;
			check(!changed && event.type == MKGUI_EVENT_NONE && !strcmp(ta->text, sample), "failed undo snapshot cancels deletion");
			check(ta->undo_pos == position && ta->undo_count == count && ta->undo_last_ms == last, "failed undo snapshot preserves history and typing interval");
			mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
			check(!strcmp(selected, expected), "failed undo snapshot preserves both selected spans");

		}

		inject_key(win, MKGUI_MOD_CONTROL, 'y');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED) && !strcmp(ta->text, remaining), "redo cut survives both snapshot allocation failures");
		inject_key(win, MKGUI_MOD_CONTROL, 'z');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED) && !strcmp(ta->text, sample), "restore visual selection after redoing cut");
		handle_textarea_key(win, &event, MKGUI_KEY_DELETE, 0, "", 0);
		check(event.type == MKGUI_EVENT_TEXTAREA_CHANGED && !strcmp(ta->text, remaining), "Delete removes only the highlighted graphemes");
		inject_key(win, MKGUI_MOD_CONTROL, 'z');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED), "undo deletion");
		inject_key(win, MKGUI_MOD_CONTROL, 'y');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED) && !strcmp(ta->text, remaining), "redo restores deletion");
		inject_key(win, MKGUI_MOD_CONTROL, 'z');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED), "restore visual selection for move");
		int32_t inside = base + text_position_x(win, "Arabic", 6, 4);
		inject(win, MKWIN_EV_BUTTON_PRESS, inside, y);
		capture(win, MKGUI_EVENT_NONE);
		inject(win, MKWIN_EV_MOTION, base, y);
		capture(win, MKGUI_EVENT_NONE);
		inject(win, MKWIN_EV_BUTTON_RELEASE, base, y);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED), "move the selected spans to the beginning of the heading");
		char moved[sizeof(sample)];
		size_t destination = (size_t)(heading - sample);
		memcpy(moved, remaining, destination);
		memcpy(moved + destination, expected, sizeof(expected) - 1);
		strcpy(moved + destination + sizeof(expected) - 1, remaining + destination);
		check(!strcmp(ta->text, moved), "drag moves only the highlighted text");
		inject_key(win, MKGUI_MOD_CONTROL, 'z');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED) && !strcmp(ta->text, sample), "undo visual selection move");
		mkgui_clipboard_set(win, "X", 1);
		inject_key(win, MKGUI_MOD_CONTROL, 'v');
		check(capture(win, MKGUI_EVENT_TEXTAREA_CHANGED), "replace visual selection with paste");
		memmove(remaining + before + 1, remaining + before, strlen(remaining + before) + 1);
		remaining[before] = 'X';
		check(!strcmp(ta->text, remaining), "paste preserves unselected Arabic characters");
		mkgui_textarea_set(win, 2, sample);
		mkgui_textarea_set_cursor(win, 2, line + 2, 0);
		uint32_t arabic = (uint32_t)(heading - sample) + 7;
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_UP);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && ta->cursor == arabic + sizeof(phrase) - 1, "Shift+Up from an empty row reaches the visible left edge of Arabic");
		mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
		check(!strncmp(selected, phrase, sizeof(phrase) - 1) && !strcmp(selected + sizeof(phrase) - 1, "\n"), "Shift+Up highlights the Arabic row and its newline");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_UP);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && ta->cursor == arabic - 7, "second Shift+Up reaches the English heading");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_UP);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && textarea_cursor_line(ta) == line - 1, "third Shift+Up continues above the heading");

		for(uint32_t i = 0; i < 3; ++i) {
			inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_DOWN);
			check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && textarea_cursor_line(ta) == line + i, "Shift+Down retraces one row per keypress");

		}

		check(!textarea_has_selection(ta), "returning to the keyboard anchor clears the highlight");
		mkgui_textarea_set_cursor(win, 2, line + 1, sizeof(prefix) - 1);

		while(ta->cursor > arabic) {
			uint32_t old = ta->cursor;
			inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_RIGHT);
			check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && ta->cursor < old && ta->cursor >= arabic, "Shift+Right moves one stop toward the start of Arabic");

			if(ta->cursor >= old || ta->cursor < arabic) {
				break;

			}

			uint32_t bytes = mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
			check(bytes == arabic + sizeof(prefix) - 1 - ta->cursor && !memcmp(selected, sample + ta->cursor, bytes), "Shift+Right retains the Arabic letters crossed so far");

		}

		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_RIGHT);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && ta->cursor == arabic - 1, "Right at the beginning of Arabic crosses to the preceding heading");
		mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
		check(selected[0] == '\n' && !strcmp(selected + 1, prefix), "crossing the RTL paragraph boundary adds the newline and keeps the selected Arabic");
		mkgui_textarea_set_cursor(win, 2, line, 3);
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_DOWN);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && textarea_cursor_line(ta) == line + 1, "Shift+Down from the heading reaches Arabic");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_DOWN);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && textarea_cursor_line(ta) == line + 2, "Shift+Down crosses the short blank row");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_UP);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && textarea_cursor_line(ta) == line + 1, "Shift+Up returns to Arabic");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_UP);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && ta->cursor == arabic - 4 && !textarea_has_selection(ta), "vertical reversal restores the original column and clears the highlight");
		mkgui_textarea_set(win, 2, "A\u05d0\u05d1\u05bc" "B");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_RIGHT);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR), "step over Latin A");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_RIGHT);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR), "step into the Hebrew run");
		mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
		check(!strcmp(selected, "A\u05d1\u05bc"), "visual keyboard selection keeps the Hebrew letter and its combining mark together");
		inject_key(win, MKGUI_MOD_CONTROL, 'c');
		capture(win, MKGUI_EVENT_NONE);
		const char *copied = mkgui_clipboard_get(win, NULL);
		check(copied && !strcmp(copied, selected), "Copy exports the discontiguous keyboard selection");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_LEFT);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR), "reverse at the Hebrew run boundary");
		mkgui_textarea_get_selection_text(win, 2, selected, sizeof(selected));
		check(!strcmp(selected, "A"), "reversing at the bidi boundary removes just the crossed grapheme");
		inject_key(win, MKGUI_MOD_SHIFT, MKGUI_KEY_LEFT);
		check(capture(win, MKGUI_EVENT_TEXTAREA_CURSOR) && !textarea_has_selection(ta), "Shift+Left returns to the visual anchor");
		mkgui_window_destroy(win);

	}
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
			test_wrap_cache(win);
			test_wrap_intervals(win);
			test_storage(win);
			test_history_failures(win);
			test_links(win);
			test_selection_fonts(win);
			test_selection_bidi(win);
			test_selection_visual(win);
			test_selection_visual_rows(win);
			test_notes_visual_selection(ctx);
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
