// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT
//
// Layout test harness for mkgui.
// Creates widget trees, runs layout, and checks computed rects.
// Build: gcc -std=c99 -O2 test_layout.c -o test_layout $(pkg-config --cflags freetype2) -lX11 -lXext $(pkg-config --libs freetype2) -lm

#include "../mkgui.c"
#include "test_frame.h"

struct layout_stride_widget {
	struct mkgui_widget widget;
	uint32_t extra;
};

static uint32_t tests_run;
static uint32_t tests_passed;
static uint32_t tests_failed;

#define TEST_BEGIN(name) \
	do { \
		++tests_run; \
		char *test_name__ = (name); \
		uint32_t fail__ = 0;

#define CHECK(cond, fmt, ...) \
	do { \
		if(!(cond)) { \
			if(!fail__) { \
				fprintf(stderr, "FAIL: %s\n", test_name__); \
			} \
			fprintf(stderr, "  line %d: " fmt "\n", __LINE__, ##__VA_ARGS__); \
			fail__ = 1; \
		} \
	} while(0)

#define TEST_END() \
		if(fail__) { \
			++tests_failed; \
		} else { \
			++tests_passed; \
		} \
	} while(0)

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static struct mkgui_window *create_and_layout(struct mkgui_widget *widgets, uint32_t count, struct mkgui_ctx **out_ctx) {
	*out_ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(*out_ctx, NULL, widgets, count, NULL, 0, 0);
	if(!win) {
		fprintf(stderr, "FATAL: mkgui_window_create returned NULL\n");
		mkgui_ctx_destroy(*out_ctx);
		*out_ctx = NULL;
		return NULL;
	}
	layout_widgets(win);
	return win;
}

static struct mkgui_rect get_rect(struct mkgui_window *win, uint32_t id) {
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		struct mkgui_rect zero = {0, 0, 0, 0};
		return zero;
	}
	return win->rects[idx];
}

static void check_no_overlap_siblings(struct mkgui_window *win, uint32_t parent_id, char *test_name, uint32_t *fail) {
	uint32_t children[256];
	uint32_t child_count = 0;
	for(uint32_t i = 0; i < win->widget_count; ++i) {
		if(win->widgets[i].parent_id == parent_id && !(win->widgets[i].flags & MKGUI_HIDDEN)) {
			if(child_count < 256) {
				children[child_count++] = i;
			}
		}
	}
	for(uint32_t a = 0; a < child_count; ++a) {
		struct mkgui_rect ra = win->rects[children[a]];
		for(uint32_t b = a + 1; b < child_count; ++b) {
			struct mkgui_rect rb = win->rects[children[b]];
			uint32_t overlap_x = (ra.x < rb.x + rb.w) && (ra.x + ra.w > rb.x);
			uint32_t overlap_y = (ra.y < rb.y + rb.h) && (ra.y + ra.h > rb.y);
			if(overlap_x && overlap_y && ra.w > 0 && ra.h > 0 && rb.w > 0 && rb.h > 0) {
				fprintf(stderr, "  overlap: widget[%u] id=%u (%d,%d %dx%d) vs widget[%u] id=%u (%d,%d %dx%d)\n", children[a], win->widgets[children[a]].id, ra.x, ra.y, ra.w, ra.h, children[b], win->widgets[children[b]].id, rb.x, rb.y, rb.w, rb.h);
				*fail = 1;
			}
		}
	}
}

static void check_children_inside_parent(struct mkgui_window *win, uint32_t parent_id, char *test_name, uint32_t *fail) {
	int32_t pi = find_widget_idx(win, parent_id);
	if(pi < 0) {
		return;
	}
	struct mkgui_rect pr = win->rects[pi];
	for(uint32_t i = 0; i < win->widget_count; ++i) {
		if(win->widgets[i].parent_id == parent_id && !(win->widgets[i].flags & MKGUI_HIDDEN)) {
			struct mkgui_rect cr = win->rects[i];
			if(cr.w <= 0 || cr.h <= 0) {
				continue;
			}

			if(cr.x < pr.x || cr.y < pr.y || cr.x + cr.w > pr.x + pr.w || cr.y + cr.h > pr.y + pr.h) {
				fprintf(stderr, "  outside parent: widget[%u] id=%u (%d,%d %dx%d) parent id=%u (%d,%d %dx%d)\n", i, win->widgets[i].id, cr.x, cr.y, cr.w, cr.h, parent_id, pr.x, pr.y, pr.w, pr.h);
				*fail = 1;
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

// [=]===^=[ test_column_basic ]=====================================[=]
static void test_column_basic(void) {
	TEST_BEGIN("column: children get positive size and don't overlap");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, BTN2 = 4, BTN3 = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,    600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,  0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", COLUMN1, 0,  0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "B",    "", COLUMN1, 0,  0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN3,  "C",    "", COLUMN1, 0,  0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		for(uint32_t id = BTN1; id <= BTN3; ++id) {
			struct mkgui_rect r = get_rect(win, id);
			CHECK(r.w > 0, "id=%u w=%d", id, r.w);
			CHECK(r.h > 0, "id=%u h=%d", id, r.h);
		}
		check_no_overlap_siblings(win, COLUMN1, test_name__, &fail__);
		check_children_inside_parent(win, COLUMN1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_row_basic ]=====================================[=]
static void test_row_basic(void) {
	TEST_BEGIN("row: children get positive size and don't overlap");
	enum { WIN = 1, ROW1 = 2, BTN1 = 3, BTN2 = 4, BTN3 = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_ROW,    ROW1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", ROW1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "B",    "", ROW1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN3,  "C",    "", ROW1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		for(uint32_t id = BTN1; id <= BTN3; ++id) {
			struct mkgui_rect r = get_rect(win, id);
			CHECK(r.w > 0, "id=%u w=%d", id, r.w);
			CHECK(r.h > 0, "id=%u h=%d", id, r.h);
		}
		check_no_overlap_siblings(win, ROW1, test_name__, &fail__);
		check_children_inside_parent(win, ROW1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_weights ]========================================[=]
static void test_weights(void) {
	TEST_BEGIN("column: weight=2 gets roughly double the extra space of weight=1");
	enum { WIN = 1, COLUMN1 = 2, LBL1 = 3, LBL2 = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL1,  "A",    "", COLUMN1, 0,   0,   0, 0, 1),
		MKGUI_W(MKGUI_LABEL,  LBL2,  "B",    "", COLUMN1, 0,   0,   0, 0, 2),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 4, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect r1 = get_rect(win, LBL1);
		struct mkgui_rect r2 = get_rect(win, LBL2);
		CHECK(r1.h > 0, "lbl1 h=%d", r1.h);
		CHECK(r2.h > 0, "lbl2 h=%d", r2.h);
		CHECK(r2.h > r1.h, "weight=2 (%d) should be taller than weight=1 (%d)", r2.h, r1.h);
		int32_t nh = natural_height(win, MKGUI_LABEL);
		int32_t extra1 = r1.h - nh;
		int32_t extra2 = r2.h - nh;
		CHECK(extra1 > 0 && extra2 > 0, "both should get extra space: e1=%d e2=%d", extra1, extra2);
		int32_t tolerance = 3;
		CHECK(extra2 >= extra1 * 2 - tolerance && extra2 <= extra1 * 2 + tolerance, "weight=2 extra=%d, expected ~%d (2x of %d)", extra2, extra1 * 2, extra1);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_fixed_width ]====================================[=]
static void test_fixed_width(void) {
	TEST_BEGIN("row: FIXED widget gets its declared width");
	enum { WIN = 1, ROW1 = 2, BTN1 = 3, BTN2 = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_ROW,    ROW1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "Fix",  "", ROW1, 120, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "Flex", "", ROW1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 4, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect r1 = get_rect(win, BTN1);
		struct mkgui_rect r2 = get_rect(win, BTN2);
		CHECK(r1.w == 120, "fixed btn w=%d, expected 120", r1.w);
		CHECK(r2.w > r1.w, "flex btn w=%d should be wider than fixed %d", r2.w, r1.w);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_hidden_no_space ]=================================[=]
static void test_hidden_no_space(void) {
	TEST_BEGIN("column: hidden widgets get zero rect and don't affect siblings");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, BTN2 = 4, BTN3 = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "Hid",  "", COLUMN1, 0,   0,   MKGUI_HIDDEN, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN3,  "C",    "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect r1 = get_rect(win, BTN1);
		struct mkgui_rect r3 = get_rect(win, BTN3);
		CHECK(r1.w > 0 && r1.h > 0, "btn1 should be visible");
		CHECK(r3.w > 0 && r3.h > 0, "btn3 should be visible");
		int32_t gap_between = r3.y - (r1.y + r1.h);
		CHECK(gap_between < r1.h, "gap between btn1 and btn3 (%d) should be small (no hidden btn space)", gap_between);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_chrome_no_overlap ]===============================[=]
static void test_chrome_no_overlap(void) {
	TEST_BEGIN("window: chrome (menu, toolbar, statusbar) does not overlap content");
	enum { WIN = 1, MENU1 = 2, MI1 = 3, TB = 4, TB_BTN = 5, SB = 6, COLUMN1 = 7, BTN1 = 8 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,    WIN,    "Test",  "", 0,   600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_MENU,      MENU1,  "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_MENUITEM,  MI1,    "File",  "", MENU1, 0, 0,   0, 0, 0),
		MKGUI_W(MKGUI_TOOLBAR,   TB,     "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,    TB_BTN, "Save",  "", TB,  0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_STATUSBAR, SB,     "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,    COLUMN1,  "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,    BTN1,   "Click", "", COLUMN1, 0, 0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 8, &ctx);
	CHECK(win, "create failed");
	if(win) {
		mkgui_statusbar_setup(win, SB, 1, (int32_t[]){-1});
		layout_widgets(win);
		struct mkgui_rect menu_r = get_rect(win, MENU1);
		struct mkgui_rect tb_r   = get_rect(win, TB);
		struct mkgui_rect sb_r   = get_rect(win, SB);
		struct mkgui_rect column_r = get_rect(win, COLUMN1);

		CHECK(menu_r.h > 0, "menu h=%d", menu_r.h);
		CHECK(tb_r.h > 0, "toolbar h=%d", tb_r.h);
		CHECK(sb_r.h > 0, "statusbar h=%d", sb_r.h);
		CHECK(column_r.h > 0, "content column h=%d", column_r.h);

		CHECK(tb_r.y >= menu_r.y + menu_r.h, "toolbar y=%d should be below menu bottom=%d", tb_r.y, menu_r.y + menu_r.h);
		CHECK(column_r.y >= tb_r.y + tb_r.h, "content y=%d should be below toolbar bottom=%d", column_r.y, tb_r.y + tb_r.h);
		CHECK(column_r.y + column_r.h <= sb_r.y, "content bottom=%d should be above statusbar y=%d", column_r.y + column_r.h, sb_r.y);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_deep_auto ]=================================================================[=]
static void test_deep_auto(void) {
	TEST_BEGIN("alternating auto-sized containers preserve both leaf dimensions");
	struct mkgui_widget widgets[26] = { { .type = MKGUI_WINDOW, .id = 1, .w = 400, .h = 300, .flags = MKGUI_NO_PAD } };

	for(uint32_t i = 1; i <= 24; ++i) {
		widgets[i] = (struct mkgui_widget){ .type = i & 1 ? MKGUI_COLUMN : MKGUI_ROW, .id = i + 1, .parent_id = i, .flags = MKGUI_NO_PAD };

	}

	widgets[25] = (struct mkgui_widget){ .type = MKGUI_LABEL, .id = 26, .parent_id = 25, .w = 113, .h = 37 };
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 26, &ctx);
	CHECK(win, "create failed");

	if(win) {
		int32_t width, height;
		mkgui_get_min_size(win, &width, &height);
		CHECK(width == sc(win, 113) && height == sc(win, 37), "unexpected minimum %d x %d", width, height);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_empty_scroll_layout ]========================================================[=]
static void test_empty_scroll_layout(uint32_t type) {
	TEST_BEGIN("scroll extent after removing the last child");
	enum { WIN = 1, BOX, CHILD };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN, "Scroll", "", 0, 320, 240, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(type, BOX, "", "", WIN, 0, 0, MKGUI_SCROLL, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 2, &ctx);
	CHECK(win, "create scroll container");

	if(win) {
		struct mkgui_box_scroll *scroll = find_box_scroll(win, BOX);
		int32_t empty = type == MKGUI_ROW ? scroll->content_w : scroll->content_h;
		struct mkgui_widget child = MKGUI_W(MKGUI_BUTTON, CHILD, "Child", "", BOX, 400, 400, MKGUI_FIXED, 0, 0);
		CHECK(mkgui_widget_add(win, child, 0), "add scroll child");
		mkgui_flush(win);
		CHECK((type == MKGUI_ROW ? scroll->content_w : scroll->content_h) > empty, "child increases scroll extent");
		CHECK(mkgui_widget_remove(win, CHILD), "remove scroll child");
		mkgui_flush(win);
		CHECK((type == MKGUI_ROW ? scroll->content_w : scroll->content_h) == empty, "empty scroll extent restored");
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_nested_containers ]===============================[=]
static void test_nested_containers(void) {
	TEST_BEGIN("nested: column inside row inside tab inside window");
	enum { WIN = 1, TABS = 2, TAB1 = 3, ROW1 = 4, COLUMN1 = 5, BTN1 = 6, BTN2 = 7, BTN3 = 8 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_TABS,   TABS,  "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TAB,    TAB1,  "Tab1", "", TABS,  0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_ROW,    ROW1, "",     "", TAB1,  0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", ROW1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "B",    "", ROW1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN3,  "C",    "", ROW1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 8, &ctx);
	CHECK(win, "create failed");
	if(win) {
		for(uint32_t id = BTN1; id <= BTN3; ++id) {
			struct mkgui_rect r = get_rect(win, id);
			CHECK(r.w > 0, "id=%u w=%d", id, r.w);
			CHECK(r.h > 0, "id=%u h=%d", id, r.h);
		}
		check_no_overlap_siblings(win, ROW1, test_name__, &fail__);
		check_children_inside_parent(win, ROW1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_split_children_positive ]=========================[=]
static void test_split_children_positive(void) {
	TEST_BEGIN("split_lr: both panes get positive dimensions");
	enum { WIN = 1, SPLIT = 2, LEFT = 3, RIGHT = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_SPLIT_LR, SPLIT, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, LEFT,  "",     "", SPLIT, 0,   0,   MKGUI_REGION_LEFT, 0, 0),
		MKGUI_W(MKGUI_COLUMN, RIGHT, "",     "", SPLIT, 0,   0,   MKGUI_REGION_RIGHT, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 4, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect lr = get_rect(win, LEFT);
		struct mkgui_rect rr = get_rect(win, RIGHT);
		CHECK(lr.w > 0, "left pane w=%d", lr.w);
		CHECK(lr.h > 0, "left pane h=%d", lr.h);
		CHECK(rr.w > 0, "right pane w=%d", rr.w);
		CHECK(rr.h > 0, "right pane h=%d", rr.h);
		CHECK(rr.x > lr.x, "right pane x=%d should be after left pane x=%d", rr.x, lr.x);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_split_tb_children_positive ]=========================[=]
static void test_split_tb_children_positive(void) {
	TEST_BEGIN("split_tb: both panes get positive dimensions");
	enum { WIN = 1, SPLIT = 2, TOP = 3, BOT = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_SPLIT_TB, SPLIT, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, TOP,   "",     "", SPLIT, 0,   0,   MKGUI_REGION_TOP, 0, 0),
		MKGUI_W(MKGUI_COLUMN, BOT,   "",     "", SPLIT, 0,   0,   MKGUI_REGION_BOTTOM, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 4, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect tr = get_rect(win, TOP);
		struct mkgui_rect br = get_rect(win, BOT);
		CHECK(tr.w > 0, "top pane w=%d", tr.w);
		CHECK(tr.h > 0, "top pane h=%d", tr.h);
		CHECK(br.w > 0, "bottom pane w=%d", br.w);
		CHECK(br.h > 0, "bottom pane h=%d", br.h);
		CHECK(br.y > tr.y, "bottom pane y=%d should be below top pane y=%d", br.y, tr.y);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_many_children_no_zero ]===========================[=]
static void test_many_children_no_zero(void) {
	TEST_BEGIN("column: 20 flex children all get positive height");
	enum { WIN = 1, COLUMN1 = 2 };
	struct mkgui_widget widgets[22];
	widgets[0] = (struct mkgui_widget)MKGUI_W(MKGUI_WINDOW, WIN, "Test", "", 0, 600, 400, 0, 0, 0);
	widgets[1] = (struct mkgui_widget)MKGUI_W(MKGUI_COLUMN, COLUMN1, "", "", WIN, 0, 0, 0, 0, 0);
	for(uint32_t i = 0; i < 20; ++i) {
		widgets[2 + i] = (struct mkgui_widget)MKGUI_W(MKGUI_BUTTON, 10 + i, "Btn", "", COLUMN1, 0, 0, 0, 0, 0);
	}
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 22, &ctx);
	CHECK(win, "create failed");
	if(win) {
		for(uint32_t i = 0; i < 20; ++i) {
			struct mkgui_rect r = get_rect(win, 10 + i);
			CHECK(r.h > 0, "id=%u h=%d (should be > 0)", 10 + i, r.h);
			CHECK(r.w > 0, "id=%u w=%d (should be > 0)", 10 + i, r.w);
		}
		check_no_overlap_siblings(win, COLUMN1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_small_window_no_zero ]=============================[=]
static void test_small_window_no_zero(void) {
	TEST_BEGIN("small window: widgets compress but stay positive");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, BTN2 = 4, LV = 5, BTN3 = 6 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     200, 100, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LISTVIEW, LV,    "",     "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN3,  "C",    "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 6, &ctx);
	CHECK(win, "create failed");
	if(win) {
		for(uint32_t id = BTN1; id <= BTN3; ++id) {
			struct mkgui_rect r = get_rect(win, id);
			CHECK(r.w > 0, "id=%u w=%d", id, r.w);
			CHECK(r.h > 0, "id=%u h=%d", id, r.h);
		}
		struct mkgui_rect lv_r = get_rect(win, LV);
		CHECK(lv_r.w > 0, "listview w=%d", lv_r.w);
		CHECK(lv_r.h > 0, "listview h=%d", lv_r.h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_form_layout ]=====================================[=]
static void test_form_layout(void) {
	TEST_BEGIN("form: label+control pairs don't overlap and stay inside form");
	enum { WIN = 1, FORM1 = 2, LBL1 = 3, INP1 = 4, LBL2 = 5, INP2 = 6 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test",  "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_FORM,   FORM1, "",      "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL1,  "Name",  "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,  INP1,  "",       "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL2,  "Email", "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,  INP2,  "",       "", FORM1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 6, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect l1 = get_rect(win, LBL1);
		struct mkgui_rect i1 = get_rect(win, INP1);
		struct mkgui_rect l2 = get_rect(win, LBL2);
		CHECK(l1.w > 0 && l1.h > 0, "label1 has size");
		CHECK(i1.w > 0 && i1.h > 0, "input1 has size");
		CHECK(l1.x + l1.w <= i1.x, "label1 right=%d should be left of input1 x=%d", l1.x + l1.w, i1.x);
		CHECK(l2.y > l1.y, "row2 y=%d should be below row1 y=%d", l2.y, l1.y);
		check_children_inside_parent(win, FORM1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_group_collapsed ]=================================[=]
static void test_group_collapsed(void) {
	TEST_BEGIN("group: collapsed group in column uses only header height");
	enum { WIN = 1, COLUMN1 = 2, GRP = 3, BTN1 = 4, BTN2 = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_GROUP,  GRP,   "Grp",  "", COLUMN1, 0,   0,   MKGUI_FIXED, MKGUI_GROUP_COLLAPSIBLE | MKGUI_GROUP_COLLAPSED, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", GRP,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect gr = get_rect(win, GRP);
		int32_t header_h = win->font_height + 4;
		CHECK(gr.h == header_h, "collapsed group h=%d, expected header_h=%d", gr.h, header_h);
		struct mkgui_rect br = get_rect(win, BTN2);
		CHECK(br.h > 0, "sibling button below collapsed group h=%d", br.h);
		CHECK(br.y >= gr.y + gr.h, "sibling y=%d should be below collapsed group bottom=%d", br.y, gr.y + gr.h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_row_many_children_no_zero ]======================[=]
static void test_row_many_children_no_zero(void) {
	TEST_BEGIN("row: 15 flex children all get positive width");
	enum { WIN = 1, ROW1 = 2 };
	struct mkgui_widget widgets[17];
	widgets[0] = (struct mkgui_widget)MKGUI_W(MKGUI_WINDOW, WIN, "Test", "", 0, 600, 400, 0, 0, 0);
	widgets[1] = (struct mkgui_widget)MKGUI_W(MKGUI_ROW, ROW1, "", "", WIN, 0, 0, 0, 0, 0);
	for(uint32_t i = 0; i < 15; ++i) {
		widgets[2 + i] = (struct mkgui_widget)MKGUI_W(MKGUI_BUTTON, 10 + i, "B", "", ROW1, 0, 0, 0, 0, 0);
	}
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 17, &ctx);
	CHECK(win, "create failed");
	if(win) {
		for(uint32_t i = 0; i < 15; ++i) {
			struct mkgui_rect r = get_rect(win, 10 + i);
			CHECK(r.w > 0, "id=%u w=%d (should be > 0)", 10 + i, r.w);
			CHECK(r.h > 0, "id=%u h=%d (should be > 0)", 10 + i, r.h);
		}
		check_no_overlap_siblings(win, ROW1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_mixed_fixed_flex ]================================[=]
static void test_mixed_fixed_flex(void) {
	TEST_BEGIN("column: mixed fixed + flex children, flex gets remaining space");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, LV = 4, BTN2 = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN1,  "Top",  "", COLUMN1, 0,   40,  MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LISTVIEW, LV,    "",     "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN2,  "Bot",  "", COLUMN1, 0,   40,  MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect b1 = get_rect(win, BTN1);
		struct mkgui_rect lv = get_rect(win, LV);
		struct mkgui_rect b2 = get_rect(win, BTN2);
		CHECK(b1.h == 40, "fixed top h=%d, expected 40", b1.h);
		CHECK(b2.h == 40, "fixed bot h=%d, expected 40", b2.h);
		CHECK(lv.h > 40, "flex listview h=%d should be larger than fixed buttons", lv.h);
		check_no_overlap_siblings(win, COLUMN1, test_name__, &fail__);
		check_children_inside_parent(win, COLUMN1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_tabs_content_inside ]==============================[=]
static void test_tabs_content_inside(void) {
	TEST_BEGIN("tabs: tab content stays inside tab area");
	enum { WIN = 1, TABS1 = 2, TAB1 = 3, TAB2 = 4, BTN1 = 5, BTN2 = 6 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,    600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_TABS,   TABS1, "",     "", WIN,  0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TAB,    TAB1,  "T1",   "", TABS1, 0,  0,   0, 0, 0),
		MKGUI_W(MKGUI_TAB,    TAB2,  "T2",   "", TABS1, 0,  0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", TAB1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "B",    "", TAB2, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 6, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect tabs_r = get_rect(win, TABS1);
		struct mkgui_rect btn1_r = get_rect(win, BTN1);
		CHECK(tabs_r.w > 0 && tabs_r.h > 0, "tabs has size");
		CHECK(btn1_r.w > 0 && btn1_r.h > 0, "tab1 btn has size");
		CHECK(btn1_r.x >= tabs_r.x && btn1_r.y >= tabs_r.y && btn1_r.x + btn1_r.w <= tabs_r.x + tabs_r.w && btn1_r.y + btn1_r.h <= tabs_r.y + tabs_r.h, "btn (%d,%d %dx%d) outside tabs (%d,%d %dx%d)", btn1_r.x, btn1_r.y, btn1_r.w, btn1_r.h, tabs_r.x, tabs_r.y, tabs_r.w, tabs_r.h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_resize_smaller ]=================================[=]
static void test_resize_smaller(void) {
	TEST_BEGIN("resize: shrinking window keeps all widgets positive");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, LV = 4, BTN2 = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LISTVIEW, LV,    "",     "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		int32_t sizes[] = { 300, 200, 150, 120, 100 };
		for(uint32_t s = 0; s < 5; ++s) {
			win->win_h = sizes[s];
			dirty_all(win);
			layout_widgets(win);
			for(uint32_t id = BTN1; id <= BTN2; ++id) {
				struct mkgui_rect r = get_rect(win, id);
				CHECK(r.w > 0, "h=%d id=%u w=%d", sizes[s], id, r.w);
				CHECK(r.h > 0, "h=%d id=%u h=%d", sizes[s], id, r.h);
			}
			struct mkgui_rect lv_r = get_rect(win, LV);
			CHECK(lv_r.w > 0, "h=%d listview w=%d", sizes[s], lv_r.w);
			CHECK(lv_r.h > 0, "h=%d listview h=%d", sizes[s], lv_r.h);
		}
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_split_resize_no_negative ]========================[=]
static void test_split_resize_no_negative(void) {
	TEST_BEGIN("split_lr: small window doesn't produce negative pane sizes");
	enum { WIN = 1, SPLIT = 2, LEFT = 3, RIGHT = 4, BTN1 = 5, BTN2 = 6 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     200, 150, 0, 0, 0),
		MKGUI_W(MKGUI_SPLIT_LR, SPLIT, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, LEFT,  "",     "", SPLIT, 0,   0,   MKGUI_REGION_LEFT, 0, 0),
		MKGUI_W(MKGUI_COLUMN, RIGHT, "",     "", SPLIT, 0,   0,   MKGUI_REGION_RIGHT, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "L",    "", LEFT,  0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "R",    "", RIGHT, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 6, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect lr = get_rect(win, LEFT);
		struct mkgui_rect rr = get_rect(win, RIGHT);
		CHECK(lr.w > 0, "left pane w=%d", lr.w);
		CHECK(rr.w > 0, "right pane w=%d", rr.w);
		struct mkgui_rect b1 = get_rect(win, BTN1);
		struct mkgui_rect b2 = get_rect(win, BTN2);
		CHECK(b1.w > 0, "left btn w=%d", b1.w);
		CHECK(b2.w > 0, "right btn w=%d", b2.w);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_full_chrome_stack ]===============================[=]
static void test_full_chrome_stack(void) {
	TEST_BEGIN("window: menu + toolbar + pathbar + statusbar leaves positive content area");
	enum { WIN = 1, MENU1 = 2, MI1 = 3, TB = 4, TB_BTN = 5, PB = 6, SB = 7, COLUMN1 = 8, BTN1 = 9 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,    WIN,    "Test",  "", 0,   600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_MENU,      MENU1,  "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_MENUITEM,  MI1,    "File",  "", MENU1, 0, 0,   0, 0, 0),
		MKGUI_W(MKGUI_TOOLBAR,   TB,     "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,    TB_BTN, "Save",  "", TB,  0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_PATHBAR,   PB,     "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_STATUSBAR, SB,     "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,    COLUMN1,  "",      "", WIN, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,    BTN1,   "Click", "", COLUMN1, 0, 0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 9, &ctx);
	CHECK(win, "create failed");
	if(win) {
		mkgui_statusbar_setup(win, SB, 1, (int32_t[]){-1});
		layout_widgets(win);
		struct mkgui_rect column_r = get_rect(win, COLUMN1);
		CHECK(column_r.h > 0, "content area h=%d after full chrome stack", column_r.h);
		CHECK(column_r.w > 0, "content area w=%d after full chrome stack", column_r.w);
		struct mkgui_rect btn_r = get_rect(win, BTN1);
		CHECK(btn_r.h > 0, "button in content h=%d", btn_r.h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_panel_border ]====================================[=]
static void test_panel_border(void) {
	TEST_BEGIN("panel: children stay inside bordered panel");
	enum { WIN = 1, PANEL1 = 2, BTN1 = 3, BTN2 = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,    "Test", "", 0,      600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_PANEL,  PANEL1, "",     "", WIN,    0,   0,   0, MKGUI_PANEL_BORDER, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,   "A",    "", PANEL1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,   "B",    "", PANEL1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 4, &ctx);
	CHECK(win, "create failed");
	if(win) {
		check_children_inside_parent(win, PANEL1, test_name__, &fail__);
		check_no_overlap_siblings(win, PANEL1, test_name__, &fail__);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_no_widget_zero_size ]=============================[=]
static void test_no_widget_zero_size(void) {
	TEST_BEGIN("universal: no visible widget should have zero width or height");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, INP1 = 4, CB = 5, DD = 6, SL = 7, PG = 8, LBL1 = 9 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test",   "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",        "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN1,  "Button",  "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,    INP1,  "",        "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_CHECKBOX, CB,    "Check",   "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_DROPDOWN, DD,    "",        "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_SLIDER,   SL,    "",        "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_PROGRESS, PG,    "",        "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,    LBL1,  "Label",   "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 9, &ctx);
	CHECK(win, "create failed");
	if(win) {
		for(uint32_t i = 0; i < win->widget_count; ++i) {
			if(win->widgets[i].flags & MKGUI_HIDDEN) {
				continue;
			}

			if(win->widgets[i].type == MKGUI_WINDOW) {
				continue;
			}
			struct mkgui_rect r = win->rects[i];
			CHECK(r.w > 0, "widget[%u] id=%u type=%u w=%d", i, win->widgets[i].id, win->widgets[i].type, r.w);
			CHECK(r.h > 0, "widget[%u] id=%u type=%u h=%d", i, win->widgets[i].id, win->widgets[i].type, r.h);
		}
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_listview_min_height ]=============================[=]
static void test_listview_min_height(void) {
	TEST_BEGIN("column: listview under pressure keeps minimum height (3 rows)");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, BTN2 = 4, BTN3 = 5, BTN4 = 6, BTN5 = 7, LV = 8 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     300, 200, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN3,  "C",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN4,  "D",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN5,  "E",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LISTVIEW, LV,    "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 8, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect lv_r = get_rect(win, LV);
		int32_t min_h = win->row_height * 3;
		CHECK(lv_r.h >= min_h, "listview h=%d, minimum should be %d (3 rows)", lv_r.h, min_h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_textarea_min_height ]=============================[=]
static void test_textarea_min_height(void) {
	TEST_BEGIN("column: textarea under pressure keeps minimum height");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, BTN2 = 4, BTN3 = 5, BTN4 = 6, TA = 7 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     300, 200, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN3,  "C",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN4,  "D",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TEXTAREA, TA,    "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 7, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect ta_r = get_rect(win, TA);
		int32_t min_h = win->row_height * 3;
		CHECK(ta_r.h >= min_h, "textarea h=%d, minimum should be %d (3 rows)", ta_r.h, min_h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_row_min_width ]==================================[=]
static void test_row_min_width(void) {
	TEST_BEGIN("row: flex children keep minimum width under pressure");
	enum { WIN = 1, ROW1 = 2 };
	struct mkgui_widget widgets[22];
	widgets[0] = (struct mkgui_widget)MKGUI_W(MKGUI_WINDOW, WIN, "Test", "", 0, 200, 200, 0, 0, 0);
	widgets[1] = (struct mkgui_widget)MKGUI_W(MKGUI_ROW, ROW1, "", "", WIN, 0, 0, 0, 0, 0);
	for(uint32_t i = 0; i < 20; ++i) {
		widgets[2 + i] = (struct mkgui_widget)MKGUI_W(MKGUI_BUTTON, 10 + i, "B", "", ROW1, 0, 0, 0, 0, 0);
	}
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 22, &ctx);
	CHECK(win, "create failed");
	if(win) {
		int32_t min_w = natural_width(win, find_widget(win, 10));
		for(uint32_t i = 0; i < 20; ++i) {
			struct mkgui_rect r = get_rect(win, 10 + i);
			CHECK(r.w >= min_w, "id=%u w=%d, minimum should be %d", 10 + i, r.w, min_w);
		}
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_tabs_min_height ]=================================[=]
static void test_tabs_min_height(void) {
	TEST_BEGIN("column: tabs widget keeps minimum height under pressure");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, BTN2 = 4, BTN3 = 5, TABS1 = 6, TAB1 = 7, BTN4 = 8 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     300, 180, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN3,  "C",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TABS,   TABS1, "",     "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TAB,    TAB1,  "Tab",  "", TABS1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN4,  "In",   "", TAB1,  0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 8, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect tabs_r = get_rect(win, TABS1);
		int32_t min_h = win->tab_height + win->row_height * 2;
		CHECK(tabs_r.h >= min_h, "tabs h=%d, minimum should be %d", tabs_r.h, min_h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_split_pane_min_height ]==========================[=]
static void test_split_pane_min_height(void) {
	TEST_BEGIN("column: split widget keeps minimum height under pressure");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, BTN2 = 4, BTN3 = 5, SPLIT = 6, TOP = 7, BOT = 8 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     300, 180, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN3,  "C",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_SPLIT_TB, SPLIT, "",     "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, TOP,   "",     "", SPLIT, 0,   0,   MKGUI_REGION_TOP, 0, 0),
		MKGUI_W(MKGUI_COLUMN, BOT,   "",     "", SPLIT, 0,   0,   MKGUI_REGION_BOTTOM, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 8, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect split_r = get_rect(win, SPLIT);
		int32_t min_h = win->split_min_px * 2 + win->split_thick;
		CHECK(split_r.h >= min_h, "split h=%d, minimum should be %d", split_r.h, min_h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_row_label_progress_spinner ]=====================[=]
static void test_row_label_progress_spinner(void) {
	TEST_BEGIN("row: label(fixed) + progress(flex) + spinner(fixed) all fit");
	enum { WIN = 1, COLUMN1 = 2, ROW1 = 3, LBL = 4, PG = 5, SP = 6 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_ROW,      ROW1, "",     "", COLUMN1, 0,   28,  MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL,    LBL,   "Progress:", "", ROW1, 80, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_PROGRESS, PG,    "",     "", ROW1, 0,   0,   0, 0, 1),
		MKGUI_W(MKGUI_SPINNER,  SP,    "",     "", ROW1, 28,  0,   MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 6, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect row_r = get_rect(win, ROW1);
		struct mkgui_rect lbl_r = get_rect(win, LBL);
		struct mkgui_rect pg_r = get_rect(win, PG);
		struct mkgui_rect sp_r = get_rect(win, SP);
		CHECK(sp_r.w == 28, "spinner w=%d, expected 28", sp_r.w);
		CHECK(sp_r.x + sp_r.w <= row_r.x + row_r.w, "spinner right=%d overflows row right=%d", sp_r.x + sp_r.w, row_r.x + row_r.w);
		CHECK(lbl_r.x + lbl_r.w <= pg_r.x, "label right=%d overlaps progress x=%d", lbl_r.x + lbl_r.w, pg_r.x);
		CHECK(pg_r.x + pg_r.w <= sp_r.x, "progress right=%d overlaps spinner x=%d", pg_r.x + pg_r.w, sp_r.x);
		CHECK(pg_r.w > 0, "progress w=%d should be positive", pg_r.w);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_single_line_control_rows ]==================================================[=]
static void test_single_line_control_rows(void) {
	TEST_BEGIN("single-line controls in automatic rows share a height and gap");
	enum { WIN = 1, BODY, PROGRESS_ROW, METER_ROW, COUNT_ROW, BUTTON_ROW, PROGRESS_LABEL, METER_LABEL, COUNT_LABEL, PROGRESS, SPINNER, METER, COUNT, APPLY };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN, "Rows", "", 0, 600, 400, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_COLUMN, BODY, "", "", WIN, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_ROW, PROGRESS_ROW, "", "", BODY, 0, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL, PROGRESS_LABEL, "Progress:", "", PROGRESS_ROW, 80, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_PROGRESS, PROGRESS, "", "", PROGRESS_ROW, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_SPINNER, SPINNER, "", "", PROGRESS_ROW, 28, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_ROW, METER_ROW, "", "", BODY, 0, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL, METER_LABEL, "Meter:", "", METER_ROW, 80, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_METER, METER, "", "", METER_ROW, 0, 0, 0, MKGUI_METER_TEXT, 1),
		MKGUI_W(MKGUI_ROW, COUNT_ROW, "", "", BODY, 0, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL, COUNT_LABEL, "Count:", "", COUNT_ROW, 80, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_SPINBOX, COUNT, "", "", COUNT_ROW, 120, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_ROW, BUTTON_ROW, "", "", BODY, 0, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_BUTTON, APPLY, "Apply", "", BUTTON_ROW, 100, 0, MKGUI_FIXED, 0, 0),
	};
	float scales[] = { 0.83f, 1.0f, 1.5f };
	uint32_t ids[] = { PROGRESS, METER, COUNT, APPLY };
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(*widgets), &ctx);
	CHECK(win, "create failed");

	if(win) {
		for(uint32_t s = 0; s < sizeof(scales) / sizeof(*scales); ++s) {
			mkgui_ctx_set_scale(ctx, scales[s]);
			layout_widgets(win);
			struct mkgui_rect first = get_rect(win, PROGRESS);
			struct mkgui_rect previous = first;
			struct mkgui_rect spinner = get_rect(win, SPINNER);
			CHECK(first.h > 0, "scale %g: progress height %d", (double)scales[s], first.h);
			CHECK(spinner.y == first.y && spinner.h == first.h, "scale %g: spinner y=%d h=%d, progress y=%d h=%d", (double)scales[s], spinner.y, spinner.h, first.y, first.h);

			for(uint32_t i = 1; i < sizeof(ids) / sizeof(*ids); ++i) {
				struct mkgui_rect rect = get_rect(win, ids[i]);
				CHECK(rect.h == first.h, "scale %g: control %u height %d, progress height %d", (double)scales[s], ids[i], rect.h, first.h);
				CHECK(rect.y - previous.y - previous.h == win->box_gap, "scale %g: control %u gap %d, expected %d", (double)scales[s], ids[i], rect.y - previous.y - previous.h, win->box_gap);
				previous = rect;

			}
		}

		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_widget_font_heights ]=======================================================[=]
static void test_widget_font_heights(void) {
	TEST_BEGIN("font overrides in automatic column, row and form heights");
	enum { WIN = 1, BODY, BUTTON, ROW, IN_ROW, EXPLICIT, FORM, LABEL, IN_FORM, SMALL_LABEL, NORMAL, LAST };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN, "Fonts", "", 0, 600, 500, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_COLUMN, BODY, "", "", WIN, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BUTTON, "Apply", "", BODY, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_ROW, ROW, "", "", BODY, 0, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_BUTTON, IN_ROW, "Apply", "", ROW, 100, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_BUTTON, EXPLICIT, "Apply", "", ROW, 100, 18, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_FORM, FORM, "", "", BODY, 0, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL, LABEL, "Name", "", FORM, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_INPUT, IN_FORM, "", "", FORM, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_LABEL, SMALL_LABEL, "Count", "", FORM, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_SPINBOX, NORMAL, "", "", FORM, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_LABEL, LAST, "Heading", "", FORM, 0, 0, 0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(*widgets), &ctx);
	CHECK(win, "create failed");

	if(win) {
		uint32_t font = mkgui_font_load(ctx, NULL, 30, 0);
		uint32_t ids[] = { BUTTON, IN_ROW, EXPLICIT, IN_FORM, LAST };
		int32_t normal = get_rect(win, BUTTON).h;

		for(uint32_t i = 0; i < sizeof(ids) / sizeof(*ids); ++i) {
			CHECK(font && mkgui_widget_set_font(win, ids[i], font), "set font on widget %u", ids[i]);

		}

		struct mkgui_font_metrics metrics = { 0 };
		CHECK(mkgui_font_get_metrics(ctx, font, &metrics), "get font metrics");
		int32_t large = metrics.height + win->control_vpad;
		layout_widgets(win);
		struct mkgui_rect first = get_rect(win, IN_FORM);
		struct mkgui_rect middle = get_rect(win, NORMAL);
		struct mkgui_rect last = get_rect(win, LAST);
		CHECK(large > normal && get_rect(win, BUTTON).h == large, "column child height");
		CHECK(get_rect(win, ROW).h == large && get_rect(win, IN_ROW).h == large, "automatic row and button heights");
		CHECK(get_rect(win, EXPLICIT).h == sc(win, 18), "explicit button height");
		CHECK(first.h == large && get_rect(win, LABEL).h == large, "pair uses the control font height");
		CHECK(middle.h == normal && middle.y == first.y + large + win->box_gap, "following pair keeps default height and gap");
		CHECK(last.h == large && last.y == middle.y + normal + win->box_gap, "trailing label uses its font height");
		CHECK(get_rect(win, FORM).h == 2 * large + normal + 2 * win->box_gap, "measured form height");
		CHECK(mkgui_widget_set_font(win, IN_FORM, 0), "clear control font");
		CHECK(mkgui_widget_set_font(win, LABEL, font), "assign label font");
		layout_widgets(win);
		CHECK(get_rect(win, IN_FORM).h == large && get_rect(win, LABEL).h == large, "pair uses the label font height");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_column_shrink_no_overlap ]==========================[=]
static void test_column_shrink_no_overlap(void) {
	TEST_BEGIN("column: children shrink proportionally and don't overlap");
	enum { WIN = 1, COLUMN1 = 2, BTN1 = 3, LV = 4, BTN2 = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     300, 200, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN1,  "A",    "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LISTVIEW, LV,    "",     "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON,   BTN2,  "B",    "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		check_no_overlap_siblings(win, COLUMN1, test_name__, &fail__);
		struct mkgui_rect b1 = get_rect(win, BTN1);
		struct mkgui_rect lv_r = get_rect(win, LV);
		struct mkgui_rect b2 = get_rect(win, BTN2);
		CHECK(b1.h > 0, "btn1 h=%d", b1.h);
		CHECK(lv_r.h > 0, "listview h=%d", lv_r.h);
		CHECK(b2.h > 0, "btn2 h=%d", b2.h);
		CHECK(lv_r.y >= b1.y + b1.h, "listview y=%d should be below btn1 bottom=%d", lv_r.y, b1.y + b1.h);
		CHECK(b2.y >= lv_r.y + lv_r.h, "btn2 y=%d should be below listview bottom=%d", b2.y, lv_r.y + lv_r.h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_row_shrink_stays_inside ]========================[=]
static void test_row_shrink_stays_inside(void) {
	TEST_BEGIN("row: children shrink proportionally and stay inside parent");
	enum { WIN = 1, ROW1 = 2, LBL = 3, INP = 4, CB = 5 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     200, 200, 0, 0, 0),
		MKGUI_W(MKGUI_ROW,    ROW1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL,   "Search:", "", ROW1, 60, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_INPUT,  INP,   "",     "", ROW1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COMBOBOX, CB,  "",     "", ROW1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 5, &ctx);
	CHECK(win, "create failed");
	if(win) {
		check_children_inside_parent(win, ROW1, test_name__, &fail__);
		check_no_overlap_siblings(win, ROW1, test_name__, &fail__);
		struct mkgui_rect lbl_r = get_rect(win, LBL);
		struct mkgui_rect inp_r = get_rect(win, INP);
		struct mkgui_rect cb_r = get_rect(win, CB);
		CHECK(inp_r.w > 0, "input w=%d", inp_r.w);
		CHECK(cb_r.w > 0, "combobox w=%d", cb_r.w);
		CHECK(inp_r.x >= lbl_r.x + lbl_r.w, "input x=%d should be after label right=%d", inp_r.x, lbl_r.x + lbl_r.w);
		CHECK(cb_r.x >= inp_r.x + inp_r.w, "combobox x=%d should be after input right=%d", cb_r.x, inp_r.x + inp_r.w);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_form_shrink_no_overlap ]===========================[=]
static void test_form_shrink_no_overlap(void) {
	TEST_BEGIN("form: shrunk window keeps labels and controls from overlapping");
	enum { WIN = 1, FORM1 = 2, LBL1 = 3, INP1 = 4, LBL2 = 5, DD = 6, LBL3 = 7, CB = 8 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test",    "", 0,     200, 150, 0, 0, 0),
		MKGUI_W(MKGUI_FORM,     FORM1, "",        "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,    LBL1,  "Name",    "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,    INP1,  "",        "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,    LBL2,  "Enable",  "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_DROPDOWN, DD,    "",        "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,    LBL3,  "Search",  "", FORM1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_COMBOBOX, CB,    "",        "", FORM1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 8, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect l1 = get_rect(win, LBL1);
		struct mkgui_rect i1 = get_rect(win, INP1);
		CHECK(l1.x + l1.w <= i1.x, "label1 right=%d should not overlap input1 x=%d", l1.x + l1.w, i1.x);
		struct mkgui_rect l3 = get_rect(win, LBL3);
		struct mkgui_rect cb_r = get_rect(win, CB);
		CHECK(l3.x + l3.w <= cb_r.x, "label3 right=%d should not overlap combobox x=%d", l3.x + l3.w, cb_r.x);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_form_font_width ]============================================================[=]
static void test_form_font_width(void) {
	TEST_BEGIN("changing a form font matches a fresh form with that font");
	enum { WIN = 1, FORM, NAME, FIELD, LAST };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN, "Form", "", 0, 640, 320, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_FORM, FORM, "", "", WIN, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_LABEL, NAME, "Name", "", FORM, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_INPUT, FIELD, "", "", FORM, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_LABEL, LAST, "Device description", "", FORM, 0, 0, 0, 0, 0),
	};
	uint32_t count = sizeof(widgets) / sizeof(*widgets);
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, count, &ctx);
	CHECK(win, "create form");

	if(win) {
		struct mkgui_rect initial = get_rect(win, FIELD);
		uint32_t font = mkgui_font_load(ctx, NULL, 30, 0);
		CHECK(font && mkgui_widget_set_font(win, FORM, font), "set form font");
		mkgui_flush(win);
		struct mkgui_rect changed = get_rect(win, FIELD);
		widgets[1].font_id = font;
		struct mkgui_window *fresh = mkgui_window_create(ctx, NULL, widgets, count, NULL, 0, 0);
		CHECK(fresh, "create reference form");

		if(fresh) {
			mkgui_flush(fresh);
			struct mkgui_rect expected = get_rect(fresh, FIELD);
			CHECK(expected.x > initial.x && expected.h > initial.h, "larger font must increase label width and row height");
			CHECK(changed.x == expected.x && changed.h == expected.h, "runtime field x=%d h=%d, fresh x=%d h=%d", changed.x, changed.h, expected.x, expected.h);
			mkgui_window_destroy(fresh);

		}

		CHECK(mkgui_widget_set_font(win, FORM, 0), "restore default form font");
		mkgui_flush(win);
		struct mkgui_rect restored = get_rect(win, FIELD);
		CHECK(restored.x == initial.x && restored.h == initial.h, "restoring the font must restore field geometry");
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_label_layout ]================================================================[=]
static void test_label_layout(void) {
	TEST_BEGIN("label updates preserve explicit widths and remeasure natural and form widths");
	enum { WIN = 1, BODY, ROW, CELL, AUTO, FORM, NAME, FIELD, APPLY };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN, "Labels", "", 0, 640, 320, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_COLUMN, BODY, "", "", WIN, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_ROW, ROW, "", "", BODY, 0, 32, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL, CELL, "1", "", ROW, 64, 24, MKGUI_FIXED | MKGUI_ALIGN_CENTER, 0, 0),
		MKGUI_W(MKGUI_LABEL, AUTO, "2", "", ROW, 0, 24, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_BUTTON, APPLY, "Apply", "", ROW, 120, 24, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_FORM, FORM, "", "", BODY, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_LABEL, NAME, "3", "", FORM, 64, 24, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_INPUT, FIELD, "", "", FORM, 0, 0, 0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(*widgets), &ctx);
	CHECK(win, "create failed");

	if(win) {
		mkgui_flush(win);
		struct mkgui_rect cell = get_rect(win, CELL);
		int32_t natural = get_rect(win, AUTO).w;
		int32_t field = get_rect(win, FIELD).x;
		mkgui_label_set(win, CELL, "123");
		CHECK(!win->layout_dirty && !win->minimum_dirty, "fixed label requested layout");
		CHECK(win->dirty && !win->dirty_full && win->dirty_count == 1 && !memcmp(win->dirty_rects, &cell, sizeof(cell)), "fixed label damage differs from its bounds");
		mkgui_flush(win);
		mkgui_label_set(win, AUTO, "Longer text");
		mkgui_label_set(win, CELL, "456");
		CHECK(win->layout_dirty, "fixed update lost the pending natural width change");
		mkgui_flush(win);
		CHECK(get_rect(win, AUTO).w > natural, "zero width did not follow text");
		mkgui_label_set(win, NAME, "Longer field name");
		mkgui_flush(win);
		CHECK(get_rect(win, FIELD).x > field, "form column did not follow text");
		size_t bytes = (size_t)win->win_w * (size_t)win->win_h * sizeof(*win->pixels);
		uint32_t *partial = malloc(bytes);
		CHECK(partial != NULL, "allocate label repaint comparison");

		if(partial) {
			uint32_t ids[] = { AUTO, NAME };

			for(uint32_t i = 0; i < sizeof(ids) / sizeof(*ids); ++i) {
				for(uint32_t wide = 0; wide < 2; ++wide) {
					mkgui_label_set(win, ids[i], wide ? "Much longer label text" : "A");
					flush_test_frame(win);
					memcpy(partial, win->pixels, bytes);
					dirty_all(win);
					flush_test_frame(win);
					CHECK(!memcmp(partial, win->pixels, bytes), "label %u width change left stale pixels", ids[i]);

				}
			}

			free(partial);

		}

		uint32_t font = mkgui_font_load(ctx, NULL, 30, 0);
		CHECK(font && mkgui_widget_set_font(win, FORM, font), "set form font");
		mkgui_label_set(win, NAME, "Name");
		mkgui_flush(win);
		mkgui_widget_set_font(win, NAME, 0);
		mkgui_flush(win);
		field = get_rect(win, FIELD).x;
		mkgui_label_set(win, NAME, "Name");
		CHECK(!win->layout_dirty, "identical form label requested layout");
		mkgui_flush(win);
		CHECK(get_rect(win, FIELD).x == field, "identical label moved the field");
		mkgui_label_set(win, NAME, "Name of device");
		mkgui_flush(win);
		int32_t wider = get_rect(win, FIELD).x;
		mkgui_widget_set_font(win, NAME, 0);
		mkgui_flush(win);
		CHECK(wider > field && get_rect(win, FIELD).x == wider, "label update differs from fresh measurement with the form font");
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_row_fixed_zero_width ]==============================[=]
static void test_row_fixed_zero_width(void) {
	TEST_BEGIN("row: FIXED widget with w=0 gets natural width, not zero");
	enum { WIN = 1, ROW1 = 2, BTN1 = 3, BTN2 = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_ROW,    ROW1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1,  "Fix",  "", ROW1, 0,   0,   MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN2,  "Flex", "", ROW1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 4, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect r1 = get_rect(win, BTN1);
		int32_t nw = natural_width(win, find_widget(win, BTN1));
		CHECK(r1.w == nw, "fixed w=0 btn w=%d, expected natural_width %d", r1.w, nw);
		CHECK(r1.w > 0, "fixed w=0 btn must not be zero width");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_generic_fixed_zero_size ]============================[=]
static void test_generic_fixed_zero_size(void) {
	TEST_BEGIN("generic container: FIXED widget with w=0 h=0 gets natural size, not parent fill");
	enum { WIN = 1, BTN1 = 2 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,  "Test", "", 0,   600, 400, 0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN1, "OK",   "", WIN, 0,   0,   MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, 2, &ctx);
	CHECK(win, "create failed");
	if(win) {
		struct mkgui_rect win_r = get_rect(win, WIN);
		struct mkgui_rect btn_r = get_rect(win, BTN1);
		struct mkgui_widget *bw = find_widget(win, BTN1);
		int32_t nw = natural_width(win, bw);
		int32_t nh = natural_height(win, MKGUI_BUTTON);
		CHECK(btn_r.w == nw, "fixed btn w=%d, expected natural_width %d (not parent %d)", btn_r.w, nw, win_r.w);
		CHECK(btn_r.h == nh, "fixed btn h=%d, expected natural_height %d (not parent %d)", btn_r.h, nh, win_r.h);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_row_fixed_width_container ]====================[=]
static void test_row_fixed_width_container(uint32_t type) {
	TEST_BEGIN("row: fixed-width zero-height container fills the column height");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Fixed column", "", 0, 1000, 700, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_ROW, 2, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, 3, "", "", 2, 0, 0, 0, 0, 1),
		MKGUI_W(type, 4, "Column", "", 2, 320, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_COLUMN, 5, "", "", 4, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_LABEL, 6, "First row", "", 5, 0, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LISTVIEW, 7, "", "", 5, 0, 0, 0, 0, 1),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(widgets[0]), &ctx);
	CHECK(win != NULL, "create failed");

	if(win) {
		float scales[] = {1.0f, 2.13f};

		for(uint32_t i = 0; i < sizeof(scales) / sizeof(scales[0]); ++i) {
			mkgui_ctx_set_scale(ctx, scales[i]);
			layout_widgets(win);
			struct mkgui_rect left = get_rect(win, 3);
			struct mkgui_rect right = get_rect(win, 4);
			struct mkgui_rect content = get_rect(win, 5);
			struct mkgui_rect list = get_rect(win, 7);
			CHECK(right.w == sc(win, 320), "type=%u fixed column width=%d", type, right.w);
			CHECK(right.y == left.y && right.h == left.h, "type=%u column y=%d h=%d, expected y=%d h=%d", type, right.y, right.h, left.y, left.h);
			CHECK(content.y >= right.y && content.y + content.h <= right.y + right.h, "type=%u content overflows column", type);
			CHECK(list.h > win->row_height && list.y + list.h <= right.y + right.h, "type=%u list overflows column", type);

		}

		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_row_cross_axis_fill ]===========================[=]
static void test_row_cross_axis_fill(uint32_t type) {
	TEST_BEGIN("row: zero-height controls fill five flexible rows, including editor stride");
	static struct mkgui_widget widgets[22];
	static struct layout_stride_widget editor_widgets[22];
	static struct mkgui_rect editor_rects[22];
	static uint32_t parents[22];
	static uint32_t first_child[22];
	static uint32_t next_sibling[22];
	static struct mkgui_layout_hash_entry ids[64];
	uint32_t count = 2;
	widgets[0] = (struct mkgui_widget)MKGUI_W(MKGUI_WINDOW, 1, "Rows", "", 0, 800, 1000, 0, MKGUI_WINDOW_HIDDEN, 0);
	widgets[1] = (struct mkgui_widget)MKGUI_W(MKGUI_COLUMN, 2, "", "", 1, 0, 0, 0, 0, 0);

	for(uint32_t row = 0; row < 5; ++row) {
		uint32_t parent = 10 + row;
		widgets[count++] = (struct mkgui_widget)MKGUI_W(MKGUI_ROW, parent, "", "", 2, 0, 0, 0, 0, 0);

		for(uint32_t col = 0; col <= row; ++col) {
			widgets[count] = (struct mkgui_widget)MKGUI_W(type, 100 + count, "Control", "", parent, 0, 0, 0, 0, 0);
			++count;

		}
	}

	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, count, &ctx);
	CHECK(win, "create failed");

	if(win) {
		for(uint32_t i = 0; i < count; ++i) {
			editor_widgets[i].widget = win->widgets[i];
			editor_widgets[i].extra = 0x12345678;
			memset(&editor_rects[i], 0, sizeof(editor_rects[i]));

			if(widgets[i].type == type) {
				struct mkgui_rect parent = get_rect(win, widgets[i].parent_id);
				struct mkgui_rect child = win->rects[i];
				CHECK(child.h == parent.h && child.y == parent.y, "type=%u id=%u height=%d row=%d y=%d row_y=%d", type, widgets[i].id, child.h, parent.h, child.y, parent.y);

			}
		}

		struct layout_ctx lc = {
			.widgets = (struct mkgui_widget *)editor_widgets,
			.rects = editor_rects,
			.first_child = first_child,
			.next_sibling = next_sibling,
			.parent = parents,
			.id_map = ids,
			.hash_mask = 63,
			.widget_count = count,
			.widget_stride = sizeof(editor_widgets[0]),
		};
		lc_build_index(&lc);
		editor_rects[0] = win->rects[0];
		lc_layout_node(win, &lc, 0);
		int32_t runtime_w, runtime_h, editor_w, editor_h;
		mkgui_get_min_size(win, &runtime_w, &runtime_h);
		lc_window_min_size(win, &lc, 0, &editor_w, &editor_h);
		CHECK(runtime_w == editor_w && runtime_h == editor_h, "editor/runtime minimum sizes differ for type=%u", type);

		for(uint32_t i = 0; i < count; ++i) {
			CHECK(memcmp(&editor_rects[i], &win->rects[i], sizeof(editor_rects[i])) == 0, "editor/runtime layout differs for type=%u index=%u", type, i);

		}

		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_direct_content ]============================================================[=]
static void test_direct_content(uint32_t owner_type) {
	TEST_BEGIN("direct content: window, group, panel and tab need no layout wrapper");
	uint32_t owner = owner_type == MKGUI_WINDOW ? 1 : owner_type == MKGUI_TABS ? 3 : 2;
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Content", "", 0, 800, 600, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_COLUMN, 2, "Content", "", 1, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_TAB, 3, "Content", "", 2, 0, 0, MKGUI_HIDDEN, 0, 0),
		MKGUI_W(MKGUI_TREEVIEW, 4, "", "", owner, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_COLUMN, 5, "", "", owner, 0, 0, MKGUI_HIDDEN, 0, 1),
		MKGUI_W(MKGUI_ROW, 6, "", "", 5, 0, 0, 0, 0, 1),
	};

	if(owner_type == MKGUI_WINDOW) {
		widgets[1].flags = MKGUI_HIDDEN;

	} else {
		widgets[1].type = owner_type;

	}

	if(owner_type == MKGUI_TABS) {
		widgets[2].flags = 0;

	}

	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(widgets[0]), &ctx);

	CHECK(win, "create failed");

	if(win) {
		struct mkgui_rect direct = get_rect(win, 4);
		int32_t minimum_w, minimum_h;
		mkgui_get_min_size(win, &minimum_w, &minimum_h);
		CHECK(direct.w > 0 && direct.h > 0, "owner type=%u did not place its direct view", owner_type);

		if(owner_type == MKGUI_WINDOW) {
			CHECK(minimum_w == natural_width(win, &win->widgets[3]) && minimum_h == natural_height(win, MKGUI_TREEVIEW), "window added padding to the minimum size");

		} else {
			CHECK(minimum_w >= natural_width(win, &win->widgets[3]) + win->box_pad * 2 && minimum_h >= natural_height(win, MKGUI_TREEVIEW) + win->box_pad * 2, "owner type=%u did not measure its direct view", owner_type);

		}

		win->widgets[3].parent_id = 6;
		win->widgets[4].flags = 0;
		layout_widgets(win);
		struct mkgui_rect wrapped = get_rect(win, 4);
		int32_t wrapped_w, wrapped_h;
		mkgui_get_min_size(win, &wrapped_w, &wrapped_h);
		int32_t pad = owner_type == MKGUI_WINDOW ? win->box_pad : 0;
		CHECK(wrapped.x == direct.x + pad && wrapped.y == direct.y + pad && wrapped.w == direct.w - pad * 2 && wrapped.h == direct.h - pad * 2, "owner type=%u has incorrect box padding", owner_type);
		CHECK(minimum_w + pad * 2 == wrapped_w && minimum_h + pad * 2 == wrapped_h, "owner type=%u measured incorrect box padding", owner_type);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_content_spacing ]===========================================================[=]
static void test_content_spacing(void) {
	TEST_BEGIN("content spacing: only the outer layout box adds padding");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Spacing", "", 0, 800, 600, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_MENU, 2, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_STATUSBAR, 3, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_SPLIT_LR, 4, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_TREEVIEW, 5, "", "", 4, 0, 0, MKGUI_REGION_LEFT, 0, 1),
		MKGUI_W(MKGUI_LISTVIEW, 6, "", "", 4, 0, 0, MKGUI_REGION_RIGHT, 0, 1),
		MKGUI_W(MKGUI_COLUMN, 7, "", "", 4, 0, 0, MKGUI_REGION_RIGHT | MKGUI_HIDDEN, 0, 1),
		MKGUI_W(MKGUI_ROW, 8, "", "", 7, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_COLUMN, 9, "", "", 1, 0, 0, MKGUI_HIDDEN, 0, 1),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(widgets[0]), &ctx);

	CHECK(win, "create failed");

	if(win) {
		for(uint32_t scale = 1; scale <= 2; ++scale) {
			mkgui_ctx_set_scale(ctx, (float)scale);

			for(uint32_t horizontal = 0; horizontal < 2; ++horizontal) {
				win->widgets[3].type = horizontal ? MKGUI_SPLIT_TB : MKGUI_SPLIT_LR;
				win->widgets[4].flags = horizontal ? MKGUI_REGION_TOP : MKGUI_REGION_LEFT;
				win->widgets[5].flags = horizontal ? MKGUI_REGION_BOTTOM : MKGUI_REGION_RIGHT;
				win->widgets[5].parent_id = 4;
				win->widgets[6].flags = win->widgets[5].flags | MKGUI_HIDDEN;
				layout_widgets(win);
				struct mkgui_rect split = get_rect(win, 4);
				struct mkgui_rect first = get_rect(win, 5);
				struct mkgui_rect direct = get_rect(win, 6);
				struct mkgui_rect menu = get_rect(win, 2);
				struct mkgui_rect status = get_rect(win, 3);
				int32_t divider = (horizontal ? split.y + split.h / 2 : split.x + split.w / 2);
				int32_t minimum_w, minimum_h;
				mkgui_get_min_size(win, &minimum_w, &minimum_h);

				CHECK(split.x == 0 && split.y == menu.h, "window content must start directly below the menu");
				CHECK(split.x + split.w == win->win_w && split.y + split.h == status.y, "window content must reach the right edge and status bar");
				CHECK(menu.x == 0 && menu.w == win->win_w && status.x == 0 && status.w == win->win_w, "window chrome was inset");
				CHECK(horizontal ? divider - first.y - first.h == win->box_pad : divider - first.x - first.w == win->box_pad, "first pane lacks divider clearance");
				CHECK(horizontal ? direct.y - divider - win->split_thick == win->box_pad : direct.x - divider - win->split_thick == win->box_pad, "second pane lacks divider clearance");
				win->widgets[5].parent_id = 8;
				win->widgets[5].flags = 0;
				win->widgets[6].flags &= ~MKGUI_HIDDEN;
				layout_widgets(win);
				struct mkgui_rect wrapped = get_rect(win, 6);

				CHECK(memcmp(&direct, &wrapped, sizeof(direct)) == 0, "Column/Row wrappers changed the view's surrounding spacing");
				win->widgets[3].parent_id = 9;
				win->widgets[8].flags = 0;
				layout_widgets(win);
				struct mkgui_rect wrapped_split = get_rect(win, 4);
				int32_t wrapped_minimum_w, wrapped_minimum_h;
				mkgui_get_min_size(win, &wrapped_minimum_w, &wrapped_minimum_h);

				int32_t pad = win->box_pad;
				CHECK(wrapped_split.x == split.x + pad && wrapped_split.y == split.y + pad && wrapped_split.w == split.w - pad * 2 && wrapped_split.h == split.h - pad * 2, "root Column must pad its splitter once");
				CHECK(minimum_w + pad * 2 == wrapped_minimum_w && minimum_h + pad * 2 == wrapped_minimum_h, "root Column padding missing from minimum window size");
				win->widgets[3].parent_id = 1;
				win->widgets[8].flags = MKGUI_HIDDEN;
				win->widgets[0].flags |= MKGUI_NO_PAD;
				win->widgets[3].flags |= MKGUI_NO_PAD;
				layout_widgets(win);
				struct mkgui_rect flush_split = get_rect(win, 4);
				struct mkgui_rect flush_first = get_rect(win, 5);
				struct mkgui_rect flush_second = get_rect(win, 6);

				CHECK(flush_split.x == 0 && flush_split.y == menu.h && flush_split.w == win->win_w, "No Pad changed the window body");
				CHECK(horizontal ? flush_first.y + flush_first.h + win->split_thick == flush_second.y : flush_first.x + flush_first.w + win->split_thick == flush_second.x, "No Pad did not remove the divider clearance");
				win->widgets[0].flags &= ~MKGUI_NO_PAD;
				win->widgets[3].flags &= ~MKGUI_NO_PAD;

			}
		}

		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_nested_split_matrix ]======================================================[=]
static void test_nested_split_matrix(void) {
	TEST_BEGIN("nested split matrix: orientations, ratios, sizes, DPI and padding");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Nested splits", "", 0, 1600, 1000, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_SPLIT_LR, 2, "", "", 1, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_SPLIT_LR, 3, "", "", 2, 0, 0, MKGUI_REGION_LEFT, 0, 1),
		MKGUI_W(MKGUI_SPLIT_LR, 4, "", "", 2, 0, 0, MKGUI_REGION_RIGHT, 0, 1),
		MKGUI_W(MKGUI_TREEVIEW, 5, "", "", 3, 0, 0, MKGUI_REGION_LEFT, 0, 1),
		MKGUI_W(MKGUI_LISTVIEW, 6, "", "", 3, 0, 0, MKGUI_REGION_RIGHT, 0, 1),
		MKGUI_W(MKGUI_LOGVIEW, 7, "", "", 4, 0, 0, MKGUI_REGION_LEFT, 0, 1),
		MKGUI_W(MKGUI_TEXTAREA, 8, "", "", 4, 0, 0, MKGUI_REGION_RIGHT, 0, 1),
	};
	float scales[] = {0.75f, 1.0f, 1.25f, 1.5f, 2.0f};
	float ratios[] = {0.2f, 0.5f, 0.8f};
	int32_t widths[] = {320, 800, 1600};
	int32_t heights[] = {200, 600, 1000};
	uint32_t cases = 0;
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(widgets[0]), &ctx);
	CHECK(win, "create failed");

	if(win) {
		for(uint32_t scale = 0; scale < sizeof(scales) / sizeof(scales[0]); ++scale) {
			mkgui_ctx_set_scale(ctx, scales[scale]);

			for(uint32_t axes = 0; axes < 4; ++axes) {
				for(uint32_t i = 1; i <= 3; ++i) {
					uint32_t horizontal = axes & (i == 1 ? 1u : 2u);
					uint32_t first_child = i == 1 ? 2 : i == 2 ? 4 : 6;
					win->widgets[i].type = horizontal ? MKGUI_SPLIT_TB : MKGUI_SPLIT_LR;
					win->widgets[first_child].flags = horizontal ? MKGUI_REGION_TOP : MKGUI_REGION_LEFT;
					win->widgets[first_child + 1].flags = horizontal ? MKGUI_REGION_BOTTOM : MKGUI_REGION_RIGHT;

				}

				for(uint32_t padding = 0; padding < 8; ++padding) {
					for(uint32_t i = 0; i <= 3; ++i) {
						win->widgets[i].flags &= ~MKGUI_NO_PAD;
						win->widgets[i].flags |= padding & (i < 2 ? 1u << i : 4u) ? MKGUI_NO_PAD : 0;

					}

					for(uint32_t outer = 0; outer < 3; ++outer) {
						mkgui_split_set_ratio(win, 2, ratios[outer]);

						for(uint32_t inner = 0; inner < 3; ++inner) {
							mkgui_split_set_ratio(win, 3, ratios[inner]);
							mkgui_split_set_ratio(win, 4, ratios[inner]);

							for(uint32_t size = 0; size < 3; ++size) {
								win->win_w = widths[size];
								win->win_h = heights[size];
								layout_widgets(win);

								for(uint32_t i = 1; i <= 3; ++i) {
									uint32_t first_child = i == 1 ? 2 : i == 2 ? 4 : 6;
									uint32_t horizontal = win->widgets[i].type == MKGUI_SPLIT_TB;
									struct mkgui_rect parent = win->rects[i];
									struct mkgui_rect first_rect = win->rects[first_child];
									struct mkgui_rect second_rect = win->rects[first_child + 1];
									int32_t pad = win->widgets[i].flags & MKGUI_NO_PAD ? 0 : win->box_pad;
									CHECK(first_rect.w >= 0 && first_rect.h >= 0 && second_rect.w >= 0 && second_rect.h >= 0, "negative nested pane: axes=%u padding=%u size=%u scale=%g", axes, padding, size, (double)scales[scale]);

									if(first_rect.w > 0 && first_rect.h > 0 && second_rect.w > 0 && second_rect.h > 0) {
										int32_t gap = horizontal ? second_rect.y - first_rect.y - first_rect.h : second_rect.x - first_rect.x - first_rect.w;
										CHECK(gap == win->split_thick + pad * 2, "nested divider clearance changed: axes=%u padding=%u size=%u scale=%g", axes, padding, size, (double)scales[scale]);

									}

									CHECK(horizontal ? first_rect.x == parent.x && first_rect.w == parent.w && second_rect.x == parent.x && second_rect.w == parent.w : first_rect.y == parent.y && first_rect.h == parent.h && second_rect.y == parent.y && second_rect.h == parent.h, "nested splitter inset the wrong axis");
									check_no_overlap_siblings(win, i + 1, test_name__, &fail__);
									check_children_inside_parent(win, i + 1, test_name__, &fail__);

								}

								++cases;

							}
						}
					}
				}
			}
		}

		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	fprintf(stderr, "  nested split matrix: %u combinations\n", cases);
	TEST_END();

}

// [=]===^=[ test_spacing_matrix ]===========================================================[=]
static void test_spacing_matrix(uint32_t owner_type, uint32_t view_type) {
	TEST_BEGIN("spacing matrix: owner, view, DPI, padding, chrome and wrapper combinations");
	uint32_t owner = owner_type == MKGUI_WINDOW ? 1 : owner_type == MKGUI_TABS ? 3 : 2;
	uint32_t split = owner_type == MKGUI_SPLIT_LR || owner_type == MKGUI_SPLIT_TB;
	uint32_t first = owner_type == MKGUI_SPLIT_TB ? MKGUI_REGION_TOP : MKGUI_REGION_LEFT;
	uint32_t second = owner_type == MKGUI_SPLIT_TB ? MKGUI_REGION_BOTTOM : MKGUI_REGION_RIGHT;
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Matrix", "", 0, 1600, 1200, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_COLUMN, 2, "Owner", "", 1, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_TAB, 3, "Page", "", 2, 0, 0, MKGUI_HIDDEN, 0, 0),
		MKGUI_W(view_type, 4, "", "", owner, 0, 0, split ? first : 0, 0, 1),
		MKGUI_W(MKGUI_TREEVIEW, 5, "", "", owner, 0, 0, split ? second : MKGUI_HIDDEN, 0, 1),
		MKGUI_W(MKGUI_COLUMN, 6, "", "", owner, 0, 0, MKGUI_HIDDEN, 0, 1),
		MKGUI_W(MKGUI_ROW, 7, "", "", 6, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_COLUMN, 8, "", "", 7, 0, 0, 0, 0, 1),
		MKGUI_W(MKGUI_LISTVIEW, 9, "", "", owner, 4096, 4096, MKGUI_HIDDEN, 0, 1),
		MKGUI_W(MKGUI_MENU, 10, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_STATUSBAR, 11, "", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_TOOLBAR, 12, "", "", 1, 0, 0, 0, MKGUI_TOOLBAR_TEXT_ONLY, 0),
		MKGUI_W(MKGUI_PATHBAR, 13, "", "", 1, 0, 0, 0, 0, 0),
	};
	float scales[] = {0.75f, 1.0f, 1.25f, 1.5f, 2.0f};
	uint32_t owner_index = owner - 1;
	uint32_t cases = 0;

	if(owner_type == MKGUI_WINDOW) {
		widgets[1].flags = MKGUI_HIDDEN;

	} else {
		widgets[1].type = owner_type;
		widgets[1].style = owner_type == MKGUI_COLUMN || owner_type == MKGUI_ROW ? STYLE_BORDER_BIT : 0;

	}

	if(owner_type == MKGUI_TABS) {
		widgets[2].flags = 0;

	}

	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(widgets[0]), &ctx);
	CHECK(win, "create failed");

	if(win) {
		for(uint32_t scale = 0; scale < sizeof(scales) / sizeof(scales[0]); ++scale) {
			mkgui_ctx_set_scale(ctx, scales[scale]);

			for(uint32_t root_mode = 0; root_mode < 3; ++root_mode) {
				for(uint32_t owner_mode = 0; owner_mode < (owner == 1 ? 1u : 2u); ++owner_mode) {
					for(uint32_t chrome = 0; chrome < 2; ++chrome) {
						win->widgets[0].flags = root_mode == 1 ? MKGUI_NO_PAD : 0;
						win->widgets[0].style = MKGUI_WINDOW_HIDDEN | (root_mode == 2 ? MKGUI_WINDOW_CANVAS : 0);
						win->widgets[owner_index].flags |= owner_mode ? MKGUI_NO_PAD : 0;

						if(!owner_mode && owner != 1) {
							win->widgets[owner_index].flags &= ~MKGUI_NO_PAD;

						}

						win->widgets[9].flags = chrome ? 0 : MKGUI_HIDDEN;
						win->widgets[10].flags = chrome ? 0 : MKGUI_HIDDEN;
						win->widgets[11].flags = chrome ? 0 : MKGUI_HIDDEN;
						win->widgets[12].flags = chrome ? 0 : MKGUI_HIDDEN;
						win->widgets[3].parent_id = owner;
						win->widgets[3].flags = split ? first : 0;
						win->widgets[5].flags = MKGUI_HIDDEN;
						layout_widgets(win);
						struct mkgui_rect direct = get_rect(win, 4);
						int32_t minimum_w, minimum_h;
						mkgui_get_min_size(win, &minimum_w, &minimum_h);
						int32_t owner_pad = owner_mode ? 0 : win->box_pad;
						int32_t top = chrome ? win->menu_height + win->font_height + 10 + win->pathbar_height : 0;
						struct mkgui_rect expected = { 0, top, win->win_w, win->win_h - top - (chrome ? win->statusbar_height : 0) };
						CHECK(minimum_w < sc(win, 4096) && minimum_h < sc(win, 4096), "hidden view enlarged the minimum window size");

						if(owner_type == MKGUI_GROUP) {
							expected.x += owner_pad;
							expected.y += win->font_height + 4;
							expected.w -= owner_pad * 2;
							expected.h -= win->font_height + 4 + owner_pad;

						} else if(owner_type == MKGUI_TABS) {
							struct mkgui_rect tabs = get_rect(win, 2);
							CHECK(memcmp(&tabs, &expected, sizeof(tabs)) == 0, "tab strip must span the window body at scale %g", (double)scales[scale]);
							int32_t inset = owner_mode ? 0 : win->box_gap;
							expected.x += inset;
							expected.y += win->tab_height + inset;
							expected.w -= inset * 2;
							expected.h -= win->tab_height + inset * 2;

						} else if(split) {
							if(owner_type == MKGUI_SPLIT_TB) {
								expected.h = expected.h / 2 - owner_pad;

							} else {
								expected.w = expected.w / 2 - owner_pad;

							}

						} else if(owner_type != MKGUI_WINDOW) {
							expected.x += owner_pad;
							expected.y += owner_pad;
							expected.w -= owner_pad * 2;
							expected.h -= owner_pad * 2;

						}

						CHECK(memcmp(&direct, &expected, sizeof(direct)) == 0, "owner=%u view=%u scale=%g root=%u pad=%u chrome=%u: rect=(%d,%d,%d,%d), expected=(%d,%d,%d,%d)", owner_type, view_type, (double)scales[scale], root_mode, owner_mode, chrome, direct.x, direct.y, direct.w, direct.h, expected.x, expected.y, expected.w, expected.h);
						++cases;

						int32_t pad = owner_type == MKGUI_WINDOW && !root_mode ? win->box_pad : 0;
						expected.x += pad;
						expected.y += pad;
						expected.w -= pad * 2;
						expected.h -= pad * 2;
						minimum_w += pad * 2;
						minimum_h += pad * 2;

						for(uint32_t wrappers = 1; wrappers <= 4; ++wrappers) {
							win->widgets[5].type = wrappers == 2 || wrappers == 4 ? MKGUI_ROW : MKGUI_COLUMN;
							win->widgets[6].type = wrappers == 4 ? MKGUI_COLUMN : MKGUI_ROW;
							win->widgets[7].type = MKGUI_ROW;
							win->widgets[5].flags = split ? first : 0;
							win->widgets[6].flags = wrappers < 3 ? MKGUI_HIDDEN : 0;
							win->widgets[7].flags = wrappers < 4 ? MKGUI_HIDDEN : 0;
							win->widgets[3].parent_id = wrappers < 3 ? 6 : wrappers == 3 ? 7 : 8;
							win->widgets[3].flags = 0;
							layout_widgets(win);
							struct mkgui_rect wrapped = get_rect(win, 4);
							int32_t wrapped_w, wrapped_h;
							mkgui_get_min_size(win, &wrapped_w, &wrapped_h);
							CHECK(memcmp(&expected, &wrapped, sizeof(expected)) == 0, "owner=%u view=%u scale=%g root=%u pad=%u chrome=%u wrappers=%u changed the view rectangle", owner_type, view_type, (double)scales[scale], root_mode, owner_mode, chrome, wrappers);
							CHECK(minimum_w == wrapped_w && minimum_h == wrapped_h, "owner=%u view=%u scale=%g root=%u pad=%u chrome=%u wrappers=%u changed minimum from %dx%d to %dx%d", owner_type, view_type, (double)scales[scale], root_mode, owner_mode, chrome, wrappers, minimum_w, minimum_h, wrapped_w, wrapped_h);
							++cases;

						}
					}
				}
			}
		}

		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	fprintf(stderr, "  spacing matrix: owner=%u view=%u: %u combinations\n", owner_type, view_type, cases);
	TEST_END();

}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

// [=]===^=[ main ]==========================================================================[=]
int main(void) {
	uint32_t owners[] = {MKGUI_WINDOW, MKGUI_GROUP, MKGUI_PANEL, MKGUI_TABS, MKGUI_SPLIT_LR, MKGUI_SPLIT_TB, MKGUI_COLUMN, MKGUI_ROW};
	uint32_t views[] = {MKGUI_TREEVIEW, MKGUI_LISTVIEW, MKGUI_LOGVIEW, MKGUI_TEXTAREA};
	fprintf(stderr, "mkgui layout test harness\n");
	fprintf(stderr, "========================\n\n");

	TEST_BEGIN("layout index: a window with ID zero terminates the parent chain");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 0, "Views", "", 0, 600, 400, 0, MKGUI_WINDOW_HIDDEN, 0),
		MKGUI_W(MKGUI_TABS, 1, "", "", 0, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_TAB, 2, "Data", "", 1, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_LISTVIEW, 3, "", "", 2, 0, 0, 0, 0, 1),
	};
	struct mkgui_ctx *ctx;
	struct mkgui_window *win = create_and_layout(widgets, sizeof(widgets) / sizeof(widgets[0]), &ctx);
	CHECK(win, "create failed");

	if(win) {
		CHECK(win->layout_parent[0] == UINT32_MAX, "window has parent index %u", win->layout_parent[0]);
		CHECK(win->layout_parent[1] == 0 && win->layout_parent[2] == 1 && win->layout_parent[3] == 2, "list ancestry must reach the window");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

	test_direct_content(MKGUI_WINDOW);
	test_direct_content(MKGUI_GROUP);
	test_direct_content(MKGUI_PANEL);
	test_direct_content(MKGUI_TABS);
	test_content_spacing();
	test_nested_split_matrix();

	for(uint32_t owner = 0; owner < sizeof(owners) / sizeof(owners[0]); ++owner) {
		for(uint32_t view = 0; view < sizeof(views) / sizeof(views[0]); ++view) {
			test_spacing_matrix(owners[owner], views[view]);

		}
	}

	test_column_basic();
	test_row_basic();
	test_row_fixed_width_container(MKGUI_COLUMN);
	test_row_fixed_width_container(MKGUI_ROW);
	test_row_fixed_width_container(MKGUI_FORM);
	test_row_fixed_width_container(MKGUI_PANEL);
	test_row_fixed_width_container(MKGUI_GROUP);
	test_row_cross_axis_fill(MKGUI_BUTTON);
	test_row_cross_axis_fill(MKGUI_SPINNER);
	test_weights();
	test_fixed_width();
	test_hidden_no_space();
	test_chrome_no_overlap();
	test_nested_containers();
	test_empty_scroll_layout(MKGUI_ROW);
	test_empty_scroll_layout(MKGUI_COLUMN);
	test_deep_auto();
	test_split_children_positive();
	test_split_tb_children_positive();
	test_many_children_no_zero();
	test_small_window_no_zero();
	test_form_layout();
	test_group_collapsed();
	test_row_many_children_no_zero();
	test_mixed_fixed_flex();
	test_tabs_content_inside();
	test_resize_smaller();
	test_split_resize_no_negative();
	test_full_chrome_stack();
	test_panel_border();
	test_no_widget_zero_size();
	test_listview_min_height();
	test_textarea_min_height();
	test_row_min_width();
	test_tabs_min_height();
	test_split_pane_min_height();
	test_row_label_progress_spinner();
	test_single_line_control_rows();
	test_widget_font_heights();
	test_form_font_width();
	test_column_shrink_no_overlap();
	test_row_shrink_stays_inside();
	test_form_shrink_no_overlap();
	test_label_layout();
	test_row_fixed_zero_width();
	test_generic_fixed_zero_size();

	if(tests_run != tests_passed + tests_failed) {
		fprintf(stderr, "FAIL: %u tests did not complete\n", tests_run - tests_passed - tests_failed);
		tests_failed = tests_run - tests_passed;

	}

	fprintf(stderr, "\n========================\n");
	fprintf(stderr, "%u tests: %u passed, %u failed\n", tests_run, tests_passed, tests_failed);
	return tests_failed > 0 ? 1 : 0;

}
