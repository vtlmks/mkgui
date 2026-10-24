// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#define MKGUI_RICHLIST_DEFAULT_ROW_HEIGHT 56

// [=]===^=[ richlist_clamp_scroll ]===============================[=]
static void richlist_clamp_scroll(struct mkgui_richlist_data *rl, int32_t content_h) {
	int32_t total = (int32_t)rl->row_count * rl->row_height;
	int32_t max_scroll = total - content_h;
	if(max_scroll < 0) {
		max_scroll = 0;
	}

	if(rl->scroll_y < 0) {
		rl->scroll_y = 0;
	}

	if(rl->scroll_y > max_scroll) {
		rl->scroll_y = max_scroll;
	}
}

// [=]===^=[ richlist_scrollbar_hit ]==============================[=]
static uint32_t richlist_scrollbar_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_richlist_data *rl = find_richlist_data(win, w->id);
	if(!rl || rl->row_count == 0) {
		return 0;
	}

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	int32_t sb_x = rx + rw - win->scrollbar_w - 1;
	int32_t sb_y = ry + 1;
	int32_t sb_h = rh - 2;

	if(mx < sb_x || mx >= sb_x + win->scrollbar_w || my < sb_y || my >= sb_y + sb_h) {
		return 0;
	}

	int32_t total_h = (int32_t)rl->row_count * rl->row_height;
	if(total_h <= sb_h) {
		return 0;
	}

	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = sb_h * sb_h / total_h;
	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;
	}
	int32_t thumb_y = sb_y + (int32_t)((int64_t)rl->scroll_y * (sb_h - thumb_h) / (total_h - sb_h));

	if(my >= thumb_y && my < thumb_y + thumb_h) {
		return 1;
	}
	return (my < thumb_y) ? 2 : 3;
}

// [=]===^=[ richlist_thumb_offset ]===============================[=]
static int32_t richlist_thumb_offset(struct mkgui_window *win, uint32_t idx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_richlist_data *rl = find_richlist_data(win, w->id);
	if(!rl) {
		return 0;
	}

	int32_t ry = win->rects[idx].y;
	int32_t rh = win->rects[idx].h;
	int32_t sb_y = ry + 1;
	int32_t sb_h = rh - 2;

	int32_t total_h = (int32_t)rl->row_count * rl->row_height;
	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = sb_h * sb_h / total_h;
	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;
	}
	int32_t thumb_y = sb_y + (int32_t)((int64_t)rl->scroll_y * (sb_h - thumb_h) / (total_h - sb_h));
	return my - thumb_y;
}

// [=]===^=[ richlist_scroll_to_y ]================================[=]
static void richlist_scroll_to_y(struct mkgui_window *win, uint32_t id, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		return;
	}
	struct mkgui_richlist_data *rl = find_richlist_data(win, id);
	if(!rl) {
		return;
	}

	int32_t ry = win->rects[idx].y;
	int32_t rh = win->rects[idx].h;
	int32_t sb_y = ry + 1;
	int32_t sb_h = rh - 2;

	int32_t total_h = (int32_t)rl->row_count * rl->row_height;
	if(total_h <= sb_h) {
		return;
	}
	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = sb_h * sb_h / total_h;
	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;
	}

	int32_t usable = sb_h - thumb_h;
	if(usable < 1) {
		return;
	}

	float frac = (float)(my - sb_y - win->drag_scrollbar_offset) / (float)usable;
	if(frac < 0.0f) {
		frac = 0.0f;
	}

	if(frac > 1.0f) {
		frac = 1.0f;
	}

	rl->scroll_y = (int32_t)(frac * (float)(total_h - sb_h));
	dirty_all(win);
}

// [=]===^=[ richlist_row_hit ]====================================[=]
static int32_t richlist_row_hit(struct mkgui_window *win, uint32_t idx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t ry = win->rects[idx].y;
	int32_t rh = win->rects[idx].h;

	struct mkgui_richlist_data *rl = find_richlist_data(win, win->widgets[idx].id);
	if(!rl) {
		return -1;
	}

	int32_t content_y = ry + 1;
	int32_t content_bottom = ry + rh - 1;

	if(my < content_y || my >= content_bottom) {
		return -1;
	}

	int32_t sb_x = win->rects[idx].x + win->rects[idx].w - win->scrollbar_w - 1;
	if(win->mouse_x >= sb_x) {
		return -1;
	}

	int32_t row = (my - content_y + rl->scroll_y) / rl->row_height;
	if(row < 0 || row >= (int32_t)rl->row_count) {
		return -1;
	}
	return row;
}

// [=]===^=[ render_richlist ]=====================================[=]
static void render_richlist(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	struct mkgui_richlist_data *rl = find_richlist_data(win, w->id);

	if(!rl) {
		return;

	}

	uint32_t focused = (win->focus_id == w->id);

	draw_patch(win, MKGUI_STYLE_SUNKEN, rx, ry, rw, rh, win->theme.input_bg, focused ? win->theme.highlight : win->theme.widget_border);

	int32_t content_w = rw - 2 - win->scrollbar_w;
	int32_t content_y = ry + 1;
	int32_t content_h = rh - 2;

	richlist_clamp_scroll(rl, content_h);

	int32_t clip_left = rx + 1;
	int32_t clip_right = rx + 1 + content_w;
	int32_t clip_top = content_y;
	int32_t clip_bottom = content_y + content_h;
	int32_t saved_clip_x1 = render_clip_x1;
	int32_t saved_clip_y1 = render_clip_y1;
	int32_t saved_clip_x2 = render_clip_x2;
	int32_t saved_clip_y2 = render_clip_y2;

	if(clip_left > render_clip_x1) {
		render_clip_x1 = clip_left;

	}

	if(clip_top > render_clip_y1) {
		render_clip_y1 = clip_top;

	}

	if(clip_right < render_clip_x2) {
		render_clip_x2 = clip_right;

	}

	if(clip_bottom < render_clip_y2) {
		render_clip_y2 = clip_bottom;

	}

	int32_t visible_rows = content_h / rl->row_height + 2;
	int32_t first_row = rl->scroll_y / rl->row_height;
	int32_t thumb_pad = sc(win, 4);
	int32_t text_pad = sc(win, 6);
	int32_t right_pad = sc(win, 8);
	int32_t thumb_size = rl->row_height - thumb_pad * 2;

	if(thumb_size < sc(win, 4)) {
		thumb_size = sc(win, 4);

	}

	struct mkgui_richlist_row row_data;
	uint32_t sep_color = blend_pixel(win->theme.input_bg, win->theme.widget_border, 60);

	for(int32_t r = 0; r < visible_rows && (first_row + r) < (int32_t)rl->row_count; ++r) {
		int32_t row_idx = first_row + r;
		int32_t row_y = content_y + r * rl->row_height - (rl->scroll_y % rl->row_height);

		if(row_y >= clip_bottom || row_y + rl->row_height <= clip_top) {
			continue;

		}

		int32_t draw_y = row_y < clip_top ? clip_top : row_y;
		int32_t draw_end = row_y + rl->row_height;

		if(draw_end > clip_bottom) {
			draw_end = clip_bottom;

		}

		int32_t draw_h = draw_end - draw_y;
		uint32_t is_selected = (row_idx == rl->selected_row);
		uint32_t row_bg = (row_idx & 1) ? win->theme.listview_alt : win->theme.input_bg;

		if(is_selected) {
			row_bg = win->theme.selection;

		}

		draw_rect_fill(win->pixels, win->win_w, win->win_h, rx + 1, draw_y, content_w, draw_h, row_bg);
		memset(&row_data, 0, sizeof(row_data));

		if(rl->row_cb) {
			rl->row_cb((uint32_t)row_idx, &row_data, rl->userdata);

		}

		int32_t text_x = clip_left + text_pad;

		if(row_data.thumbnail && row_data.thumb_w > 0 && row_data.thumb_h > 0) {
			int32_t tx = clip_left + thumb_pad;
			int32_t ty = row_y + thumb_pad;
			int32_t tw = thumb_size;
			int32_t th = thumb_size;
			int32_t right = tx + (tw < row_data.thumb_w ? tw : row_data.thumb_w);
			int32_t bottom = ty + (th < row_data.thumb_h ? th : row_data.thumb_h);

			draw_image_pixels_cached(win->pixels, win->win_w, win->win_h, row_data.thumbnail, row_data.thumb_w, row_data.thumb_h, tx, ty, tw, th, clip_left, clip_top, right < clip_right ? right : clip_right, bottom < clip_bottom ? bottom : clip_bottom, (uint32_t)row_idx + 1, ++raster_serial);
			text_x = clip_left + thumb_pad + thumb_size + text_pad;

		}

		uint32_t tc_title = is_selected ? win->theme.sel_text : win->theme.text;
		uint32_t tc_sub = is_selected ? win->theme.sel_text : win->theme.text_disabled;
		int32_t right_w = 0;

		if(row_data.right_text[0]) {
			right_w = text_width(win, row_data.right_text) + right_pad;

		}

		int32_t text_right = clip_right - right_w;

		if(row_data.title[0]) {
			int32_t ty;

			if(row_data.subtitle[0]) {
				ty = row_y + rl->row_height / 2 - win->font_height - 1;

			} else {
				ty = row_y + (rl->row_height - win->font_height) / 2;

			}

			push_text_clip(text_x, ty, row_data.title, tc_title, text_x, clip_top, text_right, clip_bottom);

		}

		if(row_data.subtitle[0]) {
			int32_t ty = row_y + rl->row_height / 2 + sc(win, 2);

			push_text_clip(text_x, ty, row_data.subtitle, tc_sub, text_x, clip_top, text_right, clip_bottom);

		}

		if(row_data.right_text[0]) {
			int32_t rtw = text_width(win, row_data.right_text);
			int32_t rtx = clip_right - rtw - right_pad;
			int32_t rty = row_y + (rl->row_height - win->font_height) / 2;

			push_text_clip(rtx, rty, row_data.right_text, tc_sub, rtx, clip_top, clip_right, clip_bottom);

		}

		int32_t sep_y = row_y + rl->row_height - 1;

		if(sep_y >= clip_top && sep_y < clip_bottom) {
			draw_hline(win->pixels, win->win_w, win->win_h, rx + 1, sep_y, content_w, sep_color);

		}
	}

	render_clip_x1 = saved_clip_x1;
	render_clip_y1 = saved_clip_y1;
	render_clip_x2 = saved_clip_x2;
	render_clip_y2 = saved_clip_y2;

	if(rl->row_count > 0) {
		int32_t sb_x = rx + rw - win->scrollbar_w - 1;
		int32_t sb_y = content_y;
		int32_t sb_h = content_h;

		draw_rect_fill(win->pixels, win->win_w, win->win_h, sb_x, sb_y, win->scrollbar_w, sb_h, win->theme.scrollbar_bg);

		int32_t total_h = (int32_t)rl->row_count * rl->row_height;

		if(total_h > sb_h) {
			int32_t min_th = sc(win, 20);
			int32_t thumb_h = sb_h * sb_h / total_h;

			if(thumb_h < min_th) {
				thumb_h = min_th;

			}

			int32_t thumb_y = sb_y + (int32_t)((int64_t)rl->scroll_y * (sb_h - thumb_h) / (total_h - sb_h));
			uint32_t thumb_color = (win->drag_scrollbar_id == w->id) ? win->theme.widget_hover : win->theme.scrollbar_thumb;
			int32_t sb_inset = sc(win, 2);

			draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, sb_x + sb_inset, thumb_y, win->scrollbar_w - sb_inset * 2, thumb_h, thumb_color, win->theme.corner_radius);

		}
	}
}

// [=]===^=[ handle_richlist_click ]==============================[=]
// Returns 1 only on a row select or dblclick; scrollbar hits arm drag or page and return 0.
static uint32_t handle_richlist_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *hw = &win->widgets[idx];
	uint32_t rl_sb_hit = richlist_scrollbar_hit(win, idx, win->mouse_x, win->mouse_y);
	if(rl_sb_hit == 1) {
		win->drag_scrollbar_id = hw->id;
		win->drag_scrollbar_offset = richlist_thumb_offset(win, idx, win->mouse_y);

	} else if(rl_sb_hit == 2 || rl_sb_hit == 3) {
		struct mkgui_richlist_data *rl = find_richlist_data(win, hw->id);
		if(rl) {
			int32_t content_h = win->rects[idx].h - 2;
			rl->scroll_y += (rl_sb_hit == 2 ? -1 : 1) * content_h;
			richlist_clamp_scroll(rl, content_h);
			dirty_widget(win, idx);
		}

	} else {
		struct mkgui_richlist_data *rl = find_richlist_data(win, hw->id);
		if(rl) {
			int32_t row = richlist_row_hit(win, idx, win->mouse_y);
			if(row >= 0) {
				uint32_t now = (uint32_t)(mkgui_now_ns() / 1000000ull);
				uint32_t is_dblclick = (win->dblclick_id == hw->id && win->dblclick_row == row && (now - win->dblclick_time) < 400);
				win->dblclick_id = hw->id;
				win->dblclick_row = row;
				win->dblclick_time = now;
				rl->selected_row = row;
				dirty_widget(win, idx);
				if(is_dblclick) {
					win->dblclick_id = 0;
					ev->type = MKGUI_EVENT_RICHLIST_DBLCLICK;
					ev->id = hw->id;
					ev->value = row;
					return 1;
				}
				ev->type = MKGUI_EVENT_RICHLIST_SELECT;
				ev->id = hw->id;
				ev->value = row;
				return 1;
			}
		}
	}
	return 0;
}

// [=]===^=[ handle_richlist_key ]=================================[=]
static uint32_t handle_richlist_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_richlist_data *rl = find_richlist_data(win, win->focus_id);
	if(!rl || rl->row_count == 0) {
		return 0;
	}

	int32_t idx = find_widget_idx(win, win->focus_id);
	if(idx < 0) {
		return 0;
	}
	int32_t rh = win->rects[idx].h;
	int32_t content_h = rh - 2;
	int32_t page = content_h / rl->row_height;
	if(page < 1) {
		page = 1;
	}

	switch(ks) {
	case MKGUI_KEY_UP: {
		if(rl->selected_row > 0) {
			--rl->selected_row;
		}
	} break;

	case MKGUI_KEY_DOWN: {
		if(rl->selected_row < (int32_t)rl->row_count - 1) {
			++rl->selected_row;
		}
	} break;

	case MKGUI_KEY_PAGE_UP: {
		rl->selected_row -= page;
		if(rl->selected_row < 0) {
			rl->selected_row = 0;
		}
	} break;

	case MKGUI_KEY_PAGE_DOWN: {
		rl->selected_row += page;
		if(rl->selected_row >= (int32_t)rl->row_count) {
			rl->selected_row = (int32_t)rl->row_count - 1;
		}
	} break;

	case MKGUI_KEY_HOME: {
		rl->selected_row = 0;
	} break;

	case MKGUI_KEY_END: {
		rl->selected_row = (int32_t)rl->row_count - 1;
	} break;

	default: {
		return 0;
	}
	}

	int32_t row_y = rl->selected_row * rl->row_height;
	if(row_y < rl->scroll_y) {
		rl->scroll_y = row_y;
	}

	if(row_y + rl->row_height > rl->scroll_y + content_h) {
		rl->scroll_y = row_y + rl->row_height - content_h;
	}
	richlist_clamp_scroll(rl, content_h);
	dirty_all(win);
	ev->type = MKGUI_EVENT_RICHLIST_SELECT;
	ev->id = win->focus_id;
	ev->value = rl->selected_row;
	return 1;
}

// [=]===^=[ mkgui_richlist_setup ]================================[=]
MKGUI_API void mkgui_richlist_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, int32_t row_height, mkgui_richlist_cb cb, void *userdata) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	if(!cb) {
		return;
	}
	struct mkgui_richlist_data *rl = find_richlist_data(win, id);
	if(!rl) {
		MKGUI_AUX_GROW(&win->arenas.richlists, win->richlist_count, win->richlist_cap, struct mkgui_richlist_data);
		if(win->richlist_count >= win->richlist_cap) {
			return;
		}
		rl = &win->richlists[win->richlist_count++];
		memset(rl, 0, sizeof(*rl));
		rl->widget_id = id;
		rl->selected_row = -1;
	}
	rl->row_count = row_count;
	rl->row_height = row_height > 0 ? sc(win, row_height) : sc(win, MKGUI_RICHLIST_DEFAULT_ROW_HEIGHT);
	rl->row_cb = cb;
	rl->userdata = userdata;
	rl->scroll_y = 0;
	dirty_all(win);
}

// [=]===^=[ mkgui_richlist_set_rows ]=============================[=]
MKGUI_API void mkgui_richlist_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_richlist_data *rl = find_richlist_data(win, id);
	if(!rl) {
		return;
	}
	rl->row_count = row_count;
	dirty_all(win);
}

// [=]===^=[ mkgui_richlist_get_selected ]==========================[=]
MKGUI_API int32_t mkgui_richlist_get_selected(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, -1);
	struct mkgui_richlist_data *rl = find_richlist_data(win, id);
	return rl ? rl->selected_row : -1;
}

// [=]===^=[ mkgui_richlist_set_selected ]==========================[=]
MKGUI_API void mkgui_richlist_set_selected(struct mkgui_window *win, uint32_t id, int32_t row) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_richlist_data *rl = find_richlist_data(win, id);
	if(rl) {
		rl->selected_row = row;
		dirty_all(win);
	}
}

// [=]===^=[ mkgui_richlist_scroll_to ]=============================[=]
MKGUI_API void mkgui_richlist_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_richlist_data *rl = find_richlist_data(win, id);
	if(!rl) {
		return;
	}
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		return;
	}
	int32_t rh = win->rects[idx].h;
	int32_t content_h = rh - 2;
	int32_t row_y = row * rl->row_height;
	if(row_y < rl->scroll_y) {
		rl->scroll_y = row_y;
	}

	if(row_y + rl->row_height > rl->scroll_y + content_h) {
		rl->scroll_y = row_y + rl->row_height - content_h;
	}

	if(rl->scroll_y < 0) {
		rl->scroll_y = 0;
	}
	dirty_all(win);
}
