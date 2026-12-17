// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_checkbox ]===================================[=]
static void render_checkbox(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	int32_t box_size = sc(win, 16);
	int32_t by = rect.y + (rect.h - box_size) / 2;

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	uint32_t hovered = (!disabled && win->hover_id == w->id);
	uint32_t pressed = (!disabled && win->press_id == w->id);
	uint32_t bg = (w->style & MKGUI_CHECKBOX_CHECKED) ? win->theme.selection : (pressed ? win->theme.widget_press : (hovered ? win->theme.widget_hover : win->theme.input_bg));
	uint32_t border = (focused || hovered) ? win->theme.highlight : win->theme.widget_border;
	bg = disabled_blend(bg, win->theme.bg, disabled);
	border = disabled_blend(border, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_SUNKEN, rect.x, by, box_size, box_size, bg, border);

	if(w->style & MKGUI_CHECKBOX_CHECKED) {
		int32_t cx = rect.x + box_size / 2;
		int32_t cy = by + box_size / 2;
		uint32_t check_color = disabled ? win->theme.text_disabled : win->theme.sel_text;
		draw_line(win, cx - sc(win, 4), cy - sc(win, 1), cx - sc(win, 1), cy + sc(win, 3), check_color, sc(win, 2));
		draw_line(win, cx - sc(win, 1), cy + sc(win, 3), cx + sc(win, 5), cy - sc(win, 4), check_color, sc(win, 2));
	}

	draw_caption(win, w, rect, rect.x + box_size + sc(win, 6));

}

// [=]===^=[ activate_checkbox ]===============================================================[=]
static uint32_t activate_checkbox(struct mkgui_window *win, struct mkgui_event *ev, struct mkgui_widget *w) {
	w->style ^= MKGUI_CHECKBOX_CHECKED;
	ev->type = MKGUI_EVENT_CHECKBOX_CHANGED;
	ev->id = w->id;
	ev->value = (w->style & MKGUI_CHECKBOX_CHECKED) ? 1 : 0;
	return 1;

}

// [=]===^=[ handle_checkbox_key ]===============================[=]
static uint32_t handle_checkbox_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	if(ks == MKGUI_KEY_SPACE) {
		uint32_t idx = (uint32_t)find_widget_idx(win, win->focus_id);
		dirty_widget(win, idx);
		return activate_checkbox(win, ev, &win->widgets[idx]);

	}

	return 0;

}

// [=]===^=[ mkgui_checkbox_get ]================================[=]
MKGUI_API uint32_t mkgui_checkbox_get(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_widget *w = find_widget(win, id);
	if(!w) {
		return 0;
	}
	return (w->style & MKGUI_CHECKBOX_CHECKED) ? 1 : 0;
}

// [=]===^=[ mkgui_checkbox_set ]================================[=]
MKGUI_API void mkgui_checkbox_set(struct mkgui_window *win, uint32_t id, uint32_t checked) {
	MKGUI_CHECK(win);
	struct mkgui_widget *w = find_widget(win, id);

	if(!w) {
		return;

	}

	if(checked) {
		w->style |= MKGUI_CHECKBOX_CHECKED;

	} else {
		w->style &= ~MKGUI_CHECKBOX_CHECKED;

	}

	dirty_widget_id(win, id);

}
