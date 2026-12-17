// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ meter_zone_color ]=====================================[=]
static uint32_t meter_zone_color(struct mkgui_meter_data *md, uint32_t low, uint32_t middle, uint32_t high) {
	int32_t pct = (int32_t)((int64_t)md->value * 100 / md->max_val);

	if(pct < md->zone_t1) {
		return low;

	}

	return pct < md->zone_t2 ? middle : high;

}

// [=]===^=[ render_meter ]=========================================[=]
static void render_meter(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];
	uint32_t vertical = w->flags & MKGUI_VERTICAL;

	draw_patch(win, MKGUI_STYLE_SUNKEN, rect.x, rect.y, rect.w, rect.h, win->theme.input_bg, win->theme.widget_border);

	struct mkgui_meter_data *md = find_meter_data_at(win, idx);
	if(!md || md->max_val <= 0) {
		return;
	}

	int32_t ix = rect.x + 1;
	int32_t iy = rect.y + 1;
	int32_t iw = rect.w - 2;
	int32_t ih = rect.h - 2;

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
					fill_rect(win, ix, iy + ih - end, iw, end - previous, md->segments[i].color);

				} else {
					fill_rect(win, ix + previous, iy, end - previous, ih, md->segments[i].color);

				}
			}

			previous = end;

		}

		if(w->style & MKGUI_METER_TEXT) {
			char text[16];

			snprintf(text, sizeof(text), "%d%%", (int32_t)(total * 100 / (uint32_t)md->max_val));
			push_text_clip(rect.x + (rect.w - text_width(win, text)) / 2, rect.y + (rect.h - win->font_height) / 2, text, win->theme.text, rect.x + 1, rect.y + 1, rect.x + rect.w - 1, rect.y + rect.h - 1);

		}

		return;

	}

	uint32_t low = md->custom_zones ? md->zone_c1 : theme_status_color(&win->theme, MKGUI_SEVERITY_SUCCESS);
	uint32_t middle = md->custom_zones ? md->zone_c2 : theme_status_color(&win->theme, MKGUI_SEVERITY_WARNING);
	uint32_t high = md->custom_zones ? md->zone_c3 : theme_status_color(&win->theme, MKGUI_SEVERITY_ERROR);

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
				fill_rect(win, ix, dim_y, iw, dim_h, blend_pixel(win->theme.input_bg, low, 56));
			}
			int32_t lit_h = zy + zh - lit_y;
			if(lit_h > 0) {
				fill_rect(win, ix, lit_y, iw, lit_h, low);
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
				fill_rect(win, ix, dim_y, iw, dim_h, blend_pixel(win->theme.input_bg, middle, 56));
			}

			if(lit > 0) {
				fill_rect(win, ix, lit_y, iw, lit, middle);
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
				fill_rect(win, ix, dim_y, iw, dim_h, blend_pixel(win->theme.input_bg, high, 56));
			}

			if(lit > 0) {
				fill_rect(win, ix, lit_y, iw, lit, high);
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
			uint32_t bar_color = meter_zone_color(md, low, middle, high);
			fill_rect(win, bar_x, bar_y, bar_w, fill_h, bar_color);
		}

		if(w->style & MKGUI_METER_TEXT) {
			char buf[16];
			int32_t pct = (int32_t)((int64_t)md->value * 100 / md->max_val);
			snprintf(buf, sizeof(buf), "%d%%", pct);
			int32_t tw = text_width(win, buf);
			int32_t tx = rect.x + (rect.w - tw) / 2;
			int32_t ty = rect.y + (rect.h - win->font_height) / 2;
			push_text_clip(tx, ty, buf, win->theme.text, rect.x + 1, rect.y + 1, rect.x + rect.w - 1, rect.y + rect.h - 1);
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
				fill_rect(win, ix, iy, lit, ih, low);
			}
			int32_t dim = z1_px - lit;
			if(dim > 0) {
				fill_rect(win, ix + lit, iy, dim, ih, blend_pixel(win->theme.input_bg, low, 56));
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
				fill_rect(win, ix + z1_px, iy, lit, ih, middle);
			}
			int32_t dim = zh - lit;
			if(dim > 0) {
				fill_rect(win, ix + z1_px + lit, iy, dim, ih, blend_pixel(win->theme.input_bg, middle, 56));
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
				fill_rect(win, ix + z2_px, iy, lit, ih, high);
			}
			int32_t dim = zh - lit;
			if(dim > 0) {
				fill_rect(win, ix + z2_px + lit, iy, dim, ih, blend_pixel(win->theme.input_bg, high, 56));
			}
		}

		// thin fill bar (60% height, centered)
		int32_t bar_h = ih * 6 / 10;
		if(bar_h < sc(win, 3)) {
			bar_h = sc(win, 3);
		}
		int32_t bar_y = iy + (ih - bar_h) / 2;
		if(fill_w > 0) {
			uint32_t bar_color = meter_zone_color(md, low, middle, high);
			fill_rect(win, ix, bar_y, fill_w, bar_h, bar_color);
		}

		if(w->style & MKGUI_METER_TEXT) {
			char buf[16];
			int32_t pct = (int32_t)((int64_t)md->value * 100 / md->max_val);
			snprintf(buf, sizeof(buf), "%d%%", pct);
			int32_t tw = text_width(win, buf);
			int32_t tx = rect.x + (rect.w - tw) / 2;
			int32_t ty = rect.y + (rect.h - win->font_height) / 2;
			push_text_clip(tx, ty, buf, win->theme.text, rect.x + 1, rect.y + 1, rect.x + rect.w - 1, rect.y + rect.h - 1);
		}
	}
}

// [=]===^=[ mkgui_meter_setup ]===================================[=]
MKGUI_API void mkgui_meter_setup(struct mkgui_window *win, uint32_t id, int32_t max_val) {
	MKGUI_CHECK(win);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	if(md) {
		md->max_val = max_val;
		md->value = 0;
		md->segment_count = 0;
		md->zone_t1 = MKGUI_METER_LOW;
		md->zone_t2 = MKGUI_METER_HIGH;
		dirty_widget_id(win, id);
	}
}

// [=]===^=[ mkgui_meter_set ]=====================================[=]
MKGUI_API void mkgui_meter_set(struct mkgui_window *win, uint32_t id, int32_t value) {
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
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	return md ? md->value : 0;
}

// [=]===^=[ mkgui_meter_set_range ]================================[=]
MKGUI_API void mkgui_meter_set_range(struct mkgui_window *win, uint32_t id, int32_t max_val) {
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

	if(count && (count != md->segment_count || memcmp(md->segments, segments, (size_t)count * sizeof(*segments)))) {
		uint64_t total = 0;

		memcpy(md->segments, segments, (size_t)count * sizeof(*segments));
		md->segment_serial = ++raster_serial;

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
	MKGUI_CHECK(win);
	struct mkgui_meter_data *md = find_meter_data(win, id);
	if(max_val) {
		*max_val = md ? md->max_val : 0;
	}
}

// [=]===^=[ mkgui_meter_set_zones ]================================[=]
MKGUI_API void mkgui_meter_set_zones(struct mkgui_window *win, uint32_t id, int32_t t1, int32_t t2, uint32_t c1, uint32_t c2, uint32_t c3) {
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
	md->custom_zones = 1;
	dirty_widget_id(win, id);
}
