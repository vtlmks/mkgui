// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT
//
// Widget event test harness for mkgui.
// Tests that all widget types fire the events they are supposed to fire.
// Uses platform deferred event queue to inject synthetic input.

#include "../mkgui.c"

static uint32_t tests_run;
static uint32_t tests_passed;
static uint32_t tests_failed;

#define TEST_BEGIN(name) \
	do { \
		++tests_run; \
		char *test_name__ = (name); \
		uint32_t fail__ = 0; \
		(void)test_name__;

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
// Event injection helpers
// ---------------------------------------------------------------------------

// [=]===^=[ flush_x_events ]====================================[=]
static void flush_x_events(struct mkgui_window *win) {
	mkwin_sync(win->mkwin);
	XSync(win->mkwin->dpy, True);

}

static void run_layout(struct mkgui_window *win) {
	dirty_all(win);
	layout_widgets(win);
	win->dirty = 0;
	win->dirty_full = 0;
	win->dirty_count = 0;
	flush_x_events(win);
}

static void inject_press(struct mkgui_window *win, int32_t x, int32_t y, uint32_t button, uint32_t keymod) {
	struct mkwin_event pev;
	memset(&pev, 0, sizeof(pev));
	pev.type = MKWIN_EV_BUTTON_PRESS;
	pev.x = x;
	pev.y = y;
	pev.button = button;
	pev.keymod = keymod;
	pev.popup_idx = -1;
	mkwin_deferred_push(win->mkwin, &pev);
}

static void inject_release(struct mkgui_window *win, int32_t x, int32_t y, uint32_t button) {
	struct mkwin_event pev;
	memset(&pev, 0, sizeof(pev));
	pev.type = MKWIN_EV_BUTTON_RELEASE;
	pev.x = x;
	pev.y = y;
	pev.button = button;
	pev.popup_idx = -1;
	mkwin_deferred_push(win->mkwin, &pev);
}

static void inject_key(struct mkgui_window *win, uint32_t keysym, uint32_t keymod) {
	struct mkwin_event pev;
	memset(&pev, 0, sizeof(pev));
	pev.type = MKWIN_EV_KEY;
	pev.keysym = keysym;
	pev.keymod = keymod;
	pev.popup_idx = -1;
	if(keysym >= 0x20 && keysym <= 0x7e) {
		pev.text[0] = (char)keysym;
		pev.text[1] = '\0';
		pev.text_len = 1;
	}
	mkwin_deferred_push(win->mkwin, &pev);
}

static void inject_motion(struct mkgui_window *win, int32_t x, int32_t y) {
	struct mkwin_event pev;
	memset(&pev, 0, sizeof(pev));
	pev.type = MKWIN_EV_MOTION;
	pev.x = x;
	pev.y = y;
	pev.popup_idx = -1;
	mkwin_deferred_push(win->mkwin, &pev);
}

static void widget_center(struct mkgui_window *win, uint32_t id, int32_t *cx, int32_t *cy) {
	int32_t idx = find_widget_idx(win, id);
	if(idx < 0) {
		*cx = 0;
		*cy = 0;
		return;
	}
	*cx = win->rects[idx].x + win->rects[idx].w / 2;
	*cy = win->rects[idx].y + win->rects[idx].h / 2;
}

static void inject_click(struct mkgui_window *win, uint32_t id) {
	int32_t cx, cy;
	widget_center(win, id, &cx, &cy);
	inject_motion(win, cx, cy);
	inject_press(win, cx, cy, 1, 0);
	inject_release(win, cx, cy, 1);
}

static void inject_right_click(struct mkgui_window *win, uint32_t id) {
	int32_t cx, cy;
	widget_center(win, id, &cx, &cy);
	inject_motion(win, cx, cy);
	inject_press(win, cx, cy, 3, 0);
	inject_release(win, cx, cy, 3);
}

static void inject_dblclick(struct mkgui_window *win, uint32_t id) {
	int32_t cx, cy;
	widget_center(win, id, &cx, &cy);
	inject_motion(win, cx, cy);
	inject_press(win, cx, cy, 1, 0);
	inject_release(win, cx, cy, 1);
	inject_press(win, cx, cy, 1, 0);
	inject_release(win, cx, cy, 1);
}

// Pump all deferred events through mkgui_window_poll, return 1 if target event found
static uint32_t poll_for_event(struct mkgui_window *win, uint32_t event_type, uint32_t target_id) {
	flush_x_events(win);
	uint32_t found = 0;
	struct mkgui_event ev;
	// Poll repeatedly; internal hover/focus state can produce events after platform events drain.
	for(uint32_t i = 0; i < 50; ++i) {
		uint32_t got = mkgui_window_poll(win, &ev);
		if(got && ev.type == event_type && (target_id == 0 || ev.id == target_id)) {
			found = 1;
		}

		if(!got && win->mkwin->deferred_head == win->mkwin->deferred_tail) {
			// One more poll to catch hover/focus state changes
			mkgui_window_poll(win, &ev);
			if(ev.type == event_type && (target_id == 0 || ev.id == target_id)) {
				found = 1;
			}
			break;
		}
	}
	return found;
}

// Drain all events, return the event type and id of the first non-hover/focus event
static struct mkgui_event poll_first_widget_event(struct mkgui_window *win) {
	struct mkgui_event result;
	memset(&result, 0, sizeof(result));
	struct mkgui_event ev;
	for(uint32_t safety = 0; safety < 200; ++safety) {
		if(!mkgui_window_poll(win, &ev)) {
			break;
		}

		if(ev.type == MKGUI_EVENT_HOVER_ENTER || ev.type == MKGUI_EVENT_HOVER_LEAVE || ev.type == MKGUI_EVENT_FOCUS || ev.type == MKGUI_EVENT_UNFOCUS || ev.type == MKGUI_EVENT_RESIZE) {
			continue;
		}

		if(result.type == MKGUI_EVENT_NONE) {
			result = ev;
		}
	}
	return result;
}

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

// [=]===^=[ test_button_click ]====================================[=]
static void test_button_click(void) {
	TEST_BEGIN("button: click fires MKGUI_EVENT_CLICK");
	enum { WIN = 1, COLUMN1 = 2, BTN = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN,   "OK",   "", COLUMN1, 100, 0, MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, BTN);
		CHECK(poll_for_event(win, MKGUI_EVENT_CLICK, BTN), "expected CLICK event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Checkbox
// ---------------------------------------------------------------------------

// [=]===^=[ test_checkbox_click_event ]=============================[=]
static void test_checkbox_click_event(void) {
	TEST_BEGIN("checkbox: click fires MKGUI_EVENT_CHECKBOX_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, CB = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_CHECKBOX, CB,    "Test", "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, CB);
		CHECK(poll_for_event(win, MKGUI_EVENT_CHECKBOX_CHANGED, CB), "expected CHECKBOX_CHANGED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Radio
// ---------------------------------------------------------------------------

// [=]===^=[ test_radio_click_event ]================================[=]
static void test_radio_click_event(void) {
	TEST_BEGIN("radio: click fires MKGUI_EVENT_RADIO_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, R1 = 3, R2 = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_RADIO,  R1,    "A",    "", COLUMN1, 0,   0,   0, MKGUI_RADIO_CHECKED, 0),
		MKGUI_W(MKGUI_RADIO,  R2,    "B",    "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, R2);
		CHECK(poll_for_event(win, MKGUI_EVENT_RADIO_CHANGED, R2), "expected RADIO_CHANGED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Toggle
// ---------------------------------------------------------------------------

// [=]===^=[ test_toggle_click_event ]===============================[=]
static void test_toggle_click_event(void) {
	TEST_BEGIN("toggle: click fires MKGUI_EVENT_TOGGLE_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, TGL = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TOGGLE, TGL,   "Test", "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, TGL);
		CHECK(poll_for_event(win, MKGUI_EVENT_TOGGLE_CHANGED, TGL), "expected TOGGLE_CHANGED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

// [=]===^=[ test_input_type_event ]=================================[=]
static void test_input_type_event(void) {
	TEST_BEGIN("input: typing fires MKGUI_EVENT_INPUT_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, INP = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,  INP,   "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, INP);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		inject_key(win, 'a', 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP), "expected INPUT_CHANGED event");
		char full[MKGUI_MAX_TEXT];
		struct mkwin_event key = { .type = MKWIN_EV_KEY, .keysym = 0xe9, .text = "\xc3\xa9", .text_len = 2, .popup_idx = -1 };
		struct mkgui_input_data *input = find_input_data(win, INP);
		memset(full, 'a', sizeof(full) - 1);
		full[sizeof(full) - 1] = '\0';
		mkgui_input_set(win, INP, full);
		inject_key(win, MKGUI_KEY_LEFT, MKGUI_MOD_SHIFT);
		inject_key(win, 'x', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP), "cut the last byte before testing redo");
		inject_key(win, 'z', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, full), "undo cut restores the full input");
		uint32_t position = input->undo_pos;
		uint32_t count = input->undo_count;
		mkwin_deferred_push(win->mkwin, &key);
		CHECK(!poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP), "oversized replacement emits no change");
		CHECK(!strcmp(input->text, full) && input->cursor == MKGUI_MAX_TEXT - 2 && input->sel_end == input->cursor && input->sel_start == MKGUI_MAX_TEXT - 1, "oversized replacement preserves text and selection");
		CHECK(input->undo_pos == position && input->undo_count == count, "oversized replacement preserves undo history");
		mkwin_clipboard_set(win->mkwin, key.text, 2);
		inject_key(win, 'v', MKGUI_MOD_CONTROL);
		CHECK(!poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP), "oversized paste emits no change");
		CHECK(!strcmp(input->text, full) && input->sel_start == MKGUI_MAX_TEXT - 1 && input->sel_end == MKGUI_MAX_TEXT - 2, "oversized paste preserves text and selection");
		CHECK(input->undo_pos == position && input->undo_count == count, "oversized paste preserves undo history");
		inject_key(win, 'y', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && strlen(input->text) == MKGUI_MAX_TEXT - 2, "redo cut survives both rejected edits");
		inject_key(win, 'z', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, full), "restore selection for exact-fit replacement");
		inject_key(win, MKGUI_KEY_LEFT, MKGUI_MOD_SHIFT);
		mkwin_deferred_push(win->mkwin, &key);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP), "exact-fit replacement emits change");
		CHECK(!strcmp(input->text + MKGUI_MAX_TEXT - 3, key.text) && input->cursor == MKGUI_MAX_TEXT - 1 && input->sel_start == input->sel_end, "exact-fit replacement installs complete character");
		inject_key(win, 'z', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, full), "undo exact-fit replacement");
		inject_key(win, MKGUI_KEY_HOME, 0);
		inject_key(win, MKGUI_KEY_BACKSPACE, 0);
		inject_key(win, MKGUI_KEY_END, 0);
		inject_key(win, MKGUI_KEY_DELETE, 0);
		CHECK(!poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, full), "empty deletions at both input boundaries emit no change");
		inject_key(win, 'y', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text + MKGUI_MAX_TEXT - 3, key.text), "redo survives empty input deletions");
		mkgui_input_set(win, INP, "");
		CHECK(mkgui_clipboard_set(win, full, sizeof(full) - 1), "write exact-fit payload");
		inject_key(win, 'v', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, full), "paste fills all 255 bytes");
		mkgui_input_set(win, INP, "42");
		mkgui_input_set_selection(win, INP, 0, 2);
		win->widgets[find_widget_idx(win, INP)].style = MKGUI_INPUT_NUMERIC;
		mkgui_clipboard_set(win, "1x2", 3);
		inject_key(win, 'v', MKGUI_MOD_CONTROL);
		CHECK(!poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, "42") && input->sel_start == 0 && input->sel_end == 2, "numeric paste rejects mixed input and keeps selection");
		mkgui_clipboard_set(win, "-1.0E+3", 7);
		inject_key(win, 'v', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, "-1.0E+3"), "numeric paste accepts the typing alphabet");
		win->widgets[find_widget_idx(win, INP)].style = 0;
		mkgui_input_set(win, INP, "");
		mkgui_clipboard_set(win, "a\r\nb\rc\nd", 8);
		inject_key(win, 'v', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, INP) && !strcmp(input->text, "a b c d"), "single-line paste collapses each logical newline");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_input_submit_event ]===============================[=]
static void test_input_submit_event(void) {
	TEST_BEGIN("input: Enter fires MKGUI_EVENT_INPUT_SUBMIT");
	enum { WIN = 1, COLUMN1 = 2, INP = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,  INP,   "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, INP);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		inject_key(win, MKGUI_KEY_RETURN, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_SUBMIT, INP), "expected INPUT_SUBMIT event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Textarea
// ---------------------------------------------------------------------------

// [=]===^=[ test_textarea_type_event ]==============================[=]
static void test_textarea_type_event(void) {
	TEST_BEGIN("textarea: typing fires MKGUI_EVENT_TEXTAREA_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, TA = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TEXTAREA, TA,    "",     "", COLUMN1, 0,   200, MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, TA);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		inject_key(win, 'x', 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, TA), "expected TEXTAREA_CHANGED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_textarea_clipboard_keys ]======================================================[=]
static void test_textarea_clipboard_keys(void) {
	TEST_BEGIN("textarea: drag selection and clipboard shortcuts");
	struct mkgui_widget widgets[] = {MKGUI_W(MKGUI_WINDOW, 1, "Notes", "", 0, 400, 300, 0, 0, 0), MKGUI_W(MKGUI_TEXTAREA, 2, "", "", 1, 0, 0, 0, 0, 0)};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	CHECK(ctx, "create context");

	if(ctx) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);
		CHECK(win, "create window");

		if(win) {
			mkgui_textarea_set(win, 2, "Type your notes here.\nLine 2.");
			run_layout(win);
			int32_t idx = find_widget_idx(win, 2);
			int32_t x = win->rects[idx].x + sc(win, 4);
			int32_t y = win->rects[idx].y + 1 + win->row_height / 2;
			int32_t end = x + text_position_x(win, "Type your notes here.", 21, 9);
			inject_press(win, x, y, 1, 0);
			poll_first_widget_event(win);
			inject_motion(win, end, y);
			poll_first_widget_event(win);
			inject_release(win, end, y, 1);
			poll_first_widget_event(win);
			uint32_t start;
			uint32_t finish;
			mkgui_textarea_get_selection(win, 2, &start, &finish);
			CHECK(start == 0 && finish == 9, "drag selects the first nine bytes");
			uint32_t primary_len;
			char *primary = mkwin_primary_get(win->mkwin, &primary_len);
			CHECK(primary && primary_len == 9 && !strcmp(primary, "Type your"), "drag publishes X11 PRIMARY");
			free(primary);
			mkgui_clipboard_set(win, "independent", 11);
			inject_press(win, x, y, 2, 0);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "middle click pastes PRIMARY");
			inject_release(win, x, y, 2);
			poll_first_widget_event(win);
			CHECK(!strcmp(mkgui_textarea_get(win, 2), "Type yourType your notes here.\nLine 2."), "middle paste inserts at pointer within selection");
			const char *clipboard = mkgui_clipboard_get(win, NULL);
			CHECK(clipboard && !strcmp(clipboard, "independent"), "PRIMARY paste leaves CLIPBOARD intact");
			inject_key(win, 'z', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "undo middle paste restores selection");
			inject_key(win, 'c', MKGUI_MOD_CONTROL);
			poll_first_widget_event(win);
			uint32_t length;
			char *copy = mkwin_clipboard_get(win->mkwin, &length);
			CHECK(copy && length == 9 && memcmp(copy, "Type your", 9) == 0, "Ctrl+C copies the dragged selection");
			free(copy);
			inject_key(win, MKGUI_KEY_END, 0);
			poll_first_widget_event(win);
			inject_key(win, 'v', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "Ctrl+V emits the text change");
			CHECK(strcmp(mkgui_textarea_get(win, 2), "Type your notes here.Type your\nLine 2.") == 0, "Ctrl+V inserts the copied text");
			char *unicode = "caf\xc3\xa9\r\n\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85";
			mkwin_clipboard_set(win->mkwin, unicode, (uint32_t)strlen(unicode));
			inject_key(win, 'a', MKGUI_MOD_CONTROL);
			poll_first_widget_event(win);
			inject_key(win, 'v', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "pasting over the selection emits a change");
			CHECK(strcmp(mkgui_textarea_get(win, 2), "caf\xc3\xa9\n\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85") == 0, "paste preserves UTF-8 and normalizes CRLF");
			inject_key(win, 'z', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "pasting remains undoable");
			CHECK(strcmp(mkgui_textarea_get(win, 2), "Type your notes here.Type your\nLine 2.") == 0, "undo restores the previous text");
			inject_key(win, 'a', MKGUI_MOD_CONTROL);
			poll_first_widget_event(win);
			mkgui_clipboard_set(win, "a\r\nb\rc\nd", 8);
			inject_key(win, 'v', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2) && !strcmp(mkgui_textarea_get(win, 2), "a\nb\nc\nd"), "textarea normalizes CRLF, CR and LF");
			inject_key(win, 'z', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "undo multiline paste");
			mkgui_textarea_set_cursor(win, 2, 0, 0);
			inject_key(win, MKGUI_KEY_BACKSPACE, 0);
			CHECK(!poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "backspace at document start emits no change");
			mkgui_textarea_set_cursor(win, 2, 1, 7);
			inject_key(win, MKGUI_KEY_DELETE, 0);
			CHECK(!poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2), "delete at document end emits no change");
			inject_key(win, 'y', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2) && !strcmp(mkgui_textarea_get(win, 2), "a\nb\nc\nd"), "redo survives empty textarea deletions");
			mkgui_textarea_set_cursor(win, 2, 1, 0);
			inject_key(win, MKGUI_KEY_BACKSPACE, 0);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2) && !strcmp(mkgui_textarea_get(win, 2), "ab\nc\nd"), "backspace joins lines at the start of a row");
			inject_key(win, 'z', MKGUI_MOD_CONTROL);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2) && !strcmp(mkgui_textarea_get(win, 2), "a\nb\nc\nd"), "undo restores the removed newline");
			mkgui_textarea_set_cursor(win, 2, 0, 1);
			inject_key(win, MKGUI_KEY_DELETE, 0);
			CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CHANGED, 2) && !strcmp(mkgui_textarea_get(win, 2), "ab\nc\nd"), "delete joins lines at the end of a row");
			mkgui_window_destroy(win);

		}

		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_textarea_cursor_event ]============================[=]
static void test_textarea_cursor_event(void) {
	TEST_BEGIN("textarea: arrow key fires MKGUI_EVENT_TEXTAREA_CURSOR");
	enum { WIN = 1, COLUMN1 = 2, TA = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TEXTAREA, TA,    "",     "", COLUMN1, 0,   200, MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, TA);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		inject_key(win, 'a', 0);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		inject_key(win, MKGUI_KEY_LEFT, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_TEXTAREA_CURSOR, TA), "expected TEXTAREA_CURSOR event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Slider
// ---------------------------------------------------------------------------

// [=]===^=[ test_slider_key_event ]=================================[=]
static void test_slider_key_event(void) {
	TEST_BEGIN("slider: arrow key fires MKGUI_EVENT_SLIDER_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, SL = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_SLIDER, SL,    "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		mkgui_slider_setup(win, SL, 0, 100, 50);
		inject_click(win, SL);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		inject_key(win, MKGUI_KEY_RIGHT, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_SLIDER_CHANGED, SL), "expected SLIDER_CHANGED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Spinbox
// ---------------------------------------------------------------------------

// [=]===^=[ test_poll_scroll ]===============================================================[=]
static void test_poll_scroll(void) {
	TEST_BEGIN("wheel and scrollbar follow a moved scroll container");
	struct mkgui_widget widgets[] = {
		{ .type = MKGUI_WINDOW, .id = 1 },
		{ .type = MKGUI_COLUMN, .id = 2, .parent_id = 1, .flags = MKGUI_HIDDEN },
		{ .type = MKGUI_COLUMN, .id = 3, .parent_id = 1, .flags = MKGUI_SCROLL },
		{ .type = MKGUI_LABEL, .id = 4, .parent_id = 3, .h = 1200, .flags = MKGUI_FIXED }
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 400, 300);
	CHECK(win, "create failed");

	if(win) {
		run_layout(win);
		inject_press(win, 100, 100, 5, 0);
		poll_first_widget_event(win);
		CHECK(find_box_scroll(win, 3)->scroll_y > 0, "wheel on a noninteractive label");
		CHECK(mkgui_widget_remove(win, 2), "remove the first box");
		mkgui_flush(win);
		flush_x_events(win);
		struct mkgui_rect rect = win->rects[find_widget_idx(win, 3)];
		int32_t before = find_box_scroll(win, 3)->scroll_y;
		int32_t x = rect.x + rect.w - 2;
		int32_t y = rect.y + rect.h - 2;
		inject_press(win, x, y, 1, 0);
		inject_release(win, x, y, 1);
		poll_first_widget_event(win);
		CHECK(find_box_scroll(win, 3)->scroll_y > before, "scroll track after compaction");
		mkgui_set_flags(win, 3, 0);
		before = find_box_scroll(win, 3)->scroll_y;
		inject_press(win, 100, 100, 5, 0);
		poll_first_widget_event(win);
		CHECK(find_box_scroll(win, 3)->scroll_y == before, "wheel after disabling scrolling");
		mkgui_window_destroy(win);

	}

	mkgui_ctx_destroy(ctx);
	TEST_END();

}

// [=]===^=[ test_poll_animation ]============================================================[=]
static void test_poll_animation(void) {
	TEST_BEGIN("animation changes before redraw and after widget removal");
	struct mkgui_widget widgets[] = {
		{ .type = MKGUI_WINDOW, .id = 1 },
		{ .type = MKGUI_COLUMN, .id = 2, .parent_id = 1 },
		{ .type = MKGUI_PROGRESS, .id = 3, .parent_id = 2 },
		{ .type = MKGUI_GROUP, .id = 4, .parent_id = 2, .h = 100 },
		{ .type = MKGUI_PROGRESS, .id = 5, .parent_id = 4, .style = MKGUI_PROGRESS_SHIMMER }
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 5, NULL, 400, 300);
	CHECK(win, "create failed");

	if(win) {
		struct mkgui_event ev;
		run_layout(win);
		mkgui_progress_set(win, 3, 50);
		mkgui_window_poll(win, &ev);
		CHECK(!win->anim_active, "ordinary progress started animation");
		mkgui_progress_set(win, 5, 50);
		mkgui_flush(win);
		flush_x_events(win);
		mkgui_window_poll(win, &ev);
		CHECK(win->anim_active && win->dirty_count == 1 && !memcmp(win->dirty_rects, &win->rects[4], sizeof(*win->rects)), "shimmer damage");
		mkgui_ctx_wait_until(ctx, mkgui_now_ns());
		CHECK(!win->dirty && win->animation_deadline_ns >= win->anim_prev_ns + 16000000ull, "animation frame did not arm the next deadline");
		flush_x_events(win);
		uint64_t future = mkgui_now_ns() + 1000000000ull;
		win->animation_deadline_ns = future;
		mkgui_window_poll(win, &ev);
		CHECK(win->anim_active && !win->dirty, "early wake redrew the shimmer");
		mkgui_window_invalidate(win);
		mkgui_ctx_wait_until(ctx, mkgui_now_ns());
		CHECK(!win->dirty && win->animation_deadline_ns == future, "explicit redraw postponed the animation");
		flush_x_events(win);
		win->animation_deadline_ns = mkgui_now_ns();
		mkgui_window_poll(win, &ev);
		CHECK(win->dirty_count == 1 && !memcmp(win->dirty_rects, &win->rects[4], sizeof(*win->rects)), "due shimmer missed its damage rectangle");
		mkgui_group_set_collapsed(win, 4, 1);
		mkgui_window_poll(win, &ev);
		CHECK(!win->anim_active, "collapsed group still active");
		mkgui_group_set_collapsed(win, 4, 0);
		mkgui_window_poll(win, &ev);
		CHECK(win->anim_active, "expanded group inactive");
		mkgui_progress_set_range(win, 5, 50);
		mkgui_window_poll(win, &ev);
		CHECK(!win->anim_active, "full progress still active");
		mkgui_progress_set_range(win, 5, 100);
		CHECK(mkgui_widget_remove(win, 3), "remove first progress");
		mkgui_window_poll(win, &ev);
		CHECK(win->anim_active, "moved shimmer inactive");
		mkgui_progress_setup(win, 5, 100);
		mkgui_window_poll(win, &ev);
		CHECK(!win->anim_active, "reset shimmer still active");
		struct mkgui_widget spinner = { .type = MKGUI_SPINNER, .id = 6, .parent_id = 2 };
		CHECK(mkgui_widget_add(win, spinner, 2), "insert spinner");
		mkgui_window_poll(win, &ev);
		CHECK(win->anim_active, "inserted spinner inactive");
		mkgui_set_flags(win, 2, MKGUI_HIDDEN);
		mkgui_window_poll(win, &ev);
		CHECK(!win->anim_active, "hidden parent still active");
		mkgui_set_visible(win, 2, 1);
		mkgui_window_poll(win, &ev);
		CHECK(win->anim_active, "shown parent inactive");
		struct mkgui_window *dialog = mkgui_window_create(ctx, win, widgets, 1, NULL, 200, 150);
		CHECK(dialog, "dialog creation");

		if(dialog) {
			win->animation_deadline_ns = 0;
			mkgui_flush(dialog);
			CHECK(win->animation_deadline_ns > win->anim_prev_ns, "parent redraw did not arm its deadline");
			CHECK(dialog->anim_active && win->anim_active, "dialog missed parent animation");
			future = mkgui_now_ns() + 1000000000ull;
			win->animation_deadline_ns = future;
			ctx_wait_until(ctx, dialog, mkgui_now_ns());
			CHECK(win->animation_deadline_ns == future && !win->dirty, "dialog advanced the parent animation deadline");
			mkgui_set_visible(win, 6, 0);
			mkgui_window_poll(dialog, &ev);
			mkgui_flush(dialog);
			CHECK(!win->anim_active, "parent animation survived hiding the spinner");
			mkgui_window_destroy(dialog);

		}

		mkgui_set_visible(win, 6, 1);
		CHECK(mkgui_widget_remove(win, 6), "remove spinner");
		mkgui_window_poll(win, &ev);
		CHECK(!win->anim_active, "removed spinner still active");
		mkgui_window_destroy(win);

	}

	mkgui_ctx_destroy(ctx);
	TEST_END();

}

// [=]===^=[ test_spinbox_click_event ]==============================[=]
static void test_spinbox_click_event(void) {
	TEST_BEGIN("spinbox: click + button fires MKGUI_EVENT_SPINBOX_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, SPN = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,  WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,  COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_SPINBOX, SPN,   "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		mkgui_spinbox_setup(win, SPN, 0, 100, 50, 1);
		int32_t idx = find_widget_idx(win, SPN);
		int32_t rx = win->rects[idx].x + win->rects[idx].w - 5;
		int32_t ry = win->rects[idx].y + 3;
		inject_motion(win, rx, ry);
		inject_press(win, rx, ry, 1, 0);
		inject_release(win, rx, ry, 1);
		CHECK(poll_for_event(win, MKGUI_EVENT_SPINBOX_CHANGED, SPN), "expected SPINBOX_CHANGED event");
		struct mkgui_widget second = { .type = MKGUI_SPINBOX, .id = 4, .parent_id = COLUMN1 };
		CHECK(mkgui_widget_add(win, second, SPN), "add second spinbox");
		run_layout(win);
		idx = find_widget_idx(win, 4);
		rx = win->rects[idx].x + win->rects[idx].w - 5;
		ry = win->rects[idx].y + 3;
		inject_press(win, rx, ry, 1, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_SPINBOX_CHANGED, 4), "start repeat");
		CHECK(mkgui_widget_remove(win, SPN), "remove first spinbox");
		win->spinboxes[0].repeat_next_ms = 0;
		CHECK(poll_for_event(win, MKGUI_EVENT_SPINBOX_CHANGED, 4), "moved spinbox repeats");
		CHECK(mkgui_spinbox_get(win, 4) == 2, "repeat value");
		inject_release(win, rx, ry, 1);
		poll_first_widget_event(win);
		poll_first_widget_event(win);
		CHECK(!win->anim_active && !win->spinboxes[0].repeat_dir, "release stops repeat");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Dropdown
// ---------------------------------------------------------------------------

// [=]===^=[ test_dropdown_select_event ]=============================[=]
static void test_dropdown_select_event(void) {
	TEST_BEGIN("dropdown: keyboard selection fires MKGUI_EVENT_DROPDOWN_CHANGED");
	enum { WIN = 1, COLUMN1 = 2, DRP = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,   COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_DROPDOWN, DRP,   "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		const char *items[] = { "One", "Two", "Three" };
		mkgui_dropdown_setup(win, DRP, items, 3);
		win->focus_id = DRP;
		inject_key(win, MKGUI_KEY_DOWN, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_DROPDOWN_CHANGED, DRP), "expected DROPDOWN_CHANGED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Tabs
// ---------------------------------------------------------------------------

// [=]===^=[ test_tabs_click_event ]=================================[=]
static void test_tabs_click_event(void) {
	TEST_BEGIN("tabs: keyboard switches tab fires MKGUI_EVENT_TAB_CHANGED");
	enum { WIN = 1, TABS1 = 2, TAB_A = 3, TAB_B = 4, LBL_A = 5, LBL_B = 6 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,    "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_TABS,   TABS1,  "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TAB,    TAB_A,  "Tab A","", TABS1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_TAB,    TAB_B,  "Tab B","", TABS1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL_A,  "A",    "", TAB_A, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL_B,  "B",    "", TAB_B, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 6, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		win->focus_id = TABS1;
		inject_key(win, MKGUI_KEY_RIGHT, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_TAB_CHANGED, TABS1), "expected TAB_CHANGED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Scrollbar
// ---------------------------------------------------------------------------

// [=]===^=[ test_scrollbar_key_event ]==============================[=]
static void test_scrollbar_wheel_event(void) {
	TEST_BEGIN("scrollbar: mouse wheel fires MKGUI_EVENT_SCROLL");
	enum { WIN = 1, COLUMN1 = 2, SB = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,    WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN,    COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_SCROLLBAR, SB,    "",     "", COLUMN1, 0,   0, MKGUI_VERTICAL, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		mkgui_scrollbar_setup(win, SB, 100, 10);
		int32_t cx, cy;
		widget_center(win, SB, &cx, &cy);
		inject_motion(win, cx, cy);
		inject_press(win, cx, cy, 5, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_SCROLL, SB), "expected SCROLL event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Context menu (right-click)
// ---------------------------------------------------------------------------

// [=]===^=[ test_button_context_event ]=============================[=]
static void test_button_context_event(void) {
	TEST_BEGIN("button: right-click fires MKGUI_EVENT_CONTEXT");
	enum { WIN = 1, COLUMN1 = 2, BTN = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN,   "OK",   "", COLUMN1, 100, 0, MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_right_click(win, BTN);
		CHECK(poll_for_event(win, MKGUI_EVENT_CONTEXT, BTN), "expected CONTEXT event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Hover enter/leave
// ---------------------------------------------------------------------------

// [=]===^=[ test_hover_events ]=====================================[=]
static void test_hover_events(void) {
	TEST_BEGIN("button: hover fires HOVER_ENTER and HOVER_LEAVE");
	enum { WIN = 1, COLUMN1 = 2, BTN = 3, LBL = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN,   "OK",   "", COLUMN1, 100, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL,   "Test", "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		int32_t cx, cy;
		widget_center(win, BTN, &cx, &cy);
		inject_motion(win, cx, cy);
		CHECK(poll_for_event(win, MKGUI_EVENT_HOVER_ENTER, BTN), "expected HOVER_ENTER");
		int32_t lx, ly;
		widget_center(win, LBL, &lx, &ly);
		inject_motion(win, lx, ly);
		CHECK(poll_for_event(win, MKGUI_EVENT_HOVER_LEAVE, BTN), "expected HOVER_LEAVE");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Focus / Unfocus
// ---------------------------------------------------------------------------

// [=]===^=[ test_toolbar_focus ]===============================================================[=]
static void test_toolbar_focus(void) {
	TEST_BEGIN("keyboard: Tab skips toolbar separators in both directions");
	enum { WIN = 1, BAR, FIRST, SEPARATOR, LAST, SLIDER };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN, "Test", "", 0, 400, 180, 0, 0, 0),
		MKGUI_W(MKGUI_TOOLBAR, BAR, "", "", WIN, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, FIRST, "First", "", BAR, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, SEPARATOR, "", "", BAR, 0, 0, 0, MKGUI_BUTTON_SEPARATOR, 0),
		MKGUI_W(MKGUI_BUTTON, LAST, "Last", "", BAR, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_SLIDER, SLIDER, "", "", WIN, 0, 0, 0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	CHECK(ctx, "create context");

	if(ctx) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 6, NULL, 0, 0);
		CHECK(win, "create window");

		if(win) {
			run_layout(win);
			mkgui_flush(win);
			inject_key(win, MKGUI_KEY_TAB, 0);
			CHECK(poll_for_event(win, MKGUI_EVENT_FOCUS, FIRST), "Tab reaches first button");
			inject_key(win, MKGUI_KEY_TAB, 0);
			CHECK(poll_for_event(win, MKGUI_EVENT_UNFOCUS, FIRST), "previous toolbar button loses focus");
			CHECK(poll_for_event(win, MKGUI_EVENT_FOCUS, LAST), "Tab skips separator");
			inject_key(win, MKGUI_KEY_TAB, MKGUI_MOD_SHIFT);
			CHECK(poll_for_event(win, MKGUI_EVENT_UNFOCUS, LAST), "previous toolbar button loses focus");
			CHECK(poll_for_event(win, MKGUI_EVENT_FOCUS, FIRST), "Shift+Tab skips separator");
			inject_key(win, MKGUI_KEY_TAB, MKGUI_MOD_SHIFT);
			CHECK(poll_for_event(win, MKGUI_EVENT_UNFOCUS, FIRST), "previous toolbar button loses focus");
			CHECK(poll_for_event(win, MKGUI_EVENT_FOCUS, SLIDER), "Shift+Tab wraps to slider");
			inject_key(win, MKGUI_KEY_RIGHT, 0);
			CHECK(poll_for_event(win, MKGUI_EVENT_SLIDER_CHANGED, SLIDER), "arrow adjusts slider");
			CHECK(win->keyboard_focus && win->focus_id == SLIDER, "arrow keeps keyboard focus visible");
			inject_click(win, SLIDER);
			CHECK(poll_for_event(win, MKGUI_EVENT_SLIDER_END, SLIDER), "pointer releases slider");
			CHECK(!win->keyboard_focus, "pointer hides keyboard outline");
			mkgui_window_destroy(win);

		}

		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// [=]===^=[ test_focus_events ]=====================================[=]
static void test_focus_events(void) {
	TEST_BEGIN("input: click fires FOCUS, click elsewhere fires UNFOCUS");
	enum { WIN = 1, COLUMN1 = 2, INP = 3, BTN = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,  INP,   "",     "", COLUMN1, 0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN,   "OK",   "", COLUMN1, 100, 0, MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, INP);
		CHECK(poll_for_event(win, MKGUI_EVENT_FOCUS, INP), "expected FOCUS on input");
		inject_click(win, BTN);
		CHECK(poll_for_event(win, MKGUI_EVENT_UNFOCUS, INP), "expected UNFOCUS on input");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// KEY event (passthrough)
// ---------------------------------------------------------------------------

// [=]===^=[ test_key_event ]========================================[=]
static void test_key_event(void) {
	TEST_BEGIN("window: unhandled key fires MKGUI_EVENT_KEY");
	enum { WIN = 1, COLUMN1 = 2, LBL = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_LABEL,  LBL,   "Hi",   "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_key(win, MKGUI_KEY_F1 + 4, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_KEY, 0), "expected KEY event for F5");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Accelerator
// ---------------------------------------------------------------------------

// [=]===^=[ test_accel_event ]======================================[=]
static void test_accel_event(void) {
	TEST_BEGIN("accelerator: Ctrl+S fires MKGUI_EVENT_ACCEL");
	enum { WIN = 1, COLUMN1 = 2, BTN = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN,   "Save", "", COLUMN1, 100, 0, MKGUI_FIXED, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		mkgui_accel_add(win, BTN, MKGUI_MOD_CONTROL, 's');
		inject_key(win, 's', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_ACCEL, BTN), "expected ACCEL event for Ctrl+S");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_accel_menu_event ]=================================[=]
static void test_accel_menu_event(void) {
	TEST_BEGIN("accelerator: Ctrl+S on menuitem fires MKGUI_EVENT_MENU");
	enum { WIN = 1, MENU1 = 2, MI_FILE = 3, MI_SAVE = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW,   WIN,     "Test", "", 0,       400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_MENU,     MENU1,   "",     "", WIN,     0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_MENUITEM, MI_FILE, "File", "", MENU1,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_MENUITEM, MI_SAVE, "Save", "", MI_FILE, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		CHECK(hit_test(win, sc(win, 8), win->menu_height / 2) == find_widget_idx(win, MI_FILE), "File must be clickable before the first resize");
		mkgui_accel_add(win, MI_SAVE, MKGUI_MOD_CONTROL, 's');
		inject_key(win, 's', MKGUI_MOD_CONTROL);
		CHECK(poll_for_event(win, MKGUI_EVENT_MENU, MI_SAVE), "expected MENU event for Ctrl+S on menuitem");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Split
// ---------------------------------------------------------------------------

// [=]===^=[ test_split_drag_event ]=================================[=]
static void test_split_drag_event(void) {
	TEST_BEGIN("split_tb: dragging divider fires MKGUI_EVENT_SPLIT_MOVED");
	enum { WIN = 1, SPLIT = 2, TOP = 3, BOT = 4 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_SPLIT_TB, SPLIT, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_PANEL,  TOP,   "",     "", SPLIT, 0,   0,   MKGUI_REGION_TOP, 0, 0),
		MKGUI_W(MKGUI_PANEL,  BOT,   "",     "", SPLIT, 0,   0,   MKGUI_REGION_BOTTOM, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 4, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		int32_t idx = find_widget_idx(win, SPLIT);
		int32_t sx = win->rects[idx].x + win->rects[idx].w / 2;
		int32_t sy = win->rects[idx].y + win->rects[idx].h / 2;
		inject_motion(win, sx, sy);
		inject_press(win, sx, sy, 1, 0);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		struct mkwin_event pev;
		memset(&pev, 0, sizeof(pev));
		pev.type = MKWIN_EV_MOTION;
		pev.x = sx;
		pev.y = sy + 20;
		mkwin_deferred_push(win->mkwin, &pev);
		inject_release(win, sx, sy + 20, 1);
		CHECK(poll_for_event(win, MKGUI_EVENT_SPLIT_MOVED, SPLIT), "expected SPLIT_MOVED event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Undo/Redo
// ---------------------------------------------------------------------------

// [=]===^=[ test_input_undo ]=======================================[=]
static void test_input_undo(void) {
	TEST_BEGIN("input: Ctrl+Z undoes last typed character");
	enum { WIN = 1, COLUMN1 = 2, INP = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_INPUT,  INP,   "",     "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		run_layout(win);
		inject_click(win, INP);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		inject_key(win, 'h', 0);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		struct mkgui_input_data *inp = find_input_data(win, INP);
		CHECK(inp && strcmp(inp->text, "h") == 0, "should have 'h' after typing");
		inp->undo_last_ms = 0;
		inject_key(win, 'i', 0);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		CHECK(inp && strcmp(inp->text, "hi") == 0, "should have 'hi' after typing");
		inject_key(win, 'z', MKGUI_MOD_CONTROL);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		CHECK(inp && strcmp(inp->text, "h") == 0, "should have 'h' after Ctrl+Z (got '%s')", inp->text);
		inject_key(win, 'y', MKGUI_MOD_CONTROL);
		poll_for_event(win, MKGUI_EVENT_NONE, 0);
		CHECK(inp && strcmp(inp->text, "hi") == 0, "should have 'hi' after Ctrl+Y (got '%s')", inp->text);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_canvas_queued_click ]===========================[=]
static void test_canvas_queued_click(void) {
	TEST_BEGIN("canvas: queued press and release retain the press event");
	struct mkgui_widget widgets[] = {MKGUI_W(MKGUI_WINDOW, 1, "Canvas event", "", 0, 320, 200, 0, 0, 0), MKGUI_W(MKGUI_CANVAS, 2, "", "", 1, 0, 0, 0, 0, 0)};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	CHECK(ctx != NULL, "create context failed");

	if(ctx) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);
		CHECK(win != NULL, "create window failed");

		if(win) {
			run_layout(win);
			inject_click(win, 2);
			struct mkgui_event event = poll_first_widget_event(win);
			CHECK(event.type == MKGUI_EVENT_CANVAS_PRESS && event.id == 2 && event.keysym == 1, "queued canvas click lost its press event");
			CHECK(event.value == win->win_w / 2 && event.col == win->win_h / 2, "canvas press coordinates changed");
			mkgui_window_destroy(win);

		}

		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

// [=]===^=[ main ]==============================================[=]
int main(void) {
	printf("mkgui event test harness\n");
	printf("========================\n\n");

	test_canvas_queued_click();
	test_button_click();
	test_checkbox_click_event();
	test_radio_click_event();
	test_toggle_click_event();
	test_input_type_event();
	test_input_submit_event();
	test_textarea_type_event();
	test_textarea_clipboard_keys();
	test_textarea_cursor_event();
	test_slider_key_event();
	test_poll_scroll();
	test_poll_animation();
	test_spinbox_click_event();
	test_dropdown_select_event();
	test_tabs_click_event();
	test_scrollbar_wheel_event();
	test_button_context_event();
	test_hover_events();
	test_toolbar_focus();
	test_focus_events();
	test_key_event();
	test_accel_event();
	test_accel_menu_event();
	test_split_drag_event();
	test_input_undo();

	if(tests_run != tests_passed + tests_failed) {
		fprintf(stderr, "FAIL: %u tests did not complete\n", tests_run - tests_passed - tests_failed);
		tests_failed = tests_run - tests_passed;

	}

	printf("\n========================\n");
	printf("%u tests: %u passed, %u failed\n", tests_run, tests_passed, tests_failed);
	return tests_failed ? 1 : 0;

}
