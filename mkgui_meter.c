// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ meter_zone_color ]=====================================[=]
static uint32_t meter_zone_color(struct mkgui_meter_data *md, int32_t pos) {
	int32_t pct = md->max_val > 0 ? (int32_t)((int64_t)pos * 100 / md->max_val) : 0;
	if(pct < md->zone_t1) {
		return md->zone_c1;
	} else if(pct < md->zone_t2) {
		return md->zone_c2;
	}
	return md->zone_c3;
}

// [=]===^=[ meter_dim_color ]======================================[=]
static uint32_t meter_dim_color(uint32_t color) {
	uint32_t a = (color >> 24) & 0xff;
	uint32_t r = ((color >> 16) & 0xff) / 4;
	uint32_t g = ((color >> 8) & 0xff) / 4;
	uint32_t b = (color & 0xff) / 4;
	return (a << 24) | (r << 16) | (g << 8) | b;
}

// [=]===^=[ render_meter ]=========================================[=]
static void render_meter(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	uint32_t vertical = w->flags & MKGUI_VERTICAL;

	draw_patch(win, MKGUI_STYLE_SUNKEN, rx, ry, rw, rh, win->theme.input_bg, win->theme.widget_border);

	struct mkgui_meter_data *md = find_meter_data(win, w->id);
	if(!md || md->max_val <= 0) {
		return;
	}

	int32_t ix = rx + 1;
	int32_t iy = ry + 1;
	int32_t iw = rw - 2;
	int32_t ih = rh - 2;

	if(md->segment_count) {
		if(iw <= 0 || ih <= 0) {
			return;

		}

		uint64_t total = 0;
		int32_t previous = 0;
		int32_t extent = vertical ? ih : iw;

		for(uint32_t i = 0; i < md->segment_count; ++i) {
			total += md->segments[i].value;

			if(total > (uint32_t)md->max_val) {
				total = (uint32_t)md->max_val;

			}

			int32_t end = (int32_t)((uint64_t)(uint32_t)extent * total / (uint32_t)md->max_val);

			if(end > previous) {
				if(vertical) {
					draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, iy + ih - end, iw, end - previous, md->segments[i].color);

				} else {
					draw_rect_fill(win->pixels, win->win_w, win->win_h, ix + previous, iy, end - previous, ih, md->segments[i].color);

				}
			}

			previous = end;

		}

		if(w->style & MKGUI_METER_TEXT) {
			char text[16];

			snprintf(text, sizeof(text), "%d%%", (int32_t)(total * 100 / (uint32_t)md->max_val));
			push_text_clip(rx + (rw - text_width(win, text)) / 2, ry + (rh - win->font_height) / 2, text, win->theme.text, rx + 1, ry + 1, rx + rw - 1, ry + rh - 1);

		}

		return;

	}

	if(vertical) {
		// thresholds are 0-100 percent
		int32_t z1_px = ih * md->zone_t1 / 100;
		int32_t z2_px = ih * md->zone_t2 / 100;
		if(z1_px > ih) {
			z1_px = ih;
		}

		if(z2_px > ih) {
			z2_px = ih;
		}

		// bottom-to-top: zone 1 at bottom, zone 3 at top
		int32_t fill_h = (int32_t)((int64_t)ih * md->value / md->max_val);
		if(fill_h < 0) {
			fill_h = 0;
		}

		if(fill_h > ih) {
			fill_h = ih;
		}

		// zone 1: bottom to z1
		if(z1_px > 0) {
			int32_t zy = iy + ih - z1_px;
			int32_t zh = z1_px;
			int32_t lit = fill_h;
			if(lit > z1_px) {
				lit = z1_px;
			}
			int32_t lit_y = iy + ih - lit;
			int32_t dim_y = zy;
			int32_t dim_h = lit_y - zy;
			if(dim_h > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, dim_y, iw, dim_h, meter_dim_color(md->zone_c1));
			}
			int32_t lit_h = zy + zh - lit_y;
			if(lit_h > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, lit_y, iw, lit_h, md->zone_c1);
			}
		}

		// zone 2: z1 to z2
		if(z2_px > z1_px) {
			int32_t zy = iy + ih - z2_px;
			int32_t zh = z2_px - z1_px;
			int32_t lit = fill_h - z1_px;
			if(lit < 0) {
				lit = 0;
			}

			if(lit > zh) {
				lit = zh;
			}
			int32_t lit_y = zy + zh - lit;
			int32_t dim_y = zy;
			int32_t dim_h = lit_y - zy;
			if(dim_h > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, dim_y, iw, dim_h, meter_dim_color(md->zone_c2));
			}

			if(lit > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, lit_y, iw, lit, md->zone_c2);
			}
		}

		// zone 3: z2 to top
		if(ih > z2_px) {
			int32_t zy = iy;
			int32_t zh = ih - z2_px;
			int32_t lit = fill_h - z2_px;
			if(lit < 0) {
				lit = 0;
			}

			if(lit > zh) {
				lit = zh;
			}
			int32_t lit_y = zy + zh - lit;
			int32_t dim_y = zy;
			int32_t dim_h = lit_y - zy;
			if(dim_h > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, dim_y, iw, dim_h, meter_dim_color(md->zone_c3));
			}

			if(lit > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, lit_y, iw, lit, md->zone_c3);
			}
		}

		// thin fill bar (60% width, centered)
		int32_t bar_w = iw * 6 / 10;
		if(bar_w < sc(win, 3)) {
			bar_w = sc(win, 3);
		}
		int32_t bar_x = ix + (iw - bar_w) / 2;
		if(fill_h > 0) {
			int32_t bar_y = iy + ih - fill_h;
			uint32_t bar_color = meter_zone_color(md, md->value);
			draw_rect_fill(win->pixels, win->win_w, win->win_h, bar_x, bar_y, bar_w, fill_h, bar_color);
		}

		if(w->style & MKGUI_METER_TEXT) {
			char buf[16];
			int32_t pct = (int32_t)((int64_t)md->value * 100 / md->max_val);
			snprintf(buf, sizeof(buf), "%d%%", pct);
			int32_t tw = text_width(win, buf);
			int32_t tx = rx + (rw - tw) / 2;
			int32_t ty = ry + (rh - win->font_height) / 2;
			push_text_clip(tx, ty, buf, win->theme.text, rx + 1, ry + 1, rx + rw - 1, ry + rh - 1);
		}
	} else {
		// thresholds are 0-100 percent
		int32_t z1_px = iw * md->zone_t1 / 100;
		int32_t z2_px = iw * md->zone_t2 / 100;
		if(z1_px > iw) {
			z1_px = iw;
		}

		if(z2_px > iw) {
			z2_px = iw;
		}

		int32_t fill_w = (int32_t)((int64_t)iw * md->value / md->max_val);
		if(fill_w < 0) {
			fill_w = 0;
		}

		if(fill_w > iw) {
			fill_w = iw;
		}

		// zone 1: 0 to z1
		if(z1_px > 0) {
			int32_t lit = fill_w;
			if(lit > z1_px) {
				lit = z1_px;
			}

			if(lit > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, iy, lit, ih, md->zone_c1);
			}
			int32_t dim = z1_px - lit;
			if(dim > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix + lit, iy, dim, ih, meter_dim_color(md->zone_c1));
			}
		}

		// zone 2: z1 to z2
		if(z2_px > z1_px) {
			int32_t zh = z2_px - z1_px;
			int32_t lit = fill_w - z1_px;
			if(lit < 0) {
				lit = 0;
			}

			if(lit > zh) {
				lit = zh;
			}

			if(lit > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix + z1_px, iy, lit, ih, md->zone_c2);
			}
			int32_t dim = zh - lit;
			if(dim > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix + z1_px + lit, iy, dim, ih, meter_dim_color(md->zone_c2));
			}
		}

		// zone 3: z2 to end
		if(iw > z2_px) {
			int32_t zh = iw - z2_px;
			int32_t lit = fill_w - z2_px;
			if(lit < 0) {
				lit = 0;
			}

			if(lit > zh) {
				lit = zh;
			}

			if(lit > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix + z2_px, iy, lit, ih, md->zone_c3);
			}
			int32_t dim = zh - lit;
			if(dim > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, ix + z2_px + lit, iy, dim, ih, meter_dim_color(md->zone_c3));
			}
		}

		// thin fill bar (60% height, centered)
		int32_t bar_h = ih * 6 / 10;
		if(bar_h < sc(win, 3)) {
			bar_h = sc(win, 3);
		}
		int32_t bar_y = iy + (ih - bar_h) / 2;
		if(fill_w > 0) {
			uint32_t bar_color = meter_zone_color(md, md->value);
			draw_rect_fill(win->pixels, win->win_w, win->win_h, ix, bar_y, fill_w, bar_h, bar_color);
		}

		if(w->style & MKGUI_METER_TEXT) {
			char buf[16];
			int32_t pct = (int32_t)((int64_t)md->value * 100 / md->max_val);
			snprintf(buf, sizeof(buf), "%d%%", pct);
			int32_t tw = text_width(win, buf);
			int32_t tx = rx + (rw - tw) / 2;
			int32_t ty = ry + (rh - win->font_height) / 2;
			push_text_clip(tx, ty, buf, win->theme.text, rx + 1, ry + 1, rx + rw - 1, ry + rh - 1);
		}
	}
}

// [=]===^=[ mkgui_meter_setup ]===================================[=]
MKGUI_API void mkgui_meter_setup(struct mkgui_window *win, uint32_t id, int32_t max_val) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	if(md) {
		md->max_val = max_val;
		md->value = 0;
		md->segment_count = 0;
		md->zone_t1 = 75;
		md->zone_t2 = 90;
		dirty_widget_id(win, id);
	}
}

// [=]===^=[ mkgui_meter_set ]=====================================[=]
MKGUI_API void mkgui_meter_set(struct mkgui_window *win, uint32_t id, int32_t value) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	if(md) {
		md->value = value;
		md->segment_count = 0;
		if(md->value < 0) {
			md->value = 0;
		}

		if(md->value > md->max_val) {
			md->value = md->max_val;
		}
		dirty_widget_id(win, id);
	}
}

// [=]===^=[ mkgui_meter_get ]=====================================[=]
MKGUI_API int32_t mkgui_meter_get(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	return md ? md->value : 0;
}

// [=]===^=[ mkgui_meter_set_range ]================================[=]
MKGUI_API void mkgui_meter_set_range(struct mkgui_window *win, uint32_t id, int32_t max_val) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	if(!md) {
		return;
	}
	md->max_val = max_val;

	if(md->segment_count) {
		uint64_t total = 0;

		for(uint32_t i = 0; i < md->segment_count; ++i) {
			total += md->segments[i].value;

		}

		md->value = max_val > 0 ? (int32_t)(total > (uint32_t)max_val ? (uint32_t)max_val : total) : 0;

	}

	if(!md->segment_count && md->value > md->max_val) {
		md->value = md->max_val;
	}
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_meter_set_segments ]=========================================================[=]
MKGUI_API uint32_t mkgui_meter_set_segments(struct mkgui_window *win, uint32_t id, const struct mkgui_meter_segment *segments, uint32_t count) {
	struct mkgui_meter_data *md = find_meter_data(win, id);

	if(!md || (count && !segments)) {
		return 0;

	}

	if(count > md->segment_capacity) {
		struct mkgui_meter_segment *storage = realloc(md->segments, (size_t)count * sizeof(*storage));

		if(!storage) {
			return 0;

		}

		md->segments = storage;
		md->segment_capacity = count;

	}

	if(count) {
		uint64_t total = 0;

		memcpy(md->segments, segments, (size_t)count * sizeof(*segments));

		for(uint32_t i = 0; i < count; ++i) {
			total += segments[i].value;

		}

		md->value = md->max_val > 0 ? (int32_t)(total > (uint32_t)md->max_val ? (uint32_t)md->max_val : total) : 0;

	}

	md->segment_count = count;
	dirty_widget_id(win, id);
	return 1;

}

// [=]===^=[ mkgui_meter_get_range ]================================[=]
MKGUI_API void mkgui_meter_get_range(struct mkgui_window *win, uint32_t id, int32_t *max_val) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	if(max_val) {
		*max_val = md ? md->max_val : 0;
	}
}

// [=]===^=[ mkgui_meter_set_zones ]================================[=]
MKGUI_API void mkgui_meter_set_zones(struct mkgui_window *win, uint32_t id, int32_t t1, int32_t t2, uint32_t c1, uint32_t c2, uint32_t c3) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	if(!md) {
		return;
	}
	md->zone_t1 = t1;
	md->zone_t2 = t2;
	md->zone_c1 = c1;
	md->zone_c2 = c2;
	md->zone_c3 = c3;
	dirty_widget_id(win, id);
}
