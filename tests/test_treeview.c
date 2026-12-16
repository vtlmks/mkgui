// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#include "../mkgui.c"

static uint32_t failures;
static uint32_t checks;

// [=]===^=[ check ]============================================================================[=]
static void check(uint32_t condition, char *message) {
	++checks;

	if(!condition) {
		++failures;
		fprintf(stderr, "FAIL: %s\n", message);

	}
}

// [=]===^=[ exercise ]=========================================================================[=]
static void exercise(struct mkgui_window *win) {
	mkgui_treeview_setup(win, 2);
	check(mkgui_treeview_add(win, 2, 100, 0, "Network A") == 100, "add first network");
	check(mkgui_treeview_add(win, 2, 101, 100, "#one") == 101, "add channel");
	check(mkgui_treeview_add(win, 2, 102, 100, "#two") == 102, "add second channel");
	check(mkgui_treeview_add(win, 2, 200, 0, "Network B") == 200, "add second network");
	check(mkgui_treeview_add(win, 2, 201, 200, "#three") == 201, "add other channel");

	for(uint32_t i = 0; i < 40; ++i) {
		check(mkgui_treeview_add(win, 2, 1000 + i, 0, "Other") == 1000 + i, "grow navigation list");

	}
	mkgui_treeview_expand(win, 2, 100);
	mkgui_treeview_expand(win, 2, 200);
	mkgui_treeview_select(win, 2, 102);
	struct mkgui_treeview_data *tree = find_treeview_data(win, 2);
	tree->scroll_y = win->row_height + 2;
	mkgui_treeview_set_node_style(win, 2, 102, 0xfff07050u, MKGUI_TREEVIEW_NODE_BOLD);
	mkgui_treeview_set_badge(win, 2, 102, "23", 0xffffffffu, 0xff800000u);
	mkgui_treeview_set_label(win, 2, 102, "renamed");
	check(tree->scroll_y == win->row_height + 2 && tree->selected_node == 102 && mkgui_treeview_is_expanded(win, 2, 100), "activity updates preserve selection, expansion, and scroll");
	struct mkgui_treeview_node *node = &tree->nodes[tv_idx_find(tree, 102)];
	check(strcmp(node->badge, "23") == 0 && strcmp(node->label, "renamed") == 0, "badge text stays separate from label");
	check(node->text_color == 0xfff07050u && node->text_style == MKGUI_TREEVIEW_NODE_BOLD, "node styling retained");
	check(mkgui_treeview_insert(win, 2, 103, 100, 101, "inserted") == 103, "insert before sibling");
	check(tree->nodes[1].id == 103 && tree->nodes[2].id == 101, "inserted sibling order");
	check(tree->scroll_y == 2 * win->row_height + 2, "insertion preserves visible top node");
	check(!mkgui_treeview_insert(win, 2, 103, 100, 0, "duplicate"), "reject duplicate IDs");
	check(!mkgui_treeview_insert(win, 2, 0, 0, 0, "zero"), "reject reserved root ID");
	check(!mkgui_treeview_insert(win, 2, 104, 9999, 0, "orphan"), "reject missing parent");
	check(!mkgui_treeview_insert(win, 2, 104, 100, 201, "wrong sibling"), "reject sibling in another network");
	check(mkgui_treeview_move(win, 2, 102, 100, 103), "reorder conversation");
	check(tree->nodes[1].id == 102 && tree->selected_node == 102, "reordering preserves selection");
	check(mkgui_treeview_move(win, 2, 102, 200, 201), "move conversation between networks");
	check(mkgui_treeview_get_parent(win, 2, 102) == 200, "move updates parent");
	node = &tree->nodes[tv_idx_find(tree, 102)];
	check(strcmp(node->badge, "23") == 0 && node->text_style == MKGUI_TREEVIEW_NODE_BOLD, "moving preserves badge and style");
	check(!mkgui_treeview_move(win, 2, 200, 102, 0), "reject moving parent below descendant");
	check(!mkgui_treeview_move(win, 2, 200, 200, 0), "reject self parent");
	check(!mkgui_treeview_move(win, 2, 100, 0, 102), "reject invalid before sibling");
	check(mkgui_treeview_move(win, 2, 200, 0, 100), "move complete network before another");
	check(tree->nodes[0].id == 200 && tree->nodes[1].id == 102 && tree->nodes[2].id == 201 && tree->nodes[3].id == 100, "moving subtree preserves descendants and order");
	check(mkgui_treeview_is_expanded(win, 2, 200) && tree->selected_node == 102, "moving subtree preserves expansion and child selection");
	mkgui_treeview_set_badge(win, 2, 100, "4", 0, 0);
	tree->scroll_y = 0;
	mkgui_flush(win);
	uint32_t badge_commands = 0;
	uint32_t bold_commands = 0;
	render_widget(win, (uint32_t)find_widget_idx(win, 2));

	for(uint32_t i = 0; i < text_cmd_count; ++i) {
		if(strcmp(text_cmds[i].layout->text, "23") == 0) {
			++badge_commands;

		}

		if(strcmp(text_cmds[i].layout->text, "renamed") == 0) {
			bold_commands += text_cmds[i].layout->style_count == 1 && text_cmds[i].layout->styles[0].flags == MKGUI_FONT_BOLD;

		}
	}
	check(badge_commands > 0 && bold_commands == 1, "render emits separate badge and emboldened label");
	flush_text(win);
	mkgui_treeview_set_badge(win, 2, 102, NULL, 0, 0);
	check(!tree->nodes[tv_idx_find(tree, 102)].badge[0], "clear badge independently");
	mkgui_treeview_remove(win, 2, 200);
	check(tree->selected_node == -1 && tv_idx_find(tree, 102) == UINT32_MAX && tv_idx_find(tree, 201) == UINT32_MAX, "removal clears selected descendants");
	mkgui_treeview_clear(win, 2);
	check(mkgui_treeview_add(win, 2, 100, 0, "reused") == 100, "IDs can be reused after clear");
	mkgui_treeview_setup(win, 2);
	check(mkgui_treeview_add(win, 2, 100, 0, "reused again") == 100, "IDs can be reused after setup");

	for(uint32_t i = 1; i <= 1024; ++i) {
		uint32_t id = 100 + (i << 12);
		check(mkgui_treeview_add(win, 2, id, 0, "root") == id, "append root with colliding ID");

	}

	for(uint32_t i = 0; i <= 1024; ++i) {
		check(tv_idx_find(tree, 100 + (i << 12)) == i, "index preserves earlier roots across growth");

	}

	check(mkgui_treeview_insert(win, 2, 200, 0, 100, "first") == 200, "insert before first root");
	check(tv_idx_find(tree, 100) == 1 && tv_idx_find(tree, 100 + (1024 << 12)) == 1025, "index follows shifted roots");
	mkgui_treeview_remove(win, 2, 100 + (512 << 12));
	check(tv_idx_find(tree, 100 + (512 << 12)) == UINT32_MAX && tv_idx_find(tree, 100 + (513 << 12)) == 513 && tv_idx_find(tree, 100 + (1024 << 12)) == 1024, "deleting a colliding ID preserves the probe chain");
	mkgui_treeview_clear(win, 2);

	for(uint32_t i = 1; i <= 40; ++i) {
		check(mkgui_treeview_add(win, 2, i, i - 1, "branch") == i, "append deep branch");

	}

	for(uint32_t i = 41; i <= 2100; ++i) {
		check(mkgui_treeview_add(win, 2, i, 1, "child") == i, "append children across capacity growth");

	}

	mkgui_treeview_expand_all(win, 2);
	treeview_rebuild_visible(tree);
	check(tree->visible_count == 2100 && treeview_subtree_end(tree, 1) == 40 && treeview_subtree_end(tree, 0) == 2100, "sibling closes deep branch and leaves root open");
	check(tree->visible[39].lines == 1 && tree->visible[2099].lines == 0, "ancestor connector survives deep nesting and ends at last sibling");
	mkgui_treeview_collapse(win, 2, 2);
	uint32_t idx = (uint32_t)find_widget_idx(win, 2);
	tree->scroll_y = win->row_height * 2000 + 3;
	int32_t hit = treeview_row_hit(win, idx, win->rects[idx].y + 1);
	check(hit == 2038 && tree->visible_count == 2062, "scrolled hit skips collapsed descendants");
	check(treeview_row_of(tree, 39) == -1 && treeview_row_of(tree, 2038) == 2000, "hidden row cannot alias a different visible node");
	check(mkgui_treeview_move(win, 2, 2, 2100, 0), "move collapsed subtree to last child");
	check(treeview_subtree_end(tree, tv_idx_find(tree, 2100)) == 2100 && tree->nodes[tv_idx_find(tree, 40)].depth == 40, "move recomputes descendant depths and branch ends");
	mkgui_treeview_remove(win, 2, 2100);
	check(tree->node_count == 2060 && tv_idx_find(tree, 40) == UINT32_MAX && treeview_subtree_end(tree, 0) == 2060, "removal includes hidden descendants");
	mkgui_treeview_clear(win, 2);
	mkgui_treeview_add(win, 2, 1, 0, "root");
	mkgui_treeview_add(win, 2, 2, 1, "branch");
	mkgui_treeview_add(win, 2, 3, 2, "leaf");
	mkgui_treeview_add(win, 2, 4, 1, "sibling");
	mkgui_treeview_add(win, 2, 5, 0, "other");
	mkgui_treeview_expand_all(win, 2);
	treeview_rebuild_visible(tree);
	mkgui_treeview_collapse(win, 2, 1);
	mkgui_treeview_collapse(win, 2, 2);
	check(!tree->dirty_visible && tree->visible_count == 2 && tree->visible[1].node == 4, "hidden toggle preserves unrelated rows");
	mkgui_treeview_expand(win, 2, 1);
	check(!tree->dirty_visible && tree->visible_count == 4 && tree->visible[2].node == 3, "reopen branch honoring hidden toggle");
	mkgui_treeview_expand(win, 2, 2);
	check(!tree->dirty_visible && tree->visible_count == 5 && tree->visible[2].lines == 1, "reopened descendants retain connector lines");
	mkgui_treeview_insert(win, 2, 6, 2, 3, "first");
	check(treeview_subtree_end(tree, 0) == 5 && treeview_subtree_end(tree, 1) == 4 && tree->nodes[2].depth == 2, "insertion grows every closed ancestor");
	mkgui_treeview_remove(win, 2, 2);
	check(treeview_subtree_end(tree, 0) == 2 && tree->nodes[1].id == 4, "middle deletion shortens ancestors");
	mkgui_treeview_remove(win, 2, 5);
	mkgui_treeview_add(win, 2, 7, 4, "tail");
	check(treeview_subtree_end(tree, 0) == 3 && treeview_subtree_end(tree, 1) == 3, "tail deletion reopens previous branch for appends");
	mkgui_treeview_remove(win, 2, 7);
	check(!tree->nodes[1].has_children, "last child removal clears expander");

}

// [=]===^=[ main ]=============================================================================[=]
int main(void) {
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		struct mkgui_widget widgets[] = {MKGUI_W(MKGUI_WINDOW, 1, "Treeview tests", "", 0, 320, 300, 0, 0, 0), MKGUI_W(MKGUI_TREEVIEW, 2, "", "", 1, 0, 0, 0, 0, 0)};
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);

		if(win) {
			layout_widgets(win);
			exercise(win);
			mkgui_window_destroy(win);

		} else {
			check(0, "create test window");

		}
		mkgui_ctx_destroy(ctx);

	} else {
		check(0, "create context");

	}
	printf("treeview: %u checks, %u failures\n", checks, failures);
	return failures ? 1 : 0;

}
