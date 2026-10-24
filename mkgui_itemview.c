// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#define MKGUI_ITEMVIEW_ICON_LINES    2
#define MKGUI_ITEMVIEW_ICON_CELL_W_PX   88
#define MKGUI_ITEMVIEW_ICON_CELL_H_PX   80
#define MKGUI_ITEMVIEW_THUMB_CELL_W_PX  120
#define MKGUI_ITEMVIEW_THUMB_CELL_H_PX  110
#define MKGUI_ITEMVIEW_COMPACT_ROW_H_PX 20
#define MKGUI_ITEMVIEW_DETAIL_ROW_H_PX  20
#define MKGUI_ITEMVIEW_THUMB_SIZE_PX    64
#define MKGUI_ITEMVIEW_ICON_SIZE_PX     48
#define MKGUI_ITEMVIEW_HSCROLL_H_PX     14
#define MKGUI_ITEMVIEW_ICON_TOP_PAD_PX  8
#define MKGUI_ITEMVIEW_CELL_PAD_PX      3
#define MKGUI_ITEMVIEW_LABEL_GAP_PX     12
#define MKGUI_ITEMVIEW_THUMB_PAD_PX     4
#define MKGUI_ITEMVIEW_ITEM_PAD_PX      4
#define MKGUI_ITEMVIEW_COMPACT_COL_W_PX 180

// [=]===^=[ itemview_cell_size ]=================================[=]
static void itemview_cell_size(struct mkgui_window *win, struct mkgui_itemview_data *iv, int32_t *cw, int32_t *ch) {
	if(iv->cell_w > 0 && iv->cell_h > 0) {
		*cw = iv->cell_w;
		*ch = iv->cell_h;
		return;
	}
	switch(iv->view_mode) {
		case MKGUI_VIEW_ICON: {
			*cw = sc(win, MKGUI_ITEMVIEW_ICON_CELL_W_PX);
			*ch = sc(win, MKGUI_ITEMVIEW_ICON_CELL_H_PX);
		} break;

		case MKGUI_VIEW_THUMBNAIL: {
			*cw = sc(win, MKGUI_ITEMVIEW_THUMB_CELL_W_PX);
			*ch = sc(win, MKGUI_ITEMVIEW_THUMB_CELL_H_PX);
		} break;

		case MKGUI_VIEW_COMPACT: {
			*cw = 0;
			*ch = sc(win, MKGUI_ITEMVIEW_COMPACT_ROW_H_PX);
		} break;

		case MKGUI_VIEW_DETAIL: {
			*cw = 0;
			*ch = sc(win, MKGUI_ITEMVIEW_DETAIL_ROW_H_PX);
		} break;

		default: {
			*cw = sc(win, MKGUI_ITEMVIEW_ICON_CELL_W_PX);
			*ch = sc(win, MKGUI_ITEMVIEW_ICON_CELL_H_PX);
		} break;
	}
}

// [=]===^=[ itemview_content_area ]===============================[=]
static void itemview_content_area(struct mkgui_window *win, struct mkgui_itemview_data *iv, int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t *cx, int32_t *cy, int32_t *cw, int32_t *ch) {
	*cx = rx + 1;
	*cy = ry + 1;
	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		*cw = rw - 2;
		*ch = rh - 2 - sc(win, MKGUI_ITEMVIEW_HSCROLL_H_PX);
	} else {
		*cw = rw - 2 - win->scrollbar_w;
		*ch = rh - 2;
	}
}

// [=]===^=[ itemview_grid_cols ]==================================[=]
static int32_t itemview_grid_cols(int32_t content_w, int32_t cell_w) {
	if(cell_w <= 0) {
		return 1;
	}
	int32_t cols = content_w / cell_w;
	return cols > 0 ? cols : 1;
}

// [=]===^=[ itemview_total_height ]===============================[=]
static int32_t itemview_total_height(struct mkgui_window *win, struct mkgui_itemview_data *iv, int32_t content_w) {
	int32_t cw, ch;
	itemview_cell_size(win, iv, &cw, &ch);

	if(iv->view_mode == MKGUI_VIEW_DETAIL) {
		return (int32_t)iv->item_count * ch;
	}

	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		return (int32_t)iv->item_count * ch;
	}

	int32_t cols = itemview_grid_cols(content_w, cw);
	int32_t rows = ((int32_t)iv->item_count + cols - 1) / cols;
	return rows * ch;
}

// [=]===^=[ itemview_compact_total_w ]============================[=]
static int32_t itemview_compact_total_w(struct mkgui_window *win, struct mkgui_itemview_data *iv, int32_t content_h) {
	int32_t row_h = sc(win, MKGUI_ITEMVIEW_COMPACT_ROW_H_PX);
	int32_t rows_per_col = content_h / row_h;
	if(rows_per_col < 1) {
		rows_per_col = 1;
	}
	int32_t col_w = iv->cell_w > 0 ? iv->cell_w : sc(win, MKGUI_ITEMVIEW_COMPACT_COL_W_PX);
	int32_t total_cols = ((int32_t)iv->item_count + rows_per_col - 1) / rows_per_col;
	return total_cols * col_w;
}

// [=]===^=[ itemview_clamp_scroll ]===============================[=]
static void itemview_clamp_scroll(struct mkgui_window *win, struct mkgui_itemview_data *iv, int32_t content_w, int32_t content_h) {
	int32_t max_scroll;
	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		max_scroll = itemview_compact_total_w(win, iv, content_h) - content_w;
	} else {
		max_scroll = itemview_total_height(win, iv, content_w) - content_h;
	}

	if(max_scroll < 0) {
		max_scroll = 0;
	}

	if(iv->scroll_y < 0) {
		iv->scroll_y = 0;
	}

	if(iv->scroll_y > max_scroll) {
		iv->scroll_y = max_scroll;
	}
}

// [=]===^=[ itemview_get_label ]==================================[=]
static void itemview_get_label(struct mkgui_itemview_data *iv, uint32_t item, char *buf, uint32_t buf_size) {
	buf[0] = '\0';
	if(iv->label_cb) {
		iv->label_cb(item, buf, buf_size, iv->userdata);
	}
}

// [=]===^=[ itemview_icon_render_size ]===========================[=]
// Per-view-mode icon size; ICON/THUMBNAIL draw larger than win->icon_size.
static int32_t itemview_icon_render_size(struct mkgui_window *win, struct mkgui_itemview_data *iv) {
	switch(iv->view_mode) {
		case MKGUI_VIEW_ICON: {
			return sc(win, MKGUI_ITEMVIEW_ICON_SIZE_PX);
		}

		case MKGUI_VIEW_THUMBNAIL: {
			return iv->thumb_size > 0 ? iv->thumb_size : sc(win, MKGUI_ITEMVIEW_THUMB_SIZE_PX);
		}

		default: {
			return win->icon_size;
		}
	}
}

// [=]===^=[ itemview_get_icon_idx ]===============================[=]
static int32_t itemview_get_icon_idx(struct mkgui_window *win, struct mkgui_itemview_data *iv, uint32_t item) {
	if(!iv->icon_cb) {
		return -1;
	}
	char name[MKGUI_ICON_NAME_LEN];
	name[0] = '\0';
	iv->icon_cb(item, name, sizeof(name), iv->userdata);
	if(!name[0]) {
		return -1;
	}
	return icon_resolve_at(win, name, itemview_icon_render_size(win, iv));
}

// [=]===^=[ render_itemview_icon ]================================[=]
static void render_itemview_icon(struct mkgui_window *win, uint32_t idx, struct mkgui_itemview_data *iv) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	int32_t cw, ch;
	itemview_cell_size(win, iv, &cw, &ch);
	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);
	int32_t cols = itemview_grid_cols(ca_w, cw);
	int32_t pad_x = (ca_w - cols * cw) / 2;

	int32_t clip_x2 = ca_x + ca_w;
	int32_t clip_y2 = ca_y + ca_h;

	int32_t first_row = iv->scroll_y / ch;
	int32_t last_row = (iv->scroll_y + ca_h + ch - 1) / ch;

	char label[MKGUI_MAX_TEXT];

	for(int32_t row = first_row; row <= last_row; ++row) {
		for(uint32_t col = 0; col < (uint32_t)cols; ++col) {
			int32_t item = row * cols + (int32_t)col;
			if(item < 0 || item >= (int32_t)iv->item_count) {
				continue;
			}

			int32_t cx = ca_x + pad_x + (int32_t)col * cw;
			int32_t cy = ca_y + row * ch - iv->scroll_y;

			if(cy + ch <= ca_y || cy >= clip_y2) {
				continue;
			}

			int32_t sel_inset = sc(win, 2);
			int32_t icon_top_pad = sc(win, MKGUI_ITEMVIEW_ICON_TOP_PAD_PX);
			int32_t cell_pad = sc(win, MKGUI_ITEMVIEW_CELL_PAD_PX);
			int32_t label_gap = sc(win, MKGUI_ITEMVIEW_LABEL_GAP_PX);

			if(item == iv->selected) {
				draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, cx + sel_inset, cy + sel_inset, cw - sel_inset * 2, ch - sel_inset * 2, win->theme.selection, win->theme.corner_radius);
			}

			int32_t icon_idx = itemview_get_icon_idx(win, iv, (uint32_t)item);
			int32_t ic_h = (icon_idx >= 0) ? icons[icon_idx].h : 0;
			if(icon_idx >= 0) {
				int32_t ix = cx + (cw - icons[icon_idx].w) / 2;
				int32_t iy = cy + icon_top_pad;
				draw_icon(win->pixels, win->win_w, win->win_h, &icons[icon_idx], ix, iy, ca_x, ca_y, clip_x2, clip_y2);
			}

			itemview_get_label(iv, (uint32_t)item, label, sizeof(label));
			if(label[0] && !(win->cell_edit.active && win->cell_edit.widget_id == win->widgets[idx].id && win->cell_edit.row == item)) {
				int32_t max_tw = cw - cell_pad * 2;
				int32_t cell_cx1 = cx + cell_pad > ca_x ? cx + cell_pad : ca_x;
				int32_t cell_cx2 = cx + cw - cell_pad < clip_x2 ? cx + cw - cell_pad : clip_x2;
				uint32_t tc = (item == iv->selected) ? win->theme.sel_text : ((win->widgets[idx].flags & MKGUI_DISABLED) ? win->theme.text_disabled : win->theme.text);
				int32_t ty = cy + ic_h + label_gap;
				char *p = label;
				for(uint32_t line = 0; line < MKGUI_ITEMVIEW_ICON_LINES && *p; ++line) {
					uint32_t remaining = (uint32_t)strlen(p);
					uint32_t brk = text_wrap_fit(win, p, remaining, max_tw, MKGUI_MAX_TEXT - 1);
					char tmp[MKGUI_MAX_TEXT];
					memcpy(tmp, p, brk);
					tmp[brk] = '\0';
					int32_t tw = text_width(win, tmp);
					int32_t tx = cx + (cw - tw) / 2;
					push_text_clip(tx, ty, tmp, tc, cell_cx1, ca_y, cell_cx2, clip_y2);
					ty += win->font_height + 1;
					if(brk > 0 && brk < remaining) {
						p += brk;
					} else {
						break;
					}
				}
			}
		}
	}
}

// [=]===^=[ render_itemview_thumbnail ]===========================[=]
static void render_itemview_thumbnail(struct mkgui_window *win, uint32_t idx, struct mkgui_itemview_data *iv) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t cw, ch;

	itemview_cell_size(win, iv, &cw, &ch);

	int32_t ca_x, ca_y, ca_w, ca_h;

	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);

	int32_t cols = itemview_grid_cols(ca_w, cw);
	int32_t pad_x = (ca_w - cols * cw) / 2;
	int32_t clip_x2 = ca_x + ca_w;
	int32_t clip_y2 = ca_y + ca_h;
	int32_t first_row = iv->scroll_y / ch;
	int32_t last_row = (iv->scroll_y + ca_h + ch - 1) / ch;
	int32_t ts = iv->thumb_size > 0 ? iv->thumb_size : sc(win, MKGUI_ITEMVIEW_THUMB_SIZE_PX);
	char label[MKGUI_MAX_TEXT];

	for(int32_t row = first_row; row <= last_row; ++row) {
		for(uint32_t col = 0; col < (uint32_t)cols; ++col) {
			int32_t item = row * cols + (int32_t)col;

			if(item < 0 || item >= (int32_t)iv->item_count) {
				continue;

			}

			int32_t cx = ca_x + pad_x + (int32_t)col * cw;
			int32_t cy = ca_y + row * ch - iv->scroll_y;

			if(cy + ch <= ca_y || cy >= clip_y2) {
				continue;

			}

			int32_t sel_inset = sc(win, 2);
			int32_t thumb_pad = sc(win, MKGUI_ITEMVIEW_THUMB_PAD_PX);

			if(item == iv->selected) {
				draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, cx + sel_inset, cy + sel_inset, cw - sel_inset * 2, ch - sel_inset * 2, win->theme.selection, win->theme.corner_radius);

			}

			int32_t tx_off = (cw - ts) / 2;
			int32_t ty_off = thumb_pad;
			int32_t thumb_x = cx + tx_off;
			int32_t thumb_y = cy + ty_off;

			draw_rect_fill(win->pixels, win->win_w, win->win_h, thumb_x, thumb_y, ts, ts, win->theme.input_bg);

			if(iv->thumbnail_cb && iv->thumb_buf) {
				iv->thumbnail_cb((uint32_t)item, iv->thumb_buf, ts, ts, iv->userdata);
				draw_image_pixels_cached(win->pixels, win->win_w, win->win_h, iv->thumb_buf, ts, ts, thumb_x, thumb_y, ts, ts, ca_x, ca_y, clip_x2, clip_y2, (uint32_t)item + 1, ++raster_serial);

			} else {
				int32_t icon_idx = itemview_get_icon_idx(win, iv, (uint32_t)item);

				if(icon_idx >= 0) {
					int32_t ix = cx + (cw - icons[icon_idx].w) / 2;
					int32_t iy = cy + (ts - icons[icon_idx].h) / 2 + ty_off;

					draw_icon(win->pixels, win->win_w, win->win_h, &icons[icon_idx], ix, iy, ca_x, ca_y, clip_x2, clip_y2);

				}
			}

			draw_rect_border(win->pixels, win->win_w, win->win_h, thumb_x, thumb_y, ts, ts, win->theme.widget_border);
			itemview_get_label(iv, (uint32_t)item, label, sizeof(label));

			if(label[0] && !(win->cell_edit.active && win->cell_edit.widget_id == win->widgets[idx].id && win->cell_edit.row == item)) {
				int32_t tw = text_width(win, label);
				int32_t max_tw = cw - thumb_pad;
				int32_t label_x = cx + (cw - (tw < max_tw ? tw : max_tw)) / 2;
				int32_t label_y = cy + ts + ty_off + thumb_pad;
				int32_t cell_clip_r = cx + cw < clip_x2 ? cx + cw : clip_x2;
				int32_t cell_clip_l = cx > ca_x ? cx : ca_x;
				uint32_t tc = (item == iv->selected) ? win->theme.sel_text : ((win->widgets[idx].flags & MKGUI_DISABLED) ? win->theme.text_disabled : win->theme.text);

				push_text_clip(label_x, label_y, label, tc, cell_clip_l, ca_y, cell_clip_r, clip_y2);

			}
		}
	}
}

// [=]===^=[ render_itemview_compact ]=============================[=]
static void render_itemview_compact(struct mkgui_window *win, uint32_t idx, struct mkgui_itemview_data *iv) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);
	int32_t clip_x2 = ca_x + ca_w;
	int32_t clip_y2 = ca_y + ca_h;

	int32_t row_h = sc(win, MKGUI_ITEMVIEW_COMPACT_ROW_H_PX);
	int32_t rows_per_col = ca_h / row_h;
	if(rows_per_col < 1) {
		rows_per_col = 1;
	}

	int32_t col_w = iv->cell_w > 0 ? iv->cell_w : sc(win, MKGUI_ITEMVIEW_COMPACT_COL_W_PX);
	int32_t visible_cols = ca_w / col_w + 2;
	int32_t total_cols = ((int32_t)iv->item_count + rows_per_col - 1) / rows_per_col;
	int32_t first_col_off = iv->scroll_y / col_w;

	char label[MKGUI_MAX_TEXT];

	for(uint32_t vc = 0; vc < (uint32_t)visible_cols; ++vc) {
		int32_t c = first_col_off + (int32_t)vc;
		if(c >= total_cols) {
			break;
		}
		int32_t col_x = ca_x + c * col_w - iv->scroll_y;
		if(col_x >= clip_x2 || col_x + col_w <= ca_x) {
			continue;
		}
		for(uint32_t r = 0; r < (uint32_t)rows_per_col; ++r) {
			int32_t item = c * rows_per_col + (int32_t)r;
			if(item >= (int32_t)iv->item_count) {
				break;
			}

			int32_t cy = ca_y + (int32_t)r * row_h;

			if(item == iv->selected) {
				draw_rect_fill(win->pixels, win->win_w, win->win_h, col_x, cy, col_w, row_h, win->theme.selection);
			}

			int32_t item_pad = sc(win, MKGUI_ITEMVIEW_ITEM_PAD_PX);
			int32_t tx = col_x + item_pad;
			int32_t icon_idx = itemview_get_icon_idx(win, iv, (uint32_t)item);
			if(icon_idx >= 0) {
				int32_t iy = cy + (row_h - icons[icon_idx].h) / 2;
				draw_icon(win->pixels, win->win_w, win->win_h, &icons[icon_idx], tx, iy, ca_x, ca_y, clip_x2, clip_y2);
				tx += icons[icon_idx].w + item_pad;
			}

			itemview_get_label(iv, (uint32_t)item, label, sizeof(label));
			if(label[0] && !(win->cell_edit.active && win->cell_edit.widget_id == win->widgets[idx].id && win->cell_edit.row == item)) {
				int32_t ty = cy + (row_h - win->font_height) / 2;
				uint32_t tc = (item == iv->selected) ? win->theme.sel_text : ((win->widgets[idx].flags & MKGUI_DISABLED) ? win->theme.text_disabled : win->theme.text);
				int32_t col_clip_r = col_x + col_w;
				if(col_clip_r > clip_x2) {
					col_clip_r = clip_x2;
				}
				push_text_clip(tx, ty, label, tc, ca_x, ca_y, col_clip_r, clip_y2);
			}
		}
	}
}

// [=]===^=[ render_itemview_detail ]==============================[=]
static void render_itemview_detail(struct mkgui_window *win, uint32_t idx, struct mkgui_itemview_data *iv) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);
	int32_t clip_y2 = ca_y + ca_h;

	int32_t row_h = sc(win, MKGUI_ITEMVIEW_DETAIL_ROW_H_PX);
	int32_t first_row = iv->scroll_y / row_h;
	int32_t visible = ca_h / row_h + 2;
	int32_t item_pad = sc(win, MKGUI_ITEMVIEW_ITEM_PAD_PX);

	char label[MKGUI_MAX_TEXT];

	for(uint32_t r = 0; r < (uint32_t)visible; ++r) {
		int32_t item = first_row + (int32_t)r;
		if(item >= (int32_t)iv->item_count) {
			break;
		}

		int32_t cy = ca_y + item * row_h - iv->scroll_y;
		if(cy + row_h <= ca_y || cy >= clip_y2) {
			continue;
		}

		uint32_t row_bg = (item & 1) ? win->theme.listview_alt : win->theme.input_bg;
		if(item == iv->selected) {
			row_bg = win->theme.selection;
		}
		draw_rect_fill(win->pixels, win->win_w, win->win_h, ca_x, cy, ca_w, row_h, row_bg);

		int32_t tx = ca_x + item_pad;
		int32_t icon_idx = itemview_get_icon_idx(win, iv, (uint32_t)item);
		if(icon_idx >= 0) {
			int32_t iy = cy + (row_h - icons[icon_idx].h) / 2;
			draw_icon(win->pixels, win->win_w, win->win_h, &icons[icon_idx], tx, iy, ca_x, ca_y, ca_x + ca_w, clip_y2);
			tx += icons[icon_idx].w + item_pad;
		}

		itemview_get_label(iv, (uint32_t)item, label, sizeof(label));
		if(label[0] && !(win->cell_edit.active && win->cell_edit.widget_id == win->widgets[idx].id && win->cell_edit.row == item)) {
			int32_t ty = cy + (row_h - win->font_height) / 2;
			uint32_t tc = (item == iv->selected) ? win->theme.sel_text : ((win->widgets[idx].flags & MKGUI_DISABLED) ? win->theme.text_disabled : win->theme.text);
			push_text_clip(tx, ty, label, tc, ca_x, ca_y, ca_x + ca_w, clip_y2);
		}
	}
}

// [=]===^=[ render_itemview_scrollbar ]===========================[=]
static void render_itemview_scrollbar(struct mkgui_window *win, uint32_t idx, struct mkgui_itemview_data *iv) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		int32_t ca_x, ca_y, ca_w, ca_h;
		itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);
		int32_t sb_x = ca_x;
		int32_t sb_y = ca_y + ca_h;
		int32_t sb_w = ca_w;
		int32_t sb_h = sc(win, MKGUI_ITEMVIEW_HSCROLL_H_PX);
		int32_t sb_inset = sc(win, 2);
		int32_t min_thumb = sc(win, 20);
		draw_rect_fill(win->pixels, win->win_w, win->win_h, sb_x, sb_y, sb_w, sb_h, win->theme.scrollbar_bg);

		int32_t total_w = itemview_compact_total_w(win, iv, ca_h);
		if(total_w > ca_w) {
			int32_t thumb_w = sb_w * ca_w / total_w;
			if(thumb_w < min_thumb) {
				thumb_w = min_thumb;
			}
			int32_t max_scroll = total_w - ca_w;
			if(max_scroll < 1) {
				max_scroll = 1;
			}
			int32_t thumb_x = sb_x + (int32_t)((int64_t)iv->scroll_y * (sb_w - thumb_w) / max_scroll);
			uint32_t thumb_color = (win->drag_scrollbar_id == win->widgets[idx].id) ? win->theme.widget_hover : win->theme.scrollbar_thumb;
			draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, thumb_x, sb_y + sb_inset, thumb_w, sb_h - sb_inset * 2, thumb_color, win->theme.corner_radius);
		}
	} else {
		int32_t ca_x, ca_y, ca_w, ca_h;
		itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);
		int32_t sb_x = ca_x + ca_w;
		int32_t sb_y = ca_y;
		int32_t sb_h = ca_h;
		draw_rect_fill(win->pixels, win->win_w, win->win_h, sb_x, sb_y, win->scrollbar_w, sb_h, win->theme.scrollbar_bg);

		int32_t sb_inset = sc(win, 2);
		int32_t min_thumb = sc(win, 20);
		int32_t total = itemview_total_height(win, iv, ca_w);
		if(total > ca_h) {
			int32_t thumb_h = sb_h * ca_h / total;
			if(thumb_h < min_thumb) {
				thumb_h = min_thumb;
			}
			int32_t max_scroll = total - ca_h;
			if(max_scroll < 1) {
				max_scroll = 1;
			}
			int32_t thumb_y = sb_y + (int32_t)((int64_t)iv->scroll_y * (sb_h - thumb_h) / max_scroll);
			uint32_t thumb_color = (win->drag_scrollbar_id == win->widgets[idx].id) ? win->theme.widget_hover : win->theme.scrollbar_thumb;
			draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, sb_x + sb_inset, thumb_y, win->scrollbar_w - sb_inset * 2, thumb_h, thumb_color, win->theme.corner_radius);
		}
	}
}

// [=]===^=[ render_itemview ]=====================================[=]
static void render_itemview(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	struct mkgui_itemview_data *iv = find_itemview_data(win, w->id);
	if(!iv) {
		return;
	}

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	uint32_t frame_bg = disabled_blend(win->theme.input_bg, win->theme.bg, disabled);
	uint32_t frame_border = disabled_blend(focused ? win->theme.highlight : win->theme.widget_border, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_SUNKEN, rx, ry, rw, rh, frame_bg, frame_border);

	int32_t save_cx1 = render_clip_x1, save_cy1 = render_clip_y1;
	int32_t save_cx2 = render_clip_x2, save_cy2 = render_clip_y2;

	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);
	itemview_clamp_scroll(win, iv, ca_w, ca_h);
	if(ca_x > render_clip_x1) {
		render_clip_x1 = ca_x;
	}

	if(ca_y > render_clip_y1) {
		render_clip_y1 = ca_y;
	}

	if(ca_x + ca_w < render_clip_x2) {
		render_clip_x2 = ca_x + ca_w;
	}

	if(ca_y + ca_h < render_clip_y2) {
		render_clip_y2 = ca_y + ca_h;
	}

	switch(iv->view_mode) {
		case MKGUI_VIEW_ICON: {
			render_itemview_icon(win, idx, iv);
		} break;

		case MKGUI_VIEW_THUMBNAIL: {
			render_itemview_thumbnail(win, idx, iv);
		} break;

		case MKGUI_VIEW_COMPACT: {
			render_itemview_compact(win, idx, iv);
		} break;

		case MKGUI_VIEW_DETAIL: {
			render_itemview_detail(win, idx, iv);
		} break;

		default: {
		} break;
	}

	render_clip_x1 = save_cx1;
	render_clip_y1 = save_cy1;
	render_clip_x2 = save_cx2;
	render_clip_y2 = save_cy2;

	render_itemview_scrollbar(win, idx, iv);
}

// [=]===^=[ itemview_scrollbar_hit ]==============================[=]
// returns: 0=miss, 1=on thumb, 2=before thumb, 3=after thumb
static uint32_t itemview_scrollbar_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_itemview_data *iv = find_itemview_data(win, win->widgets[idx].id);
	if(!iv) {
		return 0;
	}

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);

	int32_t min_thumb = sc(win, 20);
	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		int32_t sb_y = ca_y + ca_h;
		if(mx < ca_x || mx >= ca_x + ca_w || my < sb_y || my >= sb_y + sc(win, MKGUI_ITEMVIEW_HSCROLL_H_PX)) {
			return 0;
		}
		int32_t total_w = itemview_compact_total_w(win, iv, ca_h);
		if(total_w <= ca_w) {
			return 1;
		}
		int32_t thumb_w = ca_w * ca_w / total_w;
		if(thumb_w < min_thumb) {
			thumb_w = min_thumb;
		}
		int32_t max_scroll = total_w - ca_w;
		int32_t thumb_x = ca_x + (int32_t)((int64_t)iv->scroll_y * (ca_w - thumb_w) / max_scroll);
		if(mx < thumb_x) {
			return 2;
		}

		if(mx >= thumb_x + thumb_w) {
			return 3;
		}
		return 1;
	} else {
		int32_t sb_x = ca_x + ca_w;
		if(mx < sb_x || mx >= sb_x + win->scrollbar_w || my < ca_y || my >= ca_y + ca_h) {
			return 0;
		}
		int32_t total = itemview_total_height(win, iv, ca_w);
		if(total <= ca_h) {
			return 1;
		}
		int32_t thumb_h = ca_h * ca_h / total;
		if(thumb_h < min_thumb) {
			thumb_h = min_thumb;
		}
		int32_t max_scroll = total - ca_h;
		int32_t thumb_y = ca_y + (int32_t)((int64_t)iv->scroll_y * (ca_h - thumb_h) / max_scroll);
		if(my < thumb_y) {
			return 2;
		}

		if(my >= thumb_y + thumb_h) {
			return 3;
		}
		return 1;
	}
}

// [=]===^=[ itemview_thumb_offset ]===============================[=]
static int32_t itemview_thumb_offset(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_itemview_data *iv = find_itemview_data(win, win->widgets[idx].id);
	if(!iv) {
		return 0;
	}

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);

	int32_t min_thumb = sc(win, 20);
	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		int32_t total_w = itemview_compact_total_w(win, iv, ca_h);
		if(total_w <= ca_w) {
			return 0;
		}
		int32_t thumb_w = ca_w * ca_w / total_w;
		if(thumb_w < min_thumb) {
			thumb_w = min_thumb;
		}
		int32_t max_scroll = total_w - ca_w;
		int32_t thumb_x = ca_x + (int32_t)((int64_t)iv->scroll_y * (ca_w - thumb_w) / max_scroll);
		return mx - thumb_x;
	} else {
		int32_t total = itemview_total_height(win, iv, ca_w);
		if(total <= ca_h) {
			return 0;
		}
		int32_t thumb_h = ca_h * ca_h / total;
		if(thumb_h < min_thumb) {
			thumb_h = min_thumb;
		}
		int32_t max_scroll = total - ca_h;
		int32_t thumb_y = ca_y + (int32_t)((int64_t)iv->scroll_y * (ca_h - thumb_h) / max_scroll);
		return my - thumb_y;
	}
}

// [=]===^=[ itemview_page_scroll ]================================[=]
static void itemview_page_scroll(struct mkgui_window *win, uint32_t idx, int32_t direction) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_itemview_data *iv = find_itemview_data(win, win->widgets[idx].id);
	if(!iv) {
		return;
	}

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);

	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		iv->scroll_y += direction * ca_w;
	} else {
		iv->scroll_y += direction * ca_h;
	}
	itemview_clamp_scroll(win, iv, ca_w, ca_h);
	dirty_all(win);
}

// [=]===^=[ itemview_scroll_to_mouse ]============================[=]
static void itemview_scroll_to_mouse(struct mkgui_window *win, uint32_t widget_id, int32_t mouse_x, int32_t mouse_y) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	struct mkgui_itemview_data *iv = find_itemview_data(win, widget_id);
	if(!iv) {
		return;
	}

	int32_t idx = find_widget_idx(win, widget_id);
	if(idx < 0) {
		return;
	}

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);

	int32_t min_thumb = sc(win, 20);
	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		int32_t total_w = itemview_compact_total_w(win, iv, ca_h);
		int32_t max_scroll = total_w - ca_w;
		if(max_scroll <= 0) {
			return;
		}
		int32_t sb_w = ca_w;
		int32_t thumb_w = sb_w * ca_w / total_w;
		if(thumb_w < min_thumb) {
			thumb_w = min_thumb;
		}
		int32_t track = sb_w - thumb_w;
		if(track <= 0) {
			return;
		}
		float frac = (float)(mouse_x - ca_x - win->drag_scrollbar_offset) / (float)track;
		if(frac < 0.0f) {
			frac = 0.0f;
		}

		if(frac > 1.0f) {
			frac = 1.0f;
		}
		iv->scroll_y = (int32_t)(frac * (float)max_scroll);
	} else {
		int32_t total = itemview_total_height(win, iv, ca_w);
		int32_t max_scroll = total - ca_h;
		if(max_scroll <= 0) {
			return;
		}
		int32_t thumb_h = ca_h * ca_h / total;
		if(thumb_h < min_thumb) {
			thumb_h = min_thumb;
		}
		int32_t track = ca_h - thumb_h;
		if(track <= 0) {
			return;
		}
		float frac = (float)(mouse_y - ca_y - win->drag_scrollbar_offset) / (float)track;
		if(frac < 0.0f) {
			frac = 0.0f;
		}

		if(frac > 1.0f) {
			frac = 1.0f;
		}
		iv->scroll_y = (int32_t)(frac * (float)max_scroll);
	}

	itemview_clamp_scroll(win, iv, ca_w, ca_h);
	dirty_all(win);
}

// [=]===^=[ itemview_hit_item ]===================================[=]
static int32_t itemview_hit_item(struct mkgui_window *win, uint32_t idx, struct mkgui_itemview_data *iv, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;

	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);

	if(mx < ca_x || mx >= ca_x + ca_w || my < ca_y || my >= ca_y + ca_h) {
		return -1;
	}

	int32_t cw, ch;
	itemview_cell_size(win, iv, &cw, &ch);

	if(iv->view_mode == MKGUI_VIEW_DETAIL) {
		int32_t row = (my - ca_y + iv->scroll_y) / ch;
		if(row >= 0 && row < (int32_t)iv->item_count) {
			return row;
		}
		return -1;
	}

	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		int32_t row_h = sc(win, MKGUI_ITEMVIEW_COMPACT_ROW_H_PX);
		int32_t rows_per_col = ca_h / row_h;
		if(rows_per_col < 1) {
			rows_per_col = 1;
		}
		int32_t col_w = iv->cell_w > 0 ? iv->cell_w : sc(win, MKGUI_ITEMVIEW_COMPACT_COL_W_PX);
		int32_t c = (mx - ca_x + iv->scroll_y) / col_w;
		int32_t r = (my - ca_y) / row_h;
		int32_t item = c * rows_per_col + r;
		if(item >= 0 && item < (int32_t)iv->item_count) {
			return item;
		}
		return -1;
	}

	int32_t cols = itemview_grid_cols(ca_w, cw);
	int32_t pad_x = (ca_w - cols * cw) / 2;
	int32_t lx = mx - ca_x - pad_x;
	int32_t ly = my - ca_y + iv->scroll_y;
	if(lx < 0) {
		return -1;
	}
	int32_t col = lx / cw;
	int32_t row = ly / ch;
	if(col >= cols) {
		return -1;
	}
	int32_t item = row * cols + col;
	if(item >= 0 && item < (int32_t)iv->item_count) {
		return item;
	}
	return -1;
}

// [=]===^=[ handle_itemview_click ]=============================[=]
// Press: scrollbar thumb drags, trough pages, item hit selects/double-clicks/(slow click) renames.
static uint32_t handle_itemview_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *hw = &win->widgets[idx];
	uint32_t iv_sb_hit = itemview_scrollbar_hit(win, idx, win->mouse_x, win->mouse_y);
	if(iv_sb_hit == 1) {
		win->drag_scrollbar_id = hw->id;
		win->drag_scrollbar_offset = itemview_thumb_offset(win, idx, win->mouse_x, win->mouse_y);
		return 0;
	}

	if(iv_sb_hit == 2 || iv_sb_hit == 3) {
		itemview_page_scroll(win, idx, iv_sb_hit == 2 ? -1 : 1);
		return 0;
	}

	struct mkgui_itemview_data *iv = find_itemview_data(win, hw->id);
	if(!iv) {
		return 0;
	}
	int32_t item = itemview_hit_item(win, idx, iv, win->mouse_x, win->mouse_y);
	if(item < 0) {
		return 0;
	}
	uint32_t now = (uint32_t)(mkgui_now_ns() / 1000000ull);
	uint32_t elapsed = now - win->dblclick_time;
	uint32_t is_dblclick = (win->dblclick_id == hw->id && win->dblclick_row == item && elapsed < 400);
	uint32_t slow_click = (win->dblclick_id == hw->id && win->dblclick_row == item && elapsed >= 400 && elapsed < 1500);
	uint32_t was_selected = (iv->selected == item);
	win->dblclick_id = hw->id;
	win->dblclick_row = item;
	win->dblclick_time = now;
	iv->selected = item;
	if(is_dblclick) {
		ev->type = MKGUI_EVENT_ITEMVIEW_DBLCLICK;
		win->dblclick_id = 0;
	} else if(was_selected && slow_click && (hw->style & MKGUI_ITEMVIEW_EDITABLE)) {
		char label[MKGUI_MAX_TEXT] = {0};
		if(iv->label_cb) {
			iv->label_cb((uint32_t)item, label, MKGUI_MAX_TEXT, iv->userdata);
		}
		celledit_begin(win, hw->id, item, 0, label);
		dirty_widget(win, idx);
		return 1;
	} else {
		ev->type = MKGUI_EVENT_ITEMVIEW_SELECT;
	}
	ev->id = hw->id;
	ev->value = item;
	dirty_widget(win, idx);
	return 1;
}

// [=]===^=[ handle_itemview_key ]=================================[=]
static uint32_t handle_itemview_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_itemview_data *iv = find_itemview_data(win, win->focus_id);
	if(!iv) {
		return 0;
	}
	int32_t fi = find_widget_idx(win, win->focus_id);
	if(fi < 0) {
		return 0;
	}
	uint32_t widget_idx = (uint32_t)fi;
	uint32_t keysym = ks;
	int32_t rx = win->rects[widget_idx].x;
	int32_t ry = win->rects[widget_idx].y;
	int32_t rw = win->rects[widget_idx].w;
	int32_t rh = win->rects[widget_idx].h;

	int32_t ca_x, ca_y, ca_w, ca_h;
	itemview_content_area(win, iv, rx, ry, rw, rh, &ca_x, &ca_y, &ca_w, &ca_h);
	(void)ca_x;
	(void)ca_y;

	int32_t cw, ch;
	itemview_cell_size(win, iv, &cw, &ch);

	int32_t old_sel = iv->selected;

	if(iv->view_mode == MKGUI_VIEW_COMPACT) {
		int32_t row_h = sc(win, MKGUI_ITEMVIEW_COMPACT_ROW_H_PX);
		int32_t rows_per_col = ca_h / row_h;
		if(rows_per_col < 1) {
			rows_per_col = 1;
		}
		switch(keysym) {
		case MKGUI_KEY_UP: {
			if(iv->selected > 0) {
				--iv->selected;
			}
		} break;

		case MKGUI_KEY_DOWN: {
			if(iv->selected < (int32_t)iv->item_count - 1) {
				++iv->selected;
			}
		} break;

		case MKGUI_KEY_LEFT: {
			if(iv->selected >= rows_per_col) {
				iv->selected -= rows_per_col;
			}
		} break;

		case MKGUI_KEY_RIGHT: {
			if(iv->selected + rows_per_col < (int32_t)iv->item_count) {
				iv->selected += rows_per_col;
			}
		} break;

		case MKGUI_KEY_PAGE_UP: {
			int32_t page = ca_h / ch;
			iv->selected -= page;
			if(iv->selected < 0) {
				iv->selected = 0;
			}
		} break;

		case MKGUI_KEY_PAGE_DOWN: {
			int32_t page = ca_h / ch;
			iv->selected += page;
			if(iv->selected >= (int32_t)iv->item_count) {
				iv->selected = (int32_t)iv->item_count - 1;
			}
		} break;

		case MKGUI_KEY_HOME: {
			iv->selected = 0;
		} break;

		case MKGUI_KEY_END: {
			iv->selected = (int32_t)iv->item_count - 1;
		} break;

		default: {
		} break;
		}

	} else if(iv->view_mode == MKGUI_VIEW_DETAIL) {
		switch(keysym) {
		case MKGUI_KEY_UP: {
			if(iv->selected > 0) {
				--iv->selected;
			}
		} break;

		case MKGUI_KEY_DOWN: {
			if(iv->selected < (int32_t)iv->item_count - 1) {
				++iv->selected;
			}
		} break;

		case MKGUI_KEY_PAGE_UP: {
			int32_t page = ca_h / ch;
			iv->selected -= page;
			if(iv->selected < 0) {
				iv->selected = 0;
			}
		} break;

		case MKGUI_KEY_PAGE_DOWN: {
			int32_t page = ca_h / ch;
			iv->selected += page;
			if(iv->selected >= (int32_t)iv->item_count) {
				iv->selected = (int32_t)iv->item_count - 1;
			}
		} break;

		case MKGUI_KEY_HOME: {
			iv->selected = 0;
		} break;

		case MKGUI_KEY_END: {
			iv->selected = (int32_t)iv->item_count - 1;
		} break;

		default: {
		} break;
		}

	} else {
		int32_t cols = itemview_grid_cols(ca_w, cw);
		switch(keysym) {
		case MKGUI_KEY_LEFT: {
			if(iv->selected > 0) {
				--iv->selected;
			}
		} break;

		case MKGUI_KEY_RIGHT: {
			if(iv->selected < (int32_t)iv->item_count - 1) {
				++iv->selected;
			}
		} break;

		case MKGUI_KEY_UP: {
			if(iv->selected >= cols) {
				iv->selected -= cols;
			}
		} break;

		case MKGUI_KEY_DOWN: {
			if(iv->selected + cols < (int32_t)iv->item_count) {
				iv->selected += cols;
			}
		} break;

		case MKGUI_KEY_PAGE_UP: {
			int32_t page_rows = ca_h / ch;
			if(page_rows < 1) {
				page_rows = 1;
			}
			iv->selected -= page_rows * cols;
			if(iv->selected < 0) {
				iv->selected = 0;
			}
		} break;

		case MKGUI_KEY_PAGE_DOWN: {
			int32_t page_rows = ca_h / ch;
			if(page_rows < 1) {
				page_rows = 1;
			}
			iv->selected += page_rows * cols;
			if(iv->selected >= (int32_t)iv->item_count) {
				iv->selected = (int32_t)iv->item_count - 1;
			}
		} break;

		case MKGUI_KEY_HOME: {
			iv->selected = 0;
		} break;

		case MKGUI_KEY_END: {
			iv->selected = (int32_t)iv->item_count - 1;
		} break;

		default: {
		} break;
		}
	}

	if(iv->selected != old_sel) {
		if(iv->view_mode == MKGUI_VIEW_COMPACT) {
			int32_t row_h = sc(win, MKGUI_ITEMVIEW_COMPACT_ROW_H_PX);
			int32_t rows_per_col = ca_h / row_h;
			if(rows_per_col < 1) {
				rows_per_col = 1;
			}
			int32_t col_w = iv->cell_w > 0 ? iv->cell_w : sc(win, MKGUI_ITEMVIEW_COMPACT_COL_W_PX);
			int32_t item_col = iv->selected / rows_per_col;
			int32_t item_x = item_col * col_w;
			if(item_x < iv->scroll_y) {
				iv->scroll_y = item_x;
			}

			if(item_x + col_w > iv->scroll_y + ca_w) {
				iv->scroll_y = item_x + col_w - ca_w;
			}
		} else {
			int32_t item_y;
			if(iv->view_mode == MKGUI_VIEW_DETAIL) {
				item_y = iv->selected * ch;
			} else {
				int32_t cols = itemview_grid_cols(ca_w, cw);
				int32_t row = iv->selected / cols;
				item_y = row * ch;
			}

			if(item_y < iv->scroll_y) {
				iv->scroll_y = item_y;
			}

			if(item_y + ch > iv->scroll_y + ca_h) {
				iv->scroll_y = item_y + ch - ca_h;
			}
		}

		itemview_clamp_scroll(win, iv, ca_w, ca_h);
		dirty_all(win);
		ev->type = MKGUI_EVENT_ITEMVIEW_SELECT;
		ev->id = win->widgets[widget_idx].id;
		ev->value = iv->selected;
		return 1;
	}

	return 0;
}

// [=]===^=[ mkgui_itemview_setup ]================================[=]
MKGUI_API void mkgui_itemview_setup(struct mkgui_window *win, uint32_t id, uint32_t item_count, uint32_t view_mode, mkgui_itemview_label_cb label_cb, mkgui_itemview_icon_cb icon_cb, void *userdata) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv) {
		MKGUI_AUX_GROW(&win->arenas.itemviews, win->itemview_count, win->itemview_cap, struct mkgui_itemview_data);
		if(win->itemview_count >= win->itemview_cap) {
			return;
		}
		iv = &win->itemviews[win->itemview_count++];
		memset(iv, 0, sizeof(*iv));
		iv->widget_id = id;
	}

	if(!iv) {
		return;
	}
	iv->item_count = item_count;
	iv->view_mode = view_mode;
	iv->label_cb = label_cb;
	iv->icon_cb = icon_cb;
	iv->userdata = userdata;
	iv->selected = -1;
	iv->scroll_y = 0;
	iv->cell_w = 0;
	iv->cell_h = 0;
	iv->thumbnail_cb = NULL;
	iv->thumb_buf = NULL;
	iv->thumb_size = 0;
	dirty_all(win);
}

// [=]===^=[ mkgui_itemview_set_thumbnail ]========================[=]
MKGUI_API void mkgui_itemview_set_thumbnail(struct mkgui_window *win, uint32_t id, mkgui_thumbnail_cb cb, int32_t thumb_size) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv) {
		return;
	}
	iv->thumbnail_cb = cb;
	iv->thumb_size = thumb_size > 0 ? thumb_size : sc(win, MKGUI_ITEMVIEW_THUMB_SIZE_PX);
	if(iv->thumb_buf) {
		free(iv->thumb_buf);
	}
	iv->thumb_buf = (uint32_t *)calloc((uint32_t)(iv->thumb_size * iv->thumb_size), sizeof(uint32_t));
	dirty_all(win);
}

// [=]===^=[ mkgui_itemview_set_view ]=============================[=]
MKGUI_API void mkgui_itemview_set_view(struct mkgui_window *win, uint32_t id, uint32_t view_mode) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv) {
		return;
	}
	iv->view_mode = view_mode;
	iv->scroll_y = 0;
	dirty_all(win);
}

// [=]===^=[ mkgui_itemview_set_items ]============================[=]
MKGUI_API void mkgui_itemview_set_items(struct mkgui_window *win, uint32_t id, uint32_t count) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv) {
		return;
	}
	iv->item_count = count;
	if(iv->selected >= (int32_t)count) {
		iv->selected = (int32_t)count - 1;
	}
	dirty_all(win);
}

// [=]===^=[ mkgui_itemview_set_cell_size ]========================[=]
MKGUI_API void mkgui_itemview_set_cell_size(struct mkgui_window *win, uint32_t id, int32_t w, int32_t h) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv) {
		return;
	}
	iv->cell_w = sc(win, w);
	iv->cell_h = sc(win, h);
	dirty_all(win);
}

// [=]===^=[ mkgui_itemview_get_selected ]=========================[=]
MKGUI_API int32_t mkgui_itemview_get_selected(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, -1);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	return iv ? iv->selected : -1;
}

// [=]===^=[ mkgui_itemview_get_view ]=============================[=]
MKGUI_API uint32_t mkgui_itemview_get_view(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	return iv ? iv->view_mode : MKGUI_VIEW_ICON;
}

// [=]===^=[ mkgui_itemview_set_selected ]============================[=]
MKGUI_API void mkgui_itemview_set_selected(struct mkgui_window *win, uint32_t id, int32_t item) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv) {
		return;
	}
	iv->selected = item;
	dirty_all(win);
}

// [=]===^=[ mkgui_itemview_clear_selection ]=========================[=]
MKGUI_API void mkgui_itemview_clear_selection(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv) {
		return;
	}
	iv->selected = -1;
	dirty_all(win);
}

// [=]===^=[ mkgui_itemview_scroll_to ]===============================[=]
MKGUI_API void mkgui_itemview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t item) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_itemview_data *iv = find_itemview_data(win, id);
	if(!iv || item < 0 || (uint32_t)item >= iv->item_count) {
		return;
	}
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		return;
	}
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t cx, cy, cw, ch;
	itemview_content_area(win, iv, rx, ry, rw, rh, &cx, &cy, &cw, &ch);
	int32_t cell_w, cell_h;
	itemview_cell_size(win, iv, &cell_w, &cell_h);
	if(iv->view_mode == MKGUI_VIEW_COMPACT || iv->view_mode == MKGUI_VIEW_DETAIL) {
		int32_t row_y = item * cell_h;
		if(row_y < iv->scroll_y) {
			iv->scroll_y = row_y;
		}

		if(row_y + cell_h > iv->scroll_y + ch) {
			iv->scroll_y = row_y + cell_h - ch;
		}

	} else {
		int32_t cols = cw / cell_w;
		if(cols < 1) {
			cols = 1;
		}
		int32_t row = item / cols;
		int32_t row_y = row * cell_h;
		if(row_y < iv->scroll_y) {
			iv->scroll_y = row_y;
		}

		if(row_y + cell_h > iv->scroll_y + ch) {
			iv->scroll_y = row_y + cell_h - ch;
		}
	}

	if(iv->scroll_y < 0) {
		iv->scroll_y = 0;
	}
	dirty_all(win);
}
