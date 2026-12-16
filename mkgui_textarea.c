// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#define MKGUI_TEXTAREA_INIT_CAP 4096

// [=]===^=[ textarea_lines_reserve ]==========================================================[=]
static uint32_t textarea_lines_reserve(struct mkgui_textarea_data *ta, size_t needed) {
	if(needed <= ta->line_capacity) {
		return 1;

	}

	if(needed > UINT32_MAX) {
		return 0;

	}

	uint32_t capacity = ta->line_capacity ? ta->line_capacity : 128;

	while(capacity < needed) {
		capacity = capacity > UINT32_MAX / 2 ? UINT32_MAX : capacity * 2;

	}

	uint32_t *offsets = realloc(ta->line_offsets, (size_t)capacity * sizeof(*offsets));

	if(offsets) {
		ta->line_offsets = offsets;
		ta->line_capacity = capacity;
		return 1;

	}

	return 0;

}

// [=]===^=[ textarea_lines_build ]============================================================[=]
static uint32_t textarea_lines_build(struct mkgui_textarea_data *ta) {
	if(ta->lines_valid) {
		return 1;

	}

	if(!textarea_lines_reserve(ta, 1)) {
		return 0;

	}

	ta->line_count = 1;
	ta->line_offsets[0] = 0;
	uint32_t pos = 0;

	while(pos < ta->text_len) {
		char *newline = memchr(ta->text + pos, '\n', ta->text_len - pos);

		if(!newline) {
			break;

		}

		if(!textarea_lines_reserve(ta, (size_t)ta->line_count + 1)) {
			return 0;

		}

		pos = (uint32_t)(newline - ta->text) + 1;
		ta->line_offsets[ta->line_count++] = pos;

	}

	ta->lines_valid = 1;
	return 1;

}

// [=]===^=[ textarea_pos_to_line ]============================================================[=]
static uint32_t textarea_pos_to_line(struct mkgui_textarea_data *ta, uint32_t pos) {
	if(textarea_lines_build(ta)) {
		uint32_t lo = 0;
		uint32_t hi = ta->line_count;

		while(lo + 1 < hi) {
			uint32_t mid = lo + (hi - lo) / 2;

			if(ta->line_offsets[mid] <= pos) {
				lo = mid;

			} else {
				hi = mid;

			}
		}

		return lo;

	}

	uint32_t line = 0;

	for(uint32_t i = 0; i < pos && i < ta->text_len; ++i) {
		if(ta->text[i] == '\n') {
			++line;

		}
	}

	return line;

}

// [=]===^=[ textarea_line_offset ]============================================================[=]
static uint32_t textarea_line_offset(struct mkgui_textarea_data *ta, uint32_t line) {
	if(textarea_lines_build(ta)) {
		return line < ta->line_count ? ta->line_offsets[line] : ta->text_len;

	}

	uint32_t pos = 0;

	while(pos < ta->text_len && line) {
		if(ta->text[pos++] == '\n') {
			--line;

		}
	}

	return pos;

}

// [=]===^=[ textarea_lines_replace ]==========================================================[=]
static void textarea_lines_replace(struct mkgui_textarea_data *ta, uint32_t start, uint32_t removed, uint32_t inserted) {
	if(!ta->lines_valid) {
		return;

	}

	uint32_t first = textarea_pos_to_line(ta, start) + 1;
	uint32_t last = textarea_pos_to_line(ta, start + removed) + 1;
	uint32_t added = 0;

	for(uint32_t i = 0; i < inserted; ++i) {
		added += ta->text[start + i] == '\n';

	}

	uint32_t count = ta->line_count - (last - first);

	if(!textarea_lines_reserve(ta, (size_t)count + added)) {
		ta->lines_valid = 0;
		return;

	}

	memmove(ta->line_offsets + first + added, ta->line_offsets + last, (ta->line_count - last) * sizeof(*ta->line_offsets));
	ta->line_count = count + added;
	int64_t delta = (int64_t)inserted - removed;

	for(uint32_t i = first + added; i < ta->line_count; ++i) {
		ta->line_offsets[i] = (uint32_t)((int64_t)ta->line_offsets[i] + delta);

	}

	for(uint32_t i = 0; i < inserted; ++i) {
		if(ta->text[start + i] == '\n') {
			ta->line_offsets[first++] = start + i + 1;

		}
	}
}

// [=]===^=[ textarea_line_start ]================================[=]
static uint32_t textarea_line_start(struct mkgui_textarea_data *ta, uint32_t pos) {
	if(textarea_lines_build(ta)) {
		return ta->line_offsets[textarea_pos_to_line(ta, pos)];

	}

	while(pos > 0 && ta->text[pos - 1] != '\n') {
		--pos;

	}

	return pos;

}

// [=]===^=[ textarea_line_end ]=================================[=]
static uint32_t textarea_line_end(struct mkgui_textarea_data *ta, uint32_t pos) {
	if(textarea_lines_build(ta)) {
		uint32_t line = textarea_pos_to_line(ta, pos);

		return line + 1 < ta->line_count ? ta->line_offsets[line + 1] - 1 : ta->text_len;

	}

	while(pos < ta->text_len && ta->text[pos] != '\n') {
		++pos;

	}

	return pos;

}

// [=]===^=[ textarea_cursor_line ]===============================[=]
static uint32_t textarea_cursor_line(struct mkgui_textarea_data *ta) {
	return textarea_pos_to_line(ta, ta->cursor);

}

// [=]===^=[ textarea_line_count ]================================[=]
static uint32_t textarea_line_count(struct mkgui_textarea_data *ta) {
	if(textarea_lines_build(ta)) {
		return ta->line_count;

	}

	if(ta->text_len == 0) {
		return 1;

	}

	uint32_t count = 1;

	for(uint32_t i = 0; i < ta->text_len; ++i) {
		if(ta->text[i] == '\n') {
			++count;

		}
	}

	return count;

}

// [=]===^=[ textarea_ensure_cap ]================================[=]
static uint32_t textarea_ensure_cap(struct mkgui_textarea_data *ta, size_t needed) {
	if(needed <= ta->text_cap) {
		return 1;
	}
	size_t new_cap = (size_t)ta->text_cap * 2;
	if(new_cap < needed) {
		new_cap = needed;
	}
	if(new_cap > UINT32_MAX) {
		return 0;
	}
	char *text = (char *)realloc(ta->text, new_cap);
	if(!text) {
		return 0;
	}
	ta->text = text;
	ta->text_cap = (uint32_t)new_cap;
	return 1;
}

// [=]===^=[ textarea_has_selection ]==============================[=]
static uint32_t textarea_has_selection(struct mkgui_textarea_data *ta) {
	return ta->visual.count || ta->sel_start != ta->sel_end;
}

// [=]===^=[ textarea_selection_spans ]=========================================================[=]
static struct mkgui_text_spans textarea_selection_spans(struct mkgui_textarea_data *ta, struct mkgui_text_span *single) {
	if(ta->visual.count) {
		return ta->visual;

	}

	single->start = ta->sel_start < ta->sel_end ? ta->sel_start : ta->sel_end;
	single->end = ta->sel_start < ta->sel_end ? ta->sel_end : ta->sel_start;
	return (struct mkgui_text_spans){ single, single->start != single->end, 1 };

}

// [=]===^=[ textarea_selected_bytes_before ]===================================================[=]
static uint32_t textarea_selected_bytes_before(struct mkgui_text_spans spans, uint32_t offset) {
	uint32_t total = 0;

	for(uint32_t i = 0; i < spans.count && spans.items[i].start < offset; ++i) {
		uint32_t end = spans.items[i].end < offset ? spans.items[i].end : offset;
		total += end - spans.items[i].start;

	}

	return total;

}

// [=]===^=[ textarea_selection_contains ]======================================================[=]
static uint32_t textarea_selection_contains(struct mkgui_textarea_data *ta, uint32_t offset) {
	struct mkgui_text_span single;
	struct mkgui_text_spans spans = textarea_selection_spans(ta, &single);

	for(uint32_t i = 0; i < spans.count && spans.items[i].start <= offset; ++i) {
		if(offset < spans.items[i].end) {
			return 1;

		}
	}

	return 0;

}

// [=]===^=[ textarea_copy_spans ]==============================================================[=]
static uint32_t textarea_copy_spans(struct mkgui_textarea_data *ta, struct mkgui_text_spans spans, char *out, uint32_t capacity) {
	uint32_t written = 0;

	for(uint32_t i = 0; i < spans.count; ++i) {
		uint32_t length = spans.items[i].end - spans.items[i].start;
		char *source = ta->text + spans.items[i].start;

		if(length > capacity - written) {
			length = capacity - written;

			while(length && ((uint8_t)source[length] & 0xc0) == 0x80) {
				--length;

			}

			memcpy(out + written, source, length);
			return written + length;

		}

		memcpy(out + written, source, length);
		written += length;

	}

	return written;

}

// [=]===^=[ textarea_write_selection ]=========================================================[=]
static uint32_t textarea_write_selection(struct mkgui_window *win, struct mkgui_textarea_data *ta, uint32_t (*write_text)(struct mkwin_window *, const char *, uint32_t)) {
	struct mkgui_text_span single;
	struct mkgui_text_spans spans = textarea_selection_spans(ta, &single);

	if(spans.count == 1) {
		return write_text(win->mkwin, ta->text + spans.items[0].start, spans.items[0].end - spans.items[0].start);

	}

	uint32_t length = textarea_selected_bytes_before(spans, ta->text_len);
	char *text = malloc(length);

	if(text) {
		textarea_copy_spans(ta, spans, text, length);
		uint32_t ok = write_text(win->mkwin, text, length);
		free(text);
		return ok;

	}

	return 0;

}

// [=]===^=[ textarea_clear_selection ]============================[=]
static void textarea_clear_selection(struct mkgui_textarea_data *ta) {
	ta->sel_start = ta->cursor;
	ta->sel_end = ta->cursor;
	ta->visual.count = 0;
	ta->navigation = (struct mkgui_textarea_navigation){ .anchor = ta->cursor };
	ta->preferred_x_valid = 0;

}

// [=]===^=[ textarea_delete_selection ]========================================================[=]
static void textarea_delete_selection(struct mkgui_textarea_data *ta) {
	struct mkgui_text_span single;
	struct mkgui_text_spans spans = textarea_selection_spans(ta, &single);
	uint32_t first = spans.items[0].start;
	uint32_t written = first;
	uint32_t read = spans.items[0].end;

	for(uint32_t i = 1; i < spans.count; ++i) {
		uint32_t kept = spans.items[i].start - read;
		memmove(ta->text + written, ta->text + read, kept);
		written += kept;
		read = spans.items[i].end;

	}

	memmove(ta->text + written, ta->text + read, ta->text_len - read + 1);
	ta->text_len -= read - written;

	if(spans.count == 1) {
		textarea_lines_replace(ta, first, read - first, 0);

	} else {
		ta->lines_valid = 0;

	}

	ta->cursor = first;
	textarea_clear_selection(ta);

}

// [=]===^=[ textarea_hit_caret ]====================================[=]
static uint32_t textarea_hit_caret(struct mkgui_window *win, struct mkgui_textarea_data *ta, int32_t rx, int32_t ry, int32_t rh, int32_t mx, int32_t my, int32_t *visual_x, uint8_t *affinity) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, ta->widget_id);

	(void)rh;
	int32_t local_y = my - (ry + 1) + ta->scroll_y;
	int32_t hit_line = local_y / win->row_height;

	if(hit_line < 0) {
		hit_line = 0;

	}

	uint32_t lines = textarea_line_count(ta);
	uint32_t below = (uint32_t)hit_line >= lines;
	uint32_t start = textarea_line_offset(ta, below ? lines - 1 : (uint32_t)hit_line);
	uint32_t end = textarea_line_end(ta, start);
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, ta->text + start, end - start);
	uint32_t offset = 0;
	*visual_x = 0;
	*affinity = 0;

	if(layout) {
		if(below) {
			offset = end - start;
			*visual_x = layout->width;
			*affinity = MKGUI_CARET_ROW_RIGHT;

		} else {
			int32_t base = rx + sc(win, 4) - ta->scroll_x;
			offset = text_hit_affinity(layout, mx - base, 0, visual_x, affinity);

		}

		text_layout_release(layout);

	}

	return start + offset;

}

// [=]===^=[ textarea_hit_pos ]=================================================================[=]
static uint32_t textarea_hit_pos(struct mkgui_window *win, struct mkgui_textarea_data *ta, int32_t rx, int32_t ry, int32_t rh, int32_t mx, int32_t my) {
	int32_t x;
	uint8_t affinity;
	return textarea_hit_caret(win, ta, rx, ry, rh, mx, my, &x, &affinity);

}

// [=]===^=[ textarea_select_visual ]===========================================================[=]
static void textarea_select_visual(struct mkgui_window *win, struct mkgui_textarea_data *ta, int32_t x) {
	uint32_t anchor = textarea_line_start(ta, ta->navigation.anchor);
	uint32_t cursor = textarea_line_start(ta, ta->cursor);
	uint32_t first = anchor < cursor ? anchor : cursor;
	uint32_t last = anchor < cursor ? cursor : anchor;
	ta->visual.count = 0;
	ta->sel_start = ta->cursor;
	ta->sel_end = ta->cursor;

	for(uint32_t row = first;; row = last) {
		uint32_t end = textarea_line_end(ta, row);
		struct mkgui_text_layout *layout = text_layout_acquire(win->font, ta->text + row, end - row);

		if(!layout) {
			ta->visual.count = 0;
			return;

		}

		int32_t edge = x;
		int32_t left = INT32_MIN;
		int32_t right = INT32_MAX;

		if(row == anchor) {
			edge = ta->navigation.anchor_affinity == MKGUI_CARET_ROW_RIGHT ? layout->width : text_caret_x(layout, ta->navigation.anchor - anchor, ta->navigation.anchor_affinity);

		}

		if(first == last) {
			left = edge < x ? edge : x;
			right = edge < x ? x : edge;

		} else {
			uint32_t from_right = layout->rtl && (row == anchor ? ta->navigation.anchor_logical : ta->navigation.cursor_logical);

			if((row == first) != from_right) {
				left = edge;

			} else {
				right = edge;

			}
		}

		uint32_t ok = text_select_row(&ta->visual, layout, row, left, right);
		text_layout_release(layout);

		if(!ok || (row != last && !text_selection_add(&ta->visual, end, last))) {
			ta->visual.count = 0;
			return;

		}

		if(row == last) {
			break;

		}
	}

	if(ta->visual.count) {
		uint32_t lo = ta->visual.items[0].start;
		uint32_t hi = ta->visual.items[ta->visual.count - 1].end;
		ta->sel_start = ta->navigation.anchor;
		ta->sel_end = ta->cursor;

		if(ta->visual.count == 1 && ((lo == ta->sel_start && hi == ta->sel_end) || (lo == ta->sel_end && hi == ta->sel_start))) {
			ta->visual.count = 0;

		}
	}
}

// [=]===^=[ render_textarea ]====================================[=]
static void render_textarea(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	draw_input_frame(win, rect, disabled, focused);

	struct mkgui_textarea_data *ta = find_textarea_data_at(win, idx);

	if(!ta) {
		return;

	}

	int32_t clip_top = rect.y + 1;
	int32_t clip_bottom = rect.y + rect.h - 1;
	int32_t clip_left = rect.x + 1;
	int32_t clip_right = rect.x + rect.w - 1;

	struct mkgui_text_span single;
	struct mkgui_text_spans spans = textarea_selection_spans(ta, &single);
	uint32_t span = 0;

	if(!focused) {
		spans.count = 0;

	}

	int32_t first_y = render_clip_y1 > rect.y + 1 ? render_clip_y1 - rect.y - 1 : 0;
	uint32_t line = ta->scroll_y + first_y > 0 ? (uint32_t)(ta->scroll_y + first_y) / (uint32_t)win->row_height : 0;
	uint32_t line_start = textarea_line_offset(ta, line);
	uint32_t cursor_line = textarea_cursor_line(ta);
	uint32_t cursor_col = ta->cursor - textarea_line_start(ta, ta->cursor);

	uint32_t tc = disabled ? win->theme.text_disabled : win->theme.text;
	int32_t text_pad = sc(win, 4);
	int32_t cursor_inset = sc(win, 2);

	for(uint32_t i = line_start; i <= ta->text_len; ++i) {
		if(ta->lines_valid) {
			i = line + 1 < ta->line_count ? ta->line_offsets[line + 1] - 1 : ta->text_len;

		}

		if(i == ta->text_len || ta->text[i] == '\n') {
			int32_t draw_y = rect.y + 1 + (int32_t)line * win->row_height - ta->scroll_y;

			if(draw_y >= clip_bottom || draw_y >= render_clip_y2) {
				break;

			}

			if(draw_y + win->row_height > clip_top && draw_y < clip_bottom) {
				int32_t ty = draw_y + (win->row_height - win->font_height) / 2;
				int32_t tx = rect.x + text_pad - ta->scroll_x;

				uint32_t length = i - line_start;
				char *text = ta->text + line_start;
				uint32_t position = 0;

				while(span < spans.count && spans.items[span].end <= line_start) {
					++span;

				}

				for(uint32_t n = span; n < spans.count && spans.items[n].start < i; ++n) {
					uint32_t start = spans.items[n].start > line_start ? spans.items[n].start - line_start : 0;
					uint32_t end = spans.items[n].end < i ? spans.items[n].end - line_start : length;
					draw_text_background_n(win, tx, draw_y, win->row_height, text, length, start, end, win->theme.selection, clip_left, clip_right);
					push_text_span_clip_n(tx, ty, text, length, position, start, tc, clip_left, clip_top, clip_right, clip_bottom);
					push_text_span_clip_n(tx, ty, text, length, start, end, win->theme.sel_text, clip_left, clip_top, clip_right, clip_bottom);
					position = end;

				}

				push_text_span_clip_n(tx, ty, text, length, position, length, tc, clip_left, clip_top, clip_right, clip_bottom);

				if(focused && line == cursor_line) {
					struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);
					int32_t cx = tx + (layout ? text_caret_x(layout, cursor_col, ta->navigation.affinity) : 0);
					text_layout_release(layout);

					if(cx >= clip_left && cx < clip_right) {
						draw_line_v(win, cx, draw_y + cursor_inset, win->row_height - cursor_inset * 2, win->theme.text);

					}
				}

				if(win->drag_text_id == w->id && win->drag_text_drop_pos >= line_start && win->drag_text_drop_pos <= i) {
					int32_t dx = tx + text_position_x(win, text, length, win->drag_text_drop_pos - line_start);

					if(dx >= clip_left && dx < clip_right) {
						draw_line_v(win, dx, draw_y, win->row_height, win->theme.selection);
						draw_line_v(win, dx + 1, draw_y, win->row_height, win->theme.selection);

					}
				}
			}

			line_start = i + 1;
			++line;

		}
	}

	int32_t total_lines = (int32_t)textarea_line_count(ta);
	int32_t content_h = total_lines * win->row_height;
	int32_t view_h = rect.h - 2;

	if(content_h > view_h) {
		int32_t sb_x = rect.x + rect.w - win->scrollbar_w;
		fill_rect(win, sb_x, rect.y + 1, win->scrollbar_w - 1, rect.h - 2, win->theme.scrollbar_bg);

		int32_t min_thumb = sc(win, 20);
		int32_t sb_inset = sc(win, 2);
		int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);

		if(thumb_h < min_thumb) {
			thumb_h = min_thumb;

		}

		int32_t thumb_y = rect.y + 1 + (int32_t)((int64_t)ta->scroll_y * (view_h - thumb_h) / (content_h - view_h));
		fill_rounded_rect(win, sb_x + sb_inset, thumb_y, win->scrollbar_w - sb_inset * 2 - 1, thumb_h, win->theme.scrollbar_thumb, win->theme.corner_radius);

	}
}

// [=]===^=[ textarea_has_scrollbar ]==============================[=]
static uint32_t textarea_has_scrollbar(struct mkgui_window *win, uint32_t idx, struct mkgui_textarea_data *ta) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rh = win->rects[idx].h;
	int32_t content_h = (int32_t)textarea_line_count(ta) * win->row_height;
	return content_h > rh - 2;
}

// [=]===^=[ textarea_sb_hit ]========================================[=]
static int32_t textarea_sb_hit(struct mkgui_window *win, uint32_t idx, struct mkgui_textarea_data *ta, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_rect rect = win->rects[idx];
	int32_t sb_x = rect.x + rect.w - win->scrollbar_w;
	if(mx < sb_x || mx >= rect.x + rect.w) {
		return -1;
	}
	int32_t content_h = (int32_t)textarea_line_count(ta) * win->row_height;
	int32_t view_h = rect.h - 2;
	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);
	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;
	}
	int32_t max_scroll = content_h - view_h;
	if(max_scroll <= 0) {
		return -1;
	}
	int32_t thumb_y = rect.y + 1 + (int32_t)((int64_t)ta->scroll_y * (view_h - thumb_h) / max_scroll);
	return my - thumb_y;
}

// [=]===^=[ textarea_scroll_drag ]=================================[=]
static void textarea_scroll_drag(struct mkgui_window *win, uint32_t idx, struct mkgui_textarea_data *ta, int32_t my, int32_t offset) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t ry = win->rects[idx].y;
	int32_t rh = win->rects[idx].h;
	int32_t content_h = (int32_t)textarea_line_count(ta) * win->row_height;
	int32_t view_h = rh - 2;
	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);
	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;
	}
	int32_t max_scroll = content_h - view_h;
	if(max_scroll <= 0) {
		return;
	}
	int32_t track = view_h - thumb_h;
	if(track <= 0) {
		return;
	}
	int32_t thumb_pos = my - offset - (ry + 1);
	ta->scroll_y = (int32_t)((int64_t)thumb_pos * max_scroll / track);
	if(ta->scroll_y < 0) {
		ta->scroll_y = 0;
	}

	if(ta->scroll_y > max_scroll) {
		ta->scroll_y = max_scroll;
	}
	dirty_widget(win, idx);
}

// [=]===^=[ textarea_scroll_to_cursor ]=========================[=]
static void textarea_scroll_to_cursor(struct mkgui_window *win, uint32_t widget_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	struct mkgui_textarea_data *ta = find_textarea_data(win, widget_id);
	if(!ta) {
		return;
	}
	int32_t idx = find_widget_idx(win, widget_id);
	if(idx < 0) {
		return;
	}
	int32_t rh = win->rects[idx].h;
	int32_t view_h = rh - 2;
	int32_t cursor_line = (int32_t)textarea_cursor_line(ta);
	int32_t cursor_y = cursor_line * win->row_height;

	if(cursor_y < ta->scroll_y) {
		ta->scroll_y = cursor_y;
	}

	if(cursor_y + win->row_height > ta->scroll_y + view_h) {
		ta->scroll_y = cursor_y + win->row_height - view_h;
	}

	if(ta->scroll_y < 0) {
		ta->scroll_y = 0;
	}
}

// [=]===^=[ handle_textarea_click ]=============================[=]
// Press: scrollbar arms scroll-drag; hit inside selection arms text DnD; else caret + drag-select.
static uint32_t handle_textarea_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	(void)ev;
	struct mkgui_widget *hw = &win->widgets[idx];
	struct mkgui_textarea_data *ta = find_textarea_data_at(win, idx);
	if(ta && textarea_has_scrollbar(win, idx, ta)) {
		int32_t sb_off = textarea_sb_hit(win, idx, ta, win->mouse_x, win->mouse_y);
		if(sb_off >= 0) {
			win->drag_scrollbar_id = hw->id;
			win->drag_scrollbar_offset = sb_off;
			return 0;
		}
	}

	if(ta) {
		int32_t x;
		uint8_t affinity;
		uint32_t hit = textarea_hit_caret(win, ta, win->rects[idx].x, win->rects[idx].y, win->rects[idx].h, win->mouse_x, win->mouse_y, &x, &affinity);

		if(!(hw->style & MKGUI_TEXTAREA_READONLY) && textarea_selection_contains(ta, hit)) {
			win->drag_text_id = hw->id;
			win->drag_text_drop_pos = hit;
			return 0;

		}

		ta->cursor = hit;
		textarea_clear_selection(ta);
		ta->navigation.anchor_affinity = affinity;
		ta->navigation.affinity = affinity;
		win->drag_select_id = hw->id;
		dirty_widget(win, idx);
	}
	return 0;
}

// [=]===^=[ handle_textarea_key ]================================[=]
static uint32_t handle_textarea_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_textarea_data *ta = find_textarea_data(win, win->focus_id);

	if(!ta) {
		return 0;

	}

	struct mkgui_widget *w = find_widget(win, win->focus_id);
	uint32_t readonly = (w && (w->style & MKGUI_TEXTAREA_READONLY));
	uint32_t shift = (keymod & MKGUI_MOD_SHIFT);

	if(ks != MKGUI_KEY_UP && ks != MKGUI_KEY_DOWN) {
		ta->preferred_x_valid = 0;

	}

	switch(ks) {
		case MKGUI_KEY_RETURN: {
			if(readonly) {
				return 0;

			}

			if(!textarea_ensure_cap(ta, (size_t)ta->text_len + 2) || !textarea_undo_push_force(ta)) {
				return 0;

			}

			if(textarea_has_selection(ta)) {
				textarea_delete_selection(ta);

			}

			memmove(&ta->text[ta->cursor + 1], &ta->text[ta->cursor], ta->text_len - ta->cursor);
			ta->text[ta->cursor] = '\n';
			++ta->cursor;
			++ta->text_len;
			ta->text[ta->text_len] = '\0';
			textarea_lines_replace(ta, ta->cursor - 1, 0, 1);
			textarea_clear_selection(ta);
			dirty_widget_id(win, win->focus_id);
			textarea_scroll_to_cursor(win, win->focus_id);
			ev->type = MKGUI_EVENT_TEXTAREA_CHANGED;
			ev->id = win->focus_id;
			return 1;

		}

		case MKGUI_KEY_BACKSPACE: {
			if(readonly || !textarea_undo_push_force(ta)) {
				return 0;

			}

			if(textarea_has_selection(ta)) {
				textarea_delete_selection(ta);
				dirty_widget_id(win, win->focus_id);
				textarea_scroll_to_cursor(win, win->focus_id);
				ev->type = MKGUI_EVENT_TEXTAREA_CHANGED;
				ev->id = win->focus_id;
				return 1;

			}

			if(ta->cursor > 0) {
				uint32_t prev = text_character_step(win, ta->text, ta->cursor, -1);
				memmove(&ta->text[prev], &ta->text[ta->cursor], ta->text_len - ta->cursor + 1);
				ta->text_len -= (ta->cursor - prev);
				textarea_lines_replace(ta, prev, ta->cursor - prev, 0);
				ta->cursor = prev;
				textarea_clear_selection(ta);
				dirty_widget_id(win, win->focus_id);
				textarea_scroll_to_cursor(win, win->focus_id);
				ev->type = MKGUI_EVENT_TEXTAREA_CHANGED;
				ev->id = win->focus_id;
				return 1;

			}

			return 0;

		}

		case MKGUI_KEY_DELETE: {
			if(readonly || !textarea_undo_push_force(ta)) {
				return 0;

			}

			if(textarea_has_selection(ta)) {
				textarea_delete_selection(ta);
				dirty_widget_id(win, win->focus_id);
				textarea_scroll_to_cursor(win, win->focus_id);
				ev->type = MKGUI_EVENT_TEXTAREA_CHANGED;
				ev->id = win->focus_id;
				return 1;

			}

			if(ta->cursor < ta->text_len) {
				uint32_t next = text_character_step(win, ta->text, ta->cursor, 1);
				memmove(&ta->text[ta->cursor], &ta->text[next], ta->text_len - next + 1);
				ta->text_len -= (next - ta->cursor);
				textarea_lines_replace(ta, ta->cursor, next - ta->cursor, 0);
				dirty_widget_id(win, win->focus_id);
				ev->type = MKGUI_EVENT_TEXTAREA_CHANGED;
				ev->id = win->focus_id;
				return 1;

			}

			return 0;

		}

		case MKGUI_KEY_LEFT:
		case MKGUI_KEY_RIGHT:
		case MKGUI_KEY_UP:
		case MKGUI_KEY_DOWN: {
			uint32_t start = textarea_line_start(ta, ta->cursor);
			uint32_t end = textarea_line_end(ta, ta->cursor);
			struct mkgui_text_layout *layout = text_layout_acquire(win->font, ta->text + start, end - start);

			if(!layout) {
				return 0;

			}

			int32_t x = text_caret_x(layout, ta->cursor - start, ta->navigation.affinity);
			uint32_t horizontal = ks == MKGUI_KEY_LEFT || ks == MKGUI_KEY_RIGHT;
			int32_t direction = ks == MKGUI_KEY_UP || ks == MKGUI_KEY_LEFT ? -1 : 1;
			int32_t row_step = 0;
			uint32_t offset = ta->cursor - start;
			uint8_t affinity = ta->navigation.affinity;
			uint8_t rtl = (uint8_t)layout->rtl;

			if(horizontal) {
				int64_t nearest = INT64_MAX;

				for(uint32_t i = 0; i + 1 < layout->stop_count; ++i) {
					struct mkgui_text_stop *first = &layout->stops[i];
					struct mkgui_text_stop *last = &layout->stops[i + 1];
					int32_t a = text_pixel(first->after);
					int32_t b = text_pixel(last->before);
					uint32_t leading = direction > 0 ? a > b : a < b;
					int32_t edge = leading ? a : b;
					int64_t distance = ((int64_t)edge - x) * direction;

					if(a != b && distance > 0 && distance < nearest) {
						nearest = distance;
						affinity = leading ? MKGUI_CARET_AFTER : MKGUI_CARET_BEFORE;
						offset = leading ? first->offset : last->offset;

					}
				}

				if(nearest == INT64_MAX) {
					row_step = rtl ? -direction : direction;

				} else {
					x = (int32_t)(x + nearest * direction);

				}

			} else {
				if(!ta->preferred_x_valid) {
					ta->preferred_x = x;
					ta->preferred_x_valid = 1;

				}

				row_step = direction;

			}

			text_layout_release(layout);

			if((row_step < 0 && start) || (row_step > 0 && end < ta->text_len)) {
				uint32_t target = row_step < 0 ? start - 1 : end + 1;
				uint32_t next = textarea_line_start(ta, target);
				uint32_t limit = textarea_line_end(ta, target);
				layout = text_layout_acquire(win->font, ta->text + next, limit - next);

				if(!layout) {
					return 0;

				}

				if(shift && textarea_line_start(ta, ta->navigation.anchor) == start) {
					ta->navigation.anchor_logical = (uint8_t)horizontal;

				}

				ta->navigation.cursor_logical = (uint8_t)horizontal;

				if(horizontal) {
					offset = target - next;
					affinity = 0;
					x = text_cursor(layout, offset);

				} else {
					offset = text_hit_affinity(layout, ta->preferred_x, 0, &x, &affinity);

				}

				start = next;
				text_layout_release(layout);

			}

			ta->cursor = start + offset;

			if(shift) {
				textarea_select_visual(win, ta, x);

			} else {
				textarea_clear_selection(ta);
				ta->preferred_x_valid = !horizontal;
				ta->navigation.anchor_affinity = affinity;

			}

			ta->navigation.affinity = affinity;
			dirty_widget_id(win, win->focus_id);
			textarea_scroll_to_cursor(win, win->focus_id);
			ev->type = MKGUI_EVENT_TEXTAREA_CURSOR;
			ev->id = win->focus_id;
			ev->value = (int32_t)ta->cursor;
			return 1;

		}

		case MKGUI_KEY_HOME: {
			ta->cursor = textarea_line_start(ta, ta->cursor);

			if(shift) {
				ta->visual.count = 0;
				ta->navigation = (struct mkgui_textarea_navigation){ .anchor = ta->sel_start, .anchor_logical = 1, .cursor_logical = 1 };
				ta->sel_end = ta->cursor;

			} else {
				textarea_clear_selection(ta);

			}

			dirty_widget_id(win, win->focus_id);
			ev->type = MKGUI_EVENT_TEXTAREA_CURSOR;
			ev->id = win->focus_id;
			ev->value = (int32_t)ta->cursor;
			return 1;

		}

		case MKGUI_KEY_END: {
			ta->cursor = textarea_line_end(ta, ta->cursor);

			if(shift) {
				ta->visual.count = 0;
				ta->navigation = (struct mkgui_textarea_navigation){ .anchor = ta->sel_start, .anchor_logical = 1, .cursor_logical = 1 };
				ta->sel_end = ta->cursor;

			} else {
				textarea_clear_selection(ta);

			}

			dirty_widget_id(win, win->focus_id);
			ev->type = MKGUI_EVENT_TEXTAREA_CURSOR;
			ev->id = win->focus_id;
			ev->value = (int32_t)ta->cursor;
			return 1;

		}

		default: {
			if(len > 0 && (uint8_t)buf[0] >= 32) {
				if(readonly) {
					return 0;

				}

				uint32_t slen = (uint32_t)len;

				if(!textarea_ensure_cap(ta, (size_t)ta->text_len + slen + 1) || !textarea_undo_push(ta)) {
					return 0;

				}

				if(textarea_has_selection(ta)) {
					textarea_delete_selection(ta);

				}

				memmove(&ta->text[ta->cursor + slen], &ta->text[ta->cursor], ta->text_len - ta->cursor);
				memcpy(&ta->text[ta->cursor], buf, slen);
				ta->text_len += slen;
				ta->cursor += slen;
				ta->text[ta->text_len] = '\0';
				textarea_lines_replace(ta, ta->cursor - slen, 0, slen);
				textarea_clear_selection(ta);
				dirty_widget_id(win, win->focus_id);
				textarea_scroll_to_cursor(win, win->focus_id);
				ev->type = MKGUI_EVENT_TEXTAREA_CHANGED;
				ev->id = win->focus_id;
				return 1;

			}
		} break;
	}

	return 0;

}

// [=]===^=[ mkgui_textarea_set ]=================================[=]
MKGUI_API void mkgui_textarea_set(struct mkgui_window *win, uint32_t id, const char *text) {
	MKGUI_CHECK(win);

	if(!text) {
		text = "";

	}

	struct mkgui_textarea_data *ta = find_textarea_data(win, id);

	if(!ta) {
		return;

	}

	size_t text_len = strlen(text);

	if(text_len > UINT32_MAX) {
		return;

	}

	uint32_t slen = (uint32_t)text_len;

	if(!textarea_ensure_cap(ta, (size_t)slen + 1)) {
		return;

	}

	memcpy(ta->text, text, slen);
	ta->text[slen] = '\0';
	ta->text_len = slen;
	ta->lines_valid = 0;
	ta->cursor = 0;
	textarea_clear_selection(ta);
	ta->scroll_y = 0;
	ta->scroll_x = 0;
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_textarea_get ]=================================[=]
MKGUI_API const char *mkgui_textarea_get(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, "");
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	return ta ? ta->text : "";
}

// [=]===^=[ mkgui_textarea_set_readonly ]============================[=]
MKGUI_API void mkgui_textarea_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly) {
	MKGUI_CHECK(win);
	struct mkgui_widget *w = find_widget(win, id);
	if(!w) {
		return;
	}

	if(readonly) {
		w->style |= MKGUI_TEXTAREA_READONLY;

	} else {
		w->style &= ~MKGUI_TEXTAREA_READONLY;
	}
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_textarea_get_readonly ]============================[=]
MKGUI_API uint32_t mkgui_textarea_get_readonly(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_widget *w = find_widget(win, id);
	return (w && (w->style & MKGUI_TEXTAREA_READONLY)) ? 1 : 0;
}

// [=]===^=[ mkgui_textarea_get_cursor ]==============================[=]
MKGUI_API void mkgui_textarea_get_cursor(struct mkgui_window *win, uint32_t id, uint32_t *line, uint32_t *col) {
	MKGUI_CHECK(win);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	if(!ta) {
		if(line) { *line = 0; }
		if(col) { *col = 0; }
		return;
	}

	if(line) { *line = textarea_cursor_line(ta); }
	if(col) { *col = ta->cursor - textarea_line_start(ta, ta->cursor); }
}

// [=]===^=[ mkgui_textarea_set_cursor ]==============================[=]
MKGUI_API void mkgui_textarea_set_cursor(struct mkgui_window *win, uint32_t id, uint32_t line, uint32_t col) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);

	if(!ta) {
		return;

	}

	uint32_t pos = textarea_line_offset(ta, line);
	uint32_t line_end = textarea_line_end(ta, pos);
	uint32_t max_col = line_end - pos;

	if(col > max_col) {
		col = max_col;

	}

	struct mkgui_text_layout *layout = text_layout_acquire(win->font, ta->text + pos, max_col);

	if(layout) {
		uint32_t index = text_stop_index(layout, col);

		if(index == layout->stop_count || layout->stops[index].offset > col) {
			index = index ? index - 1 : 0;

		}

		col = layout->stops[index].offset;
		text_layout_release(layout);

	}

	ta->preferred_x_valid = 0;
	ta->cursor = pos + col;
	textarea_clear_selection(ta);
	textarea_scroll_to_cursor(win, id);
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_textarea_get_line_count ]==========================[=]
MKGUI_API uint32_t mkgui_textarea_get_line_count(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	return ta ? textarea_line_count(ta) : 0;
}

// [=]===^=[ mkgui_textarea_get_selection ]============================[=]
MKGUI_API void mkgui_textarea_get_selection(struct mkgui_window *win, uint32_t id, uint32_t *start, uint32_t *end) {
	MKGUI_CHECK(win);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	if(!ta) {
		if(start) { *start = 0; }
		if(end) { *end = 0; }
		return;
	}
	struct mkgui_text_span single;
	struct mkgui_text_spans spans = textarea_selection_spans(ta, &single);

	if(start) {
		*start = spans.count ? spans.items[0].start : ta->cursor;

	}

	if(end) {
		*end = spans.count ? spans.items[spans.count - 1].end : ta->cursor;

	}
}

// [=]===^=[ mkgui_textarea_get_selection_text ]===============================================[=]
MKGUI_API uint32_t mkgui_textarea_get_selection_text(struct mkgui_window *win, uint32_t id, char *out, uint32_t out_size) {
	MKGUI_CHECK_VAL(out && out_size, 0);
	out[0] = '\0';
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);

	if(ta) {
		struct mkgui_text_span single;
		struct mkgui_text_spans spans = textarea_selection_spans(ta, &single);
		uint32_t len = textarea_copy_spans(ta, spans, out, out_size - 1);
		out[len] = '\0';
		return len;

	}

	return 0;

}

// [=]===^=[ mkgui_textarea_insert ]=================================[=]
MKGUI_API void mkgui_textarea_insert(struct mkgui_window *win, uint32_t id, const char *text) {
	MKGUI_CHECK(win);

	if(!text) {
		return;

	}

	struct mkgui_textarea_data *ta = find_textarea_data(win, id);

	if(!ta) {
		return;

	}

	size_t text_len = strlen(text);

	if(text_len > UINT32_MAX) {
		return;

	}

	uint32_t slen = (uint32_t)text_len;

	if(!textarea_ensure_cap(ta, (size_t)ta->text_len + slen + 1)) {
		return;

	}

	if(textarea_has_selection(ta)) {
		textarea_delete_selection(ta);

	}

	memmove(&ta->text[ta->cursor + slen], &ta->text[ta->cursor], ta->text_len - ta->cursor);
	memcpy(&ta->text[ta->cursor], text, slen);
	ta->text_len += slen;
	ta->cursor += slen;
	ta->text[ta->text_len] = '\0';
	textarea_lines_replace(ta, ta->cursor - slen, 0, slen);
	textarea_clear_selection(ta);
	textarea_scroll_to_cursor(win, id);
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_textarea_append ]=================================[=]
MKGUI_API void mkgui_textarea_append(struct mkgui_window *win, uint32_t id, const char *text) {
	MKGUI_CHECK(win);

	if(!text) {
		return;

	}

	struct mkgui_textarea_data *ta = find_textarea_data(win, id);

	if(!ta) {
		return;

	}

	size_t text_len = strlen(text);

	if(text_len > UINT32_MAX) {
		return;

	}

	uint32_t slen = (uint32_t)text_len;

	if(!textarea_ensure_cap(ta, (size_t)ta->text_len + slen + 1)) {
		return;

	}

	memcpy(&ta->text[ta->text_len], text, slen);
	ta->text_len += slen;
	ta->text[ta->text_len] = '\0';
	textarea_lines_replace(ta, ta->text_len - slen, 0, slen);
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_textarea_scroll_to_end ]==========================[=]
MKGUI_API void mkgui_textarea_scroll_to_end(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	if(!ta) {
		return;
	}
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		return;
	}
	int32_t rh = win->rects[idx].h;
	int32_t view_h = rh - 2;
	int32_t content_h = (int32_t)textarea_line_count(ta) * win->row_height;
	int32_t max_scroll = content_h - view_h;
	if(max_scroll < 0) {
		max_scroll = 0;
	}
	ta->scroll_y = max_scroll;
	dirty_widget_id(win, id);
}
