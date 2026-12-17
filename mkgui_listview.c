// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ selection_items ]===================================================================[=]
static inline int32_t *selection_items(struct mkgui_selection *selection) {
	return selection->expanded ? selection->expanded : selection->items;

}

// [=]===^=[ selection_reserve ]=================================================================[=]
static uint32_t selection_reserve(struct mkgui_selection *selection, uint32_t count) {
	if(count > MKGUI_INLINE_SELECTION && !selection->expanded) {
		selection->expanded = malloc(MKGUI_MAX_MULTI_SEL * sizeof(*selection->expanded));

		if(!selection->expanded) {
			return 0;

		}

		memcpy(selection->expanded, selection->items, sizeof(selection->items));

	}

	return 1;

}

// [=]===^=[ selection_lower_bound ]===========================================================[=]
static uint32_t selection_lower_bound(int32_t *items, uint32_t count, int32_t value) {
	uint32_t lo = 0;
	uint32_t hi = count;

	while(lo < hi) {
		uint32_t mid = (lo + hi) / 2;

		if(items[mid] < value) {
			lo = mid + 1;

		} else {
			hi = mid;

		}
	}

	return lo;

}

// [=]===^=[ selection_contains ]==============================================================[=]
static uint32_t selection_contains(int32_t *items, uint32_t count, int32_t value) {
	uint32_t pos = selection_lower_bound(items, count, value);
	return pos < count && items[pos] == value;

}

// [=]===^=[ selection_toggle ]================================================================[=]
static uint32_t selection_toggle(struct mkgui_selection *storage, uint32_t *count, int32_t value) {
	int32_t *items = selection_items(storage);
	uint32_t pos = selection_lower_bound(items, *count, value);

	if(pos < *count && items[pos] == value) {
		--*count;
		memmove(items + pos, items + pos + 1, (*count - pos) * sizeof(*items));

	} else if(*count < MKGUI_MAX_MULTI_SEL) {
		if(!selection_reserve(storage, *count + 1)) {
			return 0;

		}

		items = selection_items(storage);
		memmove(items + pos + 1, items + pos, (*count - pos) * sizeof(*items));
		items[pos] = value;
		++*count;

	}

	return 1;

}

// [=]===^=[ table_body_height ]==============================================================[=]
static int32_t table_body_height(struct mkgui_window *win, struct mkgui_rect rect, int32_t header, int32_t columns) {
	int32_t height = rect.h - header - 2;

	if(columns > rect.w - 2 - win->scrollbar_w) {
		height -= win->scrollbar_w;

	}

	return height > 0 ? height : 0;

}

// [=]===^=[ column_at ]======================================================================[=]
static int32_t column_at(int32_t x, int32_t mouse, struct mkgui_column *columns, uint32_t *order, uint32_t count) {
	for(uint32_t d = 0; d < count; ++d) {
		int32_t width = columns[order[d]].width;

		if(mouse >= x && mouse < x + width) {
			return (int32_t)d;

		}

		x += width;

	}

	return -1;

}

// [=]===^=[ column_divider_at ]==============================================================[=]
static int32_t column_divider_at(int32_t x, int32_t mouse, int32_t radius, struct mkgui_column *columns, uint32_t *order, uint32_t count) {
	for(uint32_t d = 0; d < count; ++d) {
		x += columns[order[d]].width;

		if(mouse >= x - radius && mouse <= x + radius) {
			return (int32_t)d;

		}
	}

	return -1;

}

// [=]===^=[ listview_header_hit ]===============================[=]
static int32_t listview_header_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return -1;
	}

	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	if(my < ry || my >= ry + hh) {
		return -1;
	}

	return column_at(rx + 1 - lv->scroll_x, mx, lv->columns, lv->col_order, lv->col_count);

}

// [=]===^=[ listview_divider_hit ]================================[=]
static int32_t listview_divider_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return -1;
	}

	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	if(my < ry || my >= ry + hh) {
		return -1;
	}

	return column_divider_at(rx + 1 - lv->scroll_x, mx, sc(win, 3), lv->columns, lv->col_order, lv->col_count);

}

// [=]===^=[ column_insert_pos ]===============================================================[=]
static int32_t column_insert_pos(int32_t x, int32_t mouse, struct mkgui_column *columns, uint32_t *order, uint32_t count) {
	for(uint32_t i = 0; i < count; ++i) {
		int32_t width = columns[order[i]].width;

		if(mouse < x + width / 2) {
			return (int32_t)i;

		}

		x += width;

	}

	return (int32_t)count;

}

// [=]===^=[ column_move ]=====================================================================[=]
static void column_move(uint32_t *order, int32_t src, int32_t dst) {
	uint32_t grabbed = order[src];

	if(dst > src) {
		memmove(order + src, order + src + 1, (uint32_t)(dst - src - 1) * sizeof(*order));
		order[dst - 1] = grabbed;

	} else {
		memmove(order + dst + 1, order + dst, (uint32_t)(src - dst) * sizeof(*order));
		order[dst] = grabbed;

	}
}

// [=]===^=[ columns_width ]===================================================================[=]
static int32_t columns_width(struct mkgui_column *columns, uint32_t *order, uint32_t count) {
	int32_t total = 0;

	for(uint32_t i = 0; i < count; ++i) {
		total += columns[order[i]].width;

	}

	return total;

}

// [=]===^=[ format_size ]========================================[=]
static void format_size(int64_t bytes, char *buf, uint32_t buf_size) {
	if(bytes < 1024) {
		snprintf(buf, buf_size, "%d B", (int32_t)bytes);
	} else if(bytes < 1024 * 1024) {
		snprintf(buf, buf_size, "%.1f KB", (double)bytes / 1024.0);
	} else if(bytes < 1024 * 1024 * 1024) {
		snprintf(buf, buf_size, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
	} else {
		snprintf(buf, buf_size, "%.2f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
	}
}

// [=]===^=[ format_date ]========================================[=]
// Format a unix timestamp as "YYYY-MM-DD HH:MM"; invalid renders as "-".
static void format_date(char *timestamp_str, char *buf, uint32_t buf_size) {
	time_t ts = (time_t)strtoll(timestamp_str, NULL, 10);
	if(ts <= 0) {
		snprintf(buf, buf_size, "-");
		return;
	}
	struct tm *tm = localtime(&ts);
	if(!tm) {
		snprintf(buf, buf_size, "-");
		return;
	}
	strftime(buf, buf_size, "%Y-%m-%d %H:%M", tm);
}

// [=]===^=[ cell_text_x ]=======================================================================[=]
static int32_t cell_text_x(struct mkgui_window *win, char *text, int32_t x, int32_t width, uint32_t align) {
	int32_t padding = sc(win, 4);

	if(align == MKGUI_CELL_ALIGN_RIGHT) {
		return x + width - padding - text_width(win, text);

	}

	if(align == MKGUI_CELL_ALIGN_CENTER) {
		return x + (width - text_width(win, text)) / 2;

	}

	return x + padding;

}

// [=]===^=[ listview_cell_text ]================================================================[=]
static char *listview_cell_text(struct mkgui_listview_data *lv, uint32_t row, uint32_t col, char *buffer, uint32_t size) {
	if(lv->text_cb) {
		char *text = (char *)lv->text_cb(row, col, lv->text_userdata);

		return text ? text : "";

	}

	buffer[0] = '\0';

	if(lv->row_cb) {
		lv->row_cb(row, col, buffer, size, lv->userdata);

	}

	return buffer;

}

// [=]===^=[ selection_compare ]================================================================[=]
static int selection_compare(const void *first, const void *second) {
	int32_t a = *(const int32_t *)first;
	int32_t b = *(const int32_t *)second;

	return (a > b) - (a < b);

}

// [=]===^=[ selection_prepare ]================================================================[=]
static uint32_t selection_prepare(int32_t *output, int32_t *input, uint32_t count, uint32_t minimum, uint32_t limit, int32_t focused, uint32_t *unique_count) {
	if(count > MKGUI_MAX_MULTI_SEL || (count && !input) || focused < -1) {
		return 0;

	}

	if(count) {
		memcpy(output, input, (size_t)count * sizeof(*output));
		qsort(output, count, sizeof(*output), selection_compare);

	}

	uint32_t unique = 0;
	uint32_t found_focus = focused == -1;

	for(uint32_t i = 0; i < count; ++i) {
		if(output[i] < 0 || (uint32_t)output[i] < minimum || (uint32_t)output[i] >= limit) {
			return 0;

		}

		found_focus |= output[i] == focused;

		if(!unique || output[i] != output[unique - 1]) {
			output[unique++] = output[i];

		}
	}

	*unique_count = unique;
	return found_focus;

}

// [=]===^=[ treelist_visible_row_of ]============================[=]
static int32_t treelist_visible_row_of(struct mkgui_treelist_data *tl, int32_t handle) {
	if(handle < 1 || (uint32_t)handle > tl->node_count) {
		return -1;

	}

	uint32_t node = (uint32_t)handle - 1;
	uint32_t row = tl->nodes[node].visible_row;
	return row < tl->visible_count && tl->visible[row] == node ? (int32_t)row : -1;

}

// [=]===^=[ dirty_multi_selection ]==========================================================[=]
static void dirty_multi_selection(struct mkgui_window *win, uint32_t idx, int32_t *selection, uint32_t count) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
	struct mkgui_treelist_data *tl = NULL;
	int32_t *old;
	uint32_t old_count;
	int32_t header, scroll;

	if(win->widgets[idx].type == MKGUI_TREELIST) {
		tl = find_treelist_data_at(win, idx);

		if(tl->dirty_visible || tl->dirty_sort) {
			dirty_widget(win, idx);
			return;

		}

		old = selection_items(&tl->multi_sel);
		old_count = tl->multi_sel_count;
		header = tl->header_height;
		scroll = tl->scroll_y;

	} else {
		struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
		old = selection_items(&lv->multi_sel);
		old_count = lv->multi_sel_count;
		header = lv->header_height;
		scroll = lv->scroll_y;

	}

	header = header > 0 ? header : win->row_height;
	uint32_t i = 0;
	uint32_t j = 0;

	while(i < old_count || j < count) {
		int32_t value;

		if(j == count || (i < old_count && old[i] < selection[j])) {
			value = old[i++];

		} else if(i == old_count || selection[j] < old[i]) {
			value = selection[j++];

		} else {
			++i;
			++j;
			continue;

		}

		int32_t row = tl ? treelist_visible_row_of(tl, value) : value;
		dirty_selection(win, idx, row, row, header, win->row_height, scroll, scroll);

	}
}

// [=]===^=[ selection_click ]================================================================[=]
static uint32_t selection_click(struct mkgui_window *win, uint32_t idx, int32_t anchor, int32_t row, struct mkgui_selection *storage, uint32_t *count, uint32_t *visible, int32_t header, int32_t scroll) {
	int32_t value = visible ? (int32_t)visible[row] + 1 : row;

	if(win->press_mod & MKGUI_MOD_CONTROL) {
		if(!selection_toggle(storage, count, value)) {
			return 0;

		}

		dirty_selection(win, idx, row, row, header > 0 ? header : win->row_height, win->row_height, scroll, scroll);

	} else if((win->press_mod & MKGUI_MOD_SHIFT) && anchor >= 0) {
		int32_t selection[MKGUI_MAX_MULTI_SEL];
		int32_t first = anchor < row ? anchor : row;
		int32_t last = anchor < row ? row : anchor;
		uint32_t length = (uint32_t)(last - first) + 1;
		length = length < MKGUI_MAX_MULTI_SEL ? length : MKGUI_MAX_MULTI_SEL;

		if(!selection_reserve(storage, length)) {
			return 0;

		}

		for(uint32_t i = 0; i < length; ++i) {
			uint32_t r = (uint32_t)first + i;
			selection[i] = visible ? (int32_t)visible[r] + 1 : (int32_t)r;

		}

		if(visible) {
			qsort(selection, length, sizeof(*selection), selection_compare);

		}

		dirty_multi_selection(win, idx, selection, length);
		memcpy(selection_items(storage), selection, length * sizeof(*selection));
		*count = length;

	} else {
		dirty_multi_selection(win, idx, &value, 1);
		selection_items(storage)[0] = value;
		*count = 1;

	}

	return 1;

}

// [=]===^=[ render_cell ]========================================[=]
// Shared by listview and treelist; caller owns column geometry (cx/col_w).
static void render_cell(struct mkgui_window *win, uint32_t cell_type, char *cell_buf, int32_t cx, int32_t ty, int32_t col_w, int32_t clip_left, int32_t clip_right, int32_t clip_top, int32_t clip_bottom, uint32_t align, uint32_t tc, int32_t row_y) {
	if(col_w <= 0) {
		return;

	}

	if(clip_left < cx) {
		clip_left = cx;

	}

	int32_t cell_pad = sc(win, 4);
	switch(cell_type) {
		case MKGUI_CELL_PROGRESS: {
			int32_t val = 0;
			int32_t max = 100;
			char *slash = strchr(cell_buf, '/');
			if(slash) {
				val = (int32_t)strtol(cell_buf, NULL, 10);
				max = (int32_t)strtol(slash + 1, NULL, 10);
			} else {
				val = (int32_t)strtol(cell_buf, NULL, 10);
			}

			if(max <= 0) {
				max = 100;
			}

			if(val < 0) {
				val = 0;
			}

			if(val > max) {
				val = max;
			}
			int32_t bar_pad = sc(win, 3);
			int32_t bar_x = cx + cell_pad;
			int32_t bar_w = col_w - cell_pad * 2;
			int32_t bar_h = win->row_height - bar_pad * 2;
			int32_t bar_y = row_y + bar_pad;
			if(bar_w > 0 && bar_h > 0) {
				int32_t dx = bar_x < clip_left ? clip_left : bar_x;
				int32_t dr = bar_x + bar_w > clip_right ? clip_right : bar_x + bar_w;
				int32_t dt = bar_y < clip_top ? clip_top : bar_y;
				int32_t db = bar_y + bar_h > clip_bottom ? clip_bottom : bar_y + bar_h;
				int32_t edge = bar_x + (int32_t)((int64_t)bar_w * val / max);

				if(dx < dr && dt < db) {
					fill_rect(win, dx, dt, dr - dx, db - dt, win->theme.input_bg);

					if(dx < edge) {
						fill_rect(win, dx, dt, (edge < dr ? edge : dr) - dx, db - dt, win->theme.accent);

					}
				}

				char pct[16];
				snprintf(pct, sizeof(pct), "%d%%", (int32_t)((int64_t)val * 100 / max));
				push_progress_text(win, pct, bar_x, ty, bar_w, edge, clip_left, clip_top, clip_right, clip_bottom, tc);

			}
		} break;

		case MKGUI_CELL_ICON_TEXT: {
			char *tab = strchr(cell_buf, '\t');
			if(tab) {
				char icon_name[64];
				uint32_t len = (uint32_t)(tab - cell_buf);
				if(len >= sizeof(icon_name)) {
					len = sizeof(icon_name) - 1;
				}
				memcpy(icon_name, cell_buf, len);
				icon_name[len] = '\0';
				int32_t ii = icon_resolve(win, icon_name);
				int32_t text_x = cx + cell_pad;

				if(ii >= 0) {
					int32_t icon_x = cx + cell_pad;

					if(align == MKGUI_CELL_ALIGN_RIGHT) {
						icon_x = cx + col_w - cell_pad - icons[ii].w - cell_pad - text_width(win, tab + 1);

					} else if(align == MKGUI_CELL_ALIGN_CENTER) {
						icon_x = cx + (col_w - icons[ii].w - cell_pad - text_width(win, tab + 1)) / 2;

					}

					int32_t icon_y = row_y + (win->row_height - icons[ii].h) / 2;

					draw_widget_icon(win, &icons[ii], icon_x, icon_y, clip_left, clip_top, clip_right, clip_bottom);
					text_x = icon_x + icons[ii].w + cell_pad;
					push_text_clip(text_x, ty, tab + 1, tc, clip_left, clip_top, clip_right, clip_bottom);

				} else {
					push_text_clip(cell_text_x(win, tab + 1, cx, col_w, align), ty, tab + 1, tc, clip_left, clip_top, clip_right, clip_bottom);

				}
			} else {
				push_text_clip(cell_text_x(win, cell_buf, cx, col_w, align), ty, cell_buf, tc, clip_left, clip_top, clip_right, clip_bottom);

			}
		} break;

		case MKGUI_CELL_SIZE: {
			char fmt[32];
			int64_t bytes = strtoll(cell_buf, NULL, 10);
			format_size(bytes, fmt, sizeof(fmt));
			int32_t tx = cell_text_x(win, fmt, cx, col_w, align ? align : MKGUI_CELL_ALIGN_RIGHT);
			push_text_clip(tx, ty, fmt, tc, clip_left, clip_top, clip_right, clip_bottom);
		} break;

		case MKGUI_CELL_DATE: {
			char fmt[32];
			format_date(cell_buf, fmt, sizeof(fmt));
			push_text_clip(cell_text_x(win, fmt, cx, col_w, align), ty, fmt, tc, clip_left, clip_top, clip_right, clip_bottom);
		} break;

		case MKGUI_CELL_CHECKBOX: {
			uint32_t checked = (cell_buf[0] == '1');
			int32_t box_size = sc(win, 14);
			int32_t bx = cx + (col_w - box_size) / 2;
			int32_t by = row_y + (win->row_height - box_size) / 2;
			if(bx + box_size > clip_left && bx < clip_right && by + box_size > clip_top && by < clip_bottom) {
				uint32_t bg = checked ? win->theme.selection : win->theme.input_bg;
				draw_patch(win, MKGUI_STYLE_SUNKEN, bx, by, box_size, box_size, bg, win->theme.widget_border);
				if(checked) {
					int32_t ccx = bx + box_size / 2;
					int32_t ccy = by + box_size / 2;
					int32_t ck1 = sc(win, 3);
					int32_t ck2 = sc(win, 2);
					draw_line(win, ccx - ck1, ccy - 1, ccx - 1, ccy + ck2, win->theme.sel_text, 2);
					draw_line(win, ccx - 1, ccy + ck2, ccx + cell_pad, ccy - ck1, win->theme.sel_text, 2);
				}
			}
		} break;

		default: {
			push_text_clip(cell_text_x(win, cell_buf, cx, col_w, align), ty, cell_buf, tc, clip_left, clip_top, clip_right, clip_bottom);
		} break;
	}
}

// [=]===^=[ cell_width ]======================================================================[=]
static int32_t cell_width(struct mkgui_window *win, uint32_t cell_type, char *buf, int32_t cell_pad) {
	int32_t cell_w;

	switch(cell_type) {
		case MKGUI_CELL_ICON_TEXT: {
			char *tab = strchr(buf, '\t');
			cell_w = text_width(win, tab ? tab + 1 : buf) + win->icon_size + cell_pad;

		} break;

		case MKGUI_CELL_SIZE: {
			char fmt[32];
			format_size(strtoll(buf, NULL, 10), fmt, sizeof(fmt));
			cell_w = text_width(win, fmt);

		} break;

		case MKGUI_CELL_DATE: {
			char fmt[32];
			format_date(buf, fmt, sizeof(fmt));
			cell_w = text_width(win, fmt);

		} break;

		case MKGUI_CELL_CHECKBOX: {
			cell_w = sc(win, 14);

		} break;

		case MKGUI_CELL_PROGRESS: {
			cell_w = 0;

		} break;

		default: {
			cell_w = text_width(win, buf);

		} break;
	}

	return cell_w;

}

// [=]===^=[ listview_autosize_col ]===============================[=]
static void listview_autosize_col(struct mkgui_window *win, struct mkgui_listview_data *lv, uint32_t col) {
	if(col >= lv->col_count) {
		return;
	}

	int32_t max_w = text_width(win, lv->columns[col].label);
	int32_t cell_pad = sc(win, 4);

	char buffer[MKGUI_MAX_TEXT];
	for(uint32_t row = 0; row < lv->row_count; ++row) {
		char *buf = listview_cell_text(lv, row, col, buffer, sizeof(buffer));

		int32_t cell_w = cell_width(win, lv->columns[col].cell_type, buf, cell_pad);

		if(cell_w > max_w) {
			max_w = cell_w;
		}
	}

	lv->columns[col].width = max_w + sc(win, 12);
	lv->logical_widths[col] = (double)lv->columns[col].width / win->scale;
	dirty_widget_id(win, lv->widget_id);
}

// [=]===^=[ listview_total_col_w ]===============================[=]
static int32_t listview_total_col_w(struct mkgui_listview_data *lv) {
	return columns_width(lv->columns, lv->col_order, lv->col_count);

}

// [=]===^=[ listview_dirty_scroll ]==========================================================[=]
static void listview_dirty_scroll(struct mkgui_window *win, uint32_t idx, int32_t origin, int32_t selection) {
	uint32_t id = win->widgets[idx].id;

	if(win->list_scroll_id == id) {
		return;

	}

	uint32_t clean = !win->dirty && !win->layout_dirty;
	dirty_widget(win, idx);

	if(!clean || win->render_cb || win->canvas_window || win->cell_edit.active || win->banner.active || (win->tooltip_shown && *mkgui_get_tooltip(win, win->tooltip_id)) || find_listv_data_at(win, idx)->drag_active) {
		return;

	}

	for(uint32_t i = 0; i < MKGUI_MAX_TOASTS; ++i) {
		if(win->toasts[i].active) {
			return;

		}
	}

	struct mkgui_rect rect = win->rects[idx];
	uint32_t visible = 0;

	for(uint32_t i = 0; i < win->visible_count; ++i) {
		struct mkgui_visible_widget *entry = &win->visible[i];
		struct mkgui_rect other = win->rects[entry->idx];

		if(entry->idx == idx) {
			visible = rect.x >= entry->clip[0] && rect.y >= entry->clip[1] && rect.x + rect.w <= entry->clip[2] && rect.y + rect.h <= entry->clip[3];

		} else if(other.x < rect.x + rect.w && other.y < rect.y + rect.h && other.x + other.w > rect.x && other.y + other.h > rect.y) {
			uint32_t parent = win->layout_parent[idx];

			while(parent < win->widget_count && parent != entry->idx) {
				parent = win->layout_parent[parent];

			}

			if(visible || parent != entry->idx) {
				return;

			}
		}
	}

	if(visible) {
		win->list_scroll_id = id;
		win->list_scroll_origin = origin;
		win->list_scroll_selection = selection;

	}
}

// [=]===^=[ listview_clamp_scroll_y ]=============================[=]
static void listview_clamp_scroll_y(struct mkgui_window *win, struct mkgui_listview_data *lv, int32_t content_h) {
	int32_t total = (int32_t)lv->row_count * win->row_height;
	int32_t max_scroll = total - content_h;
	lv->scroll_y = clamp_scroll(lv->scroll_y, max_scroll);
}

// [=]===^=[ listview_clamp_scroll_x ]=============================[=]
static void listview_clamp_scroll_x(struct mkgui_listview_data *lv, int32_t content_w) {
	int32_t total = listview_total_col_w(lv);
	int32_t max_scroll = total - content_w;
	lv->scroll_x = clamp_scroll(lv->scroll_x, max_scroll);
}

// [=]===^=[ draw_table_header ]===============================================================[=]
static void draw_table_header(struct mkgui_window *win, uint32_t idx, int32_t height, int32_t scroll, struct mkgui_column *columns, uint32_t *order, uint32_t count, int32_t sort_col, int32_t sort_dir) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];
	int32_t left = rect.x + 1;
	int32_t width = rect.w - 2 - win->scrollbar_w;
	int32_t right = left + width;
	int32_t x = left - scroll;
	int32_t y = rect.y + (height - win->font_height) / 2;
	int32_t pad = sc(win, 4);
	int32_t icon_w = sc(win, 12);
	int32_t half_w = sc(win, 7) / 2;
	int32_t half_h = sc(win, 4) / 2;
	uint32_t bg = disabled_blend(win->theme.header_bg, win->theme.bg, w->flags & MKGUI_DISABLED);
	fill_rect(win, left, rect.y + 1, width, height, bg);

	for(uint32_t i = 0; i < count; ++i) {
		uint32_t col = order[i];
		int32_t end = x + columns[col].width;
		int32_t x1 = x < left ? left : x;
		int32_t x2 = end > right ? right : end;

		if(x1 < x2) {
			push_text_clip(x + pad, y, columns[col].label, win->theme.text, x1, rect.y, x2, rect.y + height);

			if(sort_col == (int32_t)col) {
				int32_t cx = end - icon_w + half_w;
				int32_t cy = rect.y + height / 2;

				if(cx - half_w >= left && cx + half_w <= right) {
					if(sort_dir > 0) {
						draw_triangle(win, cx, cy - half_h, cx - half_w, cy + half_h, cx + half_w, cy + half_h, win->theme.text);

					} else {
						draw_triangle(win, cx - half_w, cy - half_h, cx + half_w, cy - half_h, cx, cy + half_h, win->theme.text);

					}
				}
			}
		}

		x = end;

		if(x > left && x < right) {
			draw_line_v(win, x, rect.y + 1, height, win->theme.widget_border);

		}
	}

	draw_line_h(win, left, rect.y + height, width, win->theme.widget_border);

	if(win->drag_col_id == w->id && win->drag_col_src >= 0) {
		int32_t insert = column_insert_pos(left - scroll, win->mouse_x, columns, order, count);
		int32_t marker = left - scroll + columns_width(columns, order, (uint32_t)insert);

		if(marker >= left && marker <= right) {
			fill_rect(win, marker - 1, rect.y + 1, sc(win, 3), height, win->theme.highlight);

		}
	}
}

// [=]===^=[ render_listview_rows ]===========================================================[=]
static void render_listview_rows(struct mkgui_window *win, uint32_t idx, struct mkgui_listview_data *lv, int32_t content_y, int32_t content_h, int32_t content_w) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];
	int32_t clip_left = rect.x + 1;
	int32_t clip_right = clip_left + content_w;
	int32_t sx = lv->scroll_x;
	int32_t visible_rows = content_h / win->row_height;
	int32_t first_row = lv->scroll_y / win->row_height;

	int32_t clip_top = content_y;
	int32_t clip_bottom = content_y + content_h;

	char cell_buf[MKGUI_MAX_TEXT];

	for(uint32_t r = 0; r <= (uint32_t)(visible_rows + 1) && (first_row + (int32_t)r) < (int32_t)lv->row_count; ++r) {
		int32_t row_idx = first_row + (int32_t)r;
		int32_t row_y = content_y + (int32_t)r * win->row_height - (lv->scroll_y % win->row_height);

		if(row_y >= clip_bottom || row_y + win->row_height <= clip_top || row_y >= render_clip_y2 || row_y + win->row_height <= render_clip_y1) {
			continue;
		}

		int32_t draw_y = row_y < clip_top ? clip_top : row_y;
		int32_t draw_end = row_y + win->row_height;
		if(draw_end > clip_bottom) {
			draw_end = clip_bottom;
		}
		int32_t draw_h = draw_end - draw_y;

		uint32_t is_selected;
		if(w->style & MKGUI_LISTVIEW_MULTI_SELECT) {
			is_selected = selection_contains(selection_items(&lv->multi_sel), lv->multi_sel_count, row_idx);
		} else {
			is_selected = ((uint32_t)row_idx == (uint32_t)lv->selected_row);
		}
		struct mkgui_cell_style row_style = { 0 };

		if(lv->style_cb) {
			lv->style_cb((uint32_t)row_idx, MKGUI_CELL_ROW, &row_style, lv->style_userdata);

		}

		uint32_t row_bg = row_style.background ? row_style.background : ((row_idx & 1) ? win->theme.listview_alt : win->theme.input_bg);
		if(is_selected) {
			row_bg = win->theme.selection;
		}
		fill_rect(win, rect.x + 1, draw_y, content_w, draw_h, row_bg);

		int32_t ty = row_y + (win->row_height - win->font_height) / 2;
		int32_t cx = rect.x + 1 - sx;
		for(uint32_t d = 0; d < lv->col_count; ++d) {
			uint32_t c = lv->col_order[d];
			int32_t col_w = lv->columns[c].width;
			if(cx + col_w <= clip_left) {
				cx += col_w;
				continue;
			}

			if(cx >= clip_right) {
				break;
			}
			char *text = listview_cell_text(lv, (uint32_t)row_idx, c, cell_buf, sizeof(cell_buf));
			struct mkgui_cell_style style = row_style;

			if(lv->style_cb) {
				lv->style_cb((uint32_t)row_idx, c, &style, lv->style_userdata);

			}

			uint32_t color = style.text_color ? style.text_color : (row_style.text_color ? row_style.text_color : win->theme.text);
			uint32_t tc = is_selected ? win->theme.sel_text : ((w->flags & MKGUI_DISABLED) ? win->theme.text_disabled : color);
			int32_t cell_cl = cx;
			int32_t cell_cr = cx + col_w;
			if(cell_cl < clip_left) {
				cell_cl = clip_left;
			}

			if(cell_cr > clip_right) {
				cell_cr = clip_right;
			}

			if(!is_selected && style.background && style.background != row_bg) {
				fill_rect(win, cell_cl, draw_y, cell_cr - cell_cl, draw_h, style.background);

			}

			if(!(win->cell_edit.active && win->cell_edit.widget_id == w->id && win->cell_edit.row == row_idx && win->cell_edit.col == (int32_t)c)) {
				render_cell(win, lv->columns[c].cell_type, text, cx, ty, col_w, cell_cl, cell_cr, clip_top, clip_bottom, lv->col_align[c], tc, row_y);

			}
			cx += col_w;
		}
	}
}

// [=]===^=[ render_listview ]===================================[=]
static void render_listview(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return;
	}

	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	draw_input_frame(win, rect, disabled, focused);

	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t content_w = rect.w - 2 - win->scrollbar_w;
	int32_t total_col_w = listview_total_col_w(lv);
	uint32_t needs_hscroll = (total_col_w > content_w);

	int32_t content_y = rect.y + hh + 1;
	int32_t content_h = table_body_height(win, rect, hh, total_col_w);

	lv->scroll_x = clamp_scroll(lv->scroll_x, total_col_w - content_w);
	listview_clamp_scroll_y(win, lv, content_h);
	int32_t sx = lv->scroll_x;

	draw_table_header(win, idx, hh, sx, lv->columns, lv->col_order, lv->col_count, lv->sort_col, lv->sort_dir);

	render_listview_rows(win, idx, lv, content_y, content_h, content_w);

	if(lv->row_count > 0) {
		draw_view_scrollbar(win, rect.x + rect.w - win->scrollbar_w - 1, content_y, content_h, (int32_t)lv->row_count * win->row_height, lv->scroll_y, win->drag_scrollbar_id == w->id && !win->drag_scrollbar_horiz);

	}

	if(needs_hscroll) {
		draw_column_scrollbar(win, rect.x + 1, rect.y + rect.h - win->scrollbar_w - 1, content_w, total_col_w, sx, win->drag_scrollbar_id == w->id && win->drag_scrollbar_horiz);

	}

	if(lv->drag_active && lv->drag_target >= 0) {
		int32_t dhh = lv->header_height > 0 ? lv->header_height : win->row_height;
		int32_t dcy = rect.y + dhh + 1;
		int32_t tgt_y;
		if(lv->drag_target > lv->drag_source) {
			tgt_y = dcy + (lv->drag_target + 1) * win->row_height - lv->scroll_y;
		} else {
			tgt_y = dcy + lv->drag_target * win->row_height - lv->scroll_y;
		}

		if(tgt_y >= dcy && tgt_y <= rect.y + rect.h) {
			draw_line_h(win, rect.x + 1, tgt_y - 1, content_w, win->theme.accent);
			draw_line_h(win, rect.x + 1, tgt_y, content_w, win->theme.accent);
		}
	}

}

// [=]===^=[ listview_row_hit ]=================================[=]
static int32_t listview_row_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_rect rect = win->rects[idx];

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return -1;
	}

	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t content_y = rect.y + hh + 1;
	int32_t sb_x = rect.x + rect.w - win->scrollbar_w - 1;

	if(mx >= sb_x) {
		return -1;
	}

	int32_t height = table_body_height(win, rect, hh, listview_total_col_w(lv));

	if(my < content_y || my >= content_y + height) {
		return -1;
	}

	int32_t row = (my - content_y + lv->scroll_y) / win->row_height;
	if(row < 0 || row >= (int32_t)lv->row_count) {
		return -1;
	}
	return row;
}

// [=]===^=[ listview_col_hit ]=================================[=]
static int32_t listview_col_hit(struct mkgui_window *win, uint32_t idx, int32_t mx) {
	int32_t rx = win->rects[idx].x;
	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return -1;
	}

	int32_t d = column_at(rx + 1 - lv->scroll_x, mx, lv->columns, lv->col_order, lv->col_count);
	return d >= 0 ? (int32_t)lv->col_order[d] : -1;

}

// [=]===^=[ listview_scrollbar_hit ]============================[=]
// returns: 0=miss, 1=on thumb, 2=above thumb, 3=below thumb
static uint32_t listview_scrollbar_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_rect rect = win->rects[idx];

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return 0;
	}

	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t sb_x = rect.x + rect.w - win->scrollbar_w - 1;
	int32_t sb_y = rect.y + hh + 1;
	int32_t sb_h = table_body_height(win, rect, hh, listview_total_col_w(lv));

	if(mx < sb_x || mx >= sb_x + win->scrollbar_w || my < sb_y || my >= sb_y + sb_h) {
		return 0;
	}

	int32_t total_h = (int32_t)lv->row_count * win->row_height;

	if(total_h <= sb_h) {
		return 0;

	}

	return thumb_hit(view_track(win, sb_y, sb_h, total_h), lv->scroll_y, my);

}

// [=]===^=[ listview_thumb_offset ]==============================[=]
static int32_t listview_thumb_offset(struct mkgui_window *win, uint32_t idx, int32_t mouse_y) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return 0;
	}

	int32_t ry = win->rects[idx].y;
	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t sb_y = ry + hh + 1;
	int32_t sb_h = table_body_height(win, win->rects[idx], hh, listview_total_col_w(lv));

	int32_t total_h = (int32_t)lv->row_count * win->row_height;
	if(total_h <= sb_h) {
		return 0;
	}

	return mouse_y - thumb_start(view_track(win, sb_y, sb_h, total_h), lv->scroll_y);

}

// [=]===^=[ listview_page_scroll ]================================[=]
static void listview_page_scroll(struct mkgui_window *win, uint32_t idx, int32_t direction) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return;
	}

	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t content_h = table_body_height(win, win->rects[idx], hh, listview_total_col_w(lv));

	int32_t total_h = (int32_t)lv->row_count * win->row_height;
	lv->scroll_y = clamp_scroll(lv->scroll_y + direction * content_h, total_h - content_h);
	dirty_widget(win, idx);
}

// [=]===^=[ listview_scroll_to_y ]==============================[=]
static void listview_scroll_to_y(struct mkgui_window *win, uint32_t widget_id, int32_t mouse_y) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	struct mkgui_listview_data *lv = find_listv_data(win, widget_id);
	if(!lv) {
		return;
	}

	int32_t idx = find_widget_idx(win, widget_id);
	if(idx < 0) {
		return;
	}

	int32_t ry = win->rects[idx].y;
	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t content_y = ry + hh + 1;
	int32_t content_h = table_body_height(win, win->rects[idx], hh, listview_total_col_w(lv));

	int32_t total_h = (int32_t)lv->row_count * win->row_height;

	if(content_h <= 0 || total_h <= content_h) {
		return;

	}

	int32_t origin = lv->scroll_y;

	if(drag_scroll_thumb(win, view_track(win, content_y, content_h, total_h), mouse_y, &lv->scroll_y)) {
		listview_dirty_scroll(win, (uint32_t)idx, origin, lv->selected_row);

	}
}

// [=]===^=[ listview_hscrollbar_hit ]=============================[=]
static uint32_t listview_hscrollbar_hit(struct mkgui_window *win, uint32_t idx, int32_t mx, int32_t my) {
	struct mkgui_rect rect = win->rects[idx];

	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return 0;
	}

	int32_t content_w = rect.w - 2 - win->scrollbar_w;
	int32_t total_col_w = listview_total_col_w(lv);
	if(total_col_w <= content_w) {
		return 0;
	}

	int32_t hsb_x = rect.x + 1;
	int32_t hsb_y = rect.y + rect.h - win->scrollbar_w - 1;
	int32_t hsb_w = content_w;

	if(mx < hsb_x || mx >= hsb_x + hsb_w || my < hsb_y || my >= hsb_y + win->scrollbar_w) {
		return 0;
	}

	return thumb_hit(column_track(win, hsb_x, content_w, total_col_w), lv->scroll_x, mx);

}

// [=]===^=[ listview_hthumb_offset ]==============================[=]
static int32_t listview_hthumb_offset(struct mkgui_window *win, uint32_t idx, int32_t mouse_x) {
	struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
	if(!lv) {
		return 0;
	}

	int32_t rx = win->rects[idx].x;
	int32_t rw = win->rects[idx].w;
	int32_t content_w = rw - 2 - win->scrollbar_w;
	int32_t total_col_w = listview_total_col_w(lv);
	if(total_col_w <= content_w) {
		return 0;
	}

	return mouse_x - thumb_start(column_track(win, rx + 1, content_w, total_col_w), lv->scroll_x);

}

// [=]===^=[ listview_scroll_to_x ]==============================[=]
static void listview_scroll_to_x(struct mkgui_window *win, uint32_t widget_id, int32_t mouse_x) {
	struct mkgui_listview_data *lv = find_listv_data(win, widget_id);
	if(!lv) {
		return;
	}

	int32_t idx = find_widget_idx(win, widget_id);
	if(idx < 0) {
		return;
	}

	int32_t rx = win->rects[idx].x;
	int32_t rw = win->rects[idx].w;
	int32_t content_w = rw - 2 - win->scrollbar_w;
	int32_t total_col_w = listview_total_col_w(lv);
	int32_t max_sx = total_col_w - content_w;
	if(max_sx <= 0) {
		return;
	}

	if(drag_scroll_thumb(win, column_track(win, rx + 1, content_w, total_col_w), mouse_x, &lv->scroll_x)) {
		dirty_widget(win, (uint32_t)idx);

	}
}

// [=]===^=[ handle_listview_click ]=============================[=]
// Press priority: h/v scrollbar, divider, header, then row (Ctrl/Shift multi, double-click, slow re-click renames, else select + arm drag); returns 1 only on an emitted event.
static uint32_t handle_listview_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *hw = &win->widgets[idx];
	uint32_t hsb_hit = listview_hscrollbar_hit(win, idx, win->mouse_x, win->mouse_y);
	if(hsb_hit == 1) {
		win->drag_scrollbar_id = hw->id;
		win->drag_scrollbar_offset = listview_hthumb_offset(win, idx, win->mouse_x);
		win->drag_scrollbar_horiz = 1;

	} else if(hsb_hit == 2 || hsb_hit == 3) {
		struct mkgui_listview_data *hlv = find_listv_data_at(win, idx);
		if(hlv) {
			int32_t cw = win->rects[idx].w - 2 - win->scrollbar_w;
			hlv->scroll_x += (hsb_hit == 2 ? -1 : 1) * (cw / 2);
			listview_clamp_scroll_x(hlv, cw);
			dirty_widget(win, idx);
		}

	} else {
		uint32_t sb_hit = listview_scrollbar_hit(win, idx, win->mouse_x, win->mouse_y);
		if(sb_hit == 1) {
			win->drag_scrollbar_id = hw->id;
			win->drag_scrollbar_offset = listview_thumb_offset(win, idx, win->mouse_y);
			win->drag_scrollbar_horiz = 0;

		} else if(sb_hit == 2 || sb_hit == 3) {
			listview_page_scroll(win, idx, sb_hit == 2 ? -1 : 1);

		} else {
			int32_t div = listview_divider_hit(win, idx, win->mouse_x, win->mouse_y);
			if(div >= 0) {
				struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
				if(lv) {
					uint32_t logical = lv->col_order[div];
					uint32_t now_ms = (uint32_t)(mkgui_now_ns() / 1000000ull);
					if(win->divider_dblclick_id == hw->id && win->divider_dblclick_col == (int32_t)logical && (now_ms - win->divider_dblclick_time) < 400) {
						listview_autosize_col(win, lv, logical);
						win->divider_dblclick_id = 0;

					} else {
						win->divider_dblclick_id = hw->id;
						win->divider_dblclick_col = (int32_t)logical;
						win->divider_dblclick_time = now_ms;
						win->drag_col_resize_id = hw->id;
						win->drag_col_resize_col = (int32_t)logical;
						win->drag_col_resize_start_x = win->mouse_x;
						win->drag_col_resize_start_w = lv->columns[logical].width;
					}
				}

			} else {
				int32_t dcol = listview_header_hit(win, idx, win->mouse_x, win->mouse_y);
				if(dcol >= 0) {
					win->drag_col_id = hw->id;
					win->drag_col_src = dcol;
					win->drag_col_start_x = win->mouse_x;

				} else {
					int32_t row = listview_row_hit(win, idx, win->mouse_x, win->mouse_y);
					if(row >= 0) {
						struct mkgui_listview_data *lv = find_listv_data_at(win, idx);
						if(lv) {
							uint32_t now = (uint32_t)(mkgui_now_ns() / 1000000ull);
							uint32_t elapsed = now - win->dblclick_time;
							uint32_t is_dblclick = (win->dblclick_id == hw->id && win->dblclick_row == row && elapsed < 400);
							uint32_t slow_click = (win->dblclick_id == hw->id && win->dblclick_row == row && elapsed >= 400 && elapsed < 1500);
							int32_t previous = lv->selected_row;
							uint32_t was_selected = (previous == row);
							win->dblclick_id = hw->id;
							win->dblclick_row = row;
							win->dblclick_time = now;

							if(hw->style & MKGUI_LISTVIEW_MULTI_SELECT) {
								if(!selection_click(win, idx, previous, row, &lv->multi_sel, &lv->multi_sel_count, NULL, lv->header_height, lv->scroll_y)) {
									return 0;

								}
							} else {
								dirty_selection(win, idx, previous, row, lv->header_height > 0 ? lv->header_height : win->row_height, win->row_height, lv->scroll_y, lv->scroll_y);

							}

							lv->selected_row = row;
							int32_t col = listview_col_hit(win, idx, win->mouse_x);

							if(is_dblclick) {
								ev->type = MKGUI_EVENT_LISTVIEW_DBLCLICK;
								ev->id = hw->id;
								ev->value = row;
								ev->col = col;
								win->dblclick_id = 0;
								return 1;
							}

							if(was_selected && slow_click && (hw->style & MKGUI_LISTVIEW_EDITABLE)) {
								char cell_buf[MKGUI_MAX_TEXT] = {0};
								char *text = listview_cell_text(lv, (uint32_t)row, 0, cell_buf, sizeof(cell_buf));

								celledit_begin(win, hw->id, row, 0, text);
								dirty_widget(win, idx);
								return 1;
							}
							win->drag_row_id = hw->id;
							lv->drag_source = row;
							lv->drag_target = -1;
							lv->drag_start_y = win->mouse_y;
							lv->drag_active = 0;
							ev->type = MKGUI_EVENT_LISTVIEW_SELECT;
							ev->id = hw->id;
							ev->value = row;
							ev->col = col;
							return 1;
						}
					}
				}
			}
		}
	}
	return 0;
}

// [=]===^=[ handle_listview_key ]===============================[=]
static uint32_t handle_listview_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_listview_data *lv = find_listv_data(win, win->focus_id);
	if(!lv || lv->row_count == 0) {
		return 0;
	}

	int32_t idx = find_widget_idx(win, win->focus_id);
	if(idx < 0) {
		return 0;
	}

	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t content_h = table_body_height(win, win->rects[idx], hh, listview_total_col_w(lv));
	int32_t previous = lv->selected_row;
	int32_t old_scroll = lv->scroll_y;
	int32_t visible_rows = content_h / win->row_height;
	int32_t total_h = (int32_t)lv->row_count * win->row_height;
	int32_t max_scroll = total_h - content_h;
	if(max_scroll < 0) {
		max_scroll = 0;
	}

	if(previous < 0 && (ks == MKGUI_KEY_UP || ks == MKGUI_KEY_DOWN || ks == MKGUI_KEY_PAGE_UP || ks == MKGUI_KEY_PAGE_DOWN || ks == MKGUI_KEY_END)) {
		ks = MKGUI_KEY_HOME;

	}

	switch(ks) {
		case MKGUI_KEY_UP: {
			if(!previous) {
				return 0;

			}

			--lv->selected_row;
			int32_t row_y = lv->selected_row * win->row_height;

			if(row_y < lv->scroll_y) {
				lv->scroll_y = row_y;

			}
		} break;

		case MKGUI_KEY_DOWN:
		case MKGUI_KEY_PAGE_DOWN: {
			if(ks == MKGUI_KEY_DOWN && previous >= (int32_t)lv->row_count - 1) {
				return 0;

			}

			lv->selected_row += ks == MKGUI_KEY_DOWN ? 1 : visible_rows;

			if(lv->selected_row >= (int32_t)lv->row_count) {
				lv->selected_row = (int32_t)lv->row_count - 1;

			}

			int32_t bottom = (lv->selected_row + 1) * win->row_height;

			if(bottom > lv->scroll_y + content_h) {
				lv->scroll_y = bottom - content_h;

			}

			if(ks == MKGUI_KEY_PAGE_DOWN && lv->scroll_y > max_scroll) {
				lv->scroll_y = max_scroll;

			}
		} break;

		case MKGUI_KEY_PAGE_UP: {
			lv->selected_row -= visible_rows;

			if(lv->selected_row < 0) {
				lv->selected_row = 0;

			}

			lv->scroll_y = clamp_scroll(lv->selected_row * win->row_height, max_scroll);

		} break;

		case MKGUI_KEY_HOME: {
			lv->selected_row = 0;
			lv->scroll_y = 0;

		} break;

		case MKGUI_KEY_END: {
			lv->selected_row = (int32_t)lv->row_count - 1;
			lv->scroll_y = max_scroll;

		} break;

		default: {
			return 0;

		} break;
	}

	if(old_scroll != lv->scroll_y) {
		listview_dirty_scroll(win, (uint32_t)idx, old_scroll, previous);

	} else {
		dirty_selection(win, (uint32_t)idx, previous, lv->selected_row, hh, win->row_height, old_scroll, lv->scroll_y);

	}

	ev->type = MKGUI_EVENT_LISTVIEW_SELECT;
	ev->id = win->focus_id;
	ev->value = lv->selected_row;
	return 1;

}

// [=]===^=[ mkgui_listview_setup ]==============================[=]
MKGUI_API void mkgui_listview_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, uint32_t col_count, const struct mkgui_column *columns, mkgui_row_cb cb, void *userdata) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	if(!columns) {
		return;
	}

	struct mkgui_listview_data *lv = find_listv_data(win, id);

	if(!lv) {
		MKGUI_AUX_GROW(win, listvs, listv_count, listv_cap);

		if(win->listv_count >= win->listv_cap) {
			return;

		}

		lv = &win->listvs[win->listv_count];
		memset(lv, 0, sizeof(*lv));
		lv->columns = calloc(MKGUI_MAX_COLS, sizeof(*lv->columns));

		if(!lv->columns) {
			return;

		}

		lv->widget_id = id;
		++win->listv_count;
		win->pending_views += !bind_view_aux(win, id, MKGUI_LISTVIEW, win->listv_count - 1);

	}

	lv->row_count = row_count;
	lv->col_count = col_count > MKGUI_MAX_COLS ? MKGUI_MAX_COLS : col_count;
	memcpy(lv->columns, columns, lv->col_count * sizeof(*columns));

	for(uint32_t ci = 0; ci < lv->col_count; ++ci) {
		lv->logical_widths[ci] = lv->columns[ci].width;
		lv->columns[ci].width = column_width_scale(win, lv->logical_widths[ci]);

	}
	lv->row_cb = cb;
	lv->userdata = userdata;
	lv->text_cb = NULL;
	lv->text_userdata = NULL;
	lv->style_cb = NULL;
	lv->style_userdata = NULL;
	memset(lv->col_align, 0, sizeof(lv->col_align));
	lv->selected_row = -1;
	lv->multi_sel_count = 0;
	lv->sort_col = -1;
	lv->sort_dir = 1;
	lv->drag_source = -1;
	lv->drag_target = -1;
	lv->header_height = win->row_height;
	for(uint32_t i = 0; i < lv->col_count; ++i) {
		lv->col_order[i] = i;
	}
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_listview_set_text_callback ]===================================================[=]
MKGUI_API void mkgui_listview_set_text_callback(struct mkgui_window *win, uint32_t id, mkgui_cell_text_cb cb, void *userdata) {
	struct mkgui_listview_data *lv = find_listv_data(win, id);

	if(lv) {
		lv->text_cb = cb;
		lv->text_userdata = userdata;
		dirty_widget_id(win, id);

	}
}

// [=]===^=[ mkgui_listview_set_style_callback ]==================================================[=]
MKGUI_API void mkgui_listview_set_style_callback(struct mkgui_window *win, uint32_t id, mkgui_cell_style_cb cb, void *userdata) {
	struct mkgui_listview_data *lv = find_listv_data(win, id);

	if(lv) {
		lv->style_cb = cb;
		lv->style_userdata = userdata;
		dirty_widget_id(win, id);

	}
}

// [=]===^=[ mkgui_listview_set_col_align ]=======================================================[=]
MKGUI_API void mkgui_listview_set_col_align(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t align) {
	struct mkgui_listview_data *lv = find_listv_data(win, id);

	if(lv && col < lv->col_count && align <= MKGUI_CELL_ALIGN_RIGHT) {
		lv->col_align[col] = align;
		dirty_widget_id(win, id);

	}
}

// [=]===^=[ mkgui_listview_set_multi_sel ]=======================================================[=]
MKGUI_API uint32_t mkgui_listview_set_multi_sel(struct mkgui_window *win, uint32_t id, const int32_t *rows, uint32_t count, int32_t focused_row) {
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	int32_t index = find_widget_idx(win, id);
	int32_t selection[MKGUI_MAX_MULTI_SEL];
	uint32_t unique = 0;

	if(!lv || index < 0 || !selection_prepare(selection, (int32_t *)rows, count, 0, lv->row_count, focused_row, &unique)) {
		return 0;

	}

	if(unique > 1 && !(win->widgets[index].style & MKGUI_LISTVIEW_MULTI_SELECT)) {
		return 0;

	}

	if(!selection_reserve(&lv->multi_sel, unique)) {
		return 0;

	}

	if(win->widgets[index].type == MKGUI_LISTVIEW && (win->widgets[index].style & MKGUI_LISTVIEW_MULTI_SELECT)) {
		dirty_multi_selection(win, (uint32_t)index, selection, unique);

	} else {
		dirty_widget(win, (uint32_t)index);

	}

	memcpy(selection_items(&lv->multi_sel), selection, (size_t)unique * sizeof(*selection));
	lv->multi_sel_count = unique;
	lv->selected_row = focused_row >= 0 ? focused_row : (unique ? selection[0] : -1);
	return 1;

}

// [=]===^=[ mkgui_listview_set_rows ]===========================[=]
MKGUI_API void mkgui_listview_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count) {
	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);

	if(lv) {
		if(row_count < lv->row_count) {
			int32_t *selected = selection_items(&lv->multi_sel);

			if(lv->multi_sel_count && (uint32_t)selected[lv->multi_sel_count - 1] >= row_count) {
				lv->multi_sel_count = selection_lower_bound(selected, lv->multi_sel_count, (int32_t)row_count);

			}

			if((uint32_t)lv->selected_row >= row_count) {
				lv->selected_row = -1;

			}
		}

		lv->row_count = row_count;
		dirty_widget_id(win, id);

	}
}

// [=]===^=[ mkgui_listview_get_selected ]=======================[=]
MKGUI_API int32_t mkgui_listview_get_selected(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, -1);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	return lv ? lv->selected_row : -1;
}

// [=]===^=[ mkgui_listview_get_multi_sel ]======================[=]
MKGUI_API uint32_t mkgui_listview_get_multi_sel(struct mkgui_window *win, uint32_t id, int32_t **out) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		if(out) {
			*out = NULL;
		}
		return 0;
	}

	if(out) {
		*out = selection_items(&lv->multi_sel);
	}
	return lv->multi_sel_count;
}

// [=]===^=[ mkgui_listview_is_selected ]========================[=]
MKGUI_API uint32_t mkgui_listview_is_selected(struct mkgui_window *win, uint32_t id, int32_t row) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		return 0;
	}
	return selection_contains(selection_items(&lv->multi_sel), lv->multi_sel_count, row);
}

// [=]===^=[ mkgui_listview_clear_selection ]=====================[=]
MKGUI_API void mkgui_listview_clear_selection(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);

	if(lv) {
		int32_t idx = find_widget_idx(win, id);

		if(lv->multi_sel_count > 1 && idx >= 0 && win->widgets[idx].type == MKGUI_LISTVIEW && (win->widgets[idx].style & MKGUI_LISTVIEW_MULTI_SELECT)) {
			dirty_multi_selection(win, (uint32_t)idx, NULL, 0);

		} else if(idx >= 0) {
			dirty_widget(win, (uint32_t)idx);

		}

		lv->multi_sel_count = 0;
		lv->selected_row = -1;

	}
}

// [=]===^=[ mkgui_listview_get_col_order ]======================[=]
MKGUI_API const uint32_t *mkgui_listview_get_col_order(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, NULL);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	return lv ? lv->col_order : NULL;
}

// [=]===^=[ mkgui_listview_set_col_order ]======================[=]
MKGUI_API void mkgui_listview_set_col_order(struct mkgui_window *win, uint32_t id, const uint32_t *order, uint32_t count) {
	MKGUI_CHECK(win);
	MKGUI_CHECK(order);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		return;
	}

	if(count > lv->col_count) {
		count = lv->col_count;
	}
	memcpy(lv->col_order, order, count * sizeof(uint32_t));
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_listview_get_col_width ]======================[=]
MKGUI_API int32_t mkgui_listview_get_col_width(struct mkgui_window *win, uint32_t id, uint32_t col) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv || col >= lv->col_count) {
		return 0;
	}
	return (int32_t)(lv->logical_widths[col] + 0.5);

}

// [=]===^=[ mkgui_listview_get_col_count ]======================[=]
MKGUI_API uint32_t mkgui_listview_get_col_count(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	return lv ? lv->col_count : 0;
}

// [=]===^=[ mkgui_listview_get_col_label ]======================[=]
MKGUI_API const char *mkgui_listview_get_col_label(struct mkgui_window *win, uint32_t id, uint32_t col) {
	MKGUI_CHECK_VAL(win, "");
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv || col >= lv->col_count) {
		return "";
	}
	return lv->columns[col].label;
}

// [=]===^=[ mkgui_listview_set_col_width ]======================[=]
MKGUI_API void mkgui_listview_set_col_width(struct mkgui_window *win, uint32_t id, uint32_t col, int32_t width) {
	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv || col >= lv->col_count) {
		return;
	}

	int32_t min_col_w = 20;

	if(width < min_col_w) {
		width = min_col_w;
	}
	lv->logical_widths[col] = width;
	lv->columns[col].width = column_width_scale(win, lv->logical_widths[col]);
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_listview_set_cell_type ]======================[=]
MKGUI_API void mkgui_listview_set_cell_type(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t cell_type) {
	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv || col >= lv->col_count) {
		return;
	}
	lv->columns[col].cell_type = cell_type;
	dirty_widget_id(win, id);
}

// [=]===^=[ mkgui_listview_visible_range ]======================[=]
MKGUI_API void mkgui_listview_visible_range(struct mkgui_window *win, uint32_t id, int32_t *first, int32_t *last) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	MKGUI_CHECK(first);
	MKGUI_CHECK(last);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		*first = -1;
		*last = -1;
		return;
	}
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		*first = -1;
		*last = -1;
		return;
	}
	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t content_h = table_body_height(win, win->rects[idx], hh, listview_total_col_w(lv));

	if(!content_h) {
		*first = -1;
		*last = -1;
		return;

	}

	*first = lv->scroll_y / win->row_height;
	*last = (lv->scroll_y + content_h - 1) / win->row_height;
	if(*last >= (int32_t)lv->row_count) {
		*last = (int32_t)lv->row_count - 1;
	}
}

// [=]===^=[ mkgui_listview_set_selected ]============================[=]
MKGUI_API void mkgui_listview_set_selected(struct mkgui_window *win, uint32_t id, int32_t row) {
	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		return;
	}

	int32_t idx = find_widget_idx(win, id);
	uint32_t count = row >= 0 && (uint32_t)row < lv->row_count;

	if(idx >= 0 && win->widgets[idx].type == MKGUI_LISTVIEW) {
		if(win->widgets[idx].style & MKGUI_LISTVIEW_MULTI_SELECT) {
			dirty_multi_selection(win, (uint32_t)idx, &row, count);

		} else {
			__attribute__((cleanup(font_scope_leave)))
			struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
			dirty_selection(win, (uint32_t)idx, lv->selected_row, row, lv->header_height > 0 ? lv->header_height : win->row_height, win->row_height, lv->scroll_y, lv->scroll_y);

		}
	}

	lv->selected_row = row;
	lv->multi_sel_count = count;

	if(count) {
		selection_items(&lv->multi_sel)[0] = row;

	}
}

// [=]===^=[ mkgui_listview_scroll_to ]===============================[=]
MKGUI_API void mkgui_listview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		return;
	}
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		return;
	}
	int32_t hh = lv->header_height > 0 ? lv->header_height : win->row_height;
	int32_t content_h = table_body_height(win, win->rects[idx], hh, listview_total_col_w(lv));
	int32_t origin = lv->scroll_y;
	lv->scroll_y = scroll_to_row(origin, row, win->row_height, content_h);
	listview_dirty_scroll(win, (uint32_t)idx, origin, lv->selected_row);

}

// [=]===^=[ mkgui_listview_get_sort ]================================[=]
MKGUI_API void mkgui_listview_get_sort(struct mkgui_window *win, uint32_t id, int32_t *col, int32_t *dir) {
	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		if(col) { *col = -1; }
		if(dir) { *dir = 0; }
		return;
	}

	if(col) { *col = lv->sort_col; }
	if(dir) { *dir = lv->sort_dir; }
}

// [=]===^=[ mkgui_listview_set_sort ]================================[=]
MKGUI_API void mkgui_listview_set_sort(struct mkgui_window *win, uint32_t id, int32_t col, int32_t dir) {
	MKGUI_CHECK(win);
	struct mkgui_listview_data *lv = find_listv_data(win, id);
	if(!lv) {
		return;
	}
	lv->sort_col = col;
	lv->sort_dir = dir;
	dirty_widget_id(win, id);
}
