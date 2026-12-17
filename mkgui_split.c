// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_split ]======================================[=]
static void render_split(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];
	struct mkgui_split_data *sd = find_split_data_at(win, idx);
	float ratio = sd ? sd->ratio : 0.5f;
	uint32_t top_bottom = w->type == MKGUI_SPLIT_TB;
	uint32_t color = blend_pixel(win->theme.bg, win->theme.widget_border, 100);
	uint32_t grip_color = win->theme.widget_border;
	int32_t length = top_bottom ? rect.w : rect.h;
	int32_t start = top_bottom ? rect.x : rect.y;
	int32_t cross = top_bottom ? rect.y + (int32_t)(rect.h * ratio) : rect.x + (int32_t)(rect.w * ratio);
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
		fill_rect(win, top_bottom ? start : cross, top_bottom ? cross : start, top_bottom ? length : 1, top_bottom ? 1 : length, color);
		return;

	}

	if(top_bottom) {
		fill_rect(win, start + inset, cross, length / 2 - gap - inset, 1, color);
		fill_rect(win, center + gap, cross, length - length / 2 - gap - inset, 1, color);

	} else {
		fill_rect(win, cross, start + inset, 1, length / 2 - gap - inset, color);
		fill_rect(win, cross, center + gap, 1, length - length / 2 - gap - inset, color);

	}

	for(uint32_t i = 0; i < 3; ++i) {
		int32_t along = center + ((int32_t)i - 1) * dot_step - dot_size / 2;

		fill_rect(win, top_bottom ? along : cross - dot_size / 2, top_bottom ? cross - dot_size / 2 : along, dot_size, dot_size, grip_color);

	}
}

// [=]===^=[ mkgui_split_get_ratio ]================================[=]
MKGUI_API float mkgui_split_get_ratio(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0.0f);
	struct mkgui_split_data *sd = find_split_data(win, id);
	return sd ? sd->ratio : 0.5f;
}

// [=]===^=[ mkgui_split_set_ratio ]================================[=]
MKGUI_API void mkgui_split_set_ratio(struct mkgui_window *win, uint32_t id, float ratio) {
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
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	struct mkgui_split_data *sd = find_split_data_at(win, idx);
	float ratio = sd ? sd->ratio : 0.5f;

	if(w->type == MKGUI_SPLIT_TB) {
		int32_t split_y = rect.y + (int32_t)(rect.h * ratio);
		return (mx >= rect.x && mx < rect.x + rect.w && my >= split_y && my < split_y + win->split_thick);

	} else {
		int32_t split_x = rect.x + (int32_t)(rect.w * ratio);
		return (mx >= split_x && mx < split_x + win->split_thick && my >= rect.y && my < rect.y + rect.h);
	}
}

// [=]===^=[ handle_split_release ]==============================[=]
// Ratio is committed during MOVE; release only announces the final position.
static uint32_t handle_split_release(struct mkgui_window *win, struct mkgui_event *ev, uint32_t id) {
	ev->type = MKGUI_EVENT_SPLIT_MOVED;
	ev->id = id;
	return 1;
}
