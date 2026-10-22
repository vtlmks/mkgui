// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// ---------------------------------------------------------------------------
// Shared inline text editing primitives
// ---------------------------------------------------------------------------

// [=]===^=[ utf8_prev ]==============================================[=]
static uint32_t utf8_prev(char *text, uint32_t pos) {
	if(pos == 0) {
		return 0;
	}
	--pos;
	while(pos > 0 && ((uint8_t)text[pos] & 0xc0) == 0x80) {
		--pos;
	}
	return pos;
}

// [=]===^=[ utf8_next ]==============================================[=]
static uint32_t utf8_next(char *text, uint32_t pos) {
	if(!text[pos]) {
		return pos;
	}
	++pos;
	while(text[pos] && ((uint8_t)text[pos] & 0xc0) == 0x80) {
		++pos;
	}
	return pos;
}

// [=]===^=[ textedit_has_selection ]=================================[=]
static uint32_t textedit_has_selection(struct mkgui_text_edit *te) {
	return te->sel_start != te->sel_end;
}

// [=]===^=[ textedit_sel_range ]=====================================[=]
static void textedit_sel_range(struct mkgui_text_edit *te, uint32_t *lo, uint32_t *hi) {
	if(te->sel_start < te->sel_end) {
		*lo = te->sel_start;
		*hi = te->sel_end;
	} else {
		*lo = te->sel_end;
		*hi = te->sel_start;
	}
}

// [=]===^=[ textedit_clear_selection ]===============================[=]
static void textedit_clear_selection(struct mkgui_text_edit *te) {
	te->sel_start = te->cursor;
	te->sel_end = te->cursor;
}

// [=]===^=[ textedit_select_all ]====================================[=]
static void textedit_select_all(struct mkgui_text_edit *te) {
	uint32_t len = (uint32_t)strlen(te->text);
	te->sel_start = 0;
	te->sel_end = len;
	te->cursor = len;
}

// [=]===^=[ textedit_delete_selection ]==============================[=]
static uint32_t textedit_delete_selection(struct mkgui_text_edit *te) {
	if(!textedit_has_selection(te)) {
		return 0;
	}
	uint32_t lo, hi;
	textedit_sel_range(te, &lo, &hi);
	uint32_t text_len = (uint32_t)strlen(te->text);
	memmove(&te->text[lo], &te->text[hi], text_len - hi + 1);
	te->cursor = lo;
	te->sel_start = lo;
	te->sel_end = lo;
	return 1;
}

// [=]===^=[ textedit_move_left ]=====================================[=]
// collapses selection to left edge on unshifted press (standard behavior)
static void textedit_move_left(struct mkgui_window *win, struct mkgui_text_edit *te, uint32_t shift) {
	if(!shift && textedit_has_selection(te)) {
		uint32_t lo, hi;
		textedit_sel_range(te, &lo, &hi);
		te->cursor = lo;
		textedit_clear_selection(te);
		return;
	}

	te->cursor = text_visual_step(win, te->text, te->cursor, -1);

	if(shift) {
		te->sel_end = te->cursor;
	} else {
		textedit_clear_selection(te);
	}
}

// [=]===^=[ textedit_move_right ]====================================[=]
// collapses selection to right edge on unshifted press (standard behavior)
static void textedit_move_right(struct mkgui_window *win, struct mkgui_text_edit *te, uint32_t shift) {
	if(!shift && textedit_has_selection(te)) {
		uint32_t lo, hi;
		textedit_sel_range(te, &lo, &hi);
		te->cursor = hi;
		textedit_clear_selection(te);
		return;
	}
	te->cursor = text_visual_step(win, te->text, te->cursor, 1);


	if(shift) {
		te->sel_end = te->cursor;
	} else {
		textedit_clear_selection(te);
	}
}

// [=]===^=[ textedit_move_home ]=====================================[=]
static void textedit_move_home(struct mkgui_text_edit *te, uint32_t shift) {
	te->cursor = 0;
	if(shift) {
		te->sel_end = te->cursor;
	} else {
		textedit_clear_selection(te);
	}
}

// [=]===^=[ textedit_move_end ]======================================[=]
static void textedit_move_end(struct mkgui_text_edit *te, uint32_t shift) {
	te->cursor = (uint32_t)strlen(te->text);
	if(shift) {
		te->sel_end = te->cursor;
	} else {
		textedit_clear_selection(te);
	}
}

// [=]===^=[ textedit_backspace ]=====================================[=]
static uint32_t textedit_backspace(struct mkgui_window *win, struct mkgui_text_edit *te) {
	if(textedit_has_selection(te)) {
		textedit_delete_selection(te);
		return 1;
	}

	if(te->cursor > 0) {
		uint32_t prev = text_character_step(win, te->text, te->cursor, -1);
		uint32_t text_len = (uint32_t)strlen(te->text);
		memmove(&te->text[prev], &te->text[te->cursor], text_len - te->cursor + 1);
		te->cursor = prev;
		textedit_clear_selection(te);
		return 1;
	}
	return 0;
}

// [=]===^=[ textedit_delete ]========================================[=]
static uint32_t textedit_delete(struct mkgui_window *win, struct mkgui_text_edit *te) {
	if(textedit_has_selection(te)) {
		textedit_delete_selection(te);
		return 1;
	}
	uint32_t text_len = (uint32_t)strlen(te->text);
	if(te->cursor < text_len) {
		uint32_t next = text_character_step(win, te->text, te->cursor, 1);
		memmove(&te->text[te->cursor], &te->text[next], text_len - next + 1);
		return 1;
	}
	return 0;
}

// [=]===^=[ textedit_insert ]========================================[=]
static uint32_t textedit_insert(struct mkgui_text_edit *te, char *buf, uint32_t len) {
	if(textedit_has_selection(te)) {
		textedit_delete_selection(te);
	}
	uint32_t text_len = (uint32_t)strlen(te->text);
	if(text_len + len >= te->buf_size) {
		return 0;
	}
	memmove(&te->text[te->cursor + len], &te->text[te->cursor], text_len - te->cursor + 1);
	memcpy(&te->text[te->cursor], buf, len);
	te->cursor += len;
	textedit_clear_selection(te);
	return 1;
}

// [=]===^=[ textedit_hit_cursor ]====================================[=]
static uint32_t textedit_hit_cursor(struct mkgui_window *win, char *display, int32_t base_x, int32_t mx) {
	return text_position_at(win, display, (uint32_t)strlen(display), mx - base_x);

}

// [=]===^=[ textedit_mask_offset ]=============================================================[=]
static uint32_t textedit_mask_offset(struct mkgui_window *win, char *text, uint32_t position) {
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, (uint32_t)strlen(text));
	uint32_t offset = layout ? text_stop_index(layout, position) : 0;

	text_layout_release(layout);
	return offset;

}

// [=]===^=[ textedit_password_mask ]===========================================================[=]
static void textedit_password_mask(struct mkgui_window *win, char *text, char *buffer, uint32_t capacity) {
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, (uint32_t)strlen(text));
	uint32_t count = layout && layout->stop_count ? layout->stop_count - 1 : 0;
	count = count < capacity ? count : capacity - 1;
	memset(buffer, '*', count);
	buffer[count] = '\0';
	text_layout_release(layout);

}

// [=]===^=[ textedit_scroll_to_cursor ]==============================[=]
static void textedit_scroll_to_cursor(struct mkgui_window *win, struct mkgui_text_edit *te, char *display, int32_t visible_w) {
	if(visible_w < 1) {
		return;

	}

	uint32_t length = (uint32_t)strlen(display);
	uint32_t position = display == te->text ? te->cursor : textedit_mask_offset(win, te->text, te->cursor);
	int32_t x = text_position_x(win, display, length, position);

	if(x - te->scroll_x > visible_w) {
		te->scroll_x = x - visible_w;

	}

	if(x - te->scroll_x < 0) {
		te->scroll_x = x;

	}

	int32_t width = text_width(win, display);

	if(width - te->scroll_x < visible_w && te->scroll_x > 0) {
		te->scroll_x = width > visible_w ? width - visible_w : 0;

	}
}

// [=]===^=[ textedit_render ]==================================================================[=]
static void textedit_render(struct mkgui_window *win, struct mkgui_text_edit *te, char *display, int32_t tx, int32_t ty, int32_t sel_y, int32_t sel_h, int32_t clip_x1, int32_t clip_y1, int32_t clip_x2, int32_t clip_y2, uint32_t text_color, uint32_t focused) {
	uint32_t length = (uint32_t)strlen(display);
	uint32_t start = 0;
	uint32_t end = 0;

	if(focused && textedit_has_selection(te)) {
		textedit_sel_range(te, &start, &end);

		if(display != te->text) {
			start = textedit_mask_offset(win, te->text, start);
			end = textedit_mask_offset(win, te->text, end);

		}

		draw_text_background_n(win, tx, sel_y, sel_h, display, length, start, end, win->theme.selection, clip_x1, clip_x2);

	}

	push_text_span_clip_n(tx, ty, display, length, 0, start, text_color, clip_x1, clip_y1, clip_x2, clip_y2);
	push_text_span_clip_n(tx, ty, display, length, end, length, text_color, clip_x1, clip_y1, clip_x2, clip_y2);

	if(start < end) {
		push_text_span_clip_n(tx, ty, display, length, start, end, win->theme.sel_text, clip_x1, clip_y1, clip_x2, clip_y2);

	}

	if(focused) {
		uint32_t position = display == te->text ? te->cursor : textedit_mask_offset(win, te->text, te->cursor);
		int32_t x = tx + text_position_x(win, display, length, position);

		if(x >= clip_x1 && x < clip_x2) {
			draw_vline(win->pixels, win->win_w, win->win_h, x, sel_y, sel_h, win->theme.text);

		}
	}
}
