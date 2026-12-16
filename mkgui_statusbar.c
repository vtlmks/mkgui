// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ render_statusbar ]===================================[=]
static void render_statusbar(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	fill_rect(win, rect.x, rect.y, rect.w, rect.h, win->theme.header_bg);
	draw_line_h(win, rect.x, rect.y, rect.w, win->theme.widget_border);

	int32_t text_pad = sc(win, 4);
	int32_t inset2 = sc(win, 2);

	struct mkgui_statusbar_data *sb = find_statusbar_data_at(win, idx);
	if(!sb || sb->section_count == 0) {
		int32_t ty = rect.y + (rect.h - win->font_height) / 2;
		push_text_clip(rect.x + text_pad, ty, w->label, win->theme.text, rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
		return;
	}

	int32_t sx = rect.x + 1;
	for(uint32_t i = 0; i < sb->section_count; ++i) {
		int32_t sw = sb->sections[i].width;
		if(sw <= 0) {
			int32_t used = 0;
			for(uint32_t j = 0; j < sb->section_count; ++j) {
				if(sb->sections[j].width > 0) {
					used += sb->sections[j].width;
				}
			}
			sw = rect.w - used - 2;
			if(sw < 0) {
				sw = 0;
			}
		}

		int32_t ty = rect.y + (rect.h - win->font_height) / 2;
		push_text_clip(sx + text_pad, ty, sb->sections[i].text, win->theme.text, sx, rect.y, sx + sw, rect.y + rect.h);

		sx += sw;
		if(i < sb->section_count - 1) {
			draw_line_v(win, sx, rect.y + inset2, rect.h - inset2 * 2, win->theme.widget_border);
			sx += 1;
		}
	}
}

// [=]===^=[ mkgui_statusbar_setup ]==============================[=]
MKGUI_API void mkgui_statusbar_setup(struct mkgui_window *win, uint32_t id, uint32_t section_count, const int32_t *widths) {
	MKGUI_CHECK(win);
	MKGUI_CHECK(widths);
	struct mkgui_statusbar_data *sb = find_statusbar_data(win, id);
	if(!sb) {
		return;
	}
	sb->section_count = section_count > MKGUI_MAX_STATUSBAR_SECTIONS ? MKGUI_MAX_STATUSBAR_SECTIONS : section_count;
	for(uint32_t i = 0; i < sb->section_count; ++i) {
		sb->sections[i].width = widths[i] > 0 ? sc(win, widths[i]) : widths[i];
		sb->sections[i].text[0] = '\0';
	}
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_statusbar_set ]================================[=]
MKGUI_API void mkgui_statusbar_set(struct mkgui_window *win, uint32_t id, uint32_t section, const char *text) {
	MKGUI_CHECK(win);
	if(!text) {
		text = "";
	}
	struct mkgui_statusbar_data *sb = find_statusbar_data(win, id);
	if(!sb || section >= sb->section_count) {
		return;
	}
	size_t slen = strlen(text);
	if(slen >= MKGUI_MAX_TEXT) {
		slen = MKGUI_MAX_TEXT - 1;
	}
	memcpy(sb->sections[section].text, text, slen);
	sb->sections[section].text[slen] = '\0';
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_statusbar_get ]=================================[=]
MKGUI_API const char *mkgui_statusbar_get(struct mkgui_window *win, uint32_t id, uint32_t section) {
	MKGUI_CHECK_VAL(win, "");
	struct mkgui_statusbar_data *sb = find_statusbar_data(win, id);
	if(!sb || section >= sb->section_count) {
		return "";
	}
	return sb->sections[section].text;
}

// [=]===^=[ mkgui_statusbar_clear ]================================[=]
MKGUI_API void mkgui_statusbar_clear(struct mkgui_window *win, uint32_t id, uint32_t section) {
	MKGUI_CHECK(win);
	struct mkgui_statusbar_data *sb = find_statusbar_data(win, id);
	if(!sb || section >= sb->section_count) {
		return;
	}
	sb->sections[section].text[0] = '\0';
	dirty_widget_id(win, id);
}
