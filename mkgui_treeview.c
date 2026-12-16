// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#define MKGUI_TREE_INDENT_PX 18
#define MKGUI_TREE_ARROW_SIZE_PX 6
#define MKGUI_TREE_PAD_PX 4
#define MKGUI_TREE_ICON_GAP_PX 2

// [=]===^=[ tv_idx_insert ]==================================================================[=]
static void tv_idx_insert(struct mkgui_treeview_data *tv, uint32_t i) {
	uint32_t h = (tv->nodes[i].id * 2654435761u) & (tv->node_index_cap - 1);

	while(tv->node_index[h] != UINT32_MAX) {
		h = (h + 1) & (tv->node_index_cap - 1);

	}

	tv->node_index[h] = i;
	tv->nodes[i].index_slot = h;

}

// [=]===^=[ tv_idx_build ]=======================================[=]
static void tv_idx_build(struct mkgui_treeview_data *tv) {
	if((uint64_t)tv->node_count * 2 >= tv->node_index_cap) {
		uint32_t capacity = 256;

		while(capacity <= tv->node_count && capacity <= UINT32_MAX / 2) {
			capacity *= 2;

		}

		if(capacity <= UINT32_MAX / 2) {
			capacity *= 2;
			uint32_t *index = realloc(tv->node_index, (size_t)capacity * sizeof(*index));

			if(index) {
				tv->node_index = index;
				tv->node_index_cap = capacity;

			} else {
				free(tv->node_index);
				tv->node_index = NULL;
				tv->node_index_cap = 0;
				return;

			}
		} else {
			free(tv->node_index);
			tv->node_index = NULL;
			tv->node_index_cap = 0;
			return;

		}
	}

	memset(tv->node_index, 0xff, (size_t)tv->node_index_cap * sizeof(*tv->node_index));

	for(uint32_t i = 0; i < tv->node_count; ++i) {
		tv_idx_insert(tv, i);

	}
}

// [=]===^=[ tv_idx_shift ]===================================================================[=]
static void tv_idx_shift(struct mkgui_treeview_data *tv, uint32_t first) {
	for(uint32_t i = first; i < tv->node_count; ++i) {
		tv->node_index[tv->nodes[i].index_slot] = i;

	}
}

// [=]===^=[ tv_idx_find ]=====================================================================[=]
static uint32_t tv_idx_find(struct mkgui_treeview_data *tv, uint32_t id) {
	if(tv->node_index_cap) {
		uint32_t h = (id * 2654435761u) & (tv->node_index_cap - 1);

		while(tv->node_index[h] != UINT32_MAX) {
			uint32_t idx = tv->node_index[h];

			if(tv->nodes[idx].id == id) {
				return idx;

			}

			h = (h + 1) & (tv->node_index_cap - 1);

		}
	} else {
		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if(tv->nodes[i].id == id) {
				return i;

			}
		}
	}

	return UINT32_MAX;

}

// [=]===^=[ treeview_subtree_end ]===========================================================[=]
static uint32_t treeview_subtree_end(struct mkgui_treeview_data *tv, uint32_t node) {
	uint32_t size = tv->nodes[node].subtree_size;
	return size ? node + size : tv->node_count;

}

// [=]===^=[ treeview_link_node ]=============================================================[=]
// NOTE(peter): A zero size extends to the tail. Each append closes only the branches it leaves.
static void treeview_link_node(struct mkgui_treeview_data *tv, uint32_t idx, uint32_t parent) {
	struct mkgui_treeview_node *node = &tv->nodes[idx];
	node->subtree_size = 0;
	node->has_children = 0;
	node->depth = 0;

	if(parent != UINT32_MAX) {
		node->depth = tv->nodes[parent].depth + 1;
		tv->nodes[parent].has_children = 1;

	}

	if(idx) {
		uint32_t prev = idx - 1;

		while(prev != parent) {
			tv->nodes[prev].subtree_size = idx - prev;
			uint32_t id = tv->nodes[prev].parent_node;

			if(id == node->parent_node) {
				break;

			}

			prev = tv_idx_find(tv, id);

		}
	}
}

// [=]===^=[ treeview_resize_branch ]=========================================================[=]
static void treeview_resize_branch(struct mkgui_treeview_data *tv, uint32_t parent, int32_t change) {
	while(parent != UINT32_MAX && tv->nodes[parent].subtree_size) {
		struct mkgui_treeview_node *node = &tv->nodes[parent];
		node->subtree_size = (uint32_t)((int64_t)node->subtree_size + change);
		parent = node->parent_node ? tv_idx_find(tv, node->parent_node) : UINT32_MAX;

	}
}

// [=]===^=[ treeview_reindex ]===============================================================[=]
static void treeview_reindex(struct mkgui_treeview_data *tv) {
	tv_idx_build(tv);
	tv->dirty_visible = 1;

	for(uint32_t i = 0; i < tv->node_count; ++i) {
		uint32_t id = tv->nodes[i].parent_node;
		treeview_link_node(tv, i, id ? tv_idx_find(tv, id) : UINT32_MAX);

	}
}

// [=]===^=[ treeview_write_rows ]============================================================[=]
static uint32_t treeview_write_rows(struct mkgui_treeview_data *tv, uint32_t start, uint32_t limit, uint32_t row, uint32_t lines) {
	for(uint32_t i = start; i < limit;) {
		struct mkgui_treeview_node *node = &tv->nodes[i];
		uint32_t end = treeview_subtree_end(tv, i);

		if(node->depth && node->depth <= 32) {
			uint32_t bit = 1u << (node->depth - 1);

			if(end < tv->node_count && tv->nodes[end].depth == node->depth) {
				lines |= bit;

			} else {
				lines &= ~bit;

			}
		}

		tv->visible[row++] = (struct mkgui_treeview_row){ i, lines };
		i = node->expanded ? i + 1 : end;

	}

	return row;

}

// [=]===^=[ treeview_rebuild_visible ]=======================================================[=]
static void treeview_rebuild_visible(struct mkgui_treeview_data *tv) {
	if(tv->dirty_visible) {
		tv->visible_count = treeview_write_rows(tv, 0, tv->node_count, 0, 0);
		tv->dirty_visible = 0;

	}
}

// [=]===^=[ treeview_lower_bound ]===========================================================[=]
static uint32_t treeview_lower_bound(struct mkgui_treeview_data *tv, uint32_t node) {
	uint32_t lo = 0;
	uint32_t hi = tv->visible_count;

	while(lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;

		if(tv->visible[mid].node < node) {
			lo = mid + 1;

		} else {
			hi = mid;

		}
	}

	return lo;

}

// [=]===^=[ treeview_row_of ]================================================================[=]
static int32_t treeview_row_of(struct mkgui_treeview_data *tv, uint32_t node) {
	uint32_t row = treeview_lower_bound(tv, node);
	return row < tv->visible_count && tv->visible[row].node == node ? (int32_t)row : -1;

}

// [=]===^=[ treeview_set_expanded ]==========================================================[=]
static void treeview_set_expanded(struct mkgui_treeview_data *tv, uint32_t idx, uint32_t expanded) {
	struct mkgui_treeview_node *node = &tv->nodes[idx];

	if(node->expanded == expanded) {
		return;

	}

	node->expanded = expanded;

	if(tv->dirty_visible || !node->has_children) {
		return;

	}

	int32_t row = treeview_row_of(tv, idx);

	if(row >= 0) {
		uint32_t first = (uint32_t)row + 1;
		uint32_t end = treeview_subtree_end(tv, idx);

		if(expanded) {
			uint32_t count = 0;

			for(uint32_t i = idx + 1; i < end; i = tv->nodes[i].expanded ? i + 1 : treeview_subtree_end(tv, i)) {
				++count;

			}

			memmove(tv->visible + first + count, tv->visible + first, (tv->visible_count - first) * sizeof(*tv->visible));
			treeview_write_rows(tv, idx + 1, end, first, tv->visible[row].lines);
			tv->visible_count += count;

		} else {
			uint32_t after = treeview_lower_bound(tv, end);
			memmove(tv->visible + first, tv->visible + after, (tv->visible_count - after) * sizeof(*tv->visible));
			tv->visible_count -= after - first;

		}
	}
}

// [=]===^=[ treeview_anchor_capture ]========================================================[=]
static struct mkgui_treeview_anchor treeview_anchor_capture(struct mkgui_window *win, struct mkgui_treeview_data *tv) {
	struct mkgui_treeview_anchor anchor = { 0 };
	uint32_t row = (uint32_t)(tv->scroll_y / win->row_height);

	if(!row && tv->node_count) {
		anchor.node_id = tv->nodes[0].id;
		anchor.pixel = tv->scroll_y;
		return anchor;

	}

	treeview_rebuild_visible(tv);

	if(row < tv->visible_count) {
		anchor.node_id = tv->nodes[tv->visible[row].node].id;
		anchor.pixel = tv->scroll_y % win->row_height;

	}

	return anchor;

}

// [=]===^=[ treeview_anchor_restore ]========================================================[=]
static void treeview_anchor_restore(struct mkgui_window *win, struct mkgui_treeview_data *tv, struct mkgui_treeview_anchor anchor) {
	if(tv->node_count && tv->nodes[0].id == anchor.node_id) {
		tv->scroll_y = anchor.pixel;
		return;

	}

	treeview_rebuild_visible(tv);
	int32_t row = treeview_row_of(tv, tv_idx_find(tv, anchor.node_id));

	if(row >= 0) {
		tv->scroll_y = row * win->row_height + anchor.pixel;

	}
}

// [=]===^=[ render_treeview ]====================================[=]
static void render_treeview(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_widget *w = &win->widgets[idx];
	struct mkgui_rect rect = win->rects[idx];
	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	draw_input_frame(win, rect, disabled, focused);
	struct mkgui_treeview_data *tv = find_treeview_data_at(win, idx);

	if(!tv) {
		return;

	}

	int32_t tree_indent = sc(win, MKGUI_TREE_INDENT_PX);
	int32_t arrow_size = sc(win, MKGUI_TREE_ARROW_SIZE_PX);
	int32_t tree_pad = sc(win, MKGUI_TREE_PAD_PX);
	int32_t icon_gap = sc(win, MKGUI_TREE_ICON_GAP_PX);
	int32_t clip_top = rect.y + 1;
	int32_t clip_bottom = rect.y + rect.h - 1;
	int32_t view_h = rect.h - 2;
	treeview_rebuild_visible(tv);
	int32_t max_scroll = (int32_t)tv->visible_count * win->row_height - view_h;
	tv->scroll_y = clamp_scroll(tv->scroll_y, max_scroll);

	uint32_t line_color = shade_color(win->theme.widget_border, 20);
	int32_t top = render_clip_y1 > clip_top ? render_clip_y1 : clip_top;
	int32_t bottom = render_clip_y2 < clip_bottom ? render_clip_y2 : clip_bottom;
	uint32_t first = (uint32_t)((tv->scroll_y + top - clip_top) / win->row_height);

	for(uint32_t row = first; row < tv->visible_count; ++row) {
		int32_t row_y = clip_top + (int32_t)row * win->row_height - tv->scroll_y;

		if(row_y >= bottom) {
			break;

		}

		int32_t row_end = row_y + win->row_height;
		uint32_t i = tv->visible[row].node;
		uint32_t depth = tv->nodes[i].depth;
		uint32_t end = treeview_subtree_end(tv, i);
		uint32_t is_last = end == tv->node_count || tv->nodes[end].depth != depth;
		int32_t indent = (int32_t)depth * tree_indent;

		if(depth > 0) {
			for(uint32_t d = 0; d + 1 < depth && d < 32; ++d) {
				if(tv->visible[row].lines & (1u << d)) {
					int32_t lx = rect.x + tree_pad + (int32_t)d * tree_indent + tree_indent / 2;
					draw_line_v(win, lx, row_y, win->row_height, line_color);

				}
			}

			int32_t lx = rect.x + tree_pad + (int32_t)(depth - 1) * tree_indent + tree_indent / 2;
			int32_t cy = row_y + win->row_height / 2;

			if(is_last) {
				draw_line_v(win, lx, row_y, win->row_height / 2 + 1, line_color);

			} else {
				draw_line_v(win, lx, row_y, win->row_height, line_color);

			}

			int32_t hlen = tv->nodes[i].has_children ? tree_indent / 2 - 1 : tree_indent + tree_indent / 2 - sc(win, 4) - 1;
			draw_line_h(win, lx + 1, cy, hlen, line_color);

		}

		if((int32_t)tv->nodes[i].id == tv->selected_node) {
			int32_t dy = row_y < clip_top ? clip_top : row_y;
			int32_t de = row_end > clip_bottom ? clip_bottom : row_end;
			fill_rect(win, rect.x + 1, dy, rect.w - 2, de - dy, win->theme.selection);

		}

		if(tv->nodes[i].has_children) {
			int32_t ax = rect.x + tree_pad + indent;
			int32_t ay = row_y + win->row_height / 2;

			if(ay >= clip_top && ay < clip_bottom) {
				int32_t as = arrow_size;

				if(tv->nodes[i].expanded) {
					draw_triangle(win, ax, ay - as / 2, ax + as, ay - as / 2, ax + as / 2, ay + as / 2, win->theme.text);

				} else {
					draw_triangle(win, ax, ay - as / 2, ax + as, ay, ax, ay + as / 2, win->theme.text);

				}
			}
		}

		int32_t text_x = rect.x + tree_pad + indent + tree_indent;

		if(tv->nodes[i].icon_idx >= 0 && tv->nodes[i].icon_idx < (int32_t)icon_count) {
			int32_t ti = tv->nodes[i].icon_idx;
			int32_t iy = row_y + (win->row_height - icons[ti].h) / 2;
			draw_widget_icon(win, &icons[ti], text_x, iy, rect.x + 1, clip_top, rect.x + rect.w - 1, clip_bottom);
			text_x += icons[ti].w + icon_gap;

		}

		int32_t ty = row_y + (win->row_height - win->font_height) / 2;
		struct mkgui_treeview_node *node = &tv->nodes[i];
		uint32_t selected = (int32_t)node->id == tv->selected_node;
		uint32_t color = node->text_color ? node->text_color : win->theme.text;

		if(selected) {
			color = win->theme.sel_text;

		} else if(disabled) {
			color = win->theme.text_disabled;

		}

		int32_t text_right = rect.x + rect.w - 1 - tree_pad;

		if(node->badge[0]) {
			int32_t badge_width = text_width(win, node->badge);
			int32_t padding = node->badge_background ? sc(win, 4) : 0;
			int32_t left = text_right - badge_width - padding * 2;
			uint32_t badge_color = node->badge_color ? node->badge_color : color;

			if(selected || disabled) {
				badge_color = color;

			}

			if(node->badge_background) {
				uint32_t background = disabled_blend(node->badge_background, win->theme.bg, disabled);
				int32_t top = row_y + sc(win, 2);
				int32_t bottom = row_end - sc(win, 2);

				if(top < clip_top) {
					top = clip_top;

				}

				if(bottom > clip_bottom) {
					bottom = clip_bottom;

				}

				if(left < rect.x + 1) {
					left = rect.x + 1;

				}

				if(bottom > top && text_right > left) {
					fill_rounded_rect(win, left, top, text_right - left, bottom - top, background, win->theme.corner_radius);

				}
			}

			if(ty >= clip_top && ty + win->font_height <= clip_bottom) {
				push_text_clip(text_right - badge_width - padding, ty, node->badge, badge_color, rect.x + 1, clip_top, text_right, clip_bottom);

			}

			text_right = left - tree_pad;

		}

		if(ty >= clip_top && ty + win->font_height <= clip_bottom && text_right > text_x) {
			if(!(win->cell_edit.active && win->cell_edit.widget_id == w->id && win->cell_edit.row == (int32_t)node->id)) {
				struct mkgui_text_style style = {0, node->text_style & MKGUI_TREEVIEW_NODE_BOLD ? MKGUI_FONT_BOLD : 0};
				struct mkgui_text_layout *layout = text_layout_styled(win->font, node->label, (uint32_t)strlen(node->label), &style, 1);

				if(layout) {
					push_text_layout_clip(text_x, ty, win->font, layout, color, rect.x + 1, clip_top, text_right, clip_bottom);
					text_layout_release(layout);

				}
			}
		}
	}

	if(tv->drag_active && tv->drag_target >= 0 && (uint32_t)tv->drag_target < tv->node_count) {
		uint32_t depth = tv->nodes[tv->drag_target].depth;
		int32_t indent = (int32_t)depth * tree_indent + tree_indent + tree_pad;
		int32_t vis = treeview_row_of(tv, (uint32_t)tv->drag_target);

		if(vis >= 0) {
			int32_t dot_sz = sc(win, 5);
			int32_t line_y;

			if(tv->drag_pos == 0) {
				line_y = rect.y + 1 - tv->scroll_y + vis * win->row_height;

			} else if(tv->drag_pos == 2) {
				indent = (int32_t)(depth + 1) * tree_indent + tree_indent + tree_pad;
				line_y = rect.y + 1 - tv->scroll_y + vis * win->row_height + win->row_height / 2;

			} else {
				line_y = rect.y + 1 - tv->scroll_y + (vis + 1) * win->row_height;

			}

			if(line_y >= clip_top && line_y < clip_bottom) {
				draw_line_h(win, rect.x + indent, line_y, rect.w - indent - 2, win->theme.accent);
				draw_line_h(win, rect.x + indent, line_y - 1, rect.w - indent - 2, win->theme.accent);
				fill_rect(win, rect.x + indent - 2, line_y - 2, dot_sz, dot_sz, win->theme.accent);

			}
		}
	}
}

// [=]===^=[ treeview_clamp_scroll ]==============================[=]
static void treeview_clamp_scroll(struct mkgui_window *win, uint32_t widget_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	int32_t idx = find_widget_idx(win, widget_id);
	if(idx < 0) {
		return;
	}
	treeview_rebuild_visible(tv);
	int32_t content_h = (int32_t)tv->visible_count * win->row_height;
	int32_t view_h = win->rects[idx].h - 2;
	int32_t max_scroll = content_h - view_h;
	tv->scroll_y = clamp_scroll(tv->scroll_y, max_scroll);
}

// [=]===^=[ treeview_row_hit ]===================================[=]
static int32_t treeview_row_hit(struct mkgui_window *win, uint32_t widget_idx, int32_t my) {
	struct mkgui_treeview_data *tv = find_treeview_data_at(win, widget_idx);
	if(!tv) {
		return -1;
	}

	int32_t ry = win->rects[widget_idx].y;
	int32_t local_y = my - ry - 1 + tv->scroll_y;
	int32_t vis_row = local_y / win->row_height;

	treeview_rebuild_visible(tv);
	return vis_row >= 0 && (uint32_t)vis_row < tv->visible_count ? (int32_t)tv->visible[vis_row].node : -1;

}

// [=]===^=[ treeview_arrow_hit ]=================================[=]
static uint32_t treeview_arrow_hit(struct mkgui_window *win, uint32_t widget_idx, int32_t mx, int32_t node_idx) {
	struct mkgui_treeview_data *tv = find_treeview_data_at(win, widget_idx);
	if(!tv || node_idx < 0 || (uint32_t)node_idx >= tv->node_count) {
		return 0;
	}

	if(!tv->nodes[node_idx].has_children) {
		return 0;
	}
	int32_t tree_indent = sc(win, MKGUI_TREE_INDENT_PX);
	int32_t tree_pad = sc(win, MKGUI_TREE_PAD_PX);
	uint32_t depth = tv->nodes[node_idx].depth;
	int32_t rx = win->rects[widget_idx].x;
	int32_t arrow_x = rx + tree_pad + (int32_t)depth * tree_indent;
	return (mx >= arrow_x && mx < arrow_x + tree_indent);
}

// [=]===^=[ handle_treeview_click ]=============================[=]
// Press: arrow hit toggles expand/collapse; else select (double-click, slow re-click renames) and arm drag.
static uint32_t handle_treeview_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t node_idx = treeview_row_hit(win, idx, win->mouse_y);
	if(node_idx < 0) {
		return 0;
	}
	struct mkgui_widget *hw = &win->widgets[idx];
	struct mkgui_treeview_data *tv = find_treeview_data_at(win, idx);
	if(!tv) {
		return 0;
	}
	if(treeview_arrow_hit(win, idx, win->mouse_x, node_idx) && tv->nodes[node_idx].has_children) {
		treeview_set_expanded(tv, (uint32_t)node_idx, !tv->nodes[node_idx].expanded);
		dirty_widget(win, idx);
		ev->type = tv->nodes[node_idx].expanded ? MKGUI_EVENT_TREEVIEW_EXPAND : MKGUI_EVENT_TREEVIEW_COLLAPSE;
		ev->id = hw->id;
		ev->value = (int32_t)tv->nodes[node_idx].id;
		return 1;
	}
	uint32_t now_ms = (uint32_t)(mkgui_now_ns() / 1000000ull);
	int32_t node_id = (int32_t)tv->nodes[node_idx].id;
	uint32_t elapsed = now_ms - win->dblclick_time;
	uint32_t is_dblclick = (win->dblclick_id == hw->id && win->dblclick_row == node_id && elapsed < 400);
	uint32_t slow_click = (win->dblclick_id == hw->id && win->dblclick_row == node_id && elapsed >= 400 && elapsed < 1500);
	int32_t previous = treeview_row_of(tv, tv_idx_find(tv, (uint32_t)tv->selected_node));
	uint32_t was_selected = (tv->selected_node == node_id);
	win->dblclick_id = hw->id;
	win->dblclick_row = node_id;
	win->dblclick_time = now_ms;
	tv->selected_node = node_id;
	win->drag_row_id = hw->id;
	tv->drag_source = node_idx;
	tv->drag_target = -1;
	tv->drag_pos = 0;
	tv->drag_active = 0;
	tv->drag_start_y = win->mouse_y;
	dirty_selection(win, idx, previous, treeview_row_of(tv, (uint32_t)node_idx), 0, win->row_height, tv->scroll_y, tv->scroll_y);

	if(is_dblclick) {
		ev->type = MKGUI_EVENT_TREEVIEW_DBLCLICK;
		win->dblclick_id = 0;
	} else if(was_selected && slow_click && (hw->style & MKGUI_TREEVIEW_EDITABLE)) {
		celledit_begin(win, hw->id, node_id, 0, tv->nodes[node_idx].label);
		return 1;
	} else {
		ev->type = MKGUI_EVENT_TREEVIEW_SELECT;
	}
	ev->id = hw->id;
	ev->value = tv->selected_node;
	return 1;
}

// [=]===^=[ handle_treeview_key ]================================[=]
static uint32_t handle_treeview_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_treeview_data *tv = find_treeview_data(win, win->focus_id);
	if(!tv || tv->node_count == 0) {
		return 0;
	}

	treeview_rebuild_visible(tv);
	uint32_t selected = tv_idx_find(tv, (uint32_t)tv->selected_node);
	int32_t current = treeview_row_of(tv, selected);
	int32_t target = current;
	int32_t node_id = tv->selected_node;
	int32_t count = (int32_t)tv->visible_count;
	int32_t idx = find_widget_idx(win, win->focus_id);

	switch(ks) {
		case MKGUI_KEY_UP: {
			if(!current) {
				return 0;

			}

			target = current < 0 ? count - 1 : current - 1;

		} break;

		case MKGUI_KEY_DOWN: {
			if(current < 0 || current + 1 == count) {
				return 0;

			}

			target = current + 1;

		} break;

		case MKGUI_KEY_RIGHT:
		case MKGUI_KEY_LEFT: {
			if(selected == UINT32_MAX) {
				return 0;

			}

			struct mkgui_treeview_node *node = &tv->nodes[selected];
			uint32_t expand = ks == MKGUI_KEY_RIGHT;

			if(node->has_children && node->expanded != expand) {
				treeview_set_expanded(tv, selected, expand);
				dirty_widget(win, (uint32_t)idx);
				ev->type = expand ? MKGUI_EVENT_TREEVIEW_EXPAND : MKGUI_EVENT_TREEVIEW_COLLAPSE;
				ev->id = win->focus_id;
				ev->value = node_id;
				return 1;

			}

			if(expand || !node->parent_node) {
				return 0;

			}

			node_id = (int32_t)node->parent_node;
			target = treeview_row_of(tv, tv_idx_find(tv, node->parent_node));

		} break;

		case MKGUI_KEY_PAGE_UP:
		case MKGUI_KEY_PAGE_DOWN: {
			int32_t page = (win->rects[idx].h - 2) / win->row_height;
			page = page < 1 ? 1 : page;
			target = (current < 0 ? 0 : current) + (ks == MKGUI_KEY_PAGE_UP ? -page : page);
			target = clamp_value(target, 0, count - 1);

		} break;

		case MKGUI_KEY_HOME: {
			target = 0;

		} break;

		case MKGUI_KEY_END: {
			target = count - 1;

		} break;

		default: {
			return 0;

		} break;
	}

	if(target >= 0) {
		node_id = (int32_t)tv->nodes[tv->visible[target].node].id;

	}

	int32_t old_scroll = tv->scroll_y;
	tv->selected_node = node_id;
	tv->scroll_y = clamp_scroll(tv->scroll_y, count * win->row_height - (win->rects[idx].h - 2));
	dirty_selection(win, (uint32_t)idx, current, target, 0, win->row_height, old_scroll, tv->scroll_y);
	ev->type = MKGUI_EVENT_TREEVIEW_SELECT;
	ev->id = win->focus_id;
	ev->value = node_id;
	return 1;

}

// [=]===^=[ mkgui_treeview_setup ]============================================================[=]
MKGUI_API void mkgui_treeview_setup(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, id);

	if(tv) {
		struct mkgui_treeview_row *visible = malloc(256 * sizeof(*visible));

		if(visible) {
			struct mkgui_treeview_node *nodes = calloc(256, sizeof(*nodes));

			if(nodes) {
				free(tv->nodes);
				free(tv->visible);
				tv->visible = visible;
				tv->nodes = nodes;
				tv->node_cap = 256;
				tv->node_count = 0;
				tv->visible_count = 0;
				tv->dirty_visible = 0;
				tv->selected_node = -1;
				tv->scroll_y = 0;
				tv->drag_source = -1;
				tv->drag_target = -1;
				tv->drag_active = 0;

				if(tv->node_index_cap) {
					memset(tv->node_index, 0xff, (size_t)tv->node_index_cap * sizeof(*tv->node_index));

				}

				dirty_widget_id(win, id);
				return;

			} else {
				fprintf(stderr, "mkgui: cannot allocate treeview nodes\n");

			}

			free(visible);

		} else {
			fprintf(stderr, "mkgui: cannot allocate treeview rows\n");

		}
	}
}

// [=]===^=[ mkgui_treeview_insert ]============================================================[=]
MKGUI_API uint32_t mkgui_treeview_insert(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, uint32_t before_node, const char *label) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(!tv || !tv->nodes || !node_id) {
		return 0;

	}

	uint32_t parent = parent_node ? tv_idx_find(tv, parent_node) : UINT32_MAX;
	uint32_t before = before_node ? tv_idx_find(tv, before_node) : UINT32_MAX;

	if(tv_idx_find(tv, node_id) != UINT32_MAX || (parent_node && parent == UINT32_MAX) || (before_node && (before == UINT32_MAX || tv->nodes[before].parent_node != parent_node))) {
		return 0;

	}

	uint32_t at = before_node ? before : (parent_node ? treeview_subtree_end(tv, parent) : tv->node_count);
	uint32_t append = at == tv->node_count;
	struct mkgui_treeview_anchor anchor = { 0 };

	if(!append) {
		anchor = treeview_anchor_capture(win, tv);

	}

	if(tv->node_count == tv->node_cap) {
		if(tv->node_cap > UINT32_MAX / 2) {
			return 0;

		}

		uint32_t capacity = tv->node_cap * 2;
		struct mkgui_treeview_row *visible = realloc(tv->visible, (size_t)capacity * sizeof(*visible));

		if(!visible) {
			return 0;

		}

		tv->visible = visible;
		struct mkgui_treeview_node *nodes = realloc(tv->nodes, (size_t)capacity * sizeof(*nodes));

		if(!nodes) {
			return 0;

		}

		tv->nodes = nodes;
		tv->node_cap = capacity;

	}

	memmove(tv->nodes + at + 1, tv->nodes + at, (size_t)(tv->node_count - at) * sizeof(*tv->nodes));
	++tv->node_count;
	struct mkgui_treeview_node *node = tv->nodes + at;
	memset(node, 0, sizeof(*node));
	node->id = node_id;
	node->parent_node = parent_node;
	node->icon_idx = -1;

	if(label) {
		snprintf(node->label, sizeof(node->label), "%s", label);

	}

	if(append) {
		treeview_link_node(tv, at, parent);

	} else {
		node->subtree_size = 1;

		if(parent_node) {
			node->depth = tv->nodes[parent].depth + 1;
			tv->nodes[parent].has_children = 1;
			treeview_resize_branch(tv, parent, 1);

		}
	}

	if((uint64_t)tv->node_count * 2 < tv->node_index_cap) {
		tv_idx_shift(tv, at + 1);
		tv_idx_insert(tv, at);

	} else {
		tv_idx_build(tv);

	}

	tv->dirty_visible = 1;

	if(!append) {
		treeview_anchor_restore(win, tv, anchor);

	}

	dirty_widget_id(win, widget_id);
	return node_id;

}

// [=]===^=[ mkgui_treeview_add ]============================================================[=]
MKGUI_API uint32_t mkgui_treeview_add(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, const char *label) {
	return mkgui_treeview_insert(win, widget_id, node_id, parent_node, 0, label);

}

// [=]===^=[ mkgui_treeview_move ]============================================================[=]
MKGUI_API uint32_t mkgui_treeview_move(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, uint32_t before_node) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(!tv || !node_id) {
		return 0;

	}

	uint32_t source = tv_idx_find(tv, node_id);
	uint32_t parent = parent_node ? tv_idx_find(tv, parent_node) : UINT32_MAX;
	uint32_t before = before_node ? tv_idx_find(tv, before_node) : UINT32_MAX;

	if(source == UINT32_MAX || (parent_node && parent == UINT32_MAX) || (before_node && (before == UINT32_MAX || tv->nodes[before].parent_node != parent_node))) {
		return 0;

	}

	uint32_t end = treeview_subtree_end(tv, source);

	if(parent_node && parent >= source && parent < end) {
		return 0;

	}

	if(before_node == node_id) {
		return tv->nodes[source].parent_node == parent_node;

	}

	uint32_t destination = before_node ? before : (parent_node ? treeview_subtree_end(tv, parent) : tv->node_count);
	uint32_t count = end - source;
	struct mkgui_treeview_node *subtree = malloc((size_t)count * sizeof(*subtree));

	if(!subtree) {
		return 0;

	}

	struct mkgui_treeview_anchor anchor = treeview_anchor_capture(win, tv);
	memcpy(subtree, tv->nodes + source, (size_t)count * sizeof(*subtree));
	subtree[0].parent_node = parent_node;
	memmove(tv->nodes + source, tv->nodes + end, (size_t)(tv->node_count - end) * sizeof(*tv->nodes));

	if(destination > source) {
		destination -= count;

	}

	memmove(tv->nodes + destination + count, tv->nodes + destination, (size_t)(tv->node_count - count - destination) * sizeof(*tv->nodes));
	memcpy(tv->nodes + destination, subtree, (size_t)count * sizeof(*subtree));
	free(subtree);
	treeview_reindex(tv);
	treeview_anchor_restore(win, tv, anchor);
	dirty_widget_id(win, widget_id);
	return 1;

}

// [=]===^=[ mkgui_treeview_set_node_style ]============================================================[=]
MKGUI_API void mkgui_treeview_set_node_style(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t text_color, uint32_t text_style) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(tv) {
		uint32_t index = tv_idx_find(tv, node_id);

		if(index != UINT32_MAX) {
			tv->nodes[index].text_color = text_color;
			tv->nodes[index].text_style = text_style & MKGUI_TREEVIEW_NODE_BOLD;
			dirty_widget_id(win, widget_id);

		}
	}
}

// [=]===^=[ mkgui_treeview_set_badge ]============================================================[=]
MKGUI_API void mkgui_treeview_set_badge(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *text, uint32_t text_color, uint32_t background) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(tv) {
		uint32_t index = tv_idx_find(tv, node_id);

		if(index != UINT32_MAX) {
			snprintf(tv->nodes[index].badge, sizeof(tv->nodes[index].badge), "%s", text ? text : "");
			tv->nodes[index].badge_color = text_color;
			tv->nodes[index].badge_background = background;
			dirty_widget_id(win, widget_id);

		}
	}
}

// [=]===^=[ mkgui_treeview_get_selected ]========================[=]
MKGUI_API int32_t mkgui_treeview_get_selected(struct mkgui_window *win, uint32_t id) {
	MKGUI_CHECK_VAL(win, -1);
	struct mkgui_treeview_data *tv = find_treeview_data(win, id);
	return tv ? tv->selected_node : -1;
}

// [=]===^=[ mkgui_treeview_select ]==============================[=]
MKGUI_API void mkgui_treeview_select(struct mkgui_window *win, uint32_t widget_id, int32_t node_id) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	if(!tv->dirty_visible) {
		uint32_t idx = (uint32_t)find_widget_idx(win, widget_id);
		__attribute__((cleanup(font_scope_leave)))
		struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
		int32_t previous = treeview_row_of(tv, tv_idx_find(tv, (uint32_t)tv->selected_node));
		int32_t selected = treeview_row_of(tv, tv_idx_find(tv, (uint32_t)node_id));
		dirty_selection(win, idx, previous, selected, 0, win->row_height, tv->scroll_y, tv->scroll_y);

	} else {
		dirty_widget_id(win, widget_id);

	}

	tv->selected_node = node_id;

}

// [=]===^=[ mkgui_treeview_remove ]============================================================[=]
MKGUI_API void mkgui_treeview_remove(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(tv) {
		uint32_t source = tv_idx_find(tv, node_id);

		if(source != UINT32_MAX) {
			struct mkgui_treeview_anchor anchor = treeview_anchor_capture(win, tv);
			uint32_t end = treeview_subtree_end(tv, source);

			for(uint32_t i = source; i < end; ++i) {
				if((int32_t)tv->nodes[i].id == tv->selected_node) {
					tv->selected_node = -1;

				}
			}

			uint32_t parent_id = tv->nodes[source].parent_node;
			uint32_t parent = parent_id ? tv_idx_find(tv, parent_id) : UINT32_MAX;

			if(end == tv->node_count && source) {
				uint32_t prev = source - 1;

				while(prev != UINT32_MAX && tv->nodes[prev].subtree_size) {
					tv->nodes[prev].subtree_size = 0;
					uint32_t id = tv->nodes[prev].parent_node;
					prev = id ? tv_idx_find(tv, id) : UINT32_MAX;

				}
			} else {
				treeview_resize_branch(tv, parent, -(int32_t)(end - source));

			}

			uint32_t single = end == source + 1 && tv->node_index_cap;

			if(single) {
				uint32_t mask = tv->node_index_cap - 1;
				uint32_t gap = tv->nodes[source].index_slot;

				for(uint32_t slot = (gap + 1) & mask; tv->node_index[slot] != UINT32_MAX; slot = (slot + 1) & mask) {
					uint32_t displaced = tv->node_index[slot];
					uint32_t home = (tv->nodes[displaced].id * 2654435761u) & mask;

					if(((gap - home) & mask) < ((slot - home) & mask)) {
						tv->node_index[gap] = displaced;
						tv->nodes[displaced].index_slot = gap;
						gap = slot;

					}
				}

				tv->node_index[gap] = UINT32_MAX;

			}

			memmove(tv->nodes + source, tv->nodes + end, (size_t)(tv->node_count - end) * sizeof(*tv->nodes));
			tv->node_count -= end - source;

			if(parent_id) {
				tv->nodes[parent].has_children = treeview_subtree_end(tv, parent) > parent + 1;

			}

			if(single) {
				tv_idx_shift(tv, source);

			} else {
				tv_idx_build(tv);

			}

			tv->dirty_visible = 1;
			treeview_anchor_restore(win, tv, anchor);
			dirty_widget_id(win, widget_id);

		}
	}
}

// [=]===^=[ mkgui_treeview_clear ]=================================[=]
MKGUI_API void mkgui_treeview_clear(struct mkgui_window *win, uint32_t widget_id) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(!tv) {
		return;

	}

	tv->node_count = 0;
	tv->visible_count = 0;
	tv->dirty_visible = 0;

	if(tv->node_index_cap) {
		memset(tv->node_index, 0xff, (size_t)tv->node_index_cap * sizeof(*tv->node_index));

	}

	tv->selected_node = -1;
	tv->scroll_y = 0;
	tv->drag_source = -1;
	tv->drag_target = -1;
	tv->drag_active = 0;
	dirty_widget_id(win, widget_id);

}

// [=]===^=[ mkgui_set_treenode_icon ]================================[=]
MKGUI_API void mkgui_set_treenode_icon(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *icon_name) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(!tv) {
		return;

	}

	int32_t idx = icon_resolve(win, icon_name);
	uint32_t node = tv_idx_find(tv, node_id);

	if(node != UINT32_MAX) {
		tv->nodes[node].icon_idx = idx;
		dirty_widget_id(win, widget_id);

	}
}

// [=]===^=[ mkgui_treeview_set_label ]=============================[=]
MKGUI_API void mkgui_treeview_set_label(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *label) {
	MKGUI_CHECK(win);
	if(!label) {
		label = "";
	}
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}

	uint32_t i = tv_idx_find(tv, node_id);

	if(i != UINT32_MAX) {
		strncpy(tv->nodes[i].label, label, MKGUI_MAX_TEXT - 1);
		tv->nodes[i].label[MKGUI_MAX_TEXT - 1] = '\0';
		dirty_widget_id(win, widget_id);

	}
}

// [=]===^=[ mkgui_treeview_get_label ]=============================[=]
MKGUI_API const char *mkgui_treeview_get_label(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	MKGUI_CHECK_VAL(win, "");
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return "";
	}

	uint32_t i = tv_idx_find(tv, node_id);
	return i != UINT32_MAX ? tv->nodes[i].label : "";

}

// [=]===^=[ mkgui_treeview_expand ]================================[=]
MKGUI_API void mkgui_treeview_expand(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}

	uint32_t i = tv_idx_find(tv, node_id);

	if(i != UINT32_MAX) {
		treeview_set_expanded(tv, i, 1);
		dirty_widget_id(win, widget_id);

	}
}

// [=]===^=[ mkgui_treeview_collapse ]==============================[=]
MKGUI_API void mkgui_treeview_collapse(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}

	uint32_t i = tv_idx_find(tv, node_id);

	if(i != UINT32_MAX) {
		treeview_set_expanded(tv, i, 0);
		dirty_widget_id(win, widget_id);

	}
}

// [=]===^=[ mkgui_treeview_is_expanded ]============================[=]
MKGUI_API uint32_t mkgui_treeview_is_expanded(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return 0;
	}

	uint32_t i = tv_idx_find(tv, node_id);
	return i != UINT32_MAX ? tv->nodes[i].expanded : 0;

}

// [=]===^=[ mkgui_treeview_expand_all ]=============================[=]
MKGUI_API void mkgui_treeview_expand_all(struct mkgui_window *win, uint32_t widget_id) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].has_children) {
			tv->nodes[i].expanded = 1;
		}
	}

	tv->dirty_visible = 1;
	dirty_widget_id(win, widget_id);
}

// [=]===^=[ mkgui_treeview_collapse_all ]============================[=]
MKGUI_API void mkgui_treeview_collapse_all(struct mkgui_window *win, uint32_t widget_id) {
	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		tv->nodes[i].expanded = 0;
	}

	tv->dirty_visible = 1;
	dirty_widget_id(win, widget_id);
}

// [=]===^=[ mkgui_treeview_get_parent ]=============================[=]
MKGUI_API uint32_t mkgui_treeview_get_parent(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return 0;
	}

	uint32_t i = tv_idx_find(tv, node_id);
	return i != UINT32_MAX ? tv->nodes[i].parent_node : 0;

}

// [=]===^=[ mkgui_treeview_node_count ]=============================[=]
MKGUI_API uint32_t mkgui_treeview_node_count(struct mkgui_window *win, uint32_t widget_id) {
	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	return tv ? tv->node_count : 0;
}

// [=]===^=[ mkgui_treeview_scroll_to ]==============================[=]
MKGUI_API void mkgui_treeview_scroll_to(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	int32_t widx = find_widget_idx(win, widget_id);
	if(widx < 0) {
		return;
	}
	treeview_rebuild_visible(tv);
	int32_t row = treeview_row_of(tv, tv_idx_find(tv, node_id));

	if(row >= 0) {
		int32_t rh = win->rects[widx].h;
		int32_t node_y = row * win->row_height;

		if(node_y < tv->scroll_y) {
			tv->scroll_y = node_y;

		}

		if(node_y + win->row_height > tv->scroll_y + rh) {
			tv->scroll_y = node_y + win->row_height - rh;

		}

		dirty_widget(win, (uint32_t)widx);

	}
}
