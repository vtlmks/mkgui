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
	return ta->sel_start != ta->sel_end;
}

// [=]===^=[ textarea_sel_range ]=================================[=]
static void textarea_sel_range(struct mkgui_textarea_data *ta, uint32_t *lo, uint32_t *hi) {
	if(ta->sel_start < ta->sel_end) {
		*lo = ta->sel_start;
		*hi = ta->sel_end;
	} else {
		*lo = ta->sel_end;
		*hi = ta->sel_start;
	}
}

// [=]===^=[ textarea_clear_selection ]============================[=]
static void textarea_clear_selection(struct mkgui_textarea_data *ta) {
	ta->sel_start = ta->cursor;
	ta->sel_end = ta->cursor;
}

// [=]===^=[ textarea_delete_selection ]===========================[=]
static void textarea_delete_selection(struct mkgui_textarea_data *ta) {
	uint32_t lo, hi;
	textarea_sel_range(ta, &lo, &hi);
	memmove(&ta->text[lo], &ta->text[hi], ta->text_len - hi);
	ta->text_len -= (hi - lo);
	ta->text[ta->text_len] = '\0';
	textarea_lines_replace(ta, lo, hi - lo, 0);
	ta->cursor = lo;
	ta->sel_start = lo;
	ta->sel_end = lo;

}

// [=]===^=[ textarea_hit_pos ]====================================[=]
static uint32_t textarea_hit_pos(struct mkgui_window *win, struct mkgui_textarea_data *ta, int32_t rx, int32_t ry, int32_t rh, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, ta->widget_id);

	(void)rh;
	int32_t local_y = my - (ry + 1) + ta->scroll_y;
	int32_t hit_line = local_y / win->row_height;

	if(hit_line < 0) {
		hit_line = 0;

	}

	uint32_t start = textarea_line_offset(ta, (uint32_t)hit_line);
	uint32_t end = textarea_line_end(ta, start);
	int32_t x = rx + sc(win, 4) - ta->scroll_x;

	return start + text_position_at(win, ta->text + start, end - start, mx - x);

}

// [=]===^=[ render_textarea ]====================================[=]
static void render_textarea(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	uint32_t input_bg = disabled_blend(win->theme.input_bg, win->theme.bg, disabled);
	uint32_t border_color = disabled_blend(focused ? win->theme.highlight : win->theme.widget_border, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_SUNKEN, rx, ry, rw, rh, input_bg, border_color);

	struct mkgui_textarea_data *ta = find_textarea_data(win, w->id);

	if(!ta) {
		return;

	}

	int32_t clip_top = ry + 1;
	int32_t clip_bottom = ry + rh - 1;
	int32_t clip_left = rx + 1;
	int32_t clip_right = rx + rw - 1;

	uint32_t has_sel = (focused && textarea_has_selection(ta));
	uint32_t sel_lo = 0, sel_hi = 0;

	if(has_sel) {
		textarea_sel_range(ta, &sel_lo, &sel_hi);

	}

	int32_t first_y = render_clip_y1 > ry + 1 ? render_clip_y1 - ry - 1 : 0;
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
			int32_t draw_y = ry + 1 + (int32_t)line * win->row_height - ta->scroll_y;

			if(draw_y >= clip_bottom || draw_y >= render_clip_y2) {
				break;

			}

			if(draw_y + win->row_height > clip_top && draw_y < clip_bottom) {
				int32_t ty = draw_y + (win->row_height - win->font_height) / 2;
				int32_t tx = rx + text_pad - ta->scroll_x;

				uint32_t length = i - line_start;
				char *text = ta->text + line_start;
				uint32_t start = sel_lo > line_start ? sel_lo - line_start : 0;
				uint32_t end = sel_hi < i ? sel_hi - line_start : length;

				if(has_sel && sel_lo < i && sel_hi > line_start) {
					draw_text_background_n(win, tx, draw_y, win->row_height, text, length, start, end, win->theme.selection, clip_left, clip_right);

				}

				if(!has_sel || sel_lo >= i || sel_hi <= line_start) {
					start = end = 0;

				}

				push_text_span_clip_n(tx, ty, text, length, 0, start, tc, clip_left, clip_top, clip_right, clip_bottom);
				push_text_span_clip_n(tx, ty, text, length, end, length, tc, clip_left, clip_top, clip_right, clip_bottom);

				if(has_sel && sel_lo < i && sel_hi > line_start) {
					push_text_span_clip_n(tx, ty, text, length, start, end, win->theme.sel_text, clip_left, clip_top, clip_right, clip_bottom);

				}

				if(focused && line == cursor_line) {
					int32_t cx = tx + text_position_x(win, text, length, cursor_col);

					if(cx >= clip_left && cx < clip_right) {
						draw_vline(win->pixels, win->win_w, win->win_h, cx, draw_y + cursor_inset, win->row_height - cursor_inset * 2, win->theme.sel_text);

					}
				}

				if(win->drag_text_id == w->id && win->drag_text_drop_pos >= line_start && win->drag_text_drop_pos <= i) {
					int32_t dx = tx + text_position_x(win, text, length, win->drag_text_drop_pos - line_start);

					if(dx >= clip_left && dx < clip_right) {
						draw_vline(win->pixels, win->win_w, win->win_h, dx, draw_y, win->row_height, win->theme.selection);
						draw_vline(win->pixels, win->win_w, win->win_h, dx + 1, draw_y, win->row_height, win->theme.selection);

					}
				}
			}

			line_start = i + 1;
			++line;

		}
	}

	int32_t total_lines = (int32_t)textarea_line_count(ta);
	int32_t content_h = total_lines * win->row_height;
	int32_t view_h = rh - 2;

	if(content_h > view_h) {
		int32_t sb_x = rx + rw - win->scrollbar_w;
		draw_rect_fill(win->pixels, win->win_w, win->win_h, sb_x, ry + 1, win->scrollbar_w - 1, rh - 2, win->theme.scrollbar_bg);

		int32_t min_thumb = sc(win, 20);
		int32_t sb_inset = sc(win, 2);
		int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);

		if(thumb_h < min_thumb) {
			thumb_h = min_thumb;

		}

		int32_t thumb_y = ry + 1 + (int32_t)((int64_t)ta->scroll_y * (view_h - thumb_h) / (content_h - view_h));
		draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, sb_x + sb_inset, thumb_y, win->scrollbar_w - sb_inset * 2 - 1, thumb_h, win->theme.scrollbar_thumb, win->theme.corner_radius);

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

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t sb_x = rx + rw - win->scrollbar_w;
	if(mx < sb_x || mx >= rx + rw) {
		return -1;
	}
	int32_t content_h = (int32_t)textarea_line_count(ta) * win->row_height;
	int32_t view_h = rh - 2;
	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);
	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;
	}
	int32_t max_scroll = content_h - view_h;
	if(max_scroll <= 0) {
		return -1;
	}
	int32_t thumb_y = ry + 1 + (int32_t)((int64_t)ta->scroll_y * (view_h - thumb_h) / max_scroll);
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
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	(void)ev;
	struct mkgui_widget *hw = &win->widgets[idx];
	struct mkgui_textarea_data *ta = find_textarea_data(win, hw->id);
	if(ta && textarea_has_scrollbar(win, idx, ta)) {
		int32_t sb_off = textarea_sb_hit(win, idx, ta, win->mouse_x, win->mouse_y);
		if(sb_off >= 0) {
			win->drag_scrollbar_id = hw->id;
			win->drag_scrollbar_offset = sb_off;
			return 0;
		}
	}

	if(ta) {
		uint32_t hit = textarea_hit_pos(win, ta, win->rects[idx].x, win->rects[idx].y, win->rects[idx].h, win->mouse_x, win->mouse_y);
		if(textarea_has_selection(ta) && !(hw->style & MKGUI_TEXTAREA_READONLY)) {
			uint32_t lo, hi2;
			textarea_sel_range(ta, &lo, &hi2);
			if(hit >= lo && hit < hi2) {
				win->drag_text_id = hw->id;
				win->drag_text_drop_pos = hit;
				return 0;
			}
		}
		ta->cursor = hit;
		textarea_clear_selection(ta);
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

			if(!textarea_ensure_cap(ta, (size_t)ta->text_len + 2)) {
				return 0;

			}

			textarea_undo_push_force(ta);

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
			if(readonly) {
				return 0;

			}

			textarea_undo_push_force(ta);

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
			if(readonly) {
				return 0;

			}

			textarea_undo_push_force(ta);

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

		case MKGUI_KEY_LEFT: {
			ta->cursor = text_visual_step(win, ta->text, ta->cursor, -1);

			if(shift) {
				ta->sel_end = ta->cursor;

			} else {
				textarea_clear_selection(ta);

			}

			dirty_widget_id(win, win->focus_id);
			textarea_scroll_to_cursor(win, win->focus_id);
			ev->type = MKGUI_EVENT_TEXTAREA_CURSOR;
			ev->id = win->focus_id;
			ev->value = (int32_t)ta->cursor;
			return 1;

		}

		case MKGUI_KEY_RIGHT: {
			ta->cursor = text_visual_step(win, ta->text, ta->cursor, 1);

			if(shift) {
				ta->sel_end = ta->cursor;

			} else {
				textarea_clear_selection(ta);

			}

			dirty_widget_id(win, win->focus_id);
			textarea_scroll_to_cursor(win, win->focus_id);
			ev->type = MKGUI_EVENT_TEXTAREA_CURSOR;
			ev->id = win->focus_id;
			ev->value = (int32_t)ta->cursor;
			return 1;

		}

		case MKGUI_KEY_UP: {
			uint32_t ls = textarea_line_start(ta, ta->cursor);
			uint32_t end = textarea_line_end(ta, ta->cursor);

			if(!ta->preferred_x_valid) {
				ta->preferred_x = text_position_x(win, ta->text + ls, end - ls, ta->cursor - ls);
				ta->preferred_x_valid = 1;

			}

			if(ls > 0) {
				uint32_t prev_ls = textarea_line_start(ta, ls - 1);
				uint32_t prev_len = ls - 1 - prev_ls;
				ta->cursor = prev_ls + text_position_at(win, ta->text + prev_ls, prev_len, ta->preferred_x);

			}

			if(shift) {
				ta->sel_end = ta->cursor;

			} else {
				textarea_clear_selection(ta);

			}

			dirty_widget_id(win, win->focus_id);
			textarea_scroll_to_cursor(win, win->focus_id);
			ev->type = MKGUI_EVENT_TEXTAREA_CURSOR;
			ev->id = win->focus_id;
			ev->value = (int32_t)ta->cursor;
			return 1;

		}

		case MKGUI_KEY_DOWN: {
			uint32_t le = textarea_line_end(ta, ta->cursor);
			uint32_t ls = textarea_line_start(ta, ta->cursor);
			if(!ta->preferred_x_valid) {
				ta->preferred_x = text_position_x(win, ta->text + ls, le - ls, ta->cursor - ls);
				ta->preferred_x_valid = 1;

			}

			if(le < ta->text_len) {
				uint32_t next_ls = le + 1;
				uint32_t next_le = textarea_line_end(ta, next_ls);
				uint32_t next_len = next_le - next_ls;
				ta->cursor = next_ls + text_position_at(win, ta->text + next_ls, next_len, ta->preferred_x);

			}

			if(shift) {
				ta->sel_end = ta->cursor;

			} else {
				textarea_clear_selection(ta);

			}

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

				if(!textarea_ensure_cap(ta, (size_t)ta->text_len + slen + 1)) {
					return 0;

				}

				textarea_undo_push(ta);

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
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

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
	ta->sel_start = 0;
	ta->sel_end = 0;
	ta->scroll_y = 0;
	ta->scroll_x = 0;
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_textarea_get ]=================================[=]
MKGUI_API const char *mkgui_textarea_get(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, "");
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	return ta ? ta->text : "";
}

// [=]===^=[ mkgui_textarea_set_readonly ]============================[=]
MKGUI_API void mkgui_textarea_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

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
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_widget *w = find_widget(win, id);
	return (w && (w->style & MKGUI_TEXTAREA_READONLY)) ? 1 : 0;
}

// [=]===^=[ mkgui_textarea_get_cursor ]==============================[=]
MKGUI_API void mkgui_textarea_get_cursor(struct mkgui_window *win, uint32_t id, uint32_t *line, uint32_t *col) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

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
	ta->sel_start = ta->cursor;
	ta->sel_end = ta->cursor;
	textarea_scroll_to_cursor(win, id);
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_textarea_get_line_count ]==========================[=]
MKGUI_API uint32_t mkgui_textarea_get_line_count(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	return ta ? textarea_line_count(ta) : 0;
}

// [=]===^=[ mkgui_textarea_get_selection ]============================[=]
MKGUI_API void mkgui_textarea_get_selection(struct mkgui_window *win, uint32_t id, uint32_t *start, uint32_t *end) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_textarea_data *ta = find_textarea_data(win, id);
	if(!ta) {
		if(start) { *start = 0; }
		if(end) { *end = 0; }
		return;
	}
	uint32_t lo, hi;
	textarea_sel_range(ta, &lo, &hi);
	if(start) { *start = lo; }
	if(end) { *end = hi; }
}

// [=]===^=[ mkgui_textarea_insert ]=================================[=]
MKGUI_API void mkgui_textarea_insert(struct mkgui_window *win, uint32_t id, const char *text) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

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
	ta->sel_start = ta->cursor;
	ta->sel_end = ta->cursor;
	textarea_scroll_to_cursor(win, id);
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_textarea_append ]=================================[=]
MKGUI_API void mkgui_textarea_append(struct mkgui_window *win, uint32_t id, const char *text) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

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
