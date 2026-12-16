// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_panel ]======================================[=]
static void render_panel(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_rect rect = win->rects[idx];

	struct mkgui_widget *w = &win->widgets[idx];
	uint32_t bg = (w->style & MKGUI_PANEL_SUNKEN) ? shade_color(win->theme.bg, -15) : win->theme.bg;
	uint32_t bc = (w->style & MKGUI_PANEL_BORDER) ? win->theme.widget_border : 0;

	if(bc) {
		draw_rounded_frame(win, rect.x, rect.y, rect.w, rect.h, bg, bc, win->theme.corner_radius);
	} else {
		fill_rect(win, rect.x, rect.y, rect.w, rect.h, bg);
	}
}
