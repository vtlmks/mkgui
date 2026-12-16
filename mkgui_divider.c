// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_divider ]=====================================[=]
static void render_divider(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	uint32_t color = win->theme.widget_border;
	if(w->flags & MKGUI_VERTICAL) {
		int32_t cx = rect.x + rect.w / 2;
		draw_line_v(win, cx, rect.y + sc(win, 2), rect.h - sc(win, 4), color);
	} else {
		int32_t cy = rect.y + rect.h / 2;
		draw_line_h(win, rect.x + sc(win, 2), cy, rect.w - sc(win, 4), color);
	}
}
