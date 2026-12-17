// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT
//
// Win32 platform-layer tests (mingw, run under wine). The core is covered by the
// Linux suites; this exercises only the divergent Win32 surface: windowing
// lifecycle, the WndProc native-message -> plat_event translation, and VK -> keysym mapping.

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
// Helpers
// ---------------------------------------------------------------------------

static void run_layout(struct mkgui_window *win) {
	dirty_all(win);
	layout_widgets(win);
	win->dirty = 0;
	win->dirty_full = 0;
	win->dirty_count = 0;
}

// Drain whatever the window manager queued at creation (paint, initial size)
// so later assertions only see the messages this test posts.
static void settle(struct mkgui_window *win) {
	struct mkgui_event ev;
	for(uint32_t i = 0; i < 200; ++i) {
		if(!mkgui_window_poll(win, &ev)) {
			break;
		}
	}
}

static void post_msg(struct mkgui_window *win, UINT msg, WPARAM wp, LPARAM lp) {
	PostMessageA(win->mkwin->hwnd, msg, wp, lp);
}

// mkgui_window_poll pumps the Win32 queue internally, so looping it dispatches posted messages. Returns the first match (type NONE if none).
static struct mkgui_event poll_capture(struct mkgui_window *win, uint32_t event_type, uint32_t target_id) {
	struct mkgui_event ev;
	struct mkgui_event hit;
	memset(&hit, 0, sizeof(hit));
	for(uint32_t i = 0; i < 400; ++i) {
		uint32_t got = mkgui_window_poll(win, &ev);
		if(got && ev.type == event_type && (target_id == 0 || ev.id == target_id)) {
			hit = ev;
			return hit;
		}

		if(!got) {
			// queue drained and no native messages left to pump
			if(i > 4) {
				break;
			}
		}
	}
	return hit;
}

static uint32_t poll_for_event(struct mkgui_window *win, uint32_t event_type, uint32_t target_id) {
	return poll_capture(win, event_type, target_id).type == event_type;
}

// ---------------------------------------------------------------------------
// Windowing lifecycle
// ---------------------------------------------------------------------------

// [=]===^=[ test_window_lifecycle ]===============================[=]
static void test_window_lifecycle(void) {
	TEST_BEGIN("win32: window create/destroy yields a valid HWND");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Test", "", 0, 320, 240, 0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	CHECK(ctx, "ctx_create failed");
	if(ctx) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 1, NULL, 0, 0);
		CHECK(win, "window_create failed");
		if(win) {
			CHECK(win->mkwin->hwnd != NULL, "HWND is NULL after create");
			settle(win);
			mkgui_window_destroy(win);
		}
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_secondary_wait ]===============================================================[=]
static void test_secondary_wait(void) {
	TEST_BEGIN("win32: secondary input wakes a wait on the primary window");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Primary", "", 0, 320, 240, 0, MKGUI_WINDOW_HIDDEN, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	CHECK(ctx, "create context");

	if(ctx) {
		struct mkgui_window *parent = mkgui_window_create(ctx, NULL, widgets, 1, NULL, 0, 0);
		CHECK(parent, "create primary");

		if(parent) {
			struct mkgui_window *child = mkgui_window_create(ctx, parent, widgets, 1, "Secondary", 200, 120);
			CHECK(child, "create secondary");

			if(child) {
				mkgui_ctx_wait_until(ctx, mkgui_now_ns());
				settle(parent);
				settle(child);
				CHECK(PostMessageW(child->mkwin->hwnd, WM_KEYDOWN, VK_ESCAPE, 1), "post Escape");
				uint64_t deadline = mkgui_now_ns() + UINT64_C(1000000000);
				mkgui_ctx_wait_until(ctx, deadline);
				CHECK(mkgui_now_ns() + UINT64_C(500000000) < deadline, "wait slept through secondary Escape");
				struct mkgui_event event = poll_capture(child, MKGUI_EVENT_KEY, 0);
				CHECK(event.keysym == MKGUI_KEY_ESCAPE, "secondary receives Escape");
				settle(child);
				CHECK(PostMessageW(parent->mkwin->hwnd, WM_KEYDOWN, VK_RETURN, 1), "post Return to inactive parent");
				deadline = mkgui_now_ns() + UINT64_C(100000000);

				for(uint32_t i = 0; i < 8 && mkgui_now_ns() < deadline; ++i) {
					ctx_wait_until(ctx, child, deadline);

				}

				CHECK(mkgui_now_ns() + UINT64_C(50000000) >= deadline, "undrained parent input kept waking the dialog");
				event = poll_capture(parent, MKGUI_EVENT_KEY, 0);
				CHECK(event.keysym == MKGUI_KEY_RETURN, "parent retains Return");
				settle(parent);
				CHECK(PostMessageW(child->mkwin->hwnd, WM_CLOSE, 0, 0), "post close");
				CHECK(mkwin_pending(child->mkwin), "queue secondary close before waiting");
				deadline = mkgui_now_ns() + UINT64_C(1000000000);
				mkgui_ctx_wait_until(ctx, deadline);
				CHECK(mkgui_now_ns() + UINT64_C(500000000) < deadline, "wait slept through queued secondary close");
				CHECK(poll_for_event(child, MKGUI_EVENT_CLOSE, 0), "secondary receives close");
				CHECK(!mkgui_window_should_close(parent), "primary stays open");
				mkgui_window_destroy(child);

			}

			mkgui_window_destroy(parent);

		}

		mkgui_ctx_destroy(ctx);

	}

	TEST_END();

}

// ---------------------------------------------------------------------------
// VK -> keysym parity: Win32 must map native keys to the same keysym space
// the X11 backend uses (the core compares against MKGUI_KEY_* directly).
// ---------------------------------------------------------------------------

// [=]===^=[ test_vk_keysym_parity ]===============================[=]
static void test_vk_keysym_parity(void) {
	TEST_BEGIN("win32: VK codes translate to canonical MKGUI_KEY_* values");
	CHECK(mkwin_translate_vk(VK_BACK)   == MKGUI_KEY_BACKSPACE, "VK_BACK");
	CHECK(mkwin_translate_vk(VK_TAB)    == MKGUI_KEY_TAB,       "VK_TAB");
	CHECK(mkwin_translate_vk(VK_RETURN) == MKGUI_KEY_RETURN,    "VK_RETURN");
	CHECK(mkwin_translate_vk(VK_ESCAPE) == MKGUI_KEY_ESCAPE,    "VK_ESCAPE");
	CHECK(mkwin_translate_vk(VK_DELETE) == MKGUI_KEY_DELETE,    "VK_DELETE");
	CHECK(mkwin_translate_vk(VK_HOME)   == MKGUI_KEY_HOME,      "VK_HOME");
	CHECK(mkwin_translate_vk(VK_LEFT)   == MKGUI_KEY_LEFT,      "VK_LEFT");
	CHECK(mkwin_translate_vk(VK_UP)     == MKGUI_KEY_UP,        "VK_UP");
	CHECK(mkwin_translate_vk(VK_RIGHT)  == MKGUI_KEY_RIGHT,     "VK_RIGHT");
	CHECK(mkwin_translate_vk(VK_DOWN)   == MKGUI_KEY_DOWN,      "VK_DOWN");
	CHECK(mkwin_translate_vk(VK_PRIOR)  == MKGUI_KEY_PAGE_UP,   "VK_PRIOR");
	CHECK(mkwin_translate_vk(VK_NEXT)   == MKGUI_KEY_PAGE_DOWN, "VK_NEXT");
	CHECK(mkwin_translate_vk(VK_END)    == MKGUI_KEY_END,       "VK_END");
	TEST_END();
}

// ---------------------------------------------------------------------------
// Mouse: WM_LBUTTONDOWN/UP through the WndProc fires CLICK
// ---------------------------------------------------------------------------

// [=]===^=[ test_mouse_click ]====================================[=]
static void test_mouse_click(void) {
	TEST_BEGIN("win32: posted left button down/up fires CLICK");
	enum { WIN = 1, COLUMN1 = 2, BTN = 3 };
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, WIN,   "Test", "", 0,     320, 240, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, COLUMN1, "",     "", WIN,   0,   0,   0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, BTN,   "OK",   "", COLUMN1, 0,   0,   0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 3, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		settle(win);
		run_layout(win);
		int32_t idx = find_widget_idx(win, BTN);
		int32_t cx = win->rects[idx].x + win->rects[idx].w / 2;
		int32_t cy = win->rects[idx].y + win->rects[idx].h / 2;
		LPARAM lp = (LPARAM)((cy << 16) | (cx & 0xffff));
		post_msg(win, WM_LBUTTONDOWN, 0, lp);
		post_msg(win, WM_LBUTTONUP, 0, lp);
		CHECK(poll_for_event(win, MKGUI_EVENT_CLICK, BTN), "expected CLICK on button");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Keyboard: WM_KEYDOWN through the WndProc fires KEY with the mapped keysym
// ---------------------------------------------------------------------------

// [=]===^=[ test_key_through ]====================================[=]
static void test_key_through(void) {
	TEST_BEGIN("win32: posted WM_KEYDOWN fires KEY with translated keysym");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Test", "", 0, 320, 240, 0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 1, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		settle(win);
		post_msg(win, WM_KEYDOWN, VK_DOWN, 0);
		struct mkgui_event ev = poll_capture(win, MKGUI_EVENT_KEY, 0);
		CHECK(ev.type == MKGUI_EVENT_KEY, "expected KEY event");
		CHECK(ev.keysym == MKGUI_KEY_DOWN, "keysym %#x != MKGUI_KEY_DOWN", ev.keysym);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// ---------------------------------------------------------------------------
// Resize and close
// ---------------------------------------------------------------------------

// [=]===^=[ test_resize_through ]=================================[=]
static void test_resize_through(void) {
	TEST_BEGIN("win32: posted WM_SIZE fires RESIZE with new dimensions");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Test", "", 0, 320, 240, 0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 1, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		settle(win);
		int32_t nw = win->win_w + 80;
		int32_t nh = win->win_h + 60;
		LPARAM lp = (LPARAM)((nh << 16) | (nw & 0xffff));
		post_msg(win, WM_SIZE, SIZE_RESTORED, lp);
		struct mkgui_event ev = poll_capture(win, MKGUI_EVENT_RESIZE, 0);
		CHECK(ev.type == MKGUI_EVENT_RESIZE, "expected RESIZE event");
		CHECK(win->win_w == nw && win->win_h == nh, "window size not updated to %dx%d", nw, nh);
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

// [=]===^=[ test_close_through ]==================================[=]
static void test_close_through(void) {
	TEST_BEGIN("win32: posted WM_CLOSE fires CLOSE");
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, 1, "Test", "", 0, 320, 240, 0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 1, NULL, 0, 0);
	CHECK(win, "create failed");
	if(win) {
		settle(win);
		post_msg(win, WM_CLOSE, 0, 0);
		CHECK(poll_for_event(win, MKGUI_EVENT_CLOSE, 0), "expected CLOSE event");
		mkgui_window_destroy(win);
		mkgui_ctx_destroy(ctx);
	}
	TEST_END();
}

struct clipboard_lock {
	HANDLE ready;
	HANDLE release;
	BOOL opened;
};

// [=]===^=[ hold_clipboard ]===================================================================[=]
static DWORD WINAPI hold_clipboard(LPVOID argument) {
	struct clipboard_lock *lock = argument;
	lock->opened = OpenClipboard(NULL);
	SetEvent(lock->ready);

	if(lock->opened) {
		WaitForSingleObject(lock->release, INFINITE);
		CloseClipboard();

	}

	return 0;

}

// [=]===^=[ test_clipboard_cut ]===============================================================[=]
static void test_clipboard_cut(void) {
	TEST_BEGIN("win32: cut preserves selection when clipboard is busy");
	struct mkgui_widget widgets[] = { { .type = MKGUI_WINDOW, .id = 1, .w = 320, .h = 240 }, { .type = MKGUI_INPUT, .id = 2, .parent_id = 1 } };
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);
	CHECK(win, "create window");

	if(win) {
		char sample[] = "caf\xc3\xa9 / \xe6\x97\xa5 / \xf0\x9f\x8c\x8d";
		struct mkwin_event cut = { .type = MKWIN_EV_KEY, .keysym = 'x', .keymod = MKGUI_MOD_CONTROL, .popup_idx = -1 };
		struct clipboard_lock lock = { .ready = CreateEventW(NULL, TRUE, FALSE, NULL), .release = CreateEventW(NULL, TRUE, FALSE, NULL) };
		mkgui_set_focus(win, 2);
		mkgui_input_set(win, 2, sample);
		mkgui_input_set_selection(win, 2, 0, sizeof(sample) - 1);
		settle(win);
		CHECK(mkgui_clipboard_set(win, "previous", 8), "seed clipboard");
		CHECK(lock.ready && lock.release, "create clipboard lock events");

		if(lock.ready && lock.release) {
			HANDLE thread = CreateThread(NULL, 0, hold_clipboard, &lock, 0, NULL);
			CHECK(thread, "start clipboard owner thread");

			if(thread) {
				WaitForSingleObject(lock.ready, INFINITE);
				CHECK(lock.opened, "other thread opened the clipboard");

				if(lock.opened) {
					uint32_t start, end;
					evq_push(win->mkwin, &cut);
					CHECK(!poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, 2), "failed cut emits no change");
					mkgui_input_get_selection(win, 2, &start, &end);
					CHECK(start == 0 && end == sizeof(sample) - 1 && !strcmp(mkgui_input_get(win, 2), sample), "failed cut keeps selected text");
					CHECK(!mkgui_clipboard_set(win, sample, sizeof(sample) - 1), "public write reports busy clipboard");

				}

				SetEvent(lock.release);
				WaitForSingleObject(thread, INFINITE);
				CloseHandle(thread);

			}
		}

		if(lock.ready) {
			CloseHandle(lock.ready);

		}

		if(lock.release) {
			CloseHandle(lock.release);

		}

		uint32_t length;
		const char *previous = mkgui_clipboard_get(win, &length);
		CHECK(previous && length == 8 && !strcmp(previous, "previous"), "busy clipboard retained prior contents");
		evq_push(win->mkwin, &cut);
		CHECK(poll_for_event(win, MKGUI_EVENT_INPUT_CHANGED, 2) && !mkgui_input_get(win, 2)[0], "successful cut removes selection");
		const char *copied = mkgui_clipboard_get(win, &length);
		CHECK(copied && length == sizeof(sample) - 1 && !strcmp(copied, sample), "UTF-8 public clipboard read");
		BOOL opened = OpenClipboard(NULL);
		CHECK(opened, "open clipboard for native Unicode read");

		if(opened) {
			HANDLE data = GetClipboardData(CF_UNICODETEXT);
			WCHAR *wide = data ? GlobalLock(data) : NULL;
			CHECK(wide && !wcscmp(wide, L"caf\u00e9 / \u65e5 / \U0001f30d"), "native Unicode clipboard contents");

			if(wide) {
				GlobalUnlock(data);

			}

			CloseClipboard();

		}

		mkgui_window_destroy(win);

	}

	mkgui_ctx_destroy(ctx);
	TEST_END();

}

int main(void) {
	printf("mkgui win32 platform test harness\n");
	printf("=================================\n\n");

	test_window_lifecycle();
	test_secondary_wait();
	test_vk_keysym_parity();
	test_mouse_click();
	test_key_through();
	test_clipboard_cut();
	test_resize_through();
	test_close_through();

	if(tests_run != tests_passed + tests_failed) {
		fprintf(stderr, "FAIL: %u tests did not complete\n", tests_run - tests_passed - tests_failed);
		tests_failed = tests_run - tests_passed;

	}

	printf("\n=================================\n");
	printf("%u tests: %u passed, %u failed\n", tests_run, tests_passed, tests_failed);
	return tests_failed ? 1 : 0;
}
