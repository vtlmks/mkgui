// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#define IPINPUT_PAD_PX    4
#define IPINPUT_DOT_W_PX  6

// [=]===^=[ ipinput_field_x ]=====================================[=]
static int32_t ipinput_field_x(struct mkgui_window *win, int32_t rx, int32_t rw, uint32_t field) {
	int32_t pad = sc(win, IPINPUT_PAD_PX);
	int32_t dot_w = sc(win, IPINPUT_DOT_W_PX);
	int32_t field_w = (rw - pad * 2 - dot_w * 3) / 4;
	return rx + pad + (int32_t)field * (field_w + dot_w);
}

// [=]===^=[ ipinput_field_w ]=====================================[=]
static int32_t ipinput_field_w(struct mkgui_window *win, int32_t rw) {
	int32_t pad = sc(win, IPINPUT_PAD_PX);
	int32_t dot_w = sc(win, IPINPUT_DOT_W_PX);
	return (rw - pad * 2 - dot_w * 3) / 4;
}

// [=]===^=[ ipinput_hit_field ]===================================[=]
static int32_t ipinput_hit_field(struct mkgui_window *win, int32_t rx, int32_t rw, int32_t mx) {
	int32_t fw = ipinput_field_w(win, rw);
	for(uint32_t i = 0; i < 4; ++i) {
		int32_t fx = ipinput_field_x(win, rx, rw, i);
		if(mx >= fx && mx < fx + fw) {
			return (int32_t)i;
		}
	}

	if(mx < rx + rw / 2) {
		return 0;
	}
	return 3;
}

// [=]===^=[ ipinput_octet_str ]===================================[=]
static void ipinput_octet_str(uint8_t val, char *buf) {
	snprintf(buf, 4, "%u", val);
}

// [=]===^=[ ipinput_format ]======================================[=]
static void ipinput_format(struct mkgui_ipinput_data *ip, char *buf, uint32_t buf_size) {
	snprintf(buf, buf_size, "%u.%u.%u.%u", ip->octets[0], ip->octets[1], ip->octets[2], ip->octets[3]);
}

// [=]===^=[ render_ipinput ]======================================[=]
static void render_ipinput(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	draw_input_frame(win, rect, disabled, focused);

	struct mkgui_ipinput_data *ip = find_ipinput_data_at(win, idx);
	if(!ip) {
		return;
	}

	int32_t ty = rect.y + (rect.h - win->font_height) / 2;
	int32_t fw = ipinput_field_w(win, rect.w);
	uint32_t tc = disabled ? win->theme.text_disabled : win->theme.text;
	int32_t inset = sc(win, 2);

	for(uint32_t i = 0; i < 4; ++i) {
		int32_t fx = ipinput_field_x(win, rect.x, rect.w, i);
		char buf[4];
		ipinput_octet_str(ip->octets[i], buf);

		if(focused && ip->active_field == i && ip->sel_all) {
			int32_t tw = text_width(win, buf);
			int32_t sx = fx + (fw - tw) / 2;
			int32_t sel_x = sx < fx ? fx : sx;
			int32_t sel_w = tw < fw ? tw : fw;
			fill_rect(win, sel_x, rect.y + inset, sel_w, rect.h - inset * 2, win->theme.selection);
			push_text_clip(sx, ty, buf, win->theme.sel_text, fx, rect.y + 1, fx + fw, rect.y + rect.h - 1);
		} else if(focused && ip->active_field == i) {
			char edit[4];
			snprintf(edit, sizeof(edit), "%s", ip->edit_buf);
			int32_t tw = text_width(win, edit);
			int32_t sx = fx + (fw - tw) / 2;
			push_text_clip(sx, ty, edit, tc, fx, rect.y + 1, fx + fw, rect.y + rect.h - 1);
			int32_t cx = sx + tw;
			draw_line_v(win, cx, rect.y + inset, rect.h - inset * 2, win->theme.text);
		} else {
			int32_t tw = text_width(win, buf);
			int32_t sx = fx + (fw - tw) / 2;
			push_text_clip(sx, ty, buf, tc, fx, rect.y + 1, fx + fw, rect.y + rect.h - 1);
		}

		if(i < 3) {
			int32_t dx = fx + fw + 1;
			push_text(dx, ty, ".", tc);
		}
	}
}

// [=]===^=[ ipinput_commit_edit ]=================================[=]
static void ipinput_commit_edit(struct mkgui_ipinput_data *ip) {
	if(ip->editing) {
		uint32_t val = 0;
		for(uint32_t i = 0; ip->edit_buf[i]; ++i) {
			val = val * 10 + (uint32_t)(ip->edit_buf[i] - '0');
		}

		if(val > 255) {
			val = 255;
		}
		ip->octets[ip->active_field] = (uint8_t)val;
		ip->editing = 0;
		ip->edit_buf[0] = '\0';
		ip->edit_len = 0;
	}
}

// [=]===^=[ ipinput_start_edit ]=================================[=]
static void ipinput_start_edit(struct mkgui_ipinput_data *ip) {
	ip->editing = 1;
	ip->edit_buf[0] = '\0';
	ip->edit_len = 0;
	ip->sel_all = 0;
}

// [=]===^=[ ipinput_select_field ]================================[=]
static void ipinput_select_field(struct mkgui_ipinput_data *ip, uint32_t field) {
	ipinput_commit_edit(ip);
	ip->active_field = field;
	ip->sel_all = 1;
	ip->editing = 0;
}

// [=]===^=[ handle_ipinput_click ]================================[=]
static void handle_ipinput_click(struct mkgui_window *win, uint32_t widget_id, int32_t mx) {
	struct mkgui_ipinput_data *ip = find_ipinput_data(win, widget_id);
	if(!ip) {
		return;
	}
	uint32_t widx = (uint32_t)find_widget_idx(win, widget_id);
	if(widx >= win->widget_count) {
		return;
	}
	int32_t rx = win->rects[widx].x;
	int32_t rw = win->rects[widx].w;
	int32_t field = ipinput_hit_field(win, rx, rw, mx);
	if(field >= 0 && field < 4) {
		ipinput_select_field(ip, (uint32_t)field);
	}
	dirty_widget_id(win, widget_id);
}

// [=]===^=[ handle_ipinput_key ]==================================[=]
static uint32_t handle_ipinput_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	struct mkgui_ipinput_data *ip = find_ipinput_data(win, win->focus_id);
	if(!ip) {
		return 0;
	}
	(void)keymod;

	switch(ks) {
	case MKGUI_KEY_TAB: {
		if(keymod & MKGUI_MOD_SHIFT) {
			if(ip->active_field > 0) {
				ipinput_select_field(ip, ip->active_field - 1);
				dirty_widget_id(win, win->focus_id);
				return 1;
			}
			return 0;
		} else {
			if(ip->active_field < 3) {
				ipinput_select_field(ip, ip->active_field + 1);
				dirty_widget_id(win, win->focus_id);
				return 1;
			}
			return 0;
		}
	}

	case MKGUI_KEY_LEFT: {
		if(ip->editing) {
			ipinput_commit_edit(ip);
			ev->type = MKGUI_EVENT_IPINPUT_CHANGED;
			ev->id = win->focus_id;
		}

		if(ip->active_field > 0) {
			ipinput_select_field(ip, ip->active_field - 1);
		}
		dirty_widget_id(win, win->focus_id);
		return 1;
	}

	case MKGUI_KEY_RIGHT: {
		if(ip->editing) {
			ipinput_commit_edit(ip);
			ev->type = MKGUI_EVENT_IPINPUT_CHANGED;
			ev->id = win->focus_id;
		}

		if(ip->active_field < 3) {
			ipinput_select_field(ip, ip->active_field + 1);
		}
		dirty_widget_id(win, win->focus_id);
		return 1;
	}

	case MKGUI_KEY_BACKSPACE: {
		if(ip->sel_all) {
			ip->octets[ip->active_field] = 0;
			ipinput_start_edit(ip);
			ev->type = MKGUI_EVENT_IPINPUT_CHANGED;
			ev->id = win->focus_id;
			dirty_widget_id(win, win->focus_id);
			return 1;
		}

		if(ip->editing && ip->edit_len > 0) {
			--ip->edit_len;
			ip->edit_buf[ip->edit_len] = '\0';
			dirty_widget_id(win, win->focus_id);
			return 1;
		}

		if(ip->active_field > 0) {
			ipinput_select_field(ip, ip->active_field - 1);
			dirty_widget_id(win, win->focus_id);
			return 1;
		}
		return 1;
	}

	case MKGUI_KEY_RETURN: {
		ipinput_commit_edit(ip);
		ev->type = MKGUI_EVENT_IPINPUT_CHANGED;
		ev->id = win->focus_id;
		dirty_widget_id(win, win->focus_id);
		return 1;
	}

	default: {
		if(len == 1 && buf[0] == '.') {
			ipinput_commit_edit(ip);
			if(ip->active_field < 3) {
				ipinput_select_field(ip, ip->active_field + 1);
			}
			ev->type = MKGUI_EVENT_IPINPUT_CHANGED;
			ev->id = win->focus_id;
			dirty_widget_id(win, win->focus_id);
			return 1;
		}

		if(len == 1 && buf[0] >= '0' && buf[0] <= '9') {
			if(ip->sel_all) {
				ip->octets[ip->active_field] = 0;
				ipinput_start_edit(ip);
			}

			if(!ip->editing) {
				ipinput_start_edit(ip);
			}

			if(ip->edit_len < 3) {
				char tmp[4];
				memcpy(tmp, ip->edit_buf, ip->edit_len);
				tmp[ip->edit_len] = buf[0];
				tmp[ip->edit_len + 1] = '\0';
				uint32_t val = 0;
				for(uint32_t i = 0; tmp[i]; ++i) {
					val = val * 10 + (uint32_t)(tmp[i] - '0');
				}

				if(val > 255) {
					return 1;
				}
				ip->edit_buf[ip->edit_len] = buf[0];
				++ip->edit_len;
				ip->edit_buf[ip->edit_len] = '\0';

				if(ip->edit_len == 3) {
					ipinput_commit_edit(ip);
					if(ip->active_field < 3) {
						ipinput_select_field(ip, ip->active_field + 1);
					}
					ev->type = MKGUI_EVENT_IPINPUT_CHANGED;
					ev->id = win->focus_id;
					dirty_widget_id(win, win->focus_id);
					return 1;
				}
				dirty_widget_id(win, win->focus_id);
				return 1;
			}
			return 1;
		}
		return 1;
	}
	}
}

// [=]===^=[ mkgui_ipinput_set ]===================================[=]
MKGUI_API void mkgui_ipinput_set(struct mkgui_window *win, uint32_t id, const char *ip_string) {
	MKGUI_CHECK(win);
	if(!ip_string) {
		ip_string = "";
	}
	struct mkgui_ipinput_data *ip = find_ipinput_data(win, id);
	if(!ip) {
		return;
	}
	uint32_t a = 0, b = 0, c = 0, d = 0;
	sscanf(ip_string, "%u.%u.%u.%u", &a, &b, &c, &d);
	ip->octets[0] = (uint8_t)(a > 255 ? 255 : a);
	ip->octets[1] = (uint8_t)(b > 255 ? 255 : b);
	ip->octets[2] = (uint8_t)(c > 255 ? 255 : c);
	ip->octets[3] = (uint8_t)(d > 255 ? 255 : d);
	ip->editing = 0;
	ip->sel_all = 0;
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_ipinput_get ]===================================[=]
MKGUI_API const char *mkgui_ipinput_get(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, "");
	static char ipinput_buf[16];
	struct mkgui_ipinput_data *ip = find_ipinput_data(win, id);
	if(!ip) {
		snprintf(ipinput_buf, sizeof(ipinput_buf), "0.0.0.0");
		return ipinput_buf;
	}
	ipinput_format(ip, ipinput_buf, sizeof(ipinput_buf));
	return ipinput_buf;
}

// [=]===^=[ mkgui_ipinput_get_u32 ]===============================[=]
MKGUI_API uint32_t mkgui_ipinput_get_u32(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_ipinput_data *ip = find_ipinput_data(win, id);
	if(!ip) {
		return 0;
	}
	return ((uint32_t)ip->octets[0] << 24) | ((uint32_t)ip->octets[1] << 16) | ((uint32_t)ip->octets[2] << 8) | (uint32_t)ip->octets[3];
}
