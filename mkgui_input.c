// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ input_has_selection ]====================================[=]
static uint32_t input_has_selection(struct mkgui_input_data *inp) {
	return inp->sel_start != inp->sel_end;
}

// [=]===^=[ input_sel_range ]========================================[=]
static void input_sel_range(struct mkgui_input_data *inp, uint32_t *lo, uint32_t *hi) {
	if(inp->sel_start < inp->sel_end) {
		*lo = inp->sel_start;
		*hi = inp->sel_end;
	} else {
		*lo = inp->sel_end;
		*hi = inp->sel_start;
	}
}

// [=]===^=[ input_clear_selection ]==================================[=]
static void input_clear_selection(struct mkgui_input_data *inp) {
	inp->sel_start = inp->cursor;
	inp->sel_end = inp->cursor;
}

// [=]===^=[ input_delete_selection ]=================================[=]
static void input_delete_selection(struct mkgui_input_data *inp) {
	struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};
	textedit_delete_selection(&te);
	inp->cursor = te.cursor;
	inp->sel_start = te.sel_start;
	inp->sel_end = te.sel_end;
}

// [=]===^=[ input_scroll_to_cursor ]=================================[=]
static void input_scroll_to_cursor(struct mkgui_window *win, uint32_t widget_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	struct mkgui_input_data *inp = find_input_data(win, widget_id);
	if(!inp) {
		return;
	}
	int32_t widx = find_widget_idx(win, widget_id);
	if(widx < 0) {
		return;
	}
	int32_t pad = sc(win, 4);
	int32_t visible = win->rects[widx].w - pad * 2;

	char *display = inp->text;
	char masked[MKGUI_MAX_TEXT];
	struct mkgui_widget *w = &win->widgets[widx];
	if(w->style & MKGUI_INPUT_PASSWORD) {
		textedit_password_mask(win, inp->text, masked, sizeof(masked));
		display = masked;
	}

	struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};
	textedit_scroll_to_cursor(win, &te, display, visible);
	inp->scroll_x = te.scroll_x;
}

// [=]===^=[ input_hit_cursor ]=======================================[=]
static uint32_t input_hit_cursor(struct mkgui_window *win, struct mkgui_input_data *inp, char *display, int32_t rx, int32_t mx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, inp->widget_id);

	uint32_t position = textedit_hit_cursor(win, display, rx + sc(win, 4) - inp->scroll_x, mx);

	if(display != inp->text) {
		struct mkgui_text_layout *layout = text_layout_acquire(win->font, inp->text, (uint32_t)strlen(inp->text));

		if(layout) {
			position = layout->stops[position < layout->stop_count ? position : layout->stop_count - 1].offset;
			text_layout_release(layout);

		}
	}

	return position;

}

// [=]===^=[ render_input ]==========================================[=]
static void render_input(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	uint32_t input_bg = disabled_blend(win->theme.input_bg, win->theme.bg, disabled);
	uint32_t border_color = disabled_blend(focused ? win->theme.highlight : win->theme.widget_border, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_SUNKEN, rx, ry, rw, rh, input_bg, border_color);

	struct mkgui_input_data *inp = find_input_data(win, w->id);
	if(!inp) {
		return;
	}

	char *display = inp->text;
	char masked[MKGUI_MAX_TEXT];
	if(w->style & MKGUI_INPUT_PASSWORD) {
		textedit_password_mask(win, inp->text, masked, sizeof(masked));
		display = masked;
	}

	int32_t ty = ry + (rh - win->font_height) / 2;
	uint32_t tc = disabled ? win->theme.text_disabled : win->theme.text;
	int32_t tx = rx + sc(win, 4) - inp->scroll_x;
	int32_t pad2 = sc(win, 2);

	struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};
	textedit_render(win, &te, display, tx, ty, ry + pad2, rh - pad2 * 2, rx + 1, ry + 1, rx + rw - 1, ry + rh - 1, tc, focused);
}

// [=]===^=[ handle_input_key ]======================================[=]
static uint32_t handle_input_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_input_data *inp = find_input_data(win, win->focus_id);

	if(!inp) {
		return 0;

	}

	struct mkgui_widget *w = find_widget(win, win->focus_id);
	uint32_t readonly = (w && (w->style & MKGUI_INPUT_READONLY));
	uint32_t id = win->focus_id;
	uint32_t shift = (keymod & MKGUI_MOD_SHIFT);

	switch(ks) {
		case MKGUI_KEY_RETURN: {
			win->focus_id = 0;
			dirty_widget_id(win, id);
			ev->type = MKGUI_EVENT_INPUT_SUBMIT;
			ev->id = w ? w->id : 0;
			return 1;

		}

		case MKGUI_KEY_LEFT: {
			struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};
			textedit_move_left(win, &te, shift);
			inp->cursor = te.cursor;
			inp->sel_start = te.sel_start;
			inp->sel_end = te.sel_end;
			dirty_widget_id(win, id);
			input_scroll_to_cursor(win, win->focus_id);
			return 0;

		}

		case MKGUI_KEY_RIGHT: {
			struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};
			textedit_move_right(win, &te, shift);
			inp->cursor = te.cursor;
			inp->sel_start = te.sel_start;
			inp->sel_end = te.sel_end;
			dirty_widget_id(win, id);
			input_scroll_to_cursor(win, win->focus_id);
			return 0;

		}

		case MKGUI_KEY_HOME: {
			struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};
			textedit_move_home(&te, shift);
			inp->cursor = te.cursor;
			inp->sel_start = te.sel_start;
			inp->sel_end = te.sel_end;
			dirty_widget_id(win, id);
			input_scroll_to_cursor(win, win->focus_id);
			return 0;

		}

		case MKGUI_KEY_END: {
			struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};
			textedit_move_end(&te, shift);
			inp->cursor = te.cursor;
			inp->sel_start = te.sel_start;
			inp->sel_end = te.sel_end;
			dirty_widget_id(win, id);
			input_scroll_to_cursor(win, win->focus_id);
			return 0;

		}

		case MKGUI_KEY_BACKSPACE: {
			if(readonly) {
				return 0;

			}

			input_undo_push_force(inp);
			struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};

			if(textedit_backspace(win, &te)) {
				inp->cursor = te.cursor;
				inp->sel_start = te.sel_start;
				inp->sel_end = te.sel_end;
				dirty_widget_id(win, id);
				input_scroll_to_cursor(win, win->focus_id);
				ev->type = MKGUI_EVENT_INPUT_CHANGED;
				ev->id = win->focus_id;
				return 1;

			}

			return 0;

		}

		case MKGUI_KEY_DELETE: {
			if(readonly) {
				return 0;

			}

			input_undo_push_force(inp);
			struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};

			if(textedit_delete(win, &te)) {
				inp->cursor = te.cursor;
				inp->sel_start = te.sel_start;
				inp->sel_end = te.sel_end;
				dirty_widget_id(win, id);
				input_scroll_to_cursor(win, win->focus_id);
				ev->type = MKGUI_EVENT_INPUT_CHANGED;
				ev->id = win->focus_id;
				return 1;

			}

			return 0;

		}

		default: {
			if(len > 0 && (uint8_t)buf[0] >= 32) {
				if(readonly) {
					return 0;

				}

				if(w && (w->style & MKGUI_INPUT_NUMERIC)) {
					for(int32_t ci = 0; ci < len; ++ci) {
						char ch = buf[ci];

						if(!((ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '+' || ch == 'e' || ch == 'E')) {
							return 0;

						}
					}
				}

				input_undo_push(inp);
				struct mkgui_text_edit te = {inp->text, MKGUI_MAX_TEXT, inp->cursor, inp->sel_start, inp->sel_end, inp->scroll_x};

				if(textedit_insert(&te, buf, (uint32_t)len)) {
					inp->cursor = te.cursor;
					inp->sel_start = te.sel_start;
					inp->sel_end = te.sel_end;
					dirty_widget_id(win, id);
					input_scroll_to_cursor(win, win->focus_id);
					ev->type = MKGUI_EVENT_INPUT_CHANGED;
					ev->id = win->focus_id;
					return 1;

				}
			}
		} break;
	}

	return 0;

}

// [=]===^=[ handle_input_click ]====================================[=]
// idx is the widget's index (== hit-test result).
static void handle_input_click(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *hw = &win->widgets[idx];
	struct mkgui_input_data *inp = find_input_data(win, hw->id);
	if(!inp) {
		return;
	}
	uint32_t now = (uint32_t)(mkgui_now_ns() / 1000000ull);
	uint32_t is_dblclick = (win->dblclick_id == hw->id && (now - win->dblclick_time) < 400);
	win->dblclick_id = hw->id;
	win->dblclick_time = now;
	if(is_dblclick) {
		uint32_t len = (uint32_t)strlen(inp->text);
		inp->sel_start = 0;
		inp->sel_end = len;
		inp->cursor = len;
		win->dblclick_id = 0;
	} else {
		char *display = inp->text;
		char masked_buf[MKGUI_MAX_TEXT];
		if(hw->style & MKGUI_INPUT_PASSWORD) {
			textedit_password_mask(win, inp->text, masked_buf, sizeof(masked_buf));
			display = masked_buf;
		}
		inp->cursor = input_hit_cursor(win, inp, display, win->rects[idx].x, win->mouse_x);
		input_clear_selection(inp);
		win->drag_select_id = hw->id;
	}
	dirty_widget(win, idx);
	input_scroll_to_cursor(win, hw->id);
}

// [=]===^=[ mkgui_input_set ]=======================================[=]
MKGUI_API void mkgui_input_set(struct mkgui_window *win, uint32_t id, const char *text) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);

	if(!text) {
		text = "";

	}

	struct mkgui_input_data *inp = find_input_data(win, id);

	if(!inp) {
		return;

	}

	utf8_copy(inp->text, sizeof(inp->text), (char *)text);
	inp->cursor = (uint32_t)strlen(inp->text);
	inp->sel_start = inp->cursor;
	inp->sel_end = inp->cursor;
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_input_get ]=======================================[=]
MKGUI_API const char *mkgui_input_get(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, "");
	struct mkgui_input_data *inp = find_input_data(win, id);
	if(!inp) {
		return "";
	}
	return inp->text;
}

// [=]===^=[ mkgui_input_clear ]=====================================[=]
MKGUI_API void mkgui_input_clear(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_input_data *inp = find_input_data(win, id);

	if(!inp) {
		return;

	}

	inp->text[0] = '\0';
	inp->cursor = 0;
	inp->sel_start = 0;
	inp->sel_end = 0;
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_input_set_readonly ]===============================[=]
MKGUI_API void mkgui_input_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_widget *w = find_widget(win, id);

	if(!w) {
		return;

	}

	if(readonly) {
		w->style |= MKGUI_INPUT_READONLY;

	} else {
		w->style &= ~MKGUI_INPUT_READONLY;

	}

	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_input_get_readonly ]===============================[=]
MKGUI_API uint32_t mkgui_input_get_readonly(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_widget *w = find_widget(win, id);
	return (w && (w->style & MKGUI_INPUT_READONLY)) ? 1 : 0;
}

// [=]===^=[ mkgui_input_get_cursor ]=================================[=]
MKGUI_API uint32_t mkgui_input_get_cursor(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_input_data *inp = find_input_data(win, id);
	return inp ? inp->cursor : 0;
}

// [=]===^=[ mkgui_input_set_cursor ]=================================[=]
MKGUI_API void mkgui_input_set_cursor(struct mkgui_window *win, uint32_t id, uint32_t pos) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_input_data *inp = find_input_data(win, id);

	if(!inp) {
		return;

	}

	uint32_t len = (uint32_t)strlen(inp->text);

	if(pos > len) {
		pos = len;

	}

	pos = text_position_floor(win, inp->text, len, pos);
	inp->cursor = pos;
	inp->sel_start = pos;
	inp->sel_end = pos;
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_input_select_all ]=================================[=]
MKGUI_API void mkgui_input_select_all(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_input_data *inp = find_input_data(win, id);

	if(!inp) {
		return;

	}

	uint32_t len = (uint32_t)strlen(inp->text);
	inp->sel_start = 0;
	inp->sel_end = len;
	inp->cursor = len;
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_input_get_selection ]==============================[=]
MKGUI_API void mkgui_input_get_selection(struct mkgui_window *win, uint32_t id, uint32_t *start, uint32_t *end) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_input_data *inp = find_input_data(win, id);
	if(!inp) {
		if(start) { *start = 0; }
		if(end) { *end = 0; }
		return;
	}
	uint32_t lo = inp->sel_start < inp->sel_end ? inp->sel_start : inp->sel_end;
	uint32_t hi = inp->sel_start < inp->sel_end ? inp->sel_end : inp->sel_start;
	if(start) { *start = lo; }
	if(end) { *end = hi; }
}

// [=]===^=[ mkgui_input_set_selection ]==============================[=]
MKGUI_API void mkgui_input_set_selection(struct mkgui_window *win, uint32_t id, uint32_t start, uint32_t end) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_input_data *inp = find_input_data(win, id);

	if(!inp) {
		return;

	}

	uint32_t len = (uint32_t)strlen(inp->text);

	if(start > len) {
		start = len;

	}

	if(end > len) {
		end = len;

	}

	start = text_position_floor(win, inp->text, len, start);
	end = text_position_floor(win, inp->text, len, end);
	inp->sel_start = start;
	inp->sel_end = end;
	inp->cursor = end;
	dirty_widget_id(win, id);

}
