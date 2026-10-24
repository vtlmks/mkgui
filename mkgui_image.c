// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ find_image_data ]====================================[=]
static struct mkgui_image_data *find_image_data(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	for(uint32_t i = 0; i < win->image_count; ++i) {
		if(win->images[i].id == id) {
			return &win->images[i];
		}
	}
	return NULL;
}

// [=]===^=[ mkgui_image_set ]====================================[=]
MKGUI_API void mkgui_image_set(struct mkgui_window *win, uint32_t id, const uint32_t *pixels, int32_t w, int32_t h) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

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

	dirty_all(win);

}

// [=]===^=[ mkgui_image_clear ]==================================[=]
MKGUI_API void mkgui_image_clear(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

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
	dirty_all(win);

}

// [=]===^=[ render_image ]=======================================[=]
static void render_image(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_image_data *img = find_image_data(win, w->id);
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	if(w->style & MKGUI_IMAGE_BORDER) {
		draw_rounded_rect(win->pixels, win->win_w, win->win_h, rx, ry, rw, rh, win->theme.bg, win->theme.widget_border, win->theme.corner_radius);
		rx += 1;
		ry += 1;
		rw -= 2;
		rh -= 2;

	}

	if(!img || !img->pixels || img->img_w <= 0 || img->img_h <= 0) {
		draw_rect_fill(win->pixels, win->win_w, win->win_h, rx, ry, rw, rh, shade_color(win->theme.bg, -10));
		return;

	}

	int32_t iw = img->img_w;
	int32_t ih = img->img_h;
	int32_t dx, dy, dw, dh;

	if(w->style & MKGUI_IMAGE_STRETCH) {
		dx = rx;
		dy = ry;
		dw = rw;
		dh = rh;

	} else {
		float scale_x = (float)rw / (float)iw;
		float scale_y = (float)rh / (float)ih;
		float scale = scale_x < scale_y ? scale_x : scale_y;

		if(scale > 1.0f && !(w->style & MKGUI_IMAGE_STRETCH)) {
			scale = 1.0f;

		}

		dw = (int32_t)(iw * scale);
		dh = (int32_t)(ih * scale);
		dx = rx + (rw - dw) / 2;
		dy = ry + (rh - dh) / 2;

	}

	draw_rect_fill(win->pixels, win->win_w, win->win_h, rx, ry, rw, rh, shade_color(win->theme.bg, -10));
	draw_image_pixels_cached(win->pixels, win->win_w, win->win_h, img->pixels, iw, ih, dx, dy, dw, dh, rx, ry, rx + rw, ry + rh, 0, img->raster_serial);

}
