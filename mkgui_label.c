// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_label_wrap ]=================================[=]
static void render_label_wrap(struct mkgui_window *win, uint32_t idx, uint32_t tc) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t line_h = win->font_height + sc(win, 2);
	int32_t cy = ry;
	char *p = w->label;
	char line_buf[MKGUI_MAX_TEXT];

	while(*p && cy + line_h <= ry + rh) {
		uint32_t length = 0;

		while(p[length] && p[length] != '\n') {
			++length;

		}

		uint32_t used = text_wrap_fit(win, p, length, rw, sizeof(line_buf) - 1);
		uint32_t visible = used;

		while(visible && p[visible - 1] == ' ') {
			--visible;

		}

		memcpy(line_buf, p, visible);
		line_buf[visible] = '\0';
		push_text_clip(rx, cy, line_buf, tc, rx, ry, rx + rw, ry + rh);
		cy += line_h;
		p += used;

		if(used == length && *p == '\n') {
			++p;

		} else if(!used) {
			break;

		}
	}
}

// [=]===^=[ render_label ]======================================[=]
static void render_label(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	uint32_t is_link = (w->style & MKGUI_LABEL_LINK);
	uint32_t tc;
	if(w->flags & MKGUI_DISABLED) {
		tc = win->theme.text_disabled;
	} else if(is_link) {
		tc = (win->hover_id == w->id) ? win->theme.highlight : win->theme.selection;
	} else {
		tc = win->theme.text;
	}

	if(w->style & MKGUI_LABEL_WRAP) {
		render_label_wrap(win, idx, tc);
		return;
	}
	int32_t ty = ry + (rh - win->font_height) / 2;
	int32_t tx = rx;
	char *text = w->label;
	if(w->style & MKGUI_LABEL_TRUNCATE) {
		text = text_truncate(win, text, rw);
	}
	uint32_t align = w->flags & MKGUI_ALIGN_MASK;
	if(align == MKGUI_ALIGN_CENTER) {
		int32_t tw = text_width(win, text);
		tx = rx + (rw - tw) / 2;
	} else if(align == MKGUI_ALIGN_END) {
		int32_t tw = text_width(win, text);
		tx = rx + rw - tw;
	}
	push_text_clip(tx, ty, text, tc, rx, ry, rx + rw, ry + rh);
	if(is_link && !(w->flags & MKGUI_DISABLED)) {
		int32_t tw = text_width(win, text);
		int32_t uy = ty + win->font_height;
		int32_t ux2 = tx + tw;
		if(ux2 > rx + rw) {
			ux2 = rx + rw;
		}

		if(ux2 > tx) {
			draw_hline(win->pixels, win->win_w, win->win_h, tx, uy, ux2 - tx, tc);
		}
	}
}

// [=]===^=[ mkgui_label_set ]===================================[=]
MKGUI_API void mkgui_label_set(struct mkgui_window *win, uint32_t id, const char *text) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_widget *w = find_widget(win, id);
	if(!w) {
		return;
	}

	if(!text) {
		text = "";
	}
	utf8_copy(w->label, sizeof(w->label), (char *)text);
	w->label_tw = -1;
	win->layout_dirty = 1;
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_label_get ]===================================[=]
MKGUI_API const char *mkgui_label_get(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, "");
	struct mkgui_widget *w = find_widget(win, id);
	return w ? w->label : "";
}

// [=]===^=[ handle_label_click ]================================[=]
// Only link-styled labels are clickable; plain labels ignore the release.
static uint32_t handle_label_click(struct mkgui_window *win, struct mkgui_event *ev, struct mkgui_widget *w) {
	if(!(w->style & MKGUI_LABEL_LINK)) {
		return 0;
	}
	ev->type = MKGUI_EVENT_CLICK;
	ev->id = w->id;
	return 1;
}
