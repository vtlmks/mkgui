// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ slider_draw_wedge_v ]================================[=]
static void slider_draw_wedge_v(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t h, int32_t row_start, int32_t row_count, int32_t max_w, uint32_t color) {
	if(h <= 1 || row_count <= 0 || max_w <= 0) {
		return;

	}
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(x, y, max_w, h, color, 255, 6, 0, 0, 0, 0, 0, 0, NULL, render_clip_x1, y + row_start > render_clip_y1 ? y + row_start : render_clip_y1, render_clip_x2, y + row_start + row_count < render_clip_y2 ? y + row_start + row_count : render_clip_y2);
		return;

	}
#endif

	int32_t i_start = 0;
	int32_t i_end = row_count;

	if(y + row_start < 0) {
		i_start = -(y + row_start);

	}

	if(y + row_start + row_count > bh) {
		i_end = bh - y - row_start;

	}

	if(y + row_start + i_start < render_clip_y1) {
		i_start = render_clip_y1 - y - row_start;

	}

	if(y + row_start + i_end > render_clip_y2) {
		i_end = render_clip_y2 - y - row_start;

	}

	for(int32_t i = i_start; i < i_end; ++i) {
		int32_t row = row_start + i;
		int32_t py = y + row;
		float t = (float)(h - 1 - row) / (float)(h - 1);
		float w_f = t * (float)max_w;
		int32_t w_full = (int32_t)w_f;
		float frac = w_f - (float)w_full;

		if(w_full > 0 && x < bw && x + w_full > 0) {
			int32_t x0 = x < 0 ? 0 : x;
			int32_t x1 = (x + w_full) > bw ? bw : (x + w_full);

			if(x0 < render_clip_x1) {
				x0 = render_clip_x1;

			}

			if(x1 > render_clip_x2) {
				x1 = render_clip_x2;

			}

			for(int32_t px = x0; px < x1; ++px) {
				buf[py * bw + px] = color;

			}
		}

		if(frac > 0.01f) {
			int32_t ex = x + w_full;

			if(ex >= 0 && ex < bw && ex >= render_clip_x1 && ex < render_clip_x2) {
				buf[py * bw + ex] = blend_pixel(buf[py * bw + ex], color, (uint8_t)(frac * 255.0f));

			}
		}
	}
}

// [=]===^=[ slider_draw_wedge_h ]================================[=]
static void slider_draw_wedge_h(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, int32_t col_start, int32_t col_count, int32_t max_h, uint32_t color) {
	if(w <= 1 || col_count <= 0 || max_h <= 0) {
		return;

	}
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(x, y, w, max_h, color, 255, 7, 0, 0, 0, 0, 0, 0, NULL, x + col_start > render_clip_x1 ? x + col_start : render_clip_x1, render_clip_y1, x + col_start + col_count < render_clip_x2 ? x + col_start + col_count : render_clip_x2, render_clip_y2);
		return;

	}
#endif

	int32_t ci_start = 0;
	int32_t ci_end = col_count;

	if(x + col_start < 0) {
		ci_start = -(x + col_start);

	}

	if(x + col_start + col_count > bw) {
		ci_end = bw - x - col_start;

	}

	if(x + col_start + ci_start < render_clip_x1) {
		ci_start = render_clip_x1 - x - col_start;

	}

	if(x + col_start + ci_end > render_clip_x2) {
		ci_end = render_clip_x2 - x - col_start;

	}

	for(int32_t i = ci_start; i < ci_end; ++i) {
		int32_t col = col_start + i;
		int32_t px = x + col;
		float t = (float)col / (float)(w - 1);
		float h_f = t * (float)max_h;
		int32_t h_full = (int32_t)h_f;
		float frac = h_f - (float)h_full;

		if(h_full > 0) {
			int32_t y0 = y < 0 ? 0 : y;
			int32_t y1 = (y + h_full) > bh ? bh : (y + h_full);

			if(y0 < render_clip_y1) {
				y0 = render_clip_y1;

			}

			if(y1 > render_clip_y2) {
				y1 = render_clip_y2;

			}

			for(int32_t py = y0; py < y1; ++py) {
				buf[py * bw + px] = color;

			}
		}

		if(frac > 0.01f) {
			int32_t ey = y + h_full;

			if(ey >= 0 && ey < bh && ey >= render_clip_y1 && ey < render_clip_y2) {
				buf[ey * bw + px] = blend_pixel(buf[ey * bw + px], color, (uint8_t)(frac * 255.0f));

			}
		}
	}
}

// [=]===^=[ render_slider ]=====================================[=]
static void render_slider(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	struct mkgui_slider_data *sd = find_slider_data(win, w->id);
	if(!sd) {
		return;
	}

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t vertical = (w->flags & MKGUI_VERTICAL);
	uint32_t mixer = (w->style & MKGUI_SLIDER_MIXER);

	int32_t track_size = sc(win, 4);
	int32_t meter_track_size = sc(win, 8);
	int32_t thumb_size = sc(win, 10);
	int32_t wedge_max_w = sc(win, 10);

	int32_t range = sd->max_val - sd->min_val;
	if(range <= 0) {
		range = 1;
	}

	uint32_t thumb_color = (win->focus_id == w->id) ? win->theme.sel_text : win->theme.highlight;
	uint32_t thumb_border = win->theme.highlight;
	uint32_t track_color = win->theme.widget_border;
	uint32_t wedge_color = blend_pixel(win->theme.bg, win->theme.widget_border, 128);
	thumb_color = disabled_blend(thumb_color, win->theme.bg, disabled);
	thumb_border = disabled_blend(thumb_border, win->theme.bg, disabled);
	track_color = disabled_blend(track_color, win->theme.bg, disabled);
	wedge_color = disabled_blend(wedge_color, win->theme.bg, disabled);
	uint32_t meter_pre_color = disabled_blend(sd->meter_pre_color, win->theme.bg, disabled);
	uint32_t meter_post_color = disabled_blend(sd->meter_post_color, win->theme.bg, disabled);

	if(vertical) {
		int32_t track_w = mixer ? meter_track_size : track_size;
		int32_t track_x = rx + rw / 2 - track_w / 2;
		draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, track_x, ry, track_w, rh, track_color, 2);

		if(mixer) {
			int32_t meter_x = track_x + 1;
			int32_t meter_y = ry + 1;
			int32_t meter_w = track_w - 2;
			int32_t meter_h = rh - 2;
			if(sd->meter_pre_color != 0 && sd->meter_pre > 0.0f) {
				float pre = sd->meter_pre > 1.0f ? 1.0f : sd->meter_pre;
				int32_t ph = (int32_t)(pre * (float)meter_h);
				if(ph > 0) {
					draw_rect_fill(win->pixels, win->win_w, win->win_h, meter_x, meter_y + meter_h - ph, meter_w, ph, meter_pre_color);
				}
			}

			if(sd->meter_post_color != 0 && sd->meter_post > 0.0f) {
				float post = sd->meter_post > 1.0f ? 1.0f : sd->meter_post;
				int32_t ph = (int32_t)(post * (float)meter_h);
				if(ph > 0) {
					draw_rect_fill(win->pixels, win->win_w, win->win_h, meter_x, meter_y + meter_h - ph, meter_w, ph, meter_post_color);
				}
			}

			int32_t wedge_x = track_x + track_w + 1;
			slider_draw_wedge_v(win->pixels, win->win_w, win->win_h, wedge_x, ry, rh, 0, rh, wedge_max_w, wedge_color);
		}

		int32_t thumb_y = ry + rh - thumb_size - (int32_t)((int64_t)(sd->value - sd->min_val) * (rh - thumb_size) / range);
		draw_patch(win, MKGUI_STYLE_RAISED, rx + sc(win, 2), thumb_y, rw - sc(win, 4), thumb_size, thumb_color, thumb_border);

	} else {
		int32_t track_h = mixer ? meter_track_size : track_size;
		int32_t track_y = ry + rh / 2 - track_h / 2;
		draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, rx, track_y, rw, track_h, track_color, 2);

		if(mixer) {
			int32_t meter_x = rx + 1;
			int32_t meter_y = track_y + 1;
			int32_t meter_w = rw - 2;
			int32_t meter_h = track_h - 2;
			if(sd->meter_pre_color != 0 && sd->meter_pre > 0.0f) {
				float pre = sd->meter_pre > 1.0f ? 1.0f : sd->meter_pre;
				int32_t pw = (int32_t)(pre * (float)meter_w);
				if(pw > 0) {
					draw_rect_fill(win->pixels, win->win_w, win->win_h, meter_x, meter_y, pw, meter_h, meter_pre_color);
				}
			}

			if(sd->meter_post_color != 0 && sd->meter_post > 0.0f) {
				float post = sd->meter_post > 1.0f ? 1.0f : sd->meter_post;
				int32_t pw = (int32_t)(post * (float)meter_w);
				if(pw > 0) {
					draw_rect_fill(win->pixels, win->win_w, win->win_h, meter_x, meter_y, pw, meter_h, meter_post_color);
				}
			}

			int32_t wedge_y = track_y + track_h + 1;
			slider_draw_wedge_h(win->pixels, win->win_w, win->win_h, rx, wedge_y, rw, 0, rw, wedge_max_w, wedge_color);
		}

		int32_t thumb_x = rx + (int32_t)((int64_t)(sd->value - sd->min_val) * (rw - thumb_size) / range);
		draw_patch(win, MKGUI_STYLE_RAISED, thumb_x, ry + sc(win, 2), thumb_size, rh - sc(win, 4), thumb_color, thumb_border);
	}
}

// [=]===^=[ handle_slider_key ]=================================[=]
static uint32_t handle_slider_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_slider_data *sd = find_slider_data(win, win->focus_id);
	if(!sd) {
		return 0;
	}

	struct mkgui_widget *fw = find_widget(win, win->focus_id);
	uint32_t vertical = (fw && (fw->flags & MKGUI_VERTICAL));

	int32_t range = sd->max_val - sd->min_val;
	int32_t step = range / 20;
	if(step < 1) {
		step = 1;
	}

	if(ks == MKGUI_KEY_LEFT || (vertical && ks == MKGUI_KEY_DOWN)) {
		sd->value -= step;
		if(sd->value < sd->min_val) {
			sd->value = sd->min_val;
		}

	} else if(ks == MKGUI_KEY_RIGHT || (vertical && ks == MKGUI_KEY_UP)) {
		sd->value += step;
		if(sd->value > sd->max_val) {
			sd->value = sd->max_val;
		}

	} else if(ks == MKGUI_KEY_HOME) {
		sd->value = sd->min_val;

	} else if(ks == MKGUI_KEY_END) {
		sd->value = sd->max_val;

	} else {
		return 0;
	}

	dirty_widget_id(win, win->focus_id);
	ev->type = MKGUI_EVENT_SLIDER_CHANGED;
	ev->id = win->focus_id;
	ev->value = sd->value;
	return 1;
}

// [=]===^=[ handle_slider_release ]=============================[=]
static uint32_t handle_slider_release(struct mkgui_window *win, struct mkgui_event *ev, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	struct mkgui_slider_data *sd = find_slider_data(win, id);
	ev->type = MKGUI_EVENT_SLIDER_END;
	ev->id = id;
	ev->value = sd ? sd->value : 0;
	return 1;
}

// [=]===^=[ handle_slider_click ]===============================[=]
// Thumb click drags from the current value; track click jumps to the click; both emit SLIDER_START and arm drag_slider_offset.
static uint32_t handle_slider_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *hw = &win->widgets[idx];
	struct mkgui_slider_data *sd = find_slider_data(win, hw->id);
	if(!sd) {
		return 0;
	}
	int32_t range = sd->max_val - sd->min_val;
	int32_t thumb_sz = sc(win, 10);
	int32_t new_val;
	win->drag_slider_offset = 0;
	if(hw->flags & MKGUI_VERTICAL) {
		int32_t ry = win->rects[idx].y;
		int32_t rh = win->rects[idx].h;
		int32_t track = rh - thumb_sz;
		int32_t thumb_y = ry + rh - thumb_sz - (range > 0 ? (int32_t)((int64_t)(sd->value - sd->min_val) * track / range) : 0);
		if(win->mouse_y >= thumb_y && win->mouse_y < thumb_y + thumb_sz) {
			win->drag_slider_offset = win->mouse_y - (thumb_y + thumb_sz / 2);
			new_val = sd->value;
		} else {
			int32_t pos = win->mouse_y - ry - thumb_sz / 2;
			new_val = sd->max_val - (track > 0 ? (int32_t)((int64_t)pos * range / track) : 0);
		}
	} else {
		int32_t rx = win->rects[idx].x;
		int32_t rw = win->rects[idx].w;
		int32_t track = rw - thumb_sz;
		int32_t thumb_x = rx + (range > 0 ? (int32_t)((int64_t)(sd->value - sd->min_val) * track / range) : 0);
		if(win->mouse_x >= thumb_x && win->mouse_x < thumb_x + thumb_sz) {
			win->drag_slider_offset = win->mouse_x - (thumb_x + thumb_sz / 2);
			new_val = sd->value;
		} else {
			int32_t pos = win->mouse_x - rx - thumb_sz / 2;
			new_val = sd->min_val + (track > 0 ? (int32_t)((int64_t)pos * range / track) : 0);
		}
	}

	if(new_val < sd->min_val) {
		new_val = sd->min_val;
	}

	if(new_val > sd->max_val) {
		new_val = sd->max_val;
	}
	sd->value = new_val;
	ev->type = MKGUI_EVENT_SLIDER_START;
	ev->id = hw->id;
	ev->value = new_val;
	dirty_widget(win, idx);
	return 1;
}

// [=]===^=[ mkgui_slider_setup ]================================[=]
MKGUI_API void mkgui_slider_setup(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val, int32_t value) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_slider_data *sd = find_slider_data(win, id);
	if(!sd) {
		return;
	}
	sd->min_val = min_val;
	sd->max_val = max_val;
	sd->value = value;
	if(sd->value < sd->min_val) {
		sd->value = sd->min_val;
	}

	if(sd->value > sd->max_val) {
		sd->value = sd->max_val;
	}
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_slider_get ]=================================[=]
MKGUI_API int32_t mkgui_slider_get(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_slider_data *sd = find_slider_data(win, id);
	return sd ? sd->value : 0;
}

// [=]===^=[ mkgui_slider_set ]====================================[=]
MKGUI_API void mkgui_slider_set(struct mkgui_window *win, uint32_t id, int32_t value) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_slider_data *sd = find_slider_data(win, id);
	if(!sd) {
		return;
	}

	if(value < sd->min_val) {
		value = sd->min_val;
	}

	if(value > sd->max_val) {
		value = sd->max_val;
	}
	sd->value = value;
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_slider_get_range ]===============================[=]
MKGUI_API void mkgui_slider_get_range(struct mkgui_window *win, uint32_t id, int32_t *min_val, int32_t *max_val) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_slider_data *sd = find_slider_data(win, id);
	if(!sd) {
		if(min_val) { *min_val = 0; }
		if(max_val) { *max_val = 0; }
		return;
	}

	if(min_val) { *min_val = sd->min_val; }
	if(max_val) { *max_val = sd->max_val; }
}

// [=]===^=[ mkgui_slider_set_range ]===============================[=]
MKGUI_API void mkgui_slider_set_range(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_slider_data *sd = find_slider_data(win, id);
	if(!sd) {
		return;
	}
	sd->min_val = min_val;
	sd->max_val = max_val;
	if(sd->value < sd->min_val) {
		sd->value = sd->min_val;
	}

	if(sd->value > sd->max_val) {
		sd->value = sd->max_val;
	}
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_slider_set_meter ]=============================[=]
MKGUI_API void mkgui_slider_set_meter(struct mkgui_window *win, uint32_t id, float pre, float post, uint32_t pre_color, uint32_t post_color) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_slider_data *sd = find_slider_data(win, id);
	if(!sd) {
		return;
	}
	sd->meter_pre = pre;
	sd->meter_post = post;
	sd->meter_pre_color = pre_color;
	sd->meter_post_color = post_color;
	dirty_widget_id(win, id);
}
