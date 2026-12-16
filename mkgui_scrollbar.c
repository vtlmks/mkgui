// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ scroll_to_row ]==================================================================[=]
static int32_t scroll_to_row(int32_t scroll, int32_t row, int32_t height, int32_t viewport) {
	int32_t top = row * height;

	if(top < scroll) {
		scroll = top;

	}

	if(top + height > scroll + viewport) {
		scroll = top + height - viewport;

	}

	return scroll > 0 ? scroll : 0;

}

// [=]===^=[ navigate_rows ]==================================================================[=]
static uint32_t navigate_rows(uint32_t key, int32_t *row, int32_t count, int32_t page) {
	if(page < 1) {
		page = 1;

	}

	switch(key) {
		case MKGUI_KEY_UP: {
			if(*row > 0) {
				--*row;

			}
		} break;

		case MKGUI_KEY_DOWN: {
			if(*row < count - 1) {
				++*row;

			}
		} break;

		case MKGUI_KEY_PAGE_UP: {
			*row -= page;

			if(*row < 0) {
				*row = 0;

			}
		} break;

		case MKGUI_KEY_PAGE_DOWN: {
			*row += page;

			if(*row >= count) {
				*row = count - 1;

			}
		} break;

		case MKGUI_KEY_HOME: {
			*row = 0;

		} break;

		case MKGUI_KEY_END: {
			*row = count - 1;

		} break;

		default: {
			return 0;

		}
	}

	return 1;

}

// [=]===^=[ scroll_track ]====================================================================[=]
static inline struct mkgui_scroll_track scroll_track(struct mkgui_window *win, int32_t start, int32_t extent, int32_t total, int32_t thumb) {
	int32_t minimum = sc(win, 20);

	if(thumb < minimum) {
		thumb = minimum;

	}

	return (struct mkgui_scroll_track){ start, thumb, extent - thumb, total - extent };

}

// [=]===^=[ view_track ]======================================================================[=]
static inline struct mkgui_scroll_track view_track(struct mkgui_window *win, int32_t start, int32_t extent, int32_t total) {
	return scroll_track(win, start, extent, total, extent * extent / total);

}

// [=]===^=[ column_track ]====================================================================[=]
static inline struct mkgui_scroll_track column_track(struct mkgui_window *win, int32_t start, int32_t width, int32_t total) {
	return scroll_track(win, start, width, total, (int32_t)((int64_t)width * width / total));

}

// [=]===^=[ thumb_start ]=====================================================================[=]
static inline int32_t thumb_start(struct mkgui_scroll_track track, int32_t scroll) {
	return track.start + (int32_t)((int64_t)scroll * track.travel / track.range);

}

// [=]===^=[ thumb_hit ]=======================================================================[=]
static uint32_t thumb_hit(struct mkgui_scroll_track track, int32_t scroll, int32_t mouse) {
	int32_t start = thumb_start(track, scroll);

	if(mouse < start) {
		return 2;

	}

	return mouse >= start + track.thumb ? 3 : 1;

}

// [=]===^=[ drag_scroll_thumb ]===============================================================[=]
static uint32_t drag_scroll_thumb(struct mkgui_window *win, struct mkgui_scroll_track track, int32_t mouse, int32_t *scroll) {
	if(track.travel <= 0) {
		return 0;

	}

	float fraction = (float)(mouse - track.start - win->drag_scrollbar_offset) / (float)track.travel;

	if(fraction < 0.0f) {
		fraction = 0.0f;

	} else if(fraction > 1.0f) {
		fraction = 1.0f;

	}

	*scroll = (int32_t)(fraction * (float)track.range);
	return 1;

}

// [=]===^=[ draw_view_scrollbar ]=============================================================[=]
static void draw_view_scrollbar(struct mkgui_window *win, int32_t x, int32_t y, int32_t height, int32_t total, int32_t scroll, uint32_t dragging) {
	fill_rect(win, x, y, win->scrollbar_w, height, win->theme.scrollbar_bg);

	if(total > height) {
		struct mkgui_scroll_track track = view_track(win, y, height, total);
		uint32_t color = dragging ? win->theme.widget_hover : win->theme.scrollbar_thumb;
		int32_t inset = sc(win, 2);
		fill_rounded_rect(win, x + inset, thumb_start(track, scroll), win->scrollbar_w - inset * 2, track.thumb, color, win->theme.corner_radius);

	}
}

// [=]===^=[ draw_column_scrollbar ]===========================================================[=]
static void draw_column_scrollbar(struct mkgui_window *win, int32_t x, int32_t y, int32_t width, int32_t total, int32_t scroll, uint32_t dragging) {
	struct mkgui_scroll_track track = column_track(win, x, width, total);
	uint32_t color = dragging ? win->theme.widget_hover : win->theme.scrollbar_thumb;
	int32_t inset = sc(win, 2);
	fill_rect(win, x, y, width, win->scrollbar_w, win->theme.scrollbar_bg);
	fill_rounded_rect(win, thumb_start(track, scroll), y + inset, track.thumb, win->scrollbar_w - inset * 2, color, win->theme.corner_radius);

}

// [=]===^=[ find_scrollbar_data ]================================[=]
static struct mkgui_scrollbar_data *find_scrollbar_data(struct mkgui_window *win, uint32_t id) {
	for(uint32_t i = 0; i < win->scrollbar_count; ++i) {
		if(win->scrollbars[i].id == id) {
			return &win->scrollbars[i];
		}
	}
	return NULL;
}

// [=]===^=[ mkgui_scrollbar_setup ]==============================[=]
MKGUI_API void mkgui_scrollbar_setup(struct mkgui_window *win, uint32_t id, int32_t max_value, int32_t page_size) {
	MKGUI_CHECK(win);
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, id);
	if(!sb) {
		MKGUI_AUX_GROW(&win->arenas.scrollbars, win->scrollbar_count, win->scrollbar_cap, struct mkgui_scrollbar_data);
		if(win->scrollbar_count >= win->scrollbar_cap) {
			return;
		}
		sb = &win->scrollbars[win->scrollbar_count++];
		sb->id = id;
	}
	sb->value = 0;
	sb->max_value = max_value;
	sb->page_size = page_size;
}

// [=]===^=[ mkgui_scrollbar_set ]================================[=]
MKGUI_API void mkgui_scrollbar_set(struct mkgui_window *win, uint32_t id, int32_t value) {
	MKGUI_CHECK(win);
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, id);
	if(!sb) {
		return;
	}
	int32_t max_scroll = sb->max_value - sb->page_size;
	if(max_scroll < 0) {
		max_scroll = 0;
	}

	if(value < 0) {
		value = 0;
	}

	if(value > max_scroll) {
		value = max_scroll;
	}
	sb->value = value;
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_scrollbar_get ]================================[=]
MKGUI_API int32_t mkgui_scrollbar_get(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, id);
	if(!sb) {
		return 0;
	}
	return sb->value;
}

// [=]===^=[ scrollbar_thumb_rect ]===============================[=]
static void scrollbar_thumb_rect(struct mkgui_window *win, uint32_t idx, struct mkgui_scrollbar_data *sb, int32_t *out_ty, int32_t *out_th) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];
	uint32_t horizontal = (w->flags & MKGUI_VERTICAL) ? 0 : 1;

	int32_t track = horizontal ? rect.w : rect.h;
	if(track < 1) {
		track = 1;
	}

	int32_t total = sb->max_value;
	if(total < 1) {
		total = 1;
	}
	int32_t min_thumb = sc(win, 20);
	int32_t thumb = track * sb->page_size / total;
	if(thumb < min_thumb) {
		thumb = min_thumb;
	}

	if(thumb > track) {
		thumb = track;
	}

	int32_t max_scroll = sb->max_value - sb->page_size;
	if(max_scroll < 1) {
		max_scroll = 1;
	}
	int32_t pos = (int32_t)((int64_t)sb->value * (track - thumb) / max_scroll);
	if(pos < 0) {
		pos = 0;
	}

	if(pos > track - thumb) {
		pos = track - thumb;
	}

	*out_ty = (horizontal ? rect.x : rect.y) + pos;
	*out_th = thumb;
}

// [=]===^=[ render_scrollbar ]===================================[=]
static void render_scrollbar(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, w->id);
	if(!sb) {
		return;
	}

	struct mkgui_rect rect = win->rects[idx];
	uint32_t horizontal = (w->flags & MKGUI_VERTICAL) ? 0 : 1;

	fill_rect(win, rect.x, rect.y, rect.w, rect.h, win->theme.scrollbar_bg);

	if(sb->max_value <= sb->page_size) {
		return;
	}

	int32_t thumb_pos, thumb_len;
	scrollbar_thumb_rect(win, idx, sb, &thumb_pos, &thumb_len);

	uint32_t thumb_color = (win->drag_scrollbar_id == w->id) ? win->theme.widget_hover : win->theme.scrollbar_thumb;
	if(win->hover_id == w->id && win->drag_scrollbar_id != w->id) {
		thumb_color = win->theme.scrollbar_thumb_hover;
	}

	int32_t r = win->theme.corner_radius;
	int32_t inset = sc(win, 2);
	if(horizontal) {
		fill_rounded_rect(win, thumb_pos, rect.y + inset, thumb_len, rect.h - inset * 2, thumb_color, r);
	} else {
		fill_rounded_rect(win, rect.x + inset, thumb_pos, rect.w - inset * 2, thumb_len, thumb_color, r);
	}
}

// [=]===^=[ scrollbar_hit_thumb ]================================[=]
static uint32_t scrollbar_hit_thumb(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, w->id);
	if(!sb || sb->max_value <= sb->page_size) {
		return 0;
	}

	int32_t thumb_pos, thumb_len;
	scrollbar_thumb_rect(win, idx, sb, &thumb_pos, &thumb_len);

	uint32_t horizontal = (w->flags & MKGUI_VERTICAL) ? 0 : 1;
	int32_t coord = horizontal ? mx : my;
	return (coord >= thumb_pos && coord < thumb_pos + thumb_len) ? 1 : 0;
}

// [=]===^=[ scrollbar_thumb_drag_offset ]========================[=]
static int32_t scrollbar_thumb_drag_offset(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, w->id);
	if(!sb) {
		return 0;
	}

	int32_t thumb_pos, thumb_len;
	scrollbar_thumb_rect(win, idx, sb, &thumb_pos, &thumb_len);

	uint32_t horizontal = (w->flags & MKGUI_VERTICAL) ? 0 : 1;
	int32_t coord = horizontal ? mx : my;
	return coord - thumb_pos;
}

// [=]===^=[ scrollbar_drag_to ]==================================[=]
static void scrollbar_drag_to(struct mkgui_window *win, uint32_t id, int32_t mx, int32_t my) {
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		return;
	}
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, w->id);
	if(!sb) {
		return;
	}

	uint32_t horizontal = (w->flags & MKGUI_VERTICAL) ? 0 : 1;
	int32_t track = horizontal ? win->rects[idx].w : win->rects[idx].h;
	int32_t origin = horizontal ? win->rects[idx].x : win->rects[idx].y;
	int32_t coord = horizontal ? mx : my;

	int32_t total = sb->max_value;
	if(total < 1) {
		total = 1;
	}
	int32_t min_thumb = sc(win, 20);
	int32_t thumb = track * sb->page_size / total;
	if(thumb < min_thumb) {
		thumb = min_thumb;
	}

	if(thumb > track) {
		thumb = track;
	}

	int32_t usable = track - thumb;
	if(usable < 1) {
		return;
	}

	int32_t max_scroll = sb->max_value - sb->page_size;
	if(max_scroll < 0) {
		max_scroll = 0;
	}

	float frac = (float)(coord - origin - win->drag_scrollbar_offset) / (float)usable;
	if(frac < 0.0f) {
		frac = 0.0f;
	}

	if(frac > 1.0f) {
		frac = 1.0f;
	}

	sb->value = (int32_t)(frac * (float)max_scroll);
	dirty_widget(win, (uint32_t)idx);
}

// [=]===^=[ scrollbar_scroll ]=================================[=]
static void scrollbar_scroll(struct mkgui_window *win, uint32_t id, int32_t direction) {
	struct mkgui_scrollbar_data *sb = find_scrollbar_data(win, id);
	if(!sb) {
		return;
	}
	int32_t step = sb->page_size / 4;
	if(step < 1) {
		step = 1;
	}
	int32_t max_scroll = sb->max_value - sb->page_size;
	if(max_scroll < 0) {
		max_scroll = 0;
	}
	sb->value += direction * step;
	if(sb->value < 0) {
		sb->value = 0;
	}

	if(sb->value > max_scroll) {
		sb->value = max_scroll;
	}
	dirty_widget_id(win, id);
}

// [=]===^=[ handle_scrollbar_click ]============================[=]
// Thumb hit arms drag and returns 0; trough hit pages toward the click and emits SCROLL.
static uint32_t handle_scrollbar_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	struct mkgui_widget *hw = &win->widgets[idx];
	if(scrollbar_hit_thumb(win, idx, win->mouse_x, win->mouse_y)) {
		win->drag_scrollbar_id = hw->id;
		win->drag_scrollbar_offset = scrollbar_thumb_drag_offset(win, idx, win->mouse_x, win->mouse_y);
		return 0;
	}
	scrollbar_scroll(win, hw->id, win->mouse_y > win->rects[idx].y + win->rects[idx].h / 2 ? 1 : -1);
	ev->type = MKGUI_EVENT_SCROLL;
	ev->id = hw->id;
	struct mkgui_scrollbar_data *sbd = find_scrollbar_data(win, hw->id);
	ev->value = sbd ? sbd->value : 0;
	return 1;
}
