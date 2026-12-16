// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_toggle ]=======================================[=]
static void render_toggle(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	struct mkgui_toggle_data *td = find_toggle_data_at(win, idx);
	if(!td) {
		return;
	}

	int32_t track_w = sc(win, 38);
	int32_t track_h = sc(win, 18);
	int32_t knob_pad = sc(win, 3);
	int32_t knob_size = track_h - knob_pad * 2;

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	uint32_t hovered = (!disabled && win->hover_id == w->id);
	uint32_t on = td->state;

	int32_t ty = rect.y + (rect.h - track_h) / 2;
	uint32_t track_fill;
	uint32_t track_border;

	if(on) {
		track_fill = win->theme.selection;
		track_border = track_fill;

	} else {
		track_fill = hovered ? win->theme.widget_hover : win->theme.input_bg;
		track_border = (focused || hovered) ? win->theme.highlight : win->theme.widget_border;

	}

	track_fill = disabled_blend(track_fill, win->theme.bg, disabled);
	track_border = disabled_blend(track_border, win->theme.bg, disabled);
	draw_rounded_frame(win, rect.x, ty, track_w, track_h, track_fill, track_border, win->theme.corner_radius);

	int32_t knob_x;
	if(on) {
		knob_x = rect.x + track_w - knob_pad - knob_size;
	} else {
		knob_x = rect.x + knob_pad;
	}
	int32_t knob_y = ty + knob_pad;
	uint32_t knob_color = on ? win->theme.sel_text : win->theme.scrollbar_thumb_hover;
	knob_color = disabled_blend(knob_color, win->theme.bg, disabled);
	fill_rect(win, knob_x, knob_y, knob_size, knob_size, knob_color);

	if(w->label[0]) {
		draw_caption(win, w, rect, rect.x + track_w + sc(win, 6));

	}
}

// [=]===^=[ activate_toggle ]=================================[=]
static uint32_t activate_toggle(struct mkgui_window *win, struct mkgui_event *ev, uint32_t widget_id) {
	struct mkgui_toggle_data *td = find_toggle_data(win, widget_id);

	if(!td) {
		return 0;

	}

	td->state = td->state ? 0 : 1;
	ev->type = MKGUI_EVENT_TOGGLE_CHANGED;
	ev->id = widget_id;
	ev->value = (int32_t)td->state;
	dirty_widget_id(win, widget_id);
	return 1;

}

// [=]===^=[ handle_toggle_key ]===================================[=]
static uint32_t handle_toggle_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	if(ks == MKGUI_KEY_SPACE || ks == MKGUI_KEY_RETURN) {
		return activate_toggle(win, ev, win->focus_id);

	}

	return 0;

}

// [=]===^=[ mkgui_toggle_set ]====================================[=]
MKGUI_API void mkgui_toggle_set(struct mkgui_window *win, uint32_t id, uint32_t state) {
	MKGUI_CHECK(win);
	struct mkgui_toggle_data *td = find_toggle_data(win, id);

	if(td) {
		td->state = state ? 1 : 0;
		dirty_widget_id(win, id);

	}
}

// [=]===^=[ mkgui_toggle_get ]====================================[=]
MKGUI_API uint32_t mkgui_toggle_get(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_toggle_data *td = find_toggle_data(win, id);
	return td ? td->state : 0;
}
