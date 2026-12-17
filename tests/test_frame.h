// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ flush_test_frame ]================================================================[=]
static void flush_test_frame(struct mkgui_window *win) {
	mkgui_flush(win);
	mkwin_sync(win->mkwin);

#ifdef MKWIN_OPENGL
	if(win->mkwin->gl.gpu_frame) {
		gpu_readback(win->gpu, win->pixels);

	}
#endif
}
