// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ find_glview_data ]==================================[=]
static struct mkgui_glview_data *find_glview_data(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	for(uint32_t i = 0; i < win->glview_count; ++i) {
		if(win->glviews[i].id == id) {
			return &win->glviews[i];
		}
	}
	return NULL;
}

// [=]===^=[ glview_sync_all ]====================================[=]
static void glview_sync_all(struct mkgui_window *win) {
	for(uint32_t i = 0; i < win->glview_count; ++i) {
		struct mkgui_glview_data *gv = &win->glviews[i];
		if(!gv->created) {
			continue;
		}

		int32_t idx = find_widget_idx(win, gv->id);
		if(idx < 0) {
			continue;
		}

		uint32_t vis = widget_visible(win, (uint32_t)idx);
		if(vis != gv->visible) {
			gv->visible = vis;
			mkwin_glview_show(gv->mkwin,vis);
		}

		if(!vis) {
			continue;
		}

		int32_t rx = win->rects[idx].x;
		int32_t ry = win->rects[idx].y;
		int32_t rw = win->rects[idx].w;
		int32_t rh = win->rects[idx].h;

		struct mkgui_widget *w = &win->widgets[idx];
		if(w->style & MKGUI_GLVIEW_BORDER) {
			rx += 1;
			ry += 1;
			rw -= 2;
			rh -= 2;
		}

		if(rw < 1) {
			rw = 1;
		}

		if(rh < 1) {
			rh = 1;
		}

		if(rx != gv->last_x || ry != gv->last_y || rw != gv->last_w || rh != gv->last_h) {
			gv->last_x = rx;
			gv->last_y = ry;
			gv->last_w = rw;
			gv->last_h = rh;
			mkwin_glview_reposition(gv->mkwin, rx, ry, rw, rh);
		}
	}
}

// [=]===^=[ render_glview ]======================================[=]
static void render_glview(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];

	if(w->style & MKGUI_GLVIEW_BORDER) {
		int32_t rx = win->rects[idx].x;
		int32_t ry = win->rects[idx].y;
		int32_t rw = win->rects[idx].w;
		int32_t rh = win->rects[idx].h;
		draw_rect_border(win->pixels, win->win_w, win->win_h, rx, ry, rw, rh, win->theme.widget_border);
	}
}

// [=]===^=[ mkgui_glview_init ]==================================[=]
MKGUI_API uint32_t mkgui_glview_init(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_glview_data *gv = find_glview_data(win, id);
	if(gv) {
		return gv->created;
	}

	MKGUI_AUX_GROW(&win->arenas.glviews, win->glview_count, win->glview_cap, struct mkgui_glview_data);
	if(win->glview_count >= win->glview_cap) {
		return 0;
	}
	gv = &win->glviews[win->glview_count++];
	gv->id = id;
	gv->created = 0;
	gv->last_x = 0;
	gv->last_y = 0;
	gv->last_w = 0;
	gv->last_h = 0;

	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		return 0;
	}

	layout_widgets(win);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	struct mkgui_widget *w = &win->widgets[idx];
	if(w->style & MKGUI_GLVIEW_BORDER) {
		rx += 1;
		ry += 1;
		rw -= 2;
		rh -= 2;
	}

	if(rw < 1) {
		rw = 1;
	}

	if(rh < 1) {
		rh = 1;
	}

	gv->mkwin = mkwin_glview_create(win->mkwin, rx, ry, rw, rh);
	if(!gv->mkwin) {
		return 0;
	}

	gv->created = 1;
	gv->visible = widget_visible(win, (uint32_t)idx);
	gv->last_x = rx;
	gv->last_y = ry;
	gv->last_w = rw;
	gv->last_h = rh;

	if(!gv->visible) {
		mkwin_glview_show(gv->mkwin,0);
	}

	return 1;
}

// [=]===^=[ mkgui_glview_destroy ]================================[=]
MKGUI_API void mkgui_glview_destroy(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_glview_data *gv = find_glview_data(win, id);
	if(!gv || !gv->created) {
		return;
	}
	mkwin_glview_destroy(gv->mkwin);
	gv->mkwin = NULL;
	gv->created = 0;
}

// [=]===^=[ mkgui_glview_get_size ]===============================[=]
MKGUI_API void mkgui_glview_get_size(struct mkgui_window *win, uint32_t id, int32_t *w, int32_t *h) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_glview_data *gv = find_glview_data(win, id);
	if(!gv || !gv->created) {
		if(w) {
			*w = 0;
		}

		if(h) {
			*h = 0;
		}
		return;
	}

	if(w) {
		*w = gv->last_w;
	}

	if(h) {
		*h = gv->last_h;
	}
}

// [=]===^=[ mkgui_glview_get_native_window ]======================[=]
#ifdef _WIN32
MKGUI_API HWND mkgui_glview_get_hwnd(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, NULL);
	struct mkgui_glview_data *gv = find_glview_data(win, id);
	if(!gv || !gv->created) {
		return NULL;
	}
	return (HWND)mkwin_glview_handle(gv->mkwin);
}
#else
MKGUI_API Window mkgui_glview_get_x11_window(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_glview_data *gv = find_glview_data(win, id);
	if(!gv || !gv->created) {
		return 0;
	}
	return (Window)(uintptr_t)mkwin_glview_handle(gv->mkwin);
}

// [=]===^=[ mkgui_glview_get_x11_display ]========================[=]
MKGUI_API Display *mkgui_glview_get_x11_display(struct mkgui_window *win) {
	MKGUI_CHECK_VAL(win, NULL);
	return (Display *)mkwin_display(win->mkwin);
}
#endif
