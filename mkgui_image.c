// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ find_image_data ]====================================[=]
static struct mkgui_image_data *find_image_data(struct mkgui_window *win, uint32_t id) {
	for(uint32_t i = 0; i < win->image_count; ++i) {
		if(win->images[i].id == id) {
			return &win->images[i];
		}
	}
	return NULL;
}

// [=]===^=[ mkgui_image_set ]====================================[=]
MKGUI_API void mkgui_image_set(struct mkgui_window *win, uint32_t id, const uint32_t *pixels, int32_t w, int32_t h) {
	MKGUI_CHECK(win);

	if(!pixels) {
		return;

	}

	struct mkgui_image_data *img = find_image_data(win, id);

	if(!img) {
		MKGUI_AUX_GROW(&win->arenas.images, win->image_count, win->image_cap, struct mkgui_image_data);

		if(win->image_count >= win->image_cap) {
			return;

		}

		img = &win->images[win->image_count++];
		img->id = id;
		img->pixels = NULL;

	}

	img->raster_serial = ++raster_serial;
	free(img->pixels);
	img->pixels = NULL;
	img->img_w = 0;
	img->img_h = 0;

	if(pixels && w > 0 && h > 0) {
		img->pixels = (uint32_t *)malloc((size_t)w * (size_t)h * sizeof(uint32_t));

		if(img->pixels) {
			memcpy(img->pixels, pixels, (size_t)w * (size_t)h * sizeof(uint32_t));
			img->img_w = w;
			img->img_h = h;

		}
	}

	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_image_clear ]==================================[=]
MKGUI_API void mkgui_image_clear(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK(win);

	struct mkgui_image_data *img = find_image_data(win, id);

	if(!img) {
		return;

	}

	img->raster_serial = ++raster_serial;
	free(img->pixels);
	img->pixels = NULL;
	img->img_w = 0;
	img->img_h = 0;
	dirty_widget_id(win, id);

}

// [=]===^=[ render_image ]=======================================[=]
static void render_image(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_image_data *img = find_image_data(win, w->id);
	struct mkgui_rect rect = win->rects[idx];

	if(w->style & MKGUI_IMAGE_BORDER) {
		draw_rounded_frame(win, rect.x, rect.y, rect.w, rect.h, win->theme.bg, win->theme.widget_border, win->theme.corner_radius);
		rect.x += 1;
		rect.y += 1;
		rect.w -= 2;
		rect.h -= 2;

	}

	if(!img || !img->pixels || img->img_w <= 0 || img->img_h <= 0) {
		fill_rect(win, rect.x, rect.y, rect.w, rect.h, shade_color(win->theme.bg, -10));
		return;

	}

	int32_t iw = img->img_w;
	int32_t ih = img->img_h;
	int32_t dx, dy, dw, dh;

	if(w->style & MKGUI_IMAGE_STRETCH) {
		dx = rect.x;
		dy = rect.y;
		dw = rect.w;
		dh = rect.h;

	} else {
		float scale_x = (float)rect.w / (float)iw;
		float scale_y = (float)rect.h / (float)ih;
		float scale = scale_x < scale_y ? scale_x : scale_y;

		if(scale > 1.0f && !(w->style & MKGUI_IMAGE_STRETCH)) {
			scale = 1.0f;

		}

		dw = (int32_t)(iw * scale);
		dh = (int32_t)(ih * scale);
		dx = rect.x + (rect.w - dw) / 2;
		dy = rect.y + (rect.h - dh) / 2;

	}

	fill_rect(win, rect.x, rect.y, rect.w, rect.h, shade_color(win->theme.bg, -10));
	draw_image_pixels_cached(win->pixels, win->win_w, win->win_h, img->pixels, iw, ih, dx, dy, dw, dh, rect.x, rect.y, rect.x + rect.w, rect.y + rect.h, 0, img->raster_serial);

}
