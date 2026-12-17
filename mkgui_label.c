// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_label_wrap ]=================================[=]
static void render_label_wrap(struct mkgui_window *win, uint32_t idx, uint32_t tc) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];
	int32_t line_h = win->font_height + sc(win, 2);
	int32_t cy = rect.y;
	char *p = w->label;
	char line_buf[MKGUI_MAX_TEXT];

	while(*p && cy + line_h <= rect.y + rect.h) {
		uint32_t length = 0;

		while(p[length] && p[length] != '\n') {
			++length;

		}

		uint32_t used = text_wrap_fit(win, p, length, rect.w, sizeof(line_buf) - 1);
		uint32_t visible = used;

		while(visible && p[visible - 1] == ' ') {
			--visible;

		}

		memcpy(line_buf, p, visible);
		line_buf[visible] = '\0';
		push_text_clip(rect.x, cy, line_buf, tc, rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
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
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	uint32_t is_link = (w->style & MKGUI_LABEL_LINK);
	uint32_t tc;
	if(w->flags & MKGUI_DISABLED) {
		tc = win->theme.text_disabled;
	} else if(is_link) {
		tc = (win->hover_id == w->id) ? win->theme.text : win->theme.highlight;
	} else {
		tc = win->theme.text;
	}

	if(w->style & MKGUI_LABEL_WRAP) {
		render_label_wrap(win, idx, tc);
		return;
	}
	int32_t ty = rect.y + (rect.h - win->font_height) / 2;
	int32_t tx = rect.x;
	char *text = w->label;
	if(w->style & MKGUI_LABEL_TRUNCATE) {
		text = text_truncate(win, text, rect.w);
	}
	uint32_t align = w->flags & MKGUI_ALIGN_MASK;
	if(align == MKGUI_ALIGN_CENTER) {
		int32_t tw = text_width(win, text);
		tx = rect.x + (rect.w - tw) / 2;
	} else if(align == MKGUI_ALIGN_END) {
		int32_t tw = text_width(win, text);
		tx = rect.x + rect.w - tw;
	}
	push_text_clip(tx, ty, text, tc, rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
	if(is_link && !(w->flags & MKGUI_DISABLED)) {
		int32_t tw = text_width(win, text);
		int32_t uy = ty + win->font_height;
		int32_t ux2 = tx + tw;
		if(ux2 > rect.x + rect.w) {
			ux2 = rect.x + rect.w;
		}

		if(ux2 > tx) {
			draw_line_h(win, tx, uy, ux2 - tx, tc);
		}
	}
}

// [=]===^=[ mkgui_label_set ]===================================[=]
MKGUI_API void mkgui_label_set(struct mkgui_window *win, uint32_t id, const char *text) {
	MKGUI_CHECK(win);
	int32_t idx = find_widget_idx(win, id);

	if(idx >= 0) {
		struct mkgui_widget *w = &win->widgets[idx];
		uint32_t parent = win->layout_parent[idx];
		uint32_t form = MKGUI_HAS_FORM && parent < win->widget_count && win->widgets[parent].type == MKGUI_FORM;
		int32_t previous = w->label_tw;
		set_widget_label(w, (char *)text);

		if(w->type == MKGUI_LABEL && lw_sw(win, w->w) > 0 && !form) {
			dirty_widget(win, (uint32_t)idx);

		} else {
			if(previous >= 0 && !w->font_id) {
				__attribute__((cleanup(font_scope_leave)))
				struct mkgui_font_scope scope = form ? font_scope_enter(win, &win->widgets[parent]) : (struct mkgui_font_scope){ 0 };

				if(previous == label_text_width(win, w)) {
					dirty_widget(win, (uint32_t)idx);
					return;

				}
			}

			uint32_t region = (uint32_t)idx;
			struct mkgui_widget *child = w;

			// NOTE(peter): A measured width can move siblings in every enclosing row or form.
			while(parent < win->widget_count) {
				struct mkgui_widget *owner = &win->widgets[parent];

				if(owner->type == MKGUI_ROW || owner->type == MKGUI_FORM || ((child->flags & MKGUI_FIXED) && owner->type != MKGUI_COLUMN && owner->type != MKGUI_PANEL)) {
					region = parent;

				}

				if(owner->w > 0 || owner->type == MKGUI_WINDOW) {
					break;

				}

				child = owner;
				parent = win->layout_parent[parent];

			}

			dirty_layout_widget(win, region);

		}
	}
}

// [=]===^=[ mkgui_label_get ]===================================[=]
MKGUI_API const char *mkgui_label_get(struct mkgui_window *win, uint32_t id) {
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
