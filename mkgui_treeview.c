// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#define MKGUI_TREE_INDENT_PX 18
#define MKGUI_TREE_ARROW_SIZE_PX 6
#define MKGUI_TREE_PAD_PX 4
#define MKGUI_TREE_ICON_GAP_PX 2

// [=]===^=[ tv_dfs_visit ]========================================[=]
static void tv_dfs_visit(struct mkgui_treeview_data *tv, uint32_t parent_id, struct mkgui_treeview_node *out, uint32_t *pos) {
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].parent_node == parent_id) {
			out[(*pos)++] = tv->nodes[i];
			if(tv->nodes[i].has_children) {
				tv_dfs_visit(tv, tv->nodes[i].id, out, pos);
			}
		}
	}
}

// [=]===^=[ tv_reorder_dfs ]======================================[=]
static void tv_reorder_dfs(struct mkgui_treeview_data *tv) {
	if(!tv->order_dirty || tv->node_count == 0) {
		return;
	}
	tv->order_dirty = 0;
	struct mkgui_treeview_node *tmp = (struct mkgui_treeview_node *)malloc(tv->node_count * sizeof(struct mkgui_treeview_node));
	if(!tmp) {
		return;
	}
	uint32_t pos = 0;
	tv_dfs_visit(tv, 0, tmp, &pos);
	memcpy(tv->nodes, tmp, pos * sizeof(struct mkgui_treeview_node));
	tv->node_count = pos;
	free(tmp);
}

// [=]===^=[ tv_idx_build ]=======================================[=]
static void tv_idx_build(struct mkgui_treeview_data *tv) {
	tv_reorder_dfs(tv);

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
		uint32_t h = (tv->nodes[i].id * 2654435761u) & (tv->node_index_cap - 1);

		while(tv->node_index[h] != UINT32_MAX) {
			h = (h + 1) & (tv->node_index_cap - 1);

		}

		tv->node_index[h] = i;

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

// [=]===^=[ treeview_node_depth ]================================[=]
static uint32_t treeview_node_depth(struct mkgui_treeview_data *tv, uint32_t node_idx) {
	uint32_t depth = 0;
	uint32_t parent = tv->nodes[node_idx].parent_node;

	while(parent != 0) {
		uint32_t pi = tv_idx_find(tv, parent);

		if(pi == UINT32_MAX) {
			break;

		}

		parent = tv->nodes[pi].parent_node;
		++depth;

	}

	return depth;

}

// [=]===^=[ treeview_node_visible ]==============================[=]
static uint32_t treeview_node_visible(struct mkgui_treeview_data *tv, uint32_t node_idx) {
	uint32_t parent = tv->nodes[node_idx].parent_node;

	while(parent != 0) {
		uint32_t pi = tv_idx_find(tv, parent);

		if(pi == UINT32_MAX) {
			break;

		}

		if(!tv->nodes[pi].expanded) {
			return 0;

		}

		parent = tv->nodes[pi].parent_node;

	}

	return 1;

}

// [=]===^=[ treeview_is_last_visible_child ]======================[=]
static uint32_t treeview_is_last_visible_child(struct mkgui_treeview_data *tv, uint32_t node_idx) {
	uint32_t parent = tv->nodes[node_idx].parent_node;
	for(uint32_t i = node_idx + 1; i < tv->node_count; ++i) {
		if(tv->nodes[i].parent_node == parent && treeview_node_visible(tv, i)) {
			return 0;
		}
	}
	return 1;
}

// [=]===^=[ treeview_anchor_capture ]============================================================[=]
static struct mkgui_treeview_anchor treeview_anchor_capture(struct mkgui_window *win, struct mkgui_treeview_data *tv) {
	struct mkgui_treeview_anchor anchor = {0};
	uint32_t row = (uint32_t)(tv->scroll_y / win->row_height);

	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(treeview_node_visible(tv, i)) {
			if(!row) {
				anchor.node_id = tv->nodes[i].id;
				anchor.pixel = tv->scroll_y % win->row_height;
				break;

			}

			--row;

		}
	}

	return anchor;

}

// [=]===^=[ treeview_anchor_restore ]============================================================[=]
static void treeview_anchor_restore(struct mkgui_window *win, struct mkgui_treeview_data *tv, struct mkgui_treeview_anchor anchor) {
	uint32_t row = 0;

	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(treeview_node_visible(tv, i)) {
			if(tv->nodes[i].id == anchor.node_id) {
				tv->scroll_y = (int32_t)row * win->row_height + anchor.pixel;
				return;

			}

			++row;

		}
	}
}

// [=]===^=[ treeview_subtree_end ]============================================================[=]
static uint32_t treeview_subtree_end(struct mkgui_treeview_data *tv, uint32_t node) {
	uint32_t depth = treeview_node_depth(tv, node);
	uint32_t end = node + 1;

	while(end < tv->node_count && treeview_node_depth(tv, end) > depth) {
		++end;

	}

	return end;

}

// [=]===^=[ treeview_refresh_children ]============================================================[=]
static void treeview_refresh_children(struct mkgui_treeview_data *tv, uint32_t node_id) {
	if(node_id) {
		uint32_t parent = tv_idx_find(tv, node_id);
		tv->nodes[parent].has_children = 0;

		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if(tv->nodes[i].parent_node == node_id) {
				tv->nodes[parent].has_children = 1;
				break;

			}
		}
	}
}

// [=]===^=[ render_treeview ]====================================[=]
static void render_treeview(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	uint32_t frame_bg = disabled_blend(win->theme.input_bg, win->theme.bg, disabled);
	uint32_t frame_border = disabled_blend(focused ? win->theme.highlight : win->theme.widget_border, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_SUNKEN, rx, ry, rw, rh, frame_bg, frame_border);
	struct mkgui_treeview_data *tv = find_treeview_data(win, w->id);

	if(!tv) {
		return;

	}

	tv_idx_build(tv);
	int32_t tree_indent = sc(win, MKGUI_TREE_INDENT_PX);
	int32_t arrow_size = sc(win, MKGUI_TREE_ARROW_SIZE_PX);
	int32_t tree_pad = sc(win, MKGUI_TREE_PAD_PX);
	int32_t icon_gap = sc(win, MKGUI_TREE_ICON_GAP_PX);
	int32_t clip_top = ry + 1;
	int32_t clip_bottom = ry + rh - 1;
	int32_t view_h = rh - 2;
	uint32_t vis_count = 0;

	for(uint32_t vi = 0; vi < tv->node_count; ++vi) {
		if(treeview_node_visible(tv, vi)) {
			++vis_count;

		}
	}

	int32_t max_scroll = (int32_t)vis_count * win->row_height - view_h;

	if(max_scroll < 0) {
		max_scroll = 0;

	}

	if(tv->scroll_y < 0) {
		tv->scroll_y = 0;

	}

	if(tv->scroll_y > max_scroll) {
		tv->scroll_y = max_scroll;

	}

	int32_t draw_y = ry + 1 - tv->scroll_y;
	uint32_t line_active[32] = {0};
	uint32_t line_color = shade_color(win->theme.widget_border, 20);

	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(!treeview_node_visible(tv, i)) {
			continue;

		}

		int32_t row_y = draw_y;
		int32_t row_end = draw_y + win->row_height;
		draw_y += win->row_height;
		uint32_t depth = treeview_node_depth(tv, i);
		uint32_t is_last = treeview_is_last_visible_child(tv, i);

		if(depth > 0 && depth <= 32) {
			if(is_last) {
				line_active[depth - 1] = 0;

			} else {
				line_active[depth - 1] = 1;

			}
		}

		if(tv->nodes[i].has_children && tv->nodes[i].expanded && depth < 32) {
			line_active[depth] = 1;

		}

		if(row_end <= clip_top || row_y >= clip_bottom) {
			continue;

		}

		int32_t indent = (int32_t)depth * tree_indent;

		if(depth > 0) {
			for(uint32_t d = 0; d + 1 < depth; ++d) {
				if(d < 32 && line_active[d]) {
					int32_t lx = rx + tree_pad + (int32_t)d * tree_indent + tree_indent / 2;
					draw_vline(win->pixels, win->win_w, win->win_h, lx, row_y, win->row_height, line_color);

				}
			}

			int32_t lx = rx + tree_pad + (int32_t)(depth - 1) * tree_indent + tree_indent / 2;
			int32_t cy = row_y + win->row_height / 2;

			if(is_last) {
				draw_vline(win->pixels, win->win_w, win->win_h, lx, row_y, win->row_height / 2 + 1, line_color);

			} else {
				draw_vline(win->pixels, win->win_w, win->win_h, lx, row_y, win->row_height, line_color);

			}

			int32_t hlen = tv->nodes[i].has_children ? tree_indent / 2 - 1 : tree_indent + tree_indent / 2 - sc(win, 4) - 1;
			draw_hline(win->pixels, win->win_w, win->win_h, lx + 1, cy, hlen, line_color);

		}

		if((int32_t)tv->nodes[i].id == tv->selected_node) {
			int32_t dy = row_y < clip_top ? clip_top : row_y;
			int32_t de = row_end > clip_bottom ? clip_bottom : row_end;
			draw_rect_fill(win->pixels, win->win_w, win->win_h, rx + 1, dy, rw - 2, de - dy, win->theme.selection);

		}

		if(tv->nodes[i].has_children) {
			int32_t ax = rx + tree_pad + indent;
			int32_t ay = row_y + win->row_height / 2;

			if(ay >= clip_top && ay < clip_bottom) {
				int32_t as = arrow_size;

				if(tv->nodes[i].expanded) {
					draw_triangle_aa(win->pixels, win->win_w, win->win_h, ax, ay - as / 2, ax + as, ay - as / 2, ax + as / 2, ay + as / 2, win->theme.text);

				} else {
					draw_triangle_aa(win->pixels, win->win_w, win->win_h, ax, ay - as / 2, ax + as, ay, ax, ay + as / 2, win->theme.text);

				}
			}
		}

		int32_t text_x = rx + tree_pad + indent + tree_indent;

		if(tv->nodes[i].icon_idx >= 0 && tv->nodes[i].icon_idx < (int32_t)icon_count) {
			int32_t ti = tv->nodes[i].icon_idx;
			int32_t iy = row_y + (win->row_height - icons[ti].h) / 2;
			draw_icon(win->pixels, win->win_w, win->win_h, &icons[ti], text_x, iy, rx + 1, clip_top, rx + rw - 1, clip_bottom);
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

		int32_t text_right = rx + rw - 1 - tree_pad;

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

				if(left < rx + 1) {
					left = rx + 1;

				}

				if(bottom > top && text_right > left) {
					draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, left, top, text_right - left, bottom - top, background, sc(win, 4));

				}
			}

			if(ty >= clip_top && ty + win->font_height <= clip_bottom) {
				push_text_clip(text_right - badge_width - padding, ty, node->badge, badge_color, rx + 1, clip_top, text_right, clip_bottom);

			}

			text_right = left - tree_pad;

		}

		if(ty >= clip_top && ty + win->font_height <= clip_bottom && text_right > text_x) {
			if(!(win->cell_edit.active && win->cell_edit.widget_id == w->id && win->cell_edit.row == (int32_t)node->id)) {
				struct mkgui_text_style style = {0, node->text_style & MKGUI_TREEVIEW_NODE_BOLD ? MKGUI_FONT_BOLD : 0};
				struct mkgui_text_layout *layout = text_layout_styled(win->font, node->label, (uint32_t)strlen(node->label), &style, 1);

				if(layout) {
					push_text_layout_clip(text_x, ty, win->font, layout, color, rx + 1, clip_top, text_right, clip_bottom);
					text_layout_release(layout);

				}
			}
		}
	}

	if(tv->drag_active && tv->drag_target >= 0 && (uint32_t)tv->drag_target < tv->node_count) {
		uint32_t depth = treeview_node_depth(tv, (uint32_t)tv->drag_target);
		int32_t indent = (int32_t)depth * tree_indent + tree_indent + tree_pad;
		int32_t vis = 0;

		for(uint32_t i = 0; i < (uint32_t)tv->drag_target; ++i) {
			if(treeview_node_visible(tv, i)) {
				++vis;

			}
		}

		if(treeview_node_visible(tv, (uint32_t)tv->drag_target)) {
			int32_t dot_sz = sc(win, 5);
			int32_t line_y;

			if(tv->drag_pos == 0) {
				line_y = ry + 1 - tv->scroll_y + vis * win->row_height;

			} else if(tv->drag_pos == 2) {
				indent = (int32_t)(depth + 1) * tree_indent + tree_indent + tree_pad;
				line_y = ry + 1 - tv->scroll_y + vis * win->row_height + win->row_height / 2;

			} else {
				line_y = ry + 1 - tv->scroll_y + (vis + 1) * win->row_height;

			}

			if(line_y >= clip_top && line_y < clip_bottom) {
				draw_hline(win->pixels, win->win_w, win->win_h, rx + indent, line_y, rw - indent - 2, win->theme.accent);
				draw_hline(win->pixels, win->win_w, win->win_h, rx + indent, line_y - 1, rw - indent - 2, win->theme.accent);
				draw_rect_fill(win->pixels, win->win_w, win->win_h, rx + indent - 2, line_y - 2, dot_sz, dot_sz, win->theme.accent);

			}
		}
	}
}

// [=]===^=[ treeview_visible_count ]=============================[=]
static uint32_t treeview_visible_count(struct mkgui_treeview_data *tv) {
	tv_idx_build(tv);
	uint32_t count = 0;
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(treeview_node_visible(tv, i)) {
			++count;
		}
	}
	return count;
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
	int32_t content_h = (int32_t)treeview_visible_count(tv) * win->row_height;
	int32_t view_h = win->rects[idx].h - 2;
	int32_t max_scroll = content_h - view_h;
	if(max_scroll < 0) {
		max_scroll = 0;
	}

	if(tv->scroll_y < 0) {
		tv->scroll_y = 0;
	}

	if(tv->scroll_y > max_scroll) {
		tv->scroll_y = max_scroll;
	}
}

// [=]===^=[ treeview_row_hit ]===================================[=]
static int32_t treeview_row_hit(struct mkgui_window *win, uint32_t widget_idx, int32_t my) {
	struct mkgui_widget *w = &win->widgets[widget_idx];
	struct mkgui_treeview_data *tv = find_treeview_data(win, w->id);
	if(!tv) {
		return -1;
	}

	tv_idx_build(tv);
	int32_t ry = win->rects[widget_idx].y;
	int32_t local_y = my - ry - 1 + tv->scroll_y;
	int32_t vis_row = local_y / win->row_height;

	int32_t count = 0;
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(!treeview_node_visible(tv, i)) {
			continue;
		}

		if(count == vis_row) {
			return (int32_t)i;
		}
		++count;
	}
	return -1;
}

// [=]===^=[ treeview_arrow_hit ]=================================[=]
static uint32_t treeview_arrow_hit(struct mkgui_window *win, uint32_t widget_idx, int32_t mx, int32_t node_idx) {
	struct mkgui_widget *w = &win->widgets[widget_idx];
	struct mkgui_treeview_data *tv = find_treeview_data(win, w->id);
	if(!tv || node_idx < 0 || (uint32_t)node_idx >= tv->node_count) {
		return 0;
	}

	if(!tv->nodes[node_idx].has_children) {
		return 0;
	}
	tv_idx_build(tv);
	int32_t tree_indent = sc(win, MKGUI_TREE_INDENT_PX);
	int32_t tree_pad = sc(win, MKGUI_TREE_PAD_PX);
	uint32_t depth = treeview_node_depth(tv, (uint32_t)node_idx);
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
	struct mkgui_treeview_data *tv = find_treeview_data(win, hw->id);
	if(!tv) {
		return 0;
	}
	if(treeview_arrow_hit(win, idx, win->mouse_x, node_idx) && tv->nodes[node_idx].has_children) {
		tv->nodes[node_idx].expanded = !tv->nodes[node_idx].expanded;
		dirty_all(win);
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
	uint32_t was_selected = (tv->selected_node == node_id);
	win->dblclick_id = hw->id;
	win->dblclick_row = node_id;
	win->dblclick_time = now_ms;
	tv->selected_node = node_id;
	tv->drag_source = node_idx;
	tv->drag_target = -1;
	tv->drag_pos = 0;
	tv->drag_active = 0;
	tv->drag_start_y = win->mouse_y;
	dirty_widget(win, idx);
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
	tv_idx_build(tv);

	switch(ks) {
	case MKGUI_KEY_UP: {
		int32_t prev = -1;
		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if(!treeview_node_visible(tv, i)) {
				continue;
			}

			if((int32_t)tv->nodes[i].id == tv->selected_node) {
				break;
			}
			prev = (int32_t)i;
		}

		if(prev >= 0) {
			tv->selected_node = (int32_t)tv->nodes[prev].id;
			dirty_all(win);
			treeview_clamp_scroll(win, win->focus_id);
			ev->type = MKGUI_EVENT_TREEVIEW_SELECT;
			ev->id = win->focus_id;
			ev->value = tv->selected_node;
			return 1;
		}
	} break;

	case MKGUI_KEY_DOWN: {
		uint32_t found = 0;
		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if(!treeview_node_visible(tv, i)) {
				continue;
			}

			if(found) {
				tv->selected_node = (int32_t)tv->nodes[i].id;
				dirty_all(win);
				treeview_clamp_scroll(win, win->focus_id);
				ev->type = MKGUI_EVENT_TREEVIEW_SELECT;
				ev->id = win->focus_id;
				ev->value = tv->selected_node;
				return 1;
			}

			if((int32_t)tv->nodes[i].id == tv->selected_node) {
				found = 1;
			}
		}
	} break;

	case MKGUI_KEY_RIGHT: {
		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if((int32_t)tv->nodes[i].id == tv->selected_node && tv->nodes[i].has_children && !tv->nodes[i].expanded) {
				tv->nodes[i].expanded = 1;
				dirty_all(win);
				ev->type = MKGUI_EVENT_TREEVIEW_EXPAND;
				ev->id = win->focus_id;
				ev->value = tv->selected_node;
				return 1;
			}
		}
	} break;

	case MKGUI_KEY_PAGE_UP:
	case MKGUI_KEY_PAGE_DOWN:
	case MKGUI_KEY_HOME:
	case MKGUI_KEY_END: {
		uint32_t vis_idx = 0;
		uint32_t vis_total = 0;
		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if(!treeview_node_visible(tv, i)) {
				continue;
			}

			if((int32_t)tv->nodes[i].id == tv->selected_node) {
				vis_idx = vis_total;
			}
			++vis_total;
		}

		if(vis_total == 0) {
			return 0;
		}
		int32_t idx = find_widget_idx(win, win->focus_id);
		int32_t page = idx >= 0 ? (win->rects[idx].h - 2) / win->row_height : 10;
		if(page < 1) {
			page = 1;
		}
		int32_t target = (int32_t)vis_idx;
		if(ks == MKGUI_KEY_PAGE_UP) {
			target -= page;
		} else if(ks == MKGUI_KEY_PAGE_DOWN) {
			target += page;
		} else if(ks == MKGUI_KEY_HOME) {
			target = 0;
		} else {
			target = (int32_t)vis_total - 1;
		}

		if(target < 0) {
			target = 0;
		}

		if(target >= (int32_t)vis_total) {
			target = (int32_t)vis_total - 1;
		}
		uint32_t vis_cur = 0;
		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if(!treeview_node_visible(tv, i)) {
				continue;
			}

			if((int32_t)vis_cur == target) {
				tv->selected_node = (int32_t)tv->nodes[i].id;
				dirty_all(win);
				treeview_clamp_scroll(win, win->focus_id);
				ev->type = MKGUI_EVENT_TREEVIEW_SELECT;
				ev->id = win->focus_id;
				ev->value = tv->selected_node;
				return 1;
			}
			++vis_cur;
		}
	} break;

	case MKGUI_KEY_LEFT: {
		for(uint32_t i = 0; i < tv->node_count; ++i) {
			if((int32_t)tv->nodes[i].id == tv->selected_node) {
				if(tv->nodes[i].has_children && tv->nodes[i].expanded) {
					tv->nodes[i].expanded = 0;
					dirty_all(win);
					ev->type = MKGUI_EVENT_TREEVIEW_COLLAPSE;
					ev->id = win->focus_id;
					ev->value = tv->selected_node;
					return 1;

				} else if(tv->nodes[i].parent_node != 0) {
					tv->selected_node = (int32_t)tv->nodes[i].parent_node;
					dirty_all(win);
					treeview_clamp_scroll(win, win->focus_id);
					ev->type = MKGUI_EVENT_TREEVIEW_SELECT;
					ev->id = win->focus_id;
					ev->value = tv->selected_node;
					return 1;
				}
				break;
			}
		}
	} break;

	default: {
	} break;
	}

	return 0;
}

// [=]===^=[ mkgui_treeview_setup ]============================================================[=]
MKGUI_API void mkgui_treeview_setup(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, id);

	if(tv) {
		struct mkgui_treeview_node *nodes = calloc(256, sizeof(*nodes));

		if(nodes) {
			free(tv->nodes);
			tv->nodes = nodes;
			tv->node_cap = 256;
			tv->node_count = 0;
			tv->order_dirty = 0;
			tv->selected_node = -1;
			tv->scroll_y = 0;
			tv->drag_source = -1;
			tv->drag_target = -1;
			tv->drag_active = 0;

			if(tv->node_index_cap) {
				memset(tv->node_index, 0xff, (size_t)tv->node_index_cap * sizeof(*tv->node_index));

			}

			dirty_all(win);

		} else {
			fprintf(stderr, "mkgui: cannot allocate treeview nodes\n");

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

	tv_idx_build(tv);
	uint32_t parent = parent_node ? tv_idx_find(tv, parent_node) : UINT32_MAX;
	uint32_t before = before_node ? tv_idx_find(tv, before_node) : UINT32_MAX;

	if(tv_idx_find(tv, node_id) != UINT32_MAX || (parent_node && parent == UINT32_MAX) || (before_node && (before == UINT32_MAX || tv->nodes[before].parent_node != parent_node))) {
		return 0;

	}

	struct mkgui_treeview_anchor anchor = treeview_anchor_capture(win, tv);
	uint32_t at = before_node ? before : (parent_node ? treeview_subtree_end(tv, parent) : tv->node_count);

	if(tv->node_count == tv->node_cap) {
		if(tv->node_cap > UINT32_MAX / 2) {
			return 0;

		}

		uint32_t capacity = tv->node_cap * 2;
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

	if(parent_node) {
		if(parent >= at) {
			++parent;

		}

		tv->nodes[parent].has_children = 1;

	}

	tv_idx_build(tv);
	treeview_anchor_restore(win, tv, anchor);
	dirty_widget_id(win, widget_id);
	return node_id;

}

// [=]===^=[ mkgui_treeview_add ]============================================================[=]
MKGUI_API uint32_t mkgui_treeview_add(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, const char *label) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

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

	tv_idx_build(tv);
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
	uint32_t old_parent = tv->nodes[source].parent_node;
	memcpy(subtree, tv->nodes + source, (size_t)count * sizeof(*subtree));
	subtree[0].parent_node = parent_node;
	memmove(tv->nodes + source, tv->nodes + end, (size_t)(tv->node_count - end) * sizeof(*tv->nodes));

	if(destination > source) {
		destination -= count;

	}

	memmove(tv->nodes + destination + count, tv->nodes + destination, (size_t)(tv->node_count - count - destination) * sizeof(*tv->nodes));
	memcpy(tv->nodes + destination, subtree, (size_t)count * sizeof(*subtree));
	free(subtree);
	tv_idx_build(tv);
	treeview_refresh_children(tv, old_parent);
	treeview_refresh_children(tv, parent_node);
	treeview_anchor_restore(win, tv, anchor);
	dirty_widget_id(win, widget_id);
	return 1;

}

// [=]===^=[ mkgui_treeview_set_node_style ]============================================================[=]
MKGUI_API void mkgui_treeview_set_node_style(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t text_color, uint32_t text_style) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(tv) {
		tv_idx_build(tv);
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
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(tv) {
		tv_idx_build(tv);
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
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, -1);
	struct mkgui_treeview_data *tv = find_treeview_data(win, id);
	return tv ? tv->selected_node : -1;
}

// [=]===^=[ mkgui_treeview_select ]==============================[=]
MKGUI_API void mkgui_treeview_select(struct mkgui_window *win, uint32_t widget_id, int32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	tv->selected_node = node_id;
	dirty_all(win);
}

// [=]===^=[ mkgui_treeview_remove ]============================================================[=]
MKGUI_API void mkgui_treeview_remove(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(tv) {
		tv_idx_build(tv);
		uint32_t source = tv_idx_find(tv, node_id);

		if(source != UINT32_MAX) {
			struct mkgui_treeview_anchor anchor = treeview_anchor_capture(win, tv);
			uint32_t end = treeview_subtree_end(tv, source);
			uint32_t parent = tv->nodes[source].parent_node;

			for(uint32_t i = source; i < end; ++i) {
				if((int32_t)tv->nodes[i].id == tv->selected_node) {
					tv->selected_node = -1;

				}
			}

			memmove(tv->nodes + source, tv->nodes + end, (size_t)(tv->node_count - end) * sizeof(*tv->nodes));
			tv->node_count -= end - source;
			tv_idx_build(tv);
			treeview_refresh_children(tv, parent);
			treeview_anchor_restore(win, tv, anchor);
			dirty_widget_id(win, widget_id);

		}
	}
}

// [=]===^=[ mkgui_treeview_clear ]=================================[=]
MKGUI_API void mkgui_treeview_clear(struct mkgui_window *win, uint32_t widget_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);

	if(!tv) {
		return;

	}

	tv->node_count = 0;
	tv->order_dirty = 0;

	if(tv->node_index_cap) {
		memset(tv->node_index, 0xff, (size_t)tv->node_index_cap * sizeof(*tv->node_index));

	}

	tv->selected_node = -1;
	tv->scroll_y = 0;
	tv->drag_source = -1;
	tv->drag_target = -1;
	tv->drag_active = 0;
	dirty_all(win);

}

// [=]===^=[ mkgui_treeview_set_label ]=============================[=]
MKGUI_API void mkgui_treeview_set_label(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *label) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	if(!label) {
		label = "";
	}
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].id == node_id) {
			strncpy(tv->nodes[i].label, label, MKGUI_MAX_TEXT - 1);
			tv->nodes[i].label[MKGUI_MAX_TEXT - 1] = '\0';
			dirty_all(win);
			return;
		}
	}
}

// [=]===^=[ mkgui_treeview_get_label ]=============================[=]
MKGUI_API const char *mkgui_treeview_get_label(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK_VAL(win, "");
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return "";
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].id == node_id) {
			return tv->nodes[i].label;
		}
	}
	return "";
}

// [=]===^=[ mkgui_treeview_expand ]================================[=]
MKGUI_API void mkgui_treeview_expand(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].id == node_id) {
			tv->nodes[i].expanded = 1;
			dirty_all(win);
			return;
		}
	}
}

// [=]===^=[ mkgui_treeview_collapse ]==============================[=]
MKGUI_API void mkgui_treeview_collapse(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].id == node_id) {
			tv->nodes[i].expanded = 0;
			dirty_all(win);
			return;
		}
	}
}

// [=]===^=[ mkgui_treeview_is_expanded ]============================[=]
MKGUI_API uint32_t mkgui_treeview_is_expanded(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return 0;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].id == node_id) {
			return tv->nodes[i].expanded;
		}
	}
	return 0;
}

// [=]===^=[ mkgui_treeview_expand_all ]=============================[=]
MKGUI_API void mkgui_treeview_expand_all(struct mkgui_window *win, uint32_t widget_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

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
	dirty_all(win);
}

// [=]===^=[ mkgui_treeview_collapse_all ]============================[=]
MKGUI_API void mkgui_treeview_collapse_all(struct mkgui_window *win, uint32_t widget_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK(win);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		tv->nodes[i].expanded = 0;
	}
	dirty_all(win);
}

// [=]===^=[ mkgui_treeview_get_parent ]=============================[=]
MKGUI_API uint32_t mkgui_treeview_get_parent(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_treeview_data *tv = find_treeview_data(win, widget_id);
	if(!tv) {
		return 0;
	}
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(tv->nodes[i].id == node_id) {
			return tv->nodes[i].parent_node;
		}
	}
	return 0;
}

// [=]===^=[ mkgui_treeview_node_count ]=============================[=]
MKGUI_API uint32_t mkgui_treeview_node_count(struct mkgui_window *win, uint32_t widget_id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, widget_id);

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
	uint32_t vis_row = 0;
	for(uint32_t i = 0; i < tv->node_count; ++i) {
		if(!treeview_node_visible(tv, i)) {
			continue;
		}

		if(tv->nodes[i].id == node_id) {
			int32_t rh = win->rects[widx].h;
			int32_t node_y = (int32_t)vis_row * win->row_height;
			if(node_y < tv->scroll_y) {
				tv->scroll_y = node_y;
			}

			if(node_y + win->row_height > tv->scroll_y + rh) {
				tv->scroll_y = node_y + win->row_height - rh;
			}
			dirty_all(win);
			return;
		}
		++vis_row;
	}
}
