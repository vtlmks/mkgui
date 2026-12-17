// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT
//
// Stress test for dynamic widget add/insert/remove.
// Exercises vm_arena commit boundaries (256, 512, ...) and verifies
// widget array integrity after each operation.

#include "../mkgui.c"

static uint32_t fail_count;

#define CHECK(cond, fmt, ...) do { \
	if(!(cond)) { \
		fprintf(stderr, "FAIL line %d: " fmt "\n", __LINE__, ##__VA_ARGS__); \
		++fail_count; \
	} \
} while(0)

// [=]===^=[ verify_integrity ]====================================[=]
static void verify_integrity(struct mkgui_window *win, const char *tag) {
	for(uint32_t i = 0; i < win->widget_count; ++i) {
		uint32_t id = win->widgets[i].id;
		CHECK(id != 0, "%s: widget[%u] has id 0", tag, i);
		int32_t idx = find_widget_idx(win, id);
		CHECK(idx == (int32_t)i, "%s: find_widget_idx(%u) = %d, expected %u", tag, id, idx, i);
	}
	for(uint32_t i = 0; i < win->widget_count; ++i) {
		for(uint32_t j = i + 1; j < win->widget_count; ++j) {
			CHECK(win->widgets[i].id != win->widgets[j].id, "%s: duplicate id %u at [%u] and [%u]", tag, win->widgets[i].id, i, j);
		}
	}
}

// [=]===^=[ verify_order ]========================================[=]
static void verify_order(struct mkgui_window *win, uint32_t *expected_ids, uint32_t count, const char *tag) {
	CHECK(win->widget_count == count, "%s: count %u, expected %u", tag, win->widget_count, count);
	uint32_t n = win->widget_count < count ? win->widget_count : count;
	for(uint32_t i = 0; i < n; ++i) {
		CHECK(win->widgets[i].id == expected_ids[i], "%s: widgets[%u].id = %u, expected %u", tag, i, win->widgets[i].id, expected_ids[i]);
	}
}

// [=]===^=[ test_basic_add ]======================================[=]
static void test_basic_add(struct mkgui_window *win) {
	fprintf(stderr, "  test_basic_add...\n");
	uint32_t base = win->widget_count;

	for(uint32_t i = 0; i < 10; ++i) {
		struct mkgui_widget w = {0};
		w.type = MKGUI_LABEL;
		w.id = 5000 + i;
		w.parent_id = 1;
		uint32_t ok = mkgui_widget_add(win, w, 0);
		CHECK(ok == 1, "add_widget returned 0 for id %u", w.id);
	}
	CHECK(win->widget_count == base + 10, "count %u, expected %u", win->widget_count, base + 10);

	for(uint32_t i = 0; i < 10; ++i) {
		struct mkgui_widget *w = find_widget(win, 5000 + i);
		CHECK(w != NULL, "find_widget(%u) returned NULL", 5000 + i);
	}
	verify_integrity(win, "basic_add");
}

// [=]===^=[ test_insert_after ]====================================[=]
static void test_insert_after(struct mkgui_window *win) {
	fprintf(stderr, "  test_insert_after...\n");

	struct mkgui_widget a = { .type = MKGUI_LABEL, .id = 6001, .parent_id = 1 };
	struct mkgui_widget b = { .type = MKGUI_LABEL, .id = 6002, .parent_id = 1 };
	struct mkgui_widget c = { .type = MKGUI_LABEL, .id = 6003, .parent_id = 1 };
	mkgui_widget_add(win, a, 0);
	mkgui_widget_add(win, c, 0);
	mkgui_widget_add(win, b, 6001);

	int32_t ia = find_widget_idx(win, 6001);
	int32_t ib = find_widget_idx(win, 6002);
	int32_t ic = find_widget_idx(win, 6003);
	CHECK(ia >= 0 && ib >= 0 && ic >= 0, "insert_after: widgets not found");
	if(ia >= 0 && ib >= 0 && ic >= 0) {
		CHECK(ib == ia + 1, "insert_after: b(%d) should be right after a(%d)", ib, ia);
		CHECK(ic > ib, "insert_after: c(%d) should be after b(%d)", ic, ib);
	}
	verify_integrity(win, "insert_after");
}

// [=]===^=[ test_insert_first_child ]==============================[=]
static void test_insert_first_child(struct mkgui_window *win) {
	fprintf(stderr, "  test_insert_first_child...\n");

	struct mkgui_widget column_widget = { .type = MKGUI_COLUMN, .id = 7000, .parent_id = 1 };
	struct mkgui_widget child1 = { .type = MKGUI_LABEL, .id = 7001, .parent_id = 7000 };
	struct mkgui_widget child2 = { .type = MKGUI_LABEL, .id = 7002, .parent_id = 7000 };
	struct mkgui_widget first = { .type = MKGUI_LABEL, .id = 7003, .parent_id = 7000 };

	mkgui_widget_add(win, column_widget, 0);
	mkgui_widget_add(win, child1, 7000);
	mkgui_widget_add(win, child2, 7001);
	mkgui_widget_add(win, first, 7000);

	int32_t iv = find_widget_idx(win, 7000);
	int32_t i_first = find_widget_idx(win, 7003);
	int32_t i1 = find_widget_idx(win, 7001);
	int32_t i2 = find_widget_idx(win, 7002);
	CHECK(iv >= 0 && i_first >= 0 && i1 >= 0 && i2 >= 0, "first_child: widgets not found");
	if(iv >= 0 && i_first >= 0) {
		CHECK(i_first == iv + 1, "first_child: 7003(%d) should be right after column(%d)", i_first, iv);
		CHECK(i1 > i_first, "first_child: 7001(%d) should be after 7003(%d)", i1, i_first);
		CHECK(i2 > i1, "first_child: 7002(%d) should be after 7001(%d)", i2, i1);
	}
	verify_integrity(win, "first_child");
}

// [=]===^=[ test_remove ]==========================================[=]
static void test_remove(struct mkgui_window *win) {
	fprintf(stderr, "  test_remove...\n");
	uint32_t before = win->widget_count;

	struct mkgui_widget w = { .type = MKGUI_LABEL, .id = 8001, .parent_id = 1 };
	mkgui_widget_add(win, w, 0);
	CHECK(win->widget_count == before + 1, "remove: add failed");

	uint32_t ok = mkgui_widget_remove(win, 8001);
	CHECK(ok == 1, "remove: returned 0");
	CHECK(win->widget_count == before, "remove: count %u, expected %u", win->widget_count, before);
	CHECK(find_widget(win, 8001) == NULL, "remove: widget still found");
	verify_integrity(win, "remove");
}

// [=]===^=[ test_remove_cascade ]==================================[=]
static void test_remove_cascade(struct mkgui_window *win) {
	fprintf(stderr, "  test_remove_cascade...\n");
	uint32_t before = win->widget_count;

	struct mkgui_widget parent = { .type = MKGUI_COLUMN, .id = 9000, .parent_id = 1 };
	struct mkgui_widget child1 = { .type = MKGUI_LABEL, .id = 9001, .parent_id = 9000 };
	struct mkgui_widget child2 = { .type = MKGUI_LABEL, .id = 9002, .parent_id = 9000 };
	struct mkgui_widget grandchild = { .type = MKGUI_LABEL, .id = 9003, .parent_id = 9001 };

	mkgui_widget_add(win, parent, 0);
	mkgui_widget_add(win, child1, 9000);
	mkgui_widget_add(win, grandchild, 9001);
	mkgui_widget_add(win, child2, 9001);

	uint32_t ok = mkgui_widget_remove(win, 9000);
	CHECK(ok == 1, "cascade: returned 0");
	CHECK(win->widget_count == before, "cascade: count %u, expected %u", win->widget_count, before);
	CHECK(find_widget(win, 9000) == NULL, "cascade: 9000 still found");
	CHECK(find_widget(win, 9001) == NULL, "cascade: 9001 still found");
	CHECK(find_widget(win, 9002) == NULL, "cascade: 9002 still found");
	CHECK(find_widget(win, 9003) == NULL, "cascade: 9003 still found");
	verify_integrity(win, "cascade");

	mkgui_widget_add(win, parent, 0);
	mkgui_widget_add(win, child1, 0);
	mkgui_widget_add(win, grandchild, 9000);
	mkgui_widget_add(win, child2, 0);
	mkgui_widget_add(win, (struct mkgui_widget){ .type = MKGUI_LABEL, .id = 9004, .parent_id = 1 }, 9000);
	mkgui_widget_add(win, (struct mkgui_widget){ .type = MKGUI_LABEL, .id = 9005, .parent_id = 1 }, 9001);
	mkgui_set_tooltip(win, 9004, "first");
	mkgui_set_tooltip(win, 9005, "second");
	win->rects[find_widget_idx(win, 9005)].x = 123;
	CHECK(mkgui_widget_remove(win, 9000) && win->widget_count == before + 2, "cascade with interleaved survivors");
	CHECK(find_widget_idx(win, 9004) == (int32_t)before && find_widget_idx(win, 9005) == (int32_t)before + 1, "survivors retain declaration order");
	CHECK(!strcmp(mkgui_get_tooltip(win, 9004), "first") && !strcmp(mkgui_get_tooltip(win, 9005), "second") && win->rects[before + 1].x == 123, "surviving tooltips and geometry move with widgets");
	CHECK(mkgui_widget_remove(win, 9004) && mkgui_widget_remove(win, 9005), "remove survivors");
	verify_integrity(win, "interleaved cascade");

}

// [=]===^=[ test_growth_boundary ]=================================[=]
static void test_growth_boundary(struct mkgui_window *win) {
	fprintf(stderr, "  test_growth_boundary...\n");

	uint32_t target = 600;
	uint32_t start_id = 10000;
	uint32_t before = win->widget_count;

	for(uint32_t i = 0; i < target; ++i) {
		struct mkgui_widget w = {0};
		w.type = MKGUI_LABEL;
		w.id = start_id + i;
		w.parent_id = 1;
		uint32_t ok = mkgui_widget_add(win, w, 0);
		CHECK(ok == 1, "growth: add failed at i=%u (count=%u, cap=%u)", i, win->widget_count, win->widget_cap);
		if(!ok) {
			break;
		}
	}
	CHECK(win->widget_count == before + target, "growth: count %u, expected %u", win->widget_count, before + target);
	CHECK(win->widget_cap >= win->widget_count, "growth: cap %u < count %u", win->widget_cap, win->widget_count);

	for(uint32_t i = 0; i < target; ++i) {
		struct mkgui_widget *w = find_widget(win, start_id + i);
		CHECK(w != NULL, "growth: find_widget(%u) NULL", start_id + i);
	}
	verify_integrity(win, "growth");

	for(uint32_t i = 0; i < target; ++i) {
		mkgui_widget_remove(win, start_id + i);
	}
	CHECK(win->widget_count == before, "growth cleanup: count %u, expected %u", win->widget_count, before);
	verify_integrity(win, "growth_cleanup");
}

// [=]===^=[ test_insert_stress ]====================================[=]
static void test_insert_stress(struct mkgui_window *win) {
	fprintf(stderr, "  test_insert_stress...\n");

	uint32_t anchor_id = 20000;
	struct mkgui_widget anchor = { .type = MKGUI_LABEL, .id = anchor_id, .parent_id = 1 };
	mkgui_widget_add(win, anchor, 0);

	uint32_t count = 300;
	for(uint32_t i = 0; i < count; ++i) {
		struct mkgui_widget w = {0};
		w.type = MKGUI_LABEL;
		w.id = anchor_id + 1 + i;
		w.parent_id = 1;
		uint32_t ok = mkgui_widget_add(win, w, anchor_id);
		CHECK(ok == 1, "insert_stress: add failed at i=%u", i);
		if(!ok) {
			break;
		}
	}

	int32_t ai = find_widget_idx(win, anchor_id);
	CHECK(ai >= 0, "insert_stress: anchor not found");
	if(ai >= 0) {
		for(uint32_t i = 0; i < count; ++i) {
			uint32_t expected_id = anchor_id + count - i;
			CHECK(win->widgets[ai + 1 + (int32_t)i].id == expected_id, "insert_stress: widgets[%d].id = %u, expected %u", ai + 1 + (int32_t)i, win->widgets[ai + 1 + (int32_t)i].id, expected_id);
		}
	}
	verify_integrity(win, "insert_stress");

	for(uint32_t i = 0; i < count; ++i) {
		mkgui_widget_remove(win, anchor_id + 1 + i);
	}
	mkgui_widget_remove(win, anchor_id);
}

// [=]===^=[ test_aux_data ]========================================[=]
static void test_aux_data(struct mkgui_window *win) {
	fprintf(stderr, "  test_aux_data...\n");

	uint32_t slider_before = win->slider_count;
	uint32_t input_before = win->input_count;

	struct mkgui_widget s = { .type = MKGUI_SLIDER, .id = 30001, .parent_id = 1 };
	struct mkgui_widget inp = { .type = MKGUI_INPUT, .id = 30002, .parent_id = 1 };
	mkgui_widget_add(win, s, 0);
	mkgui_widget_add(win, inp, 0);

	CHECK(win->slider_count == slider_before + 1, "aux: slider_count %u, expected %u", win->slider_count, slider_before + 1);
	CHECK(win->input_count == input_before + 1, "aux: input_count %u, expected %u", win->input_count, input_before + 1);

	struct mkgui_slider_data *sd = find_slider_data(win, 30001);
	CHECK(sd != NULL, "aux: slider data not found");
	struct mkgui_input_data *id_data = find_input_data(win, 30002);
	CHECK(id_data != NULL, "aux: input data not found");

	mkgui_widget_remove(win, 30001);
	CHECK(win->slider_count == slider_before, "aux: slider_count after remove %u, expected %u", win->slider_count, slider_before);
	CHECK(find_slider_data(win, 30001) == NULL, "aux: slider data still found after remove");

	mkgui_widget_remove(win, 30002);
	CHECK(win->input_count == input_before, "aux: input_count after remove %u, expected %u", win->input_count, input_before);

	for(uint32_t i = 0; i < 50; ++i) {
		struct mkgui_widget sl = { .type = MKGUI_SLIDER, .id = 31000 + i, .parent_id = 1 };
		mkgui_widget_add(win, sl, 0);
	}
	CHECK(win->slider_count == slider_before + 50, "aux growth: slider_count %u, expected %u", win->slider_count, slider_before + 50);
	for(uint32_t i = 0; i < 50; ++i) {
		mkgui_widget_remove(win, 31000 + i);
	}
	CHECK(win->slider_count == slider_before, "aux growth cleanup: slider_count %u", win->slider_count);
}

// [=]===^=[ test_aux_index ]=================================================================[=]
static void test_aux_index(struct mkgui_window *win) {
	uint32_t before = win->widget_count;
	uint32_t capacity = win->widget_cap;
	struct mkgui_widget parent = { .type = MKGUI_COLUMN, .id = 40000, .parent_id = 1, .flags = MKGUI_SCROLL };
	struct mkgui_widget toggle = { .type = MKGUI_TOGGLE, .parent_id = parent.id };
	struct mkgui_widget progress = { .type = MKGUI_PROGRESS, .id = 40001, .parent_id = parent.id, .style = MKGUI_PROGRESS_SHIMMER };
	CHECK(mkgui_widget_add(win, parent, 0), "add scrolling parent");
	CHECK(mkgui_widget_add(win, progress, 0), "add progress bar");

	for(uint32_t i = 0; i < 300; ++i) {
		toggle.id = 50000 + i;
		CHECK(mkgui_widget_add(win, toggle, 0), "add toggle %u", i);

	}

	CHECK(win->widget_cap > capacity, "auxiliary indices survive arena growth");
	toggle.id = 50000 + 4096;
	CHECK(mkgui_widget_add(win, toggle, 50000), "insert colliding ID after first toggle");
	mkgui_toggle_set(win, toggle.id, 1);
	mkgui_toggle_set(win, 50299, 1);
	CHECK(!find_toggle_data(win, progress.id) && !find_toggle_data(win, 60000), "unrelated and missing IDs have no toggle state");
	CHECK(mkgui_widget_remove(win, 50000), "remove first toggle");
	CHECK(mkgui_toggle_get(win, toggle.id) == 1, "moved colliding toggle retains state");
	toggle.parent_id = 1;
	toggle.id = 50000;
	CHECK(mkgui_widget_add(win, toggle, parent.id), "reuse removed ID");
	poll_prepare(win);
	CHECK(!mkgui_toggle_get(win, 50000) && mkgui_toggle_get(win, 50299) == 1, "reused and shifted IDs have independent states");
	CHECK(find_box_scroll(win, parent.id) && find_progress_data(win, progress.id), "poll preparation preserves scroll and animation slots");

	for(uint32_t i = 0; i < win->widget_count; ++i) {
		if(win->widgets[i].type == MKGUI_TOGGLE) {
			struct mkgui_toggle_data *td = find_toggle_data_at(win, i);
			CHECK(td && td->widget_id == win->widgets[i].id && td == find_toggle_data(win, win->widgets[i].id), "toggle slot %u matches ID", i);

		}
	}

	CHECK(mkgui_widget_remove(win, parent.id), "remove parent and descendants");
	CHECK(win->toggle_count == 1 && !find_toggle_data(win, 50299) && find_toggle_data(win, 50000), "cascade preserves surviving toggle");
	CHECK(mkgui_widget_remove(win, 50000) && win->widget_count == before, "remove surviving toggle");

}

// [=]===^=[ test_view_slots ]================================================================[=]
static void test_view_slots(struct mkgui_window *win) {
	struct mkgui_column column = { .label = "Name", .width = 80, .cell_type = MKGUI_CELL_TEXT };
	struct mkgui_widget list = { .type = MKGUI_LISTVIEW, .id = 60001, .parent_id = 1 };
	CHECK(mkgui_widget_add(win, list, 0), "add unconfigured list");
	CHECK(!find_listv_data(win, list.id), "list has no slot before setup");
	CHECK(!win->arenas.listvs.base, "unconfigured list reserves no slots");
	mkgui_listview_setup(win, list.id, 3, 1, &column, NULL, NULL);
	mkgui_listview_setup(win, list.id, 5, 1, &column, NULL, NULL);
	mkgui_listview_setup(win, 60002, 7, 1, &column, NULL, NULL);
	CHECK(win->listv_count == 2 && win->pending_views == 1, "repeated setup reuses the same slot");
	CHECK(mkgui_widget_remove(win, list.id), "move unattached list state into removed slot");
	list.id = 60002;
	CHECK(mkgui_widget_add(win, list, 1), "attach preconfigured list");
	struct mkgui_listview_data *lv = find_listv_data_at(win, 1);
	CHECK(lv && lv->row_count == 7 && !win->pending_views, "preconfigured list retains state");
	list.id = 60003;
	CHECK(mkgui_widget_add(win, list, 1), "insert another list");
	mkgui_listview_setup(win, list.id, 9, 1, &column, NULL, NULL);
	CHECK(mkgui_widget_remove(win, 60002), "move configured list state");
	poll_prepare(win);
	lv = find_listv_data_at(win, 1);
	CHECK(lv && lv->row_count == 9 && lv == find_listv_data(win, list.id), "moved list remains indexed after polling");
	list.id = 60005;
	list.style = MKGUI_LISTVIEW_MULTI_SELECT;
	CHECK(mkgui_widget_add(win, list, 1), "insert multiselect list");
	mkgui_listview_setup(win, list.id, MKGUI_MAX_MULTI_SEL, 1, &column, NULL, NULL);
	int32_t rows[MKGUI_MAX_MULTI_SEL];

	for(uint32_t i = 0; i < MKGUI_MAX_MULTI_SEL; ++i) {
		rows[i] = (int32_t)i;

	}

	lv = find_listv_data(win, list.id);
	CHECK(mkgui_listview_set_multi_sel(win, list.id, rows, MKGUI_INLINE_SELECTION, 0) && !lv->multi_sel.expanded, "small selections stay inline");
	CHECK(selection_toggle(&lv->multi_sel, &lv->multi_sel_count, MKGUI_INLINE_SELECTION), "extend inline selection");
	CHECK(lv->multi_sel.expanded && lv->multi_sel_count == MKGUI_INLINE_SELECTION + 1 && !memcmp(lv->multi_sel.expanded, rows, lv->multi_sel_count * sizeof(*rows)), "toggle preserves selection across expansion");
	CHECK(mkgui_listview_set_multi_sel(win, list.id, rows, MKGUI_MAX_MULTI_SEL, 0), "select maximum rows");
	int32_t *expanded = lv->multi_sel.expanded;
	struct mkgui_column *columns = lv->columns;
	CHECK(mkgui_widget_remove(win, 60003), "move multiselect list state");
	poll_prepare(win);
	lv = find_listv_data_at(win, 1);
	CHECK(lv && lv->row_count == MKGUI_MAX_MULTI_SEL && lv == find_listv_data(win, list.id), "moved multiselect list retains row count");
	CHECK(lv->columns == columns && lv->multi_sel.expanded == expanded && !memcmp(expanded, rows, sizeof(rows)), "expanded selection and columns survive slot move");
	mkgui_listview_setup(win, list.id, 9, 1, &column, NULL, NULL);
	CHECK(!lv->multi_sel_count && lv->multi_sel.expanded == expanded && lv->columns == columns, "setup reuses list storage");
	CHECK(mkgui_widget_remove(win, list.id) && !win->listv_count, "remove configured list");

	struct mkgui_widget tree = { .type = MKGUI_TREELIST, .id = 60004, .parent_id = 1, .style = MKGUI_TREELIST_MULTI_SELECT };
	CHECK(mkgui_widget_add(win, tree, 0), "add unconfigured tree");
	struct mkgui_treelist_data *tl = find_treelist_data(win, tree.id);
	CHECK(!tl->columns && !tl->multi_sel.expanded, "unconfigured tree uses inline state");
	mkgui_treelist_setup(win, tree.id, 1, &column);
	columns = tl->columns;

	for(uint32_t i = 0; i <= MKGUI_INLINE_SELECTION; ++i) {
		rows[i] = (int32_t)mkgui_treelist_add(win, tree.id, 0, NULL, NULL);

	}

	CHECK(mkgui_treelist_set_multi_sel(win, tree.id, rows, MKGUI_INLINE_SELECTION + 1, -1), "select more than inline tree capacity");
	expanded = tl->multi_sel.expanded;
	mkgui_treelist_clear(win, tree.id);
	CHECK(expanded && tl->multi_sel.expanded == expanded && !tl->multi_sel_count && tl->columns == columns, "clear retains tree storage");
	CHECK(mkgui_widget_remove(win, tree.id), "remove expanded tree");

}

// [=]===^=[ test_remove_window_blocked ]============================[=]
static void test_remove_window_blocked(struct mkgui_window *win) {
	fprintf(stderr, "  test_remove_window_blocked...\n");
	uint32_t before = win->widget_count;
	uint32_t ok = mkgui_widget_remove(win, 1);
	CHECK(ok == 0, "remove_window: should return 0");
	CHECK(win->widget_count == before, "remove_window: count changed");
}

// [=]===^=[ main ]=================================================[=]
int32_t main(void) {
	struct mkgui_widget initial[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Test", "", 0, 200, 100, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, 2, "",     "", 1, 0,   0,   0, 0, 0),
	};

	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, initial, 2, NULL, 0, 0);
	if(!win) {
		fprintf(stderr, "FAIL: mkgui_window_create returned NULL\n");
		mkgui_ctx_destroy(ctx);
		return 1;
	}

	fprintf(stderr, "Running dynamic widget tests...\n");
	fprintf(stderr, "  initial: count=%u cap=%u\n", win->widget_count, win->widget_cap);

	CHECK(!win->arenas.inputs.base && !win->input_cap && !win->inputs, "unused inputs have no reservation");
	CHECK(!win->arenas.listvs.committed && !win->arenas.treelists.reserved, "unused views have no storage");
	CHECK(win->box_scroll_cap == MKGUI_GROW_AUX && win->arenas.box_scrolls.committed, "first box commits one block");
	test_basic_add(win);
	test_insert_after(win);
	test_insert_first_child(win);
	test_remove(win);
	test_remove_cascade(win);
	test_growth_boundary(win);
	test_insert_stress(win);
	test_aux_data(win);
	test_remove_window_blocked(win);
	struct mkgui_widget invalid = { .type = MKGUI_WIDGET_COUNT, .id = 32000, .parent_id = 1 };
	uint32_t count_before_invalid = win->widget_count;
	CHECK(mkgui_widget_add(win, invalid, 0) == 0, "invalid widget type should be rejected");
	CHECK(win->widget_count == count_before_invalid, "invalid widget type changed widget count");

	verify_integrity(win, "final");

	mkgui_window_destroy(win);
	win = mkgui_window_create(ctx, NULL, initial, 2, NULL, 0, 0);

	if(win) {
		struct mkgui_widget input = { .type = MKGUI_INPUT, .parent_id = 1 };

		for(uint32_t i = 0; i < MKGUI_GROW_AUX; ++i) {
			input.id = 70000 + i;
			CHECK(mkgui_widget_add(win, input, 0), "fill first input block");

		}

		struct mkgui_input_data *base = win->inputs;
		size_t reserved = win->arenas.inputs.reserved;
		uint32_t before = win->widget_count;
		win->arenas.inputs.reserved = win->arenas.inputs.committed;
		++input.id;
		CHECK(!mkgui_widget_add(win, input, 1), "exhausted arena rejects insertion");
		win->arenas.inputs.reserved = reserved;
		CHECK(win->widget_count == before && win->input_count == MKGUI_GROW_AUX && find_widget_idx(win, input.id) < 0, "failed insertion preserves widget and slot counts");
		CHECK(mkgui_widget_add(win, input, 1) && win->inputs == base && win->input_cap == 2 * MKGUI_GROW_AUX, "retry grows in place");

		for(uint32_t i = 0; i <= MKGUI_GROW_AUX; ++i) {
			CHECK(mkgui_widget_remove(win, 70000 + i), "remove input after growth");

		}

		test_aux_index(win);
		test_view_slots(win);
		mkgui_window_destroy(win);

	} else {
		CHECK(0, "could not create window for auxiliary lookup tests");

	}

	mkgui_ctx_destroy(ctx);

	if(fail_count == 0) {
		fprintf(stderr, "All tests passed.\n");
	} else {
		fprintf(stderr, "%u test(s) FAILED.\n", fail_count);
	}
	return fail_count ? 1 : 0;
}
