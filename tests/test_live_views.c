// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#ifndef _WIN32
#define _GNU_SOURCE
#endif

#include <stdint.h>
#include <stdlib.h>

static uint32_t fail_heap;

// [=]===^=[ live_malloc ]======================================================================[=]
static void *live_malloc(size_t size) {
	if(fail_heap && --fail_heap == 0) {
		return NULL;

	}

	return malloc(size);

}

// [=]===^=[ live_calloc ]======================================================================[=]
static void *live_calloc(size_t count, size_t size) {
	if(fail_heap && --fail_heap == 0) {
		return NULL;

	}

	return calloc(count, size);

}

// [=]===^=[ live_realloc ]=====================================================================[=]
static void *live_realloc(void *memory, size_t size) {
	if(fail_heap && --fail_heap == 0) {
		return NULL;

	}

	return realloc(memory, size);

}

#define malloc live_malloc
#define calloc live_calloc
#define realloc live_realloc
#include "../mkgui.c"
#undef malloc
#undef calloc
#undef realloc
#include "test_frame.h"

struct live_record {
	int32_t pid;
	int32_t nice;
	double cpu;
};

struct live_state {
	struct mkgui_window *win;
	uint32_t comparisons;
	uint32_t text_calls;
	char text[2048];
};

struct column_width_case {
	float scale;
	int32_t requested;
	int32_t expected;
};

static uint32_t checks;
static uint32_t failures;
static struct live_state state;
static char long_text[70001];

// [=]===^=[ check ]============================================================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		++failures;

	}
}

// [=]===^=[ compare_records ]==================================================================[=]
static int32_t compare_records(uint32_t first, uint32_t second, uint32_t col, void *userdata) {
	struct live_state *data = userdata;
	struct live_record *a = mkgui_treelist_get_userdata(data->win, 3, first);
	struct live_record *b = mkgui_treelist_get_userdata(data->win, 3, second);
	double x = col == 0 ? a->pid : (col == 1 ? a->cpu : a->nice);
	double y = col == 0 ? b->pid : (col == 1 ? b->cpu : b->nice);

	++data->comparisons;
	return x < y ? INT32_MIN : (x > y ? INT32_MAX : 0);

}

// [=]===^=[ list_text ]========================================================================[=]
static const char *list_text(uint32_t row, uint32_t col, void *userdata) {
	struct live_state *data = userdata;

	++data->text_calls;

	if(col == 0) {
		return row == 0 ? data->text : "row";

	}

	return col == 1 ? "12.75" : NULL;

}

// [=]===^=[ bounded_text ]=====================================================================[=]
static void bounded_text(uint32_t row, uint32_t col, char *buffer, uint32_t size, void *userdata) {
	snprintf(buffer, size, "fallback");

}

// [=]===^=[ list_style ]=======================================================================[=]
static void list_style(uint32_t row, uint32_t col, struct mkgui_cell_style *style, void *userdata) {
	if(col == MKGUI_CELL_ROW) {
		style->text_color = 0xffee7733u;
		style->background = 0xff18324au;

	} else if(col == 1) {
		style->text_color = 0xff55dd99u;
		style->background = 0xff432156u;

	}
}

// [=]===^=[ test_tree_mutation ]===============================================================[=]
static void test_tree_mutation(struct mkgui_window *win) {
	struct mkgui_column columns[] = { { "Command", 240, MKGUI_CELL_TEXT }, { "CPU", 100, MKGUI_CELL_TEXT }, { "Nice", 100, MKGUI_CELL_TEXT } };
	const char *cells[] = { "unchanged command", "12.50", "-2" };

	mkgui_treelist_setup(win, 3, 3, columns);
	uint32_t root = mkgui_treelist_add(win, 3, 0, cells, NULL);
	uint32_t child = mkgui_treelist_add(win, 3, root, cells, NULL);
	uint32_t grandchild = mkgui_treelist_add(win, 3, child, cells, NULL);
	uint32_t other = mkgui_treelist_add(win, 3, 0, cells, NULL);
	struct mkgui_treelist_data *tl = find_treelist_data(win, 3);

	check(root && child && grandchild && other, "create process hierarchy");
	mkgui_treelist_expand_all(win, 3);
	mkgui_treelist_set_selected(win, 3, (int32_t)grandchild);
	treelist_rebuild_visible(tl);
	char *original = (char *)mkgui_treelist_get_cell(win, 3, child, 0);
	char *numeric = (char *)mkgui_treelist_get_cell(win, 3, child, 1);

	check(mkgui_treelist_set_cell(win, 3, child, 1, "9.25"), "update numeric cell");
	check(numeric == mkgui_treelist_get_cell(win, 3, child, 1), "short update reuses storage");
	check(original == mkgui_treelist_get_cell(win, 3, child, 0) && strcmp(original, "unchanged command") == 0, "numeric update preserves command storage");
	check(mkgui_treelist_get_selected(win, 3) == (int32_t)grandchild && mkgui_treelist_is_expanded(win, 3, root), "cell update preserves view state");
	check(mkgui_treelist_set_cell(win, 3, child, 1, "1234567890.125"), "grow one cell independently");
	check(strcmp(mkgui_treelist_get_cell(win, 3, child, 1), "1234567890.125") == 0 && original == mkgui_treelist_get_cell(win, 3, child, 0), "growth retains unrelated strings");
	check(mkgui_treelist_set_cell(win, 3, child, 1, mkgui_treelist_get_cell(win, 3, child, 1) + 1), "overlapping cell update");
	check(strcmp(mkgui_treelist_get_cell(win, 3, child, 1), "234567890.125") == 0, "overlapping text copied correctly");
	check(!mkgui_treelist_move(win, 3, root, grandchild, 0), "reject ancestor cycle");
	check(!mkgui_treelist_move(win, 3, root, root, 0), "reject self parent");
	check(!mkgui_treelist_move(win, 3, child, other, grandchild), "reject sibling under wrong parent");
	check(!mkgui_treelist_move(win, 3, child, UINT32_MAX, 0), "reject missing parent");
	check(mkgui_treelist_move(win, 3, child, other, 0), "move complete subtree");
	check(mkgui_treelist_get_parent(win, 3, child) == other && mkgui_treelist_get_parent(win, 3, grandchild) == child, "subtree retains child relationships");
	check(!tl->nodes[root - 1].has_children && tl->nodes[other - 1].has_children, "old and new parent disclosure updated");
	check(mkgui_treelist_get_selected(win, 3) == (int32_t)grandchild && mkgui_treelist_is_expanded(win, 3, child), "move preserves selection and expansion");
	check(mkgui_treelist_move(win, 3, child, 0, root), "move subtree before root sibling");
	check(tl->root_first == child - 1 && tl->nodes[grandchild - 1].depth == 1, "root reorder updates descendant depth");
	check(mkgui_treelist_move(win, 3, child, 0, child), "moving before self is a no-op");
	check(!mkgui_treelist_add(win, 3, UINT32_MAX, cells, NULL), "reject adding to missing parent");
	int32_t selected[] = { (int32_t)grandchild, (int32_t)root, (int32_t)grandchild };

	check(mkgui_treelist_set_multi_sel(win, 3, selected, 3, (int32_t)grandchild), "restore tree multiselection");
	check(mkgui_treelist_remove(win, 3, child), "remove subtree");
	check(mkgui_treelist_node_count(win, 3) == 2 && !mkgui_treelist_get_cell(win, 3, grandchild, 0), "remove deletes descendants");
	check(mkgui_treelist_get_selected(win, 3) == -1 && tl->multi_sel_count == 1 && selection_items(&tl->multi_sel)[0] == (int32_t)root, "remove prunes selected descendants only");
	check(!mkgui_treelist_set_multi_sel(win, 3, selected, 3, (int32_t)grandchild) && tl->multi_sel_count == 1 && selection_items(&tl->multi_sel)[0] == (int32_t)root, "removed selection handles fail without changing surviving tags");
	check(!mkgui_treelist_remove(win, 3, child) && !mkgui_treelist_set_cell(win, 3, child, 0, "dead"), "reject edits to removed handles");
	uint32_t slots = tl->node_count;

	for(uint32_t i = 0; i < 32; ++i) {
		uint32_t transient = mkgui_treelist_add(win, 3, 0, cells, NULL);

		check(transient && mkgui_treelist_remove(win, 3, transient), "add/remove transient row");

	}

	check(tl->node_count == slots && mkgui_treelist_node_count(win, 3) == 2, "row churn reuses vacant slots");
	mkgui_treelist_clear(win, 3);
	memset(long_text, 'x', sizeof(long_text) - 1);
	const char *long_cells[] = { long_text, long_text, "tail" };
	uint32_t long_node = mkgui_treelist_add(win, 3, 0, long_cells, NULL);

	check(long_node && strlen(mkgui_treelist_get_cell(win, 3, long_node, 0)) == 70000, "retain long command without truncation");
	check(strlen(mkgui_treelist_get_cell(win, 3, long_node, 1)) == 70000 && strcmp(mkgui_treelist_get_cell(win, 3, long_node, 2), "tail") == 0, "cell offsets exceed 16 bits without corruption");
	mkgui_treelist_clear(win, 3);
	mkgui_treelist_begin_update(win, 3);
	root = mkgui_treelist_add(win, 3, 0, cells, NULL);
	uint32_t last = 0;

	for(uint32_t i = 0; i < 270; ++i) {
		last = mkgui_treelist_add(win, 3, root, cells, NULL);

	}

	mkgui_treelist_expand(win, 3, root);
	mkgui_treelist_end_update(win, 3);
	check(last && tl->node_cap >= 512 && tl->visible_count == 271 && mkgui_treelist_get_parent(win, 3, last) == root, "node-array growth preserves parent and sibling links");
	check(mkgui_treelist_remove(win, 3, root) && mkgui_treelist_node_count(win, 3) == 0, "remove subtree spanning node-array growth");
	mkgui_treelist_clear(win, 3);

}

// [=]===^=[ test_tree_sort_and_anchor ]========================================================[=]
static void test_tree_sort_and_anchor(struct mkgui_window *win) {
	struct mkgui_column columns[] = { { "PID", 160, MKGUI_CELL_TEXT }, { "CPU", 120, MKGUI_CELL_TEXT }, { "Nice", 100, MKGUI_CELL_TEXT } };
	const char *cells[] = { "formatted", "formatted", "formatted" };
	struct live_record records[] = { { 10, -2, 9.75 }, { 2, -20, 10.25 }, { 100, 19, 10.25 }, { 3, -1, 1.125 } };
	uint32_t handles[4];

	mkgui_treelist_setup(win, 3, 3, columns);

	for(uint32_t i = 0; i < 4; ++i) {
		handles[i] = mkgui_treelist_add(win, 3, 0, cells, &records[i]);

	}

	struct mkgui_treelist_data *tl = find_treelist_data(win, 3);

	mkgui_treelist_set_compare(win, 3, compare_records, &state);
	mkgui_treelist_set_sort(win, 3, 0, 1);
	treelist_rebuild_visible(tl);
	check(tl->visible[0] + 1 == handles[1] && tl->visible[3] + 1 == handles[2], "PID sort uses raw numeric key");
	mkgui_treelist_set_sort(win, 3, 2, 1);
	treelist_rebuild_visible(tl);
	check(tl->visible[0] + 1 == handles[1] && tl->visible[1] + 1 == handles[0], "signed nice values sort numerically");
	mkgui_treelist_set_sort(win, 3, 1, -1);
	treelist_rebuild_visible(tl);
	check(tl->visible[0] + 1 == handles[1] && tl->visible[1] + 1 == handles[2] && tl->visible[3] + 1 == handles[3], "fractional descending sort keeps insertion ties stable");
	mkgui_treelist_begin_update(win, 3);
	mkgui_treelist_begin_update(win, 3);
	state.comparisons = 0;
	records[3].cpu = 99.875;
	mkgui_treelist_set_sort(win, 3, 1, -1);
	mkgui_treelist_set_cell(win, 3, handles[0], 1, "new display");
	treelist_rebuild_visible(tl);
	check(state.comparisons == 0, "group defers sorting and visible rebuild");
	mkgui_treelist_end_update(win, 3);
	check(state.comparisons == 0 && tl->update_depth == 1, "inner group does not sort");
	mkgui_treelist_end_update(win, 3);
	check(state.comparisons && tl->visible[0] + 1 == handles[3] && !tl->dirty_sort, "outer group applies updated sort once");
	uint32_t comparisons = state.comparisons;
	uint32_t *sort_buffer = tl->sort_buffer;

	treelist_rebuild_visible(tl);
	check(state.comparisons == comparisons && tl->sort_buffer == sort_buffer, "completed group does not repeat sorting or scratch allocation");
	mkgui_treelist_set_compare(win, 3, NULL, NULL);
	mkgui_treelist_set_sort(win, 3, -1, 1);
	treelist_rebuild_visible(tl);

	for(uint32_t i = 0; i < 48; ++i) {
		mkgui_treelist_add(win, 3, 0, cells, NULL);

	}

	treelist_rebuild_visible(tl);
	tl->scroll_y = 12 * win->row_height + 3;
	uint32_t anchor = tl->visible[12] + 1;
	mkgui_treelist_set_selected(win, 3, (int32_t)anchor);
	mkgui_treelist_begin_update(win, 3);
	uint32_t added = mkgui_treelist_add(win, 3, 0, cells, NULL);

	check(mkgui_treelist_move(win, 3, added, 0, tl->root_first + 1), "insert before viewport");
	mkgui_treelist_end_update(win, 3);
	check(tl->visible[tl->scroll_y / win->row_height] + 1 == anchor && tl->scroll_y % win->row_height == 3, "group preserves top-node pixel offset");
	check(mkgui_treelist_get_selected(win, 3) == (int32_t)anchor, "group preserves selected handle");
	check(mkgui_treelist_remove(win, 3, added), "remove row above viewport");
	treelist_rebuild_visible(tl);
	check(tl->visible[tl->scroll_y / win->row_height] + 1 == anchor && tl->scroll_y % win->row_height == 3, "removal preserves surviving top node");
	mkgui_treelist_clear(win, 3);

}

// [=]===^=[ queue_pointer ]====================================================================[=]
static void queue_pointer(struct mkgui_window *win, uint32_t type, int32_t x, int32_t y) {
	struct mkwin_event pointer = { .type = type, .x = x, .y = y, .button = 1, .popup_idx = -1 };

#ifdef _WIN32
	evq_push(win->mkwin, &pointer);
#else
	mkwin_deferred_push(win->mkwin, &pointer);
#endif

}

// [=]===^=[ live_pointer ]=====================================================================[=]
static void live_pointer(struct mkgui_window *win, uint32_t type, int32_t x, int32_t y) {
	struct mkgui_event event;
	queue_pointer(win, type, x, y);

	while(mkgui_window_poll(win, &event)) {
	}
}

// [=]===^=[ test_edit_row_click ]==============================================================[=]
static void test_edit_row_click(struct mkgui_ctx *ctx, uint32_t type, uint32_t style, uint32_t select_event, int32_t (*selected)(struct mkgui_window *, uint32_t)) {
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Editable rows", "", 0, 320, 200, 0, 0, 0),
		MKGUI_W(type, 2, "", "", 1, 0, 0, 0, style, 0),
	};
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);
	check(win != NULL, "create editable view");

	if(!win) {
		return;

	}

	int32_t first = 0;
	int32_t height = win->row_height;
	int32_t header = 0;

	if(type == MKGUI_LISTVIEW) {
		struct mkgui_column column = { "Rows", 200, MKGUI_CELL_TEXT };
		mkgui_listview_setup(win, 2, 2, 1, &column, NULL, NULL);
		header = find_listv_data(win, 2)->header_height;

	} else if(type == MKGUI_TREEVIEW) {
		first = 100;
		mkgui_treeview_setup(win, 2);
		mkgui_treeview_add(win, 2, 100, 0, "One");
		mkgui_treeview_add(win, 2, 101, 0, "Two");

	} else {
		mkgui_itemview_setup(win, 2, 2, MKGUI_VIEW_DETAIL, NULL, NULL, NULL);
		height = sc(win, MKGUI_ITEMVIEW_DETAIL_ROW_H_PX);

	}

	layout_widgets(win);
	int32_t x = win->rects[1].x + 80;
	int32_t y = win->rects[1].y + header + 1 + height / 2;
	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y);
	win->dblclick_time = (uint32_t)(mkgui_now_ns() / 1000000ull) - 550;
	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y);
	check(win->cell_edit.active && win->cell_edit.row == first, "slow second click edits the first row");
	queue_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y + height);
	queue_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y + height);
	struct mkgui_event event;
	uint32_t commits = 0;
	uint32_t selections = 0;

	while(mkgui_window_poll(win, &event)) {
		if(event.type == MKGUI_EVENT_CELL_EDIT_COMMIT) {
			++commits;
			check(event.id == 2 && event.value == first && !selections && selected(win, 2) == first, "first row commits before selection changes");

		} else if(event.type == select_event) {
			++selections;
			check(commits == 1 && event.id == 2 && event.value == first + 1 && selected(win, 2) == first + 1, "same press selects the second row after commit");

		}
	}

	check(commits == 1 && selections == 1 && !win->cell_edit.active, "one click commits and selects exactly once");
	win->dblclick_time = (uint32_t)(mkgui_now_ns() / 1000000ull) - 550;
	queue_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	queue_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y);
	selections = 0;

	while(mkgui_window_poll(win, &event)) {
		selections += event.type == select_event && event.value == first;

	}

	check(selections == 1 && !win->cell_edit.active, "return click selects the first row without editing it");

	if(type == MKGUI_LISTVIEW) {
		mkgui_cell_edit_begin(win, 2, first, 0, "One");
		queue_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y + height);
		queue_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y + height);
		commits = 0;
		selections = 0;

		while(mkgui_window_poll(win, &event)) {
			if(event.type == MKGUI_EVENT_CELL_EDIT_COMMIT) {
				++commits;
				mkgui_listview_set_rows(win, 2, 1);

			} else if(event.type == select_event) {
				++selections;

			}
		}

		check(commits == 1 && !selections && selected(win, 2) == first, "commit handler can remove the clicked row");

	}

	mkgui_window_destroy(win);

}

// [=]===^=[ test_tree_scrollbar_drag ]==========================================================[=]
static void test_tree_scrollbar_drag(struct mkgui_window *win) {
	struct mkgui_column columns[] = { { "Command", 1000, MKGUI_CELL_TEXT }, { "CPU", 1000, MKGUI_CELL_TEXT } };
	const char *cells[] = { "process", "0.0" };
	struct mkgui_treelist_data *tl = find_treelist_data(win, 3);
	int32_t index = find_widget_idx(win, 3);
	struct mkgui_event event;

	mkgui_treelist_setup(win, 3, 2, columns);
	mkgui_treelist_begin_update(win, 3);

	for(uint32_t i = 0; i < 64; ++i) {
		mkgui_treelist_add(win, 3, 0, cells, NULL);

	}

	mkgui_treelist_end_update(win, 3);
	layout_widgets(win);

	while(mkgui_window_poll(win, &event)) {
	}

	int32_t rx = win->rects[index].x;
	int32_t ry = win->rects[index].y;
	int32_t rw = win->rects[index].w;
	int32_t rh = win->rects[index].h;
	int32_t content_h = rh - tl->header_height - 2 - win->scrollbar_w;
	int32_t content_w = rw - 2 - win->scrollbar_w;
	int32_t x = rx + rw - 1 - win->scrollbar_w / 2;
	int32_t y = ry + tl->header_height + 3;

	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	check(win->drag_scrollbar_id == 3 && !win->drag_scrollbar_horiz, "tree vertical thumb starts dragging through event dispatch");
	live_pointer(win, MKWIN_EV_MOTION, x, ry + rh + 40);
	check(tl->scroll_y == 64 * win->row_height - content_h, "tree vertical thumb reaches the bottom");
	live_pointer(win, MKWIN_EV_MOTION, x, ry);
	check(tl->scroll_y == 0, "tree vertical thumb returns to the top");
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, ry);
	check(!win->drag_scrollbar_id, "tree vertical thumb releases capture");
	x = rx + 3;
	y = ry + rh - 1 - win->scrollbar_w / 2;
	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	check(win->drag_scrollbar_id == 3 && win->drag_scrollbar_horiz, "tree horizontal thumb starts dragging through event dispatch");
	live_pointer(win, MKWIN_EV_MOTION, rx + rw + 40, y);
	check(tl->scroll_x == treelist_total_col_w(tl) - content_w, "tree horizontal thumb reaches the right edge");
	live_pointer(win, MKWIN_EV_MOTION, rx, y);
	check(tl->scroll_x == 0, "tree horizontal thumb returns to the left edge");
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, rx, y);
	check(!win->drag_scrollbar_id && tl->selected == -1, "scrollbar dragging leaves row selection unchanged");
	mkgui_treelist_scroll_to(win, 3, tl->visible[63] + 1);
	check(tl->scroll_y == 64 * win->row_height - content_h, "tree scroll-to exposes the last row above the horizontal bar");
	mkgui_treelist_scroll_to(win, 3, tl->visible[0] + 1);
	x = rx + rw - 1 - win->scrollbar_w / 2;
	y = ry + tl->header_height + 3;
	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	check(win->drag_scrollbar_id == 3, "tree starts drag before model clear");
	mkgui_treelist_clear(win, 3);
	live_pointer(win, MKWIN_EV_MOTION, x, y + 1);
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y + 1);
	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	check(!win->drag_scrollbar_id, "empty tree ignores scrollbar press");
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y);

	columns[0].width = 96;
	mkgui_listview_setup(win, 4, 64, 2, columns, bounded_text, NULL);
	mkgui_flush(win);
	struct mkgui_listview_data *lv = find_listv_data(win, 4);
	uint32_t idx = (uint32_t)find_widget_idx(win, 4);
	struct mkgui_rect rect = win->rects[idx];
	mkgui_listview_scroll_to(win, 4, 63);
	check(lv->scroll_y == 64 * win->row_height - (rect.h - lv->header_height - 2 - win->scrollbar_w), "list scroll-to exposes the last row above the horizontal bar");
	check(win->dirty && !win->dirty_full && win->dirty_count == 1 && !memcmp(&rect, win->dirty_rects, sizeof(rect)), "scroll-to damages only the list");
	mkgui_listview_scroll_to(win, 4, 0);
	lv->scroll_x = 13;
	int32_t edge = rect.x + 1 + lv->columns[0].width - lv->scroll_x;
	check(listview_col_hit(win, idx, edge - 1) == 0 && listview_col_hit(win, idx, edge) == 1, "list column hit follows the painted boundary after horizontal scrolling");
	lv->scroll_x = 0;
	x = rect.x + rect.w - 1 - win->scrollbar_w / 2;
	y = rect.y + win->row_height + 3;
	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	check(win->drag_scrollbar_id == 4, "list starts drag before model clear");
	mkgui_listview_set_rows(win, 4, 0);
	live_pointer(win, MKWIN_EV_MOTION, x, y + 1);
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y + 1);
	live_pointer(win, MKWIN_EV_BUTTON_PRESS, x, y);
	check(!win->drag_scrollbar_id, "empty list ignores scrollbar press");
	live_pointer(win, MKWIN_EV_BUTTON_RELEASE, x, y);

}

// [=]===^=[ test_tree_fixed_scroll ]============================================================[=]
static void test_tree_fixed_scroll(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = {
		{ .type = MKGUI_WINDOW, .id = 1, .label = "Fixed scroll tests", .w = 550, .h = 300 },
		{ .type = MKGUI_TREELIST, .id = 8, .parent_id = 1, .style = MKGUI_TREELIST_MULTI_SELECT | MKGUI_TREELIST_FIXED_SCROLL },
	};
	struct mkgui_column columns[] = { { "Command", 220, MKGUI_CELL_TEXT }, { "CPU", 110, MKGUI_CELL_SIZE } };
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(*widgets), NULL, 0, 0);

	check(win != NULL, "create fixed-scroll tree-table");

	if(win) {
		uint32_t handles[48];
		struct mkgui_treelist_data *tl = find_treelist_data(win, 8);

		mkgui_treelist_setup(win, 8, 2, columns);
		layout_widgets(win);
		mkgui_treelist_begin_update(win, 8);

		for(uint32_t i = 0; i < 48; ++i) {
			char value[32];
			const char *cells[] = { "process", value };

			snprintf(value, sizeof(value), "%u", i);
			handles[i] = mkgui_treelist_add(win, 8, 0, cells, NULL);

		}

		mkgui_treelist_set_sort(win, 8, 1, -1);
		mkgui_treelist_end_update(win, 8);
		mkgui_treelist_set_selected(win, 8, (int32_t)handles[47]);
		check(tl->visible[0] + 1 == handles[47] && !tl->scroll_y, "initial CPU ranking starts at the highest consumer");

		for(uint32_t i = 0; i < 8; ++i) {
			char value[32];

			snprintf(value, sizeof(value), "%u", 1000 + i);
			mkgui_treelist_begin_update(win, 8);
			mkgui_treelist_begin_update(win, 8);
			mkgui_treelist_set_cell(win, 8, handles[i], 1, value);
			mkgui_treelist_set_sort(win, 8, 1, -1);
			mkgui_treelist_end_update(win, 8);
			mkgui_treelist_end_update(win, 8);
			check(!tl->scroll_y && tl->visible[0] + 1 == handles[i], "repeated live CPU sorting keeps the new highest consumer at the top");
			check(tl->selected == (int32_t)handles[47], "fixed scrolling retains the selected process handle");

		}

		int32_t offset = 10 * win->row_height + 3;
		const char *cells[] = { "new process", "2000" };

		tl->scroll_y = offset;
		mkgui_treelist_begin_update(win, 8);
		uint32_t added = mkgui_treelist_add(win, 8, 0, cells, NULL);

		mkgui_treelist_set_cell(win, 8, handles[47], 1, "3000");
		mkgui_treelist_end_update(win, 8);
		check(tl->scroll_y == offset, "grouped insertions and reordering preserve a manually scrolled pixel offset");
		mkgui_treelist_remove(win, 8, added);
		treelist_rebuild_visible(tl);
		check(tl->scroll_y == offset, "individual removal above the viewport retains the pixel offset");
		mkgui_treelist_set_cell(win, 8, handles[47], 1, "0");
		treelist_rebuild_visible(tl);
		check(tl->scroll_y == offset, "individual sorted cell updates retain the pixel offset");
		mkgui_treelist_set_sort(win, 8, 1, 1);
		treelist_rebuild_visible(tl);
		check(tl->scroll_y == offset, "changing the sort direction retains the pixel offset");
		mkgui_treelist_scroll_to(win, 8, tl->visible[0] + 1);
		check(!tl->scroll_y, "explicit process following can still scroll a fixed-scroll table");
		tl->scroll_y = offset;
		mkgui_treelist_begin_update(win, 8);

		for(uint32_t i = 1; i < 48; ++i) {
			mkgui_treelist_remove(win, 8, handles[i]);

		}

		mkgui_treelist_end_update(win, 8);
		mkgui_flush(win);
		check(!tl->scroll_y, "shrinking fixed-scroll content clamps the viewport");
		mkgui_treelist_clear(win, 8);
		mkgui_treelist_setup(win, 8, 2, columns);
		mkgui_treelist_add(win, 8, 0, cells, NULL);
		uint32_t second = mkgui_treelist_add(win, 8, 0, cells, NULL);

		mkgui_treelist_set_sort(win, 8, 1, -1);
		treelist_rebuild_visible(tl);
		mkgui_treelist_set_cell(win, 8, second, 1, "3000");
		treelist_rebuild_visible(tl);
		check(!tl->scroll_y && tl->visible[0] + 1 == second, "clear and setup retain fixed scrolling through later reordering");
		mkgui_window_destroy(win);

	}
}

// [=]===^=[ test_selection ]===================================================================[=]
static void test_selection(struct mkgui_window *win) {
	struct mkgui_column columns[] = { { "Command", 220, MKGUI_CELL_TEXT }, { "CPU", 110, MKGUI_CELL_TEXT } };
	int32_t selection[] = { 8, 2, 8, 5 };
	int32_t invalid[] = { 2, 20 };
	int32_t *selected = NULL;

	mkgui_listview_setup(win, 4, 20, 2, columns, bounded_text, NULL);
	check(mkgui_listview_set_multi_sel(win, 4, selection, 4, 5), "set list selection with duplicates");
	check(mkgui_listview_get_multi_sel(win, 4, &selected) == 3 && selected[0] == 2 && selected[1] == 5 && selected[2] == 8, "selection is sorted and unique");
	check(mkgui_listview_get_selected(win, 4) == 5, "restore focused row independently");
	check(!mkgui_listview_set_multi_sel(win, 4, invalid, 2, -1) && mkgui_listview_get_selected(win, 4) == 5, "invalid row leaves selection unchanged");
	check(!mkgui_listview_set_multi_sel(win, 4, selection, 4, 7), "reject focus outside selection");
	check(!mkgui_listview_set_multi_sel(win, 4, NULL, 1, -1), "reject missing selection array");
	check(!mkgui_listview_set_multi_sel(win, 4, selection, MKGUI_MAX_MULTI_SEL + 1, -1), "reject excessive selection count");
	check(mkgui_listview_set_multi_sel(win, 4, selected, 3, -1), "selection setter accepts getter array");
	check(mkgui_listview_set_multi_sel(win, 4, NULL, 0, -1) && mkgui_listview_get_selected(win, 4) == -1, "empty selection clears focus");
	int32_t index = find_widget_idx(win, 4);

	win->widgets[index].style &= ~MKGUI_LISTVIEW_MULTI_SELECT;
	check(!mkgui_listview_set_multi_sel(win, 4, selection, 4, -1), "single-select list rejects multiple rows");
	mkgui_listview_set_selected(win, 4, 5);
	mkgui_listview_set_rows(win, 4, 6);
	check(mkgui_listview_get_selected(win, 4) == 5 && mkgui_listview_is_selected(win, 4, 5), "shrinking keeps the last surviving focused row");
	mkgui_listview_set_rows(win, 4, 0);
	check(mkgui_listview_get_selected(win, 4) == -1 && mkgui_listview_get_multi_sel(win, 4, NULL) == 0, "empty single-select list clears selection and focus");
	win->widgets[index].style |= MKGUI_LISTVIEW_MULTI_SELECT;
	mkgui_listview_set_rows(win, 4, 100);
	int32_t rows[65];

	for(uint32_t i = 0; i < 65; ++i) {
		rows[i] = (int32_t)i;

	}

	check(mkgui_listview_set_multi_sel(win, 4, rows, 65, 64), "select rows zero through 64");
	mkgui_listview_set_rows(win, 4, 3);
	check(mkgui_listview_get_multi_sel(win, 4, &selected) == 3 && selected[0] == 0 && selected[1] == 1 && selected[2] == 2, "shrinking keeps every surviving selection");
	check(mkgui_listview_get_selected(win, 4) == -1, "shrinking clears focus on a removed row");
	mkgui_listview_set_rows(win, 4, 100);
	check(mkgui_listview_get_multi_sel(win, 4, NULL) == 3 && !mkgui_listview_is_selected(win, 4, 64) && mkgui_listview_get_selected(win, 4) == -1, "growing the list preserves the trimmed selection");

}

// [=]===^=[ select_during_row_style ]========================================================[=]
static void select_during_row_style(uint32_t row, uint32_t col, struct mkgui_cell_style *style, void *userdata) {
	if(row == 0 && col == MKGUI_CELL_ROW) {
		struct mkgui_window *win = userdata;
		int32_t rows[MKGUI_INLINE_SELECTION + 1];

		for(uint32_t i = 0; i < sizeof(rows) / sizeof(*rows); ++i) {
			rows[i] = (int32_t)i;

		}

		check(mkgui_listview_set_multi_sel(win, 4, rows, sizeof(rows) / sizeof(*rows), 1), "expand selection during first row");
		mkgui_listview_set_selected(win, 4, 1);

	}
}

// [=]===^=[ test_selection_during_paint ]====================================================[=]
static void test_selection_during_paint(struct mkgui_window *win) {
	struct mkgui_column column = { "Rows", 120, MKGUI_CELL_TEXT };
	mkgui_listview_setup(win, 4, MKGUI_INLINE_SELECTION + 1, 1, &column, NULL, NULL);
	mkgui_listview_set_selected(win, 4, 2);
	mkgui_listview_set_style_callback(win, 4, select_during_row_style, win);
	dirty_all(win);
	flush_test_frame(win);
	struct mkgui_listview_data *lv = find_listv_data(win, 4);
	struct mkgui_rect rect = win->rects[find_widget_idx(win, 4)];
	int32_t x = rect.x + 2;
	int32_t y = rect.y + lv->header_height + win->row_height + 2;
	check(win->pixels[y * win->win_w + x] == win->theme.selection, "same frame highlights newly selected row");
	check(win->pixels[(y + win->row_height) * win->win_w + x] == win->theme.input_bg, "same frame clears previous selection");
	mkgui_listview_set_style_callback(win, 4, NULL, NULL);

}

// [=]===^=[ test_cell_presentation ]===========================================================[=]
static void test_cell_presentation(struct mkgui_window *win) {
	struct mkgui_column columns[] = { { "Command", 220, MKGUI_CELL_TEXT }, { "CPU", 110, MKGUI_CELL_TEXT } };

	memset(state.text, 'a', sizeof(state.text) - 1);
	mkgui_listview_setup(win, 4, 10000, 2, columns, bounded_text, NULL);
	mkgui_listview_set_text_callback(win, 4, list_text, &state);
	mkgui_listview_set_style_callback(win, 4, list_style, NULL);
	mkgui_listview_set_col_align(win, 4, 1, MKGUI_CELL_ALIGN_RIGHT);
	struct mkgui_listview_data *lv = find_listv_data(win, 4);
	int32_t index = find_widget_idx(win, 4);
	struct mkgui_rect rect = win->rects[index];
	int32_t y = rect.y + lv->header_height + 2;

	state.text_calls = 0;
	mkgui_flush(win);
	render_widget(win, (uint32_t)index);
	uint32_t long_found = 0;
	uint32_t alignment_found = 0;

	for(uint32_t i = 0; i < text_cmd_count; ++i) {
		if(strcmp(text_cmds[i].layout->text, state.text) == 0) {
			long_found = text_cmds[i].layout->length == sizeof(state.text) - 1;

		}

		if(strcmp(text_cmds[i].layout->text, "12.75") == 0) {
			alignment_found = text_cmds[i].x == rect.x + 1 + lv->columns[0].width + lv->columns[1].width - sc(win, 4) - text_width(win, "12.75");

		}
	}

	check(long_found, "list renders borrowed long text without truncation");
	check(alignment_found, "numeric text aligns at column right edge");
	check(state.text_calls < 100, "list callback visits viewport rather than full model");
	check(win->pixels[(size_t)y * (size_t)win->win_w + (uint32_t)rect.x + 2] == 0xff18324au, "row background reaches software renderer");
	check(win->pixels[(size_t)y * (size_t)win->win_w + (uint32_t)(rect.x + lv->columns[0].width + 2)] == 0xff432156u, "cell background overrides row colour");
	flush_text(win);
	mkgui_listview_set_selected(win, 4, 0);
	render_widget(win, (uint32_t)index);
	check(win->pixels[(size_t)y * (size_t)win->win_w + (uint32_t)rect.x + 2] == win->theme.selection, "selection overrides custom row background");
	check(win->pixels[(size_t)y * (size_t)win->win_w + (uint32_t)(rect.x + lv->columns[0].width + 2)] == win->theme.selection, "selection overrides custom cell background");
	flush_text(win);
	win->dirty = 0;
	win->dirty_full = 0;
	win->dirty_count = 0;
	mkgui_listview_clear_selection(win, 4);
	check(win->dirty && win->dirty_count == 1 && !memcmp(&rect, win->dirty_rects, sizeof(rect)), "clearing selection damages the list rectangle");
	win->widgets[index].style &= ~MKGUI_LISTVIEW_MULTI_SELECT;
	mkgui_listview_set_selected(win, 4, 0);
	mkgui_flush(win);
	state.text_calls = 0;
	mkgui_listview_set_selected(win, 4, 1);
	check(!win->dirty_full && win->dirty_count == 1 && win->dirty_rects[0].h == 2 * win->row_height, "adjacent selections damage two rows");
	flush_test_frame(win);
	check(state.text_calls == 4, "only two rows of two cells request text");
	check(win->pixels[(size_t)y * (size_t)win->win_w + (uint32_t)rect.x + 2] == 0xff18324au, "partial redraw restores previous row background");
	size_t bytes = (size_t)win->win_w * (size_t)win->win_h * sizeof(*win->pixels);
	uint32_t *actual = malloc(bytes);
	check(actual != NULL, "allocate scroll comparison");

	if(actual) {
		int32_t last = (rect.h - lv->header_height - 2) / win->row_height;

		for(uint32_t i = 0; i < 4; ++i) {
			state.text_calls = 0;

			if(i & 1) {
				mkgui_listview_scroll_to(win, 4, 0);

			} else {
				mkgui_listview_scroll_to(win, 4, last);
				mkgui_listview_scroll_to(win, 4, last + 1);

			}

			flush_test_frame(win);
			check(state.text_calls > 0 && state.text_calls <= 4, "overlapping scroll requests only exposed cells");
			memcpy(actual, win->pixels, bytes);
			dirty_all(win);
			flush_test_frame(win);
			check(!memcmp(actual, win->pixels, bytes), "scrolled pixels match full repaint including partial rows");

		}

		mkgui_listview_scroll_to(win, 4, last + 1);
		mkgui_listview_set_rows(win, 4, 10000);
		check(!win->list_scroll_id, "model invalidation cancels pending scroll copy");
		mkgui_listview_scroll_to(win, 4, 0);
		mkgui_listview_set_selected(win, 4, last - 1);
		mkgui_flush(win);
		struct mkgui_event event = { 0 };
		uint32_t focus = win->focus_id;
		win->focus_id = 4;
		dirty_all(win);
		mkgui_flush(win);
		handle_listview_key(win, &event, MKGUI_KEY_DOWN, 0, NULL, 0);
		flush_test_frame(win);
		memcpy(actual, win->pixels, bytes);
		dirty_all(win);
		flush_test_frame(win);
		check(!memcmp(actual, win->pixels, bytes), "keyboard scroll redraws both selection rows");
		win->focus_id = focus;
		mkgui_listview_scroll_to(win, 4, 0);
		free(actual);

	}

	win->widgets[index].style |= MKGUI_LISTVIEW_MULTI_SELECT;
	int32_t rows[] = { 0, 2, 4 };
	check(mkgui_listview_set_multi_sel(win, 4, rows, 3, 0), "set initial multiselection");
	mkgui_flush(win);
	state.text_calls = 0;
	rows[2] = 5;
	check(mkgui_listview_set_multi_sel(win, 4, rows, 3, 0), "replace one selected row");
	mkgui_flush(win);
	check(state.text_calls == 4, "unchanged selected rows do not request cells");
	mkgui_listview_clear_selection(win, 4);
	mkgui_listview_set_text_callback(win, 4, NULL, NULL);
	char buffer[MKGUI_MAX_TEXT];

	check(strcmp(listview_cell_text(lv, 0, 0, buffer, sizeof(buffer)), "fallback") == 0, "bounded callback restored");
	mkgui_listview_set_text_callback(win, 4, list_text, &state);
	mkgui_listview_set_rows(win, 4, 3);
	mkgui_treelist_setup(win, 3, 2, columns);
	const char *cells[] = { state.text, "12.75" };
	uint32_t node = mkgui_treelist_add(win, 3, 0, cells, NULL);

	check(mkgui_treelist_set_cell_style(win, 3, node, MKGUI_CELL_ROW, (struct mkgui_cell_style){ 0xffee7733u, 0xff18324au }), "set tree row colours");
	check(mkgui_treelist_set_cell_style(win, 3, node, 1, (struct mkgui_cell_style){ 0xff55dd99u, 0xff432156u }), "set tree cell colours");
	mkgui_treelist_set_col_align(win, 3, 1, MKGUI_CELL_ALIGN_CENTER);
	check(!mkgui_treelist_set_cell_style(win, 3, node, 2, (struct mkgui_cell_style){ 0 }), "reject style outside tree columns");
	int32_t tree_index = find_widget_idx(win, 3);

	render_widget(win, (uint32_t)tree_index);
	long_found = 0;
	alignment_found = 0;
	struct mkgui_treelist_data *tl = find_treelist_data(win, 3);
	struct mkgui_rect tree_rect = win->rects[tree_index];

	for(uint32_t i = 0; i < text_cmd_count; ++i) {
		long_found |= strcmp(text_cmds[i].layout->text, state.text) == 0;

		if(strcmp(text_cmds[i].layout->text, "12.75") == 0) {
			alignment_found = text_cmds[i].x == tree_rect.x + 1 + tl->columns[0].width + (tl->columns[1].width - text_width(win, "12.75")) / 2 && text_cmds[i].color == 0xff55dd99u;

		}
	}

	check(long_found, "tree renders long retained text");
	check(alignment_found, "tree cell uses centred text and custom foreground");
	flush_text(win);
	mkgui_treelist_set_col_align(win, 3, 0, MKGUI_CELL_ALIGN_RIGHT);
	render_widget(win, (uint32_t)tree_index);
	uint32_t clipped = 0;

	for(uint32_t i = 0; i < text_cmd_count; ++i) {
		if(strcmp(text_cmds[i].layout->text, state.text) == 0) {
			clipped = text_cmds[i].clip_x1 >= tree_rect.x + 1 + sc(win, MKGUI_TL_INDENT_PX);

		}
	}

	check(clipped, "aligned long tree text cannot overwrite disclosure gutter");
	flush_text(win);

}

// [=]===^=[ check_meter_pixel ]===============================================================[=]
static void check_meter_pixel(struct mkgui_window *win, int32_t x, int32_t y, uint32_t color, char *message) {
	check((uint32_t)x < (uint32_t)win->win_w && (uint32_t)y < (uint32_t)win->win_h && win->pixels[(size_t)y * (size_t)win->win_w + (uint32_t)x] == color, message);

}

// [=]===^=[ test_stacked_meters ]==============================================================[=]
static void test_stacked_meters(struct mkgui_ctx *ctx) {
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Stacked meters", "", 0, 320, 200, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, 2, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_METER, 5, "", "", 2, 0, 30, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_METER, 6, "", "", 2, 0, 120, MKGUI_FIXED | MKGUI_VERTICAL, 0, 0),
	};
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(*widgets), NULL, 0, 0);
	check(win != NULL, "create stacked meter test window");

	if(!win) {
		return;

	}

	layout_widgets(win);
	struct mkgui_meter_segment segments[] = { { 25, 0xffaa2211u }, { 0, 0xff00ff00u }, { 35, 0xff2244ccu } };
	int32_t index = find_widget_idx(win, 5);
	struct mkgui_rect rect = win->rects[index];
	int32_t y = rect.y + rect.h / 2;

	mkgui_meter_setup(win, 5, 100);
	check(mkgui_meter_set_segments(win, 5, segments, 3), "set independently valued meter segments");
	check(mkgui_meter_get(win, 5) == 60, "stacked meter reports total");
	segments[0].value = 99;
	check(find_meter_data(win, 5)->segments[0].value == 25, "meter copies input segments");
	render_widget(win, (uint32_t)index);
	check_meter_pixel(win, rect.x + rect.w / 8, y, 0xffaa2211u, "first segment starts at left");
	check_meter_pixel(win, rect.x + rect.w / 3, y, 0xff2244ccu, "second nonempty segment follows first");
	check_meter_pixel(win, rect.x + rect.w * 3 / 4, y, win->theme.input_bg, "unfilled meter retains background");
	mkgui_meter_set_range(win, 5, 50);
	check(mkgui_meter_get(win, 5) == 50, "range reduction clips segment total");
	mkgui_meter_set_range(win, 5, 200);
	check(mkgui_meter_get(win, 5) == 60, "range growth recovers original total");
	mkgui_meter_set_range(win, 5, 0);
	check(mkgui_meter_get(win, 5) == 0, "zero range produces zero stacked total");
	mkgui_meter_set_range(win, 5, -1);
	check(mkgui_meter_get(win, 5) == 0, "negative range does not produce a negative stacked total");
	mkgui_meter_set_range(win, 5, 200);
	check(!mkgui_meter_set_segments(win, 5, NULL, 1) && mkgui_meter_get(win, 5) == 60, "invalid segment input preserves meter");
	mkgui_meter_set(win, 5, 42);
	check(!find_meter_data(win, 5)->segment_count && mkgui_meter_get(win, 5) == 42, "single-value setter restores original mode");
	segments[0].value = UINT32_MAX;
	segments[2].value = UINT32_MAX;
	mkgui_meter_set_segments(win, 5, segments, 3);
	check(mkgui_meter_get(win, 5) == 200, "segment sum does not overflow");
	mkgui_meter_setup(win, 5, 100);
	segments[0].value = 25;
	segments[2].value = 35;
	mkgui_meter_set_segments(win, 5, segments, 3);
	mkgui_meter_setup(win, 6, 100);
	mkgui_meter_set_segments(win, 6, segments, 3);
	index = find_widget_idx(win, 6);
	rect = win->rects[index];
	render_widget(win, (uint32_t)index);
	int32_t x = rect.x + rect.w / 2;

	check_meter_pixel(win, x, rect.y + rect.h * 7 / 8, 0xffaa2211u, "vertical segments start at bottom");
	check_meter_pixel(win, x, rect.y + rect.h * 2 / 3, 0xff2244ccu, "vertical segments stack upward");
	check(mkgui_meter_set_segments(win, 6, NULL, 0) && !find_meter_data(win, 6)->segment_count, "clear segments restores single-value mode");
	mkgui_meter_set_segments(win, 6, segments, 3);
	struct mkgui_meter_segment replacement[] = { { 20, 0xff112233u }, { 30, 0xff445566u }, { 1, 0xff778899u }, { 2, 0xffaabbccu } };
	struct mkgui_meter_data *md = find_meter_data(win, 5);
	int32_t value = mkgui_meter_get(win, 5);
	struct mkgui_meter_segment *previous = md->segments;

	fail_heap = 1;
	uint32_t updated = mkgui_meter_set_segments(win, 5, replacement, 4);

	fail_heap = 0;
	check(!updated && md->segments == previous && mkgui_meter_get(win, 5) == value, "failed meter allocation preserves segments and total");
	mkgui_window_destroy(win);

}

// [=]===^=[ test_allocation_failures ]=========================================================[=]
static void test_allocation_failures(struct mkgui_window *win) {
	const char *cells[] = { "z", "12.75" };
	struct mkgui_treelist_data *tl = find_treelist_data(win, 3);

	mkgui_treelist_clear(win, 3);

	for(uint32_t attempt = 1; attempt <= 2; ++attempt) {
		fail_heap = attempt;
		uint32_t node = mkgui_treelist_add(win, 3, 0, cells, NULL);

		fail_heap = 0;
		check(!node && mkgui_treelist_node_count(win, 3) == 0, "failed row allocation preserves empty tree");

	}

	uint32_t node = mkgui_treelist_add(win, 3, 0, cells, NULL);

	for(uint32_t attempt = 1; attempt <= 2; ++attempt) {
		fail_heap = attempt;
		uint32_t updated = mkgui_treelist_set_cell(win, 3, node, 0, state.text);

		fail_heap = 0;
		check(!updated && strcmp(mkgui_treelist_get_cell(win, 3, node, 0), "z") == 0, "failed cell growth preserves original string");

	}

	check(mkgui_treelist_set_cell(win, 3, node, 0, state.text), "cell growth recovers after allocation failure");
	uint32_t second = mkgui_treelist_add(win, 3, 0, cells, NULL);

	fail_heap = 1;
	uint32_t styled = mkgui_treelist_set_cell_style(win, 3, second, 1, (struct mkgui_cell_style){ 0xff123456u, 0 });

	fail_heap = 0;
	check(!styled && !tl->nodes[second - 1].cell_data, "failed style allocation preserves row");
	mkgui_treelist_set_cell(win, 3, node, 0, "z");
	mkgui_treelist_set_cell(win, 3, second, 0, "a");
	mkgui_treelist_set_sort(win, 3, 0, 1);
	fail_heap = 1;
	treelist_rebuild_visible(tl);
	fail_heap = 0;
	check(tl->dirty_sort && mkgui_treelist_node_count(win, 3) == 2, "failed sort scratch allocation retains tree and pending sort");
	treelist_rebuild_visible(tl);
	check(!tl->dirty_sort && tl->visible[0] + 1 == second, "sort retries successfully after allocation failure");
	mkgui_treelist_begin_update(win, 3);
	mkgui_treelist_clear(win, 3);
	check(tl->update_depth == 1, "clear preserves active group depth");
	mkgui_treelist_add(win, 3, 0, cells, NULL);
	mkgui_treelist_end_update(win, 3);
	check(!tl->update_depth && tl->visible_count == 1, "clear and replacement complete as one group");

}

// [=]===^=[ test_column_width_scaling ]=========================================================[=]
static void test_column_width_scaling(struct mkgui_window *win) {
	struct column_width_case cases[] = { { 1.0f, -1, 20 }, { 0.75f, 19, 15 }, { 1.25f, 0, 25 }, { 1.5f, 20, 30 }, { 2.0f, 10, 40 }, { 2.0f, 20, 40 }, { 2.0f, 30, 60 }, { 2.0f, 100, 200 } };
	struct mkgui_ctx *ctx = mkgui_window_get_ctx(win);
	struct mkgui_treelist_data *tl = find_treelist_data(win, 3);
	struct mkgui_listview_data *lv = find_listv_data(win, 4);
	float previous_scale = mkgui_ctx_get_scale(ctx);

	for(uint32_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
		mkgui_ctx_set_scale(ctx, cases[i].scale);
		mkgui_treelist_set_col_width(win, 3, 0, cases[i].requested);
		check(tl->columns[0].width == cases[i].expected, "tree column width applies the logical minimum before scaling");
		mkgui_listview_set_col_width(win, 4, 0, cases[i].requested);
		check(lv->columns[0].width == cases[i].expected, "list column width applies the logical minimum before scaling");

	}

	mkgui_ctx_set_scale(ctx, previous_scale);

}

// [=]===^=[ resize_column ]====================================================================[=]
static void resize_column(struct mkgui_window *win, uint32_t id, int32_t width) {
	struct mkgui_event event;

	while(mkgui_window_poll(win, &event)) {
	}

	win->drag_col_resize_id = id;
	win->drag_col_resize_col = 0;
	win->drag_col_resize_start_x = 0;
	win->drag_col_resize_start_w = width;
	struct mkwin_event motion = { .type = MKWIN_EV_MOTION, .popup_idx = -1 };

#ifdef _WIN32
	evq_push(win->mkwin, &motion);
#else
	mkwin_deferred_push(win->mkwin, &motion);
#endif

	while(mkgui_window_poll(win, &event)) {
	}

	win->drag_col_resize_id = 0;

}

// [=]===^=[ test_column_width_units_and_rescaling ]=============================================[=]
static void test_column_width_units_and_rescaling(struct mkgui_window *win) {
	struct mkgui_ctx *ctx = mkgui_window_get_ctx(win);
	float previous_scale = mkgui_ctx_get_scale(ctx);
	struct mkgui_column columns[] = { { "Name", 101, MKGUI_CELL_TEXT }, { "Value", 61, MKGUI_CELL_TEXT } };
	struct mkgui_grid_column grid_columns[] = { { "Name", 101, MKGUI_GRID_TEXT }, { "Value", 61, MKGUI_GRID_TEXT } };
	struct column_width_case cases[] = { { 0.5f, 101, 51 }, { 0.75f, 101, 76 }, { 1.0f, 101, 101 }, { 1.25f, 101, 126 }, { 1.5f, 101, 152 }, { 2.0f, 101, 202 }, { 2.13f, 101, 215 }, { 1.0f, 101, 101 } };
	const char *cells[] = { "fallback", "fallback" };

	mkgui_ctx_set_scale(ctx, 0.5f);
	mkgui_listview_setup(win, 4, 1, 2, columns, bounded_text, NULL);
	mkgui_gridview_setup(win, 7, 1, 2, grid_columns, bounded_text, NULL);
	mkgui_treelist_setup(win, 3, 2, columns);
	mkgui_treelist_add(win, 3, 0, cells, NULL);
	struct mkgui_listview_data *lv = find_listv_data(win, 4);
	struct mkgui_gridview_data *gv = find_gridv_data(win, 7);
	struct mkgui_treelist_data *tl = find_treelist_data(win, 3);

	for(uint32_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
		mkgui_ctx_set_scale(ctx, cases[i].scale);
		check(lv->columns[0].width == cases[i].expected, "existing list column follows runtime scale");
		check(gv->columns[0].width == cases[i].expected, "existing grid column follows runtime scale");
		check(tl->columns[0].width == cases[i].expected, "existing tree column follows runtime scale");
		check(mkgui_listview_get_col_width(win, 4, 0) == 101, "list getter preserves logical width at every scale");
		check(mkgui_gridview_get_col_width(win, 7, 0) == 101, "grid getter preserves logical width at every scale");
		mkgui_listview_set_col_width(win, 4, 0, mkgui_listview_get_col_width(win, 4, 0));
		mkgui_gridview_set_col_width(win, 7, 0, mkgui_gridview_get_col_width(win, 7, 0));
		check(lv->columns[0].width == cases[i].expected && gv->columns[0].width == cases[i].expected, "get/set round trip preserves rendered widths");
		check(lv->columns[1].width == sc(win, 61) && gv->columns[1].width == sc(win, 61) && tl->columns[1].width == sc(win, 61), "scale change updates every column");

	}

	mkgui_ctx_set_scale(ctx, 1.5f);
	resize_column(win, 4, 157);
	resize_column(win, 7, 157);
	resize_column(win, 3, 157);
	check(lv->columns[0].width == 157 && gv->columns[0].width == 157 && tl->columns[0].width == 157, "native resize path records pixel widths");
	check(mkgui_listview_get_col_width(win, 4, 0) == 105 && mkgui_gridview_get_col_width(win, 7, 0) == 105, "dragged widths return nearest logical pixel");
	mkgui_ctx_set_scale(ctx, 0.75f);
	check(lv->columns[0].width == 79 && gv->columns[0].width == 79 && tl->columns[0].width == 79, "dragged widths retain fractional logical size");
	mkgui_ctx_set_scale(ctx, 1.5f);
	check(lv->columns[0].width == 157 && gv->columns[0].width == 157 && tl->columns[0].width == 157, "dragged widths survive scale round trip without drift");
	listview_autosize_col(win, lv, 0);
	gridview_autosize_col(win, gv, 0);
	treelist_autosize_col(win, tl, 0);
	int32_t list_width = lv->columns[0].width;
	int32_t grid_width = gv->columns[0].width;
	int32_t tree_width = tl->columns[0].width;

	mkgui_ctx_set_scale(ctx, 2.0f);
	mkgui_ctx_set_scale(ctx, 0.5f);
	mkgui_ctx_set_scale(ctx, 1.5f);
	check(lv->columns[0].width == list_width, "list auto-fit width survives scale round trip");
	check(gv->columns[0].width == grid_width, "grid auto-fit width survives scale round trip");
	check(tl->columns[0].width == tree_width, "tree auto-fit width survives scale round trip");
	mkgui_ctx_set_scale(ctx, previous_scale);

}

// [=]===^=[ main ]=============================================================================[=]
int main(void) {
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		struct mkgui_widget widgets[] = {
			MKGUI_W(MKGUI_WINDOW, 1, "Live view tests", "", 0, 720, 640, 0, 0, 0),
			MKGUI_W(MKGUI_COLUMN, 2, "", "", 1, 0, 0, 0, 0, 0),
			MKGUI_W(MKGUI_TREELIST, 3, "", "", 2, 0, 220, MKGUI_FIXED, MKGUI_TREELIST_MULTI_SELECT, 0),
			MKGUI_W(MKGUI_LISTVIEW, 4, "", "", 2, 0, 180, MKGUI_FIXED, MKGUI_LISTVIEW_MULTI_SELECT, 0),
			MKGUI_W(MKGUI_GRIDVIEW, 7, "", "", 2, 0, 40, MKGUI_FIXED, 0, 0),
		};
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(*widgets), NULL, 0, 0);

		if(win) {
			state.win = win;
			layout_widgets(win);
			test_tree_mutation(win);
			test_tree_sort_and_anchor(win);
			test_tree_scrollbar_drag(win);
			test_tree_fixed_scroll(ctx);
			test_selection(win);
			test_selection_during_paint(win);
			test_cell_presentation(win);
			test_stacked_meters(ctx);
			test_allocation_failures(win);
			test_column_width_scaling(win);
			test_column_width_units_and_rescaling(win);
			test_edit_row_click(ctx, MKGUI_LISTVIEW, MKGUI_LISTVIEW_EDITABLE, MKGUI_EVENT_LISTVIEW_SELECT, mkgui_listview_get_selected);
			test_edit_row_click(ctx, MKGUI_TREEVIEW, MKGUI_TREEVIEW_EDITABLE, MKGUI_EVENT_TREEVIEW_SELECT, mkgui_treeview_get_selected);
			test_edit_row_click(ctx, MKGUI_ITEMVIEW, MKGUI_ITEMVIEW_EDITABLE, MKGUI_EVENT_ITEMVIEW_SELECT, mkgui_itemview_get_selected);
			mkgui_window_destroy(win);

		} else {
			check(0, "create live-view test window");

		}

		mkgui_ctx_destroy(ctx);

	} else {
		check(0, "create context");

	}

	printf("Live views: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;

}
