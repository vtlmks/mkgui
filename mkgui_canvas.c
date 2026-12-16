// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_canvas ]======================================[=]
static void render_canvas(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	if(w->style & MKGUI_CANVAS_BORDER) {
		uint32_t bg = (w->style & MKGUI_CANVAS_SUNKEN) ? shade_color(win->theme.bg, -15) : win->theme.bg;
		draw_rounded_frame(win, rect.x, rect.y, rect.w, rect.h, bg, win->theme.widget_border, win->theme.corner_radius);

	}

	struct mkgui_canvas_data *cd = find_canvas_data_at(win, idx);

	if(cd && cd->callback && rect.w > 0 && rect.h > 0) {
		struct mkgui_clip saved = clip_push(rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
		cd->callback(win, w->id, win->pixels, rect.x, rect.y, rect.w, rect.h, cd->userdata);
		clip_restore(saved);

	}
}

// [=]===^=[ mkgui_canvas_set_callback ]============================[=]
MKGUI_API void mkgui_canvas_set_callback(struct mkgui_window *win, uint32_t id, mkgui_canvas_cb callback, void *userdata) {
	MKGUI_CHECK(win);
	struct mkgui_canvas_data *cd = find_canvas_data(win, id);
	if(cd) {
		cd->callback = callback;
		cd->userdata = userdata;
	}
}
