// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_split ]======================================[=]
static void render_split(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	struct mkgui_split_data *sd = find_split_data(win, w->id);
	float ratio = sd ? sd->ratio : 0.5f;
	uint32_t horizontal = w->type == MKGUI_HSPLIT;
	uint32_t color = blend_pixel(win->theme.bg, win->theme.widget_border, 100);
	uint32_t grip_color = win->theme.widget_border;
	int32_t length = horizontal ? rw : rh;
	int32_t start = horizontal ? rx : ry;
	int32_t cross = horizontal ? ry + (int32_t)(rh * ratio) : rx + (int32_t)(rw * ratio);
	int32_t inset = sc(win, 4);
	int32_t gap = sc(win, 8);
	int32_t dot_size = sc(win, 2) | 1;
	int32_t dot_step = sc(win, 4);
	int32_t center = start + length / 2;

	cross += win->split_thick / 2;

	if(win->hover_id == w->id || win->press_id == w->id) {
		color = win->theme.accent;
		grip_color = color;

	}

	if(length < inset * 2 + gap * 2) {
		draw_rect_fill(win->pixels, win->win_w, win->win_h, horizontal ? start : cross, horizontal ? cross : start, horizontal ? length : 1, horizontal ? 1 : length, color);
		return;

	}

	if(horizontal) {
		draw_rect_fill(win->pixels, win->win_w, win->win_h, start + inset, cross, length / 2 - gap - inset, 1, color);
		draw_rect_fill(win->pixels, win->win_w, win->win_h, center + gap, cross, length - length / 2 - gap - inset, 1, color);

	} else {
		draw_rect_fill(win->pixels, win->win_w, win->win_h, cross, start + inset, 1, length / 2 - gap - inset, color);
		draw_rect_fill(win->pixels, win->win_w, win->win_h, cross, center + gap, 1, length - length / 2 - gap - inset, color);

	}

	for(uint32_t i = 0; i < 3; ++i) {
		int32_t along = center + ((int32_t)i - 1) * dot_step - dot_size / 2;

		draw_rect_fill(win->pixels, win->win_w, win->win_h, horizontal ? along : cross - dot_size / 2, horizontal ? cross - dot_size / 2 : along, dot_size, dot_size, grip_color);

	}
}

// [=]===^=[ mkgui_split_get_ratio ]================================[=]
MKGUI_API float mkgui_split_get_ratio(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0.0f);
	struct mkgui_split_data *sd = find_split_data(win, id);
	return sd ? sd->ratio : 0.5f;
}

// [=]===^=[ mkgui_split_set_ratio ]================================[=]
MKGUI_API void mkgui_split_set_ratio(struct mkgui_window *win, uint32_t id, float ratio) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_split_data *sd = find_split_data(win, id);
	if(!sd) {
		return;
	}

	if(ratio < 0.0f) {
		ratio = 0.0f;
	}

	if(ratio > 1.0f) {
		ratio = 1.0f;
	}
	sd->ratio = ratio;
	dirty_layout(win);
}

// [=]===^=[ split_bar_hit ]=====================================[=]
static uint32_t split_bar_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	struct mkgui_split_data *sd = find_split_data(win, w->id);
	float ratio = sd ? sd->ratio : 0.5f;

	if(w->type == MKGUI_HSPLIT) {
		int32_t split_y = ry + (int32_t)(rh * ratio);
		return (mx >= rx && mx < rx + rw && my >= split_y && my < split_y + win->split_thick);

	} else {
		int32_t split_x = rx + (int32_t)(rw * ratio);
		return (mx >= split_x && mx < split_x + win->split_thick && my >= ry && my < ry + rh);
	}
}

// [=]===^=[ handle_split_release ]==============================[=]
// Ratio is committed during MOVE; release only announces the final position.
static uint32_t handle_split_release(struct mkgui_window *win, struct mkgui_event *ev, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	ev->type = MKGUI_EVENT_SPLIT_MOVED;
	ev->id = id;
	return 1;
}
