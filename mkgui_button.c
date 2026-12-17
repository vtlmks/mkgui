// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_button ]=====================================[=]
static void render_button(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t checked = (w->style & MKGUI_BUTTON_CHECKED);
	uint32_t selected = checked && !w->icon[0];
	uint32_t bg = selected ? win->theme.selection : (checked ? win->theme.widget_press : win->theme.widget_bg);
	uint32_t style = checked ? MKGUI_STYLE_SUNKEN : MKGUI_STYLE_RAISED;

	if(!disabled && win->press_id == w->id) {
		bg = win->theme.widget_press;
		selected = 0;

	} else if(!disabled && win->hover_id == w->id) {
		bg = win->theme.widget_hover;
		selected = 0;

	}

	uint32_t border = (checked || win->focus_id == w->id || (!disabled && win->hover_id == w->id)) ? win->theme.highlight : win->theme.widget_border;
	bg = disabled_blend(bg, win->theme.bg, disabled);
	border = disabled_blend(border, win->theme.bg, disabled);
	draw_patch(win, style, rect.x, rect.y, rect.w, rect.h, bg, border);

	uint32_t tc = disabled ? win->theme.text_disabled : (selected ? win->theme.sel_text : win->theme.text);
	int32_t ii = widget_icon_idx(win, w);
	uint32_t has_icon = (ii >= 0);
	int32_t tw = label_text_width(win, w);
	int32_t icon_w = has_icon ? (icons[ii].w + (w->label[0] ? sc(win, 4) : 0)) : 0;
	int32_t content_w = icon_w + (w->label[0] ? tw : 0);
	int32_t cx = rect.x + (rect.w - content_w) / 2;
	if(has_icon) {
		int32_t iy = rect.y + (rect.h - icons[ii].h) / 2;
		draw_widget_icon(win, &icons[ii], cx, iy, rect.x + 1, rect.y + 1, rect.x + rect.w - 1, rect.y + rect.h - 1);
		cx += icons[ii].w + sc(win, 4);
	}

	if(w->label[0]) {
		int32_t ty = rect.y + (rect.h - win->font_height) / 2;
		push_text_clip(cx, ty, w->label, tc, rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
	}
}

// [=]===^=[ mkgui_button_set_text ]================================[=]
MKGUI_API void mkgui_button_set_text(struct mkgui_window *win, uint32_t id, const char *text) {
	MKGUI_CHECK(win);
	struct mkgui_widget *w = find_widget(win, id);

	if(!w) {
		return;

	}

	set_widget_label(w, (char *)text);
	dirty_layout(win);

}

// [=]===^=[ mkgui_button_get_text ]================================[=]
MKGUI_API const char *mkgui_button_get_text(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, "");
	struct mkgui_widget *w = find_widget(win, id);
	return w ? w->label : "";
}

// [=]===^=[ handle_button_key ]=================================[=]
static uint32_t handle_button_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	uint32_t widget_id = win->focus_id;

	if(ks == MKGUI_KEY_RETURN || ks == MKGUI_KEY_SPACE) {
		ev->type = MKGUI_EVENT_CLICK;
		ev->id = win->focus_id;
		dirty_widget_id(win, widget_id);
		return 1;

	}

	return 0;

}

// [=]===^=[ handle_button_click ]===============================[=]
// Fired from the release path when press and release land on the same button.
static uint32_t handle_button_click(struct mkgui_window *win, struct mkgui_event *ev, struct mkgui_widget *w) {
	ev->type = MKGUI_EVENT_CLICK;
	ev->id = w->id;
	return 1;
}
