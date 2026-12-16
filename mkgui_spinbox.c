// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ spinbox_btn_hit ]====================================[=]
static int32_t spinbox_btn_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t btn_w = sc(win, 20);
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t bx = rx + rw - btn_w;

	if(mx < bx || mx >= rx + rw) {
		return 0;
	}

	if(my < ry + rh / 2) {
		return 1;
	}
	return -1;
}

// [=]===^=[ spinbox_commit_edit ]=================================[=]
static void spinbox_commit_edit(struct mkgui_spinbox_data *sd) {
	if(!sd->editing) {
		return;
	}
	sd->editing = 0;
	sd->edit_buf[sd->edit_len] = '\0';
	if(sd->edit_len == 0 || (sd->edit_len == 1 && sd->edit_buf[0] == '-')) {
		return;
	}
	int32_t v = 0;
	uint32_t neg = 0;
	uint32_t i = 0;
	if(sd->edit_buf[0] == '-') {
		neg = 1;
		i = 1;
	}
	for(; i < sd->edit_len; ++i) {
		v = v * 10 + (sd->edit_buf[i] - '0');
	}

	if(neg) {
		v = -v;
	}

	if(v < sd->min_val) {
		v = sd->min_val;
	}

	if(v > sd->max_val) {
		v = sd->max_val;
	}
	sd->value = v;
}

// [=]===^=[ spinbox_focus_lost ]===================================[=]
static void spinbox_focus_lost(struct mkgui_window *win) {
	if(!win->focus_id) {
		return;
	}
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, win->focus_id);
	if(sd && sd->editing) {
		spinbox_commit_edit(sd);
	}
}

// [=]===^=[ render_spinbox ]=====================================[=]
static void render_spinbox(struct mkgui_window *win, uint32_t idx) {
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

	int32_t btn_w = sc(win, 20);
	int32_t text_pad = sc(win, 4);
	int32_t inset2 = sc(win, 2);
	int32_t inset3 = sc(win, 3);

	struct mkgui_spinbox_data *sd = find_spinbox_data(win, w->id);
	uint32_t tc = disabled ? win->theme.text_disabled : win->theme.text;
	if(sd) {
		char *display;
		char val_buf[64];
		if(sd->editing && focused) {
			sd->edit_buf[sd->edit_len] = '\0';
			display = sd->edit_buf;
		} else {
			snprintf(val_buf, sizeof(val_buf), "%d", sd->value);
			display = val_buf;
		}
		int32_t ty = ry + (rh - win->font_height) / 2;
		int32_t text_right = rx + rw - btn_w;
		if(sd->editing && focused && sd->select_all && sd->edit_len > 0) {
			int32_t sel_w = text_width(win, display);
			if(rx + text_pad + sel_w > text_right) {
				sel_w = text_right - rx - text_pad;
			}

			if(sel_w > 0) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, rx + text_pad, ry + inset2, sel_w, rh - inset2 * 2, win->theme.selection);
				push_text_clip(rx + text_pad, ty, display, win->theme.sel_text, rx + 1, ry + 1, text_right, ry + rh - 1);
			}
		} else {
			push_text_clip(rx + text_pad, ty, display, tc, rx + 1, ry + 1, text_right, ry + rh - 1);
		}

		if(sd->editing && focused && !sd->select_all) {
			int32_t cur_x = rx + text_pad + text_width(win, display);
			if(cur_x < text_right) {
				draw_vline(win->pixels, win->win_w, win->win_h, cur_x, ry + inset3, rh - inset3 * 2, tc);
			}
		}
	}

	int32_t bx = rx + rw - btn_w;
	int32_t half = rh / 2;
	int32_t hover_btn = (!disabled && win->hover_id == w->id && sd) ? sd->hover_btn : 0;

	uint32_t btn_border = disabled_blend(win->theme.widget_border, win->theme.bg, disabled);
	uint32_t up_bg = (hover_btn == 1) ? win->theme.widget_hover : win->theme.widget_bg;
	up_bg = disabled_blend(up_bg, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_RAISED, bx, ry, btn_w, half, up_bg, btn_border);

	int32_t as = sc(win, 3);
	int32_t acx = bx + btn_w / 2;
	int32_t acy = ry + half / 2;
	draw_triangle_aa(win->pixels, win->win_w, win->win_h, acx, acy - as / 2, acx - as, acy + as / 2, acx + as, acy + as / 2, tc);

	uint32_t dn_bg = (hover_btn == -1) ? win->theme.widget_hover : win->theme.widget_bg;
	dn_bg = disabled_blend(dn_bg, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_RAISED, bx, ry + half, btn_w, rh - half, dn_bg, btn_border);

	int32_t acy2 = ry + half + (rh - half) / 2;
	draw_triangle_aa(win->pixels, win->win_w, win->win_h, acx - as, acy2 - as / 2, acx + as, acy2 - as / 2, acx, acy2 + as / 2, tc);
}

// [=]===^=[ spinbox_adjust ]=====================================[=]
static uint32_t spinbox_adjust(struct mkgui_window *win, struct mkgui_event *ev, struct mkgui_spinbox_data *sd, int32_t delta) {
	uint32_t widget_id = sd->widget_id;
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	int32_t new_val = sd->value + delta;

	if(new_val < sd->min_val) {
		new_val = sd->min_val;

	}

	if(new_val > sd->max_val) {
		new_val = sd->max_val;

	}

	if(new_val != sd->value) {
		sd->value = new_val;
		dirty_widget_id(win, widget_id);
		ev->type = MKGUI_EVENT_SPINBOX_CHANGED;
		ev->id = widget_id;
		ev->value = new_val;
		return 1;

	}

	return 0;

}

// [=]===^=[ handle_spinbox_click ]==============================[=]
// A stepper-button hit returns 1 even when the step clamped and emitted no event, so the caller still ends the press; a field hit enters inline edit and returns 0.
static uint32_t handle_spinbox_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *hw = &win->widgets[idx];
	int32_t dir = spinbox_btn_hit(win, idx, win->mouse_x, win->mouse_y);
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, hw->id);
	if(sd) {
		if(dir != 0) {
			if(!sd->repeat_dir) {
				uint32_t index = (uint32_t)(sd - win->spinboxes);
				uint32_t pos = win->repeat_count++;

				while(pos && win->repeat_indices[pos - 1] > index) {
					win->repeat_indices[pos] = win->repeat_indices[pos - 1];
					--pos;

				}

				win->repeat_indices[pos] = index;

			}

			sd->repeat_dir = dir;
			sd->repeat_next_ms = (uint32_t)(mkgui_now_ns() / 1000000ull) + 400;
			int32_t delta = (dir > 0) ? sd->step : -sd->step;
			spinbox_adjust(win, ev, sd, delta);
			return 1;

		} else {
			sd->editing = 1;
			sd->select_all = 1;
			snprintf(sd->edit_buf, sizeof(sd->edit_buf), "%d", sd->value);
			sd->edit_len = (uint32_t)strlen(sd->edit_buf);
			dirty_widget(win, idx);
		}
	}
	return 0;
}

// [=]===^=[ handle_spinbox_key ]=================================[=]
static uint32_t handle_spinbox_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	uint32_t widget_id = win->focus_id;
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, win->focus_id);

	if(!sd) {
		return 0;

	}

	if(ks == MKGUI_KEY_LEFT || ks == MKGUI_KEY_RIGHT) {
		if(sd->select_all) {
			sd->select_all = 0;
			dirty_widget_id(win, widget_id);
			return 1;

		}
	}

	switch(ks) {
		case MKGUI_KEY_ESCAPE: {
			sd->editing = 0;
			dirty_widget_id(win, widget_id);
			return 1;

		}

		case MKGUI_KEY_RETURN:
		case MKGUI_KEY_TAB: {
			if(sd->editing) {
				spinbox_commit_edit(sd);
				sd->select_all = 0;
				ev->type = MKGUI_EVENT_SPINBOX_CHANGED;
				ev->id = win->focus_id;
				ev->value = sd->value;

			}

			win->focus_id = 0;
			dirty_widget_id(win, widget_id);
			return 1;

		}

		case MKGUI_KEY_UP:
		case MKGUI_KEY_DOWN:
		case MKGUI_KEY_HOME:
		case MKGUI_KEY_END: {
			if(sd->editing) {
				spinbox_commit_edit(sd);

			}

			int32_t delta = 0;

			if(ks == MKGUI_KEY_UP) {
				delta = sd->step;

			} else if(ks == MKGUI_KEY_DOWN) {
				delta = -sd->step;

			} else if(ks == MKGUI_KEY_HOME) {
				delta = sd->min_val - sd->value;

			} else {
				delta = sd->max_val - sd->value;

			}

			uint32_t r = spinbox_adjust(win, ev, sd, delta);
			sd->editing = 1;
			sd->select_all = 1;
			snprintf(sd->edit_buf, sizeof(sd->edit_buf), "%d", sd->value);
			sd->edit_len = (uint32_t)strlen(sd->edit_buf);
			dirty_widget_id(win, widget_id);
			return r ? r : 1;

		}

		case MKGUI_KEY_BACKSPACE: {
			if(sd->editing) {
				if(sd->select_all) {
					sd->edit_len = 0;
					sd->select_all = 0;

				} else if(sd->edit_len > 0) {
					--sd->edit_len;

				}

				dirty_widget_id(win, widget_id);
				return 1;

			}

			return 0;

		}

		default: {
			if(len > 0) {
				for(uint32_t i = 0; i < (uint32_t)len; ++i) {
					char c = buf[i];
					uint32_t is_digit = (c >= '0' && c <= '9');
					uint32_t is_minus = (c == '-' && sd->min_val < 0);

					if(!is_digit && !is_minus) {
						continue;

					}

					if(!sd->editing) {
						sd->editing = 1;
						sd->edit_len = 0;
						sd->select_all = 0;

					}

					if(sd->select_all) {
						sd->edit_len = 0;
						sd->select_all = 0;

					}

					if(is_minus) {
						if(sd->edit_len == 0) {
							sd->edit_buf[sd->edit_len++] = '-';

						}
					} else {
						if(sd->edit_len < sizeof(sd->edit_buf) - 1) {
							sd->edit_buf[sd->edit_len++] = c;

						}
					}
				}

				dirty_widget_id(win, widget_id);
				return 1;

			}

			return 0;

		}
	}

	return 0;

}

// [=]===^=[ mkgui_spinbox_setup ]================================[=]
MKGUI_API void mkgui_spinbox_setup(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val, int32_t value, int32_t step) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, id);
	if(sd) {
		sd->min_val = min_val;
		sd->max_val = max_val;
		sd->value = value;
		if(sd->value < sd->min_val) {
			sd->value = sd->min_val;
		}

		if(sd->value > sd->max_val) {
			sd->value = sd->max_val;
		}
		sd->step = step > 0 ? step : 1;
		dirty_all(win);
	}
}

// [=]===^=[ mkgui_spinbox_get ]=================================[=]
MKGUI_API int32_t mkgui_spinbox_get(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, id);
	return sd ? sd->value : 0;
}

// [=]===^=[ mkgui_spinbox_set ]=================================[=]
MKGUI_API void mkgui_spinbox_set(struct mkgui_window *win, uint32_t id, int32_t value) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, id);

	if(sd) {
		sd->value = value;

		if(sd->value < sd->min_val) {
			sd->value = sd->min_val;

		}

		if(sd->value > sd->max_val) {
			sd->value = sd->max_val;

		}

		dirty_widget_id(win, id);

	}
}

// [=]===^=[ mkgui_spinbox_set_range ]==============================[=]
MKGUI_API void mkgui_spinbox_set_range(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, id);
	if(!sd) {
		return;
	}
	sd->min_val = min_val;
	sd->max_val = max_val;
	if(sd->value < sd->min_val) {
		sd->value = sd->min_val;
	}

	if(sd->value > sd->max_val) {
		sd->value = sd->max_val;
	}
	dirty_all(win);
}

// [=]===^=[ mkgui_spinbox_set_step ]===============================[=]
MKGUI_API void mkgui_spinbox_set_step(struct mkgui_window *win, uint32_t id, int32_t step) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, id);
	if(sd) {
		sd->step = step;
	}
}

// [=]===^=[ mkgui_spinbox_get_range ]==============================[=]
MKGUI_API void mkgui_spinbox_get_range(struct mkgui_window *win, uint32_t id, int32_t *min_val, int32_t *max_val) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_spinbox_data *sd = find_spinbox_data(win, id);
	if(!sd) {
		if(min_val) { *min_val = 0; }
		if(max_val) { *max_val = 0; }
		return;
	}

	if(min_val) { *min_val = sd->min_val; }
	if(max_val) { *max_val = sd->max_val; }
}
