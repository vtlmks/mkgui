// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#include "../mkgui.c"

#ifdef MKWIN_OPENGL

static uint32_t expected[2][512 * 512];
static uint32_t readback[512 * 512];
static uint32_t failures;
static uint32_t comparisons;
static uint32_t resize_checks;

#ifndef _WIN32
// [=]===^=[ opengl_resize_counter ]=========================================================[=]
static void opengl_resize_counter(struct mkwin_window *win, XSyncValue expected_value, char *phase) {
	XSyncValue current;

	++resize_checks;

	if(!XSyncQueryCounter(win->dpy, win->resize_counter, &current) || !XSyncValueEqual(current, expected_value)) {
		fprintf(stderr, "FAIL: resize synchronization counter %s\n", phase);
		++failures;

	}
}
#endif

// [=]===^=[ opengl_check ]===================================================================[=]
static void opengl_check(struct mkwin_gl_surface *surface, uint32_t *pixels) {
	struct mkwin_gl_binding previous;

	if(mkwin_gl_bind(surface, &previous)) {
		glBindTexture(GL_TEXTURE_2D, surface->texture);
		glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, readback);
		++comparisons;

		if(memcmp(readback, pixels, (size_t)surface->width * (size_t)surface->height * sizeof(*pixels))) {
			fprintf(stderr, "FAIL: retained OpenGL texture differs from submitted pixels\n");
			++failures;

		}

#ifndef _WIN32
		if(!surface->software_glx) {
			glReadBuffer(GL_FRONT);

		}
#endif
		++comparisons;
		uint32_t mismatches = 0;
		uint32_t first_expected = 0;
		uint32_t first_observed = 0;

		for(uint32_t attempt = 0; attempt < 200; ++attempt) {
#ifdef _WIN32
			MSG message;

			while(PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
				TranslateMessage(&message);
				DispatchMessageW(&message);

			}

			HDC screen = GetDC(NULL);

			if(screen) {
				HDC capture = CreateCompatibleDC(screen);

				if(capture) {
					HBITMAP bitmap = CreateCompatibleBitmap(screen, surface->width, surface->height);

					if(bitmap) {
						HBITMAP old = SelectObject(capture, bitmap);
						POINT origin = { 0, 0 };
						ClientToScreen(surface->window, &origin);

						if(!BitBlt(capture, 0, 0, surface->width, surface->height, screen, origin.x, origin.y, SRCCOPY)) {
							fprintf(stderr, "FAIL: cannot capture presented OpenGL pixels\n");
							++failures;

						}

						SelectObject(capture, old);
						BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = surface->width, .biHeight = surface->height, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };

						if(GetDIBits(capture, bitmap, 0, (UINT)surface->height, readback, &info, DIB_RGB_COLORS) != surface->height) {
							fprintf(stderr, "FAIL: cannot read captured OpenGL pixels\n");
							++failures;

						}

						DeleteObject(bitmap);

					} else {
						++failures;

					}

					DeleteDC(capture);

				} else {
					++failures;

				}

				ReleaseDC(NULL, screen);

			} else {
				++failures;

			}
#else
			if(surface->software_glx) {
				// NOTE(peter): Mesa software GLX can return an empty GL_FRONT after copying to the X drawable.
				XImage *image = XGetImage(surface->display, surface->window, 0, 0, (uint32_t)surface->width, (uint32_t)surface->height, AllPlanes, ZPixmap);

				if(!image) {
					fprintf(stderr, "FAIL: cannot capture presented X11 pixels\n");
					++failures;
					break;

				}

				for(int32_t y = 0; y < surface->height; ++y) {
					uint32_t *row = readback + (surface->height - 1 - y) * surface->width;

					for(int32_t x = 0; x < surface->width; ++x) {
						row[x] = XGetPixel(image, x, y) & 0x00ffffffu;

					}
				}

				XDestroyImage(image);

			} else {
				glReadPixels(0, 0, surface->width, surface->height, GL_BGRA, GL_UNSIGNED_BYTE, readback);

			}
#endif
			mismatches = 0;

			for(int32_t y = 0; y < surface->height; ++y) {
				for(int32_t x = 0; x < surface->width; ++x) {
					size_t source = (size_t)y * (size_t)surface->width + (size_t)x;
					size_t destination = (size_t)(surface->height - 1 - y) * (size_t)surface->width + (size_t)x;

					if((pixels[source] & 0x00ffffffu) != (readback[destination] & 0x00ffffffu)) {
						if(mismatches == 0) {
							first_expected = pixels[source];
							first_observed = readback[destination];

						}

						++mismatches;

					}
				}
			}

			if(mismatches == 0) {
				break;

			}

			mkwin_sleep_ns(1000000);

		}

		if(mismatches) {
			fprintf(stderr, "FAIL: OpenGL front buffer has %u incorrect pixels (%dx%d), %08x != %08x\n", mismatches, surface->width, surface->height, first_expected, first_observed);
			++failures;

		}

		GLenum error = glGetError();

		if(error != GL_NO_ERROR) {
			fprintf(stderr, "FAIL: OpenGL error 0x%x\n", error);
			++failures;

		}

		mkwin_gl_restore(surface, &previous);

	} else {
		fprintf(stderr, "FAIL: cannot bind readback context\n");
		++failures;

	}
}

// [=]===^=[ opengl_exercise ]================================================================[=]
static void opengl_exercise(struct mkwin_window *first, struct mkwin_window *second) {
	struct mkwin_window *views[2] = { first, second };

	for(uint32_t frame = 0; frame < 12; ++frame) {
		for(uint32_t view = 0; view < 2; ++view) {
			struct mkwin_window *win = views[view];
			uint32_t *pixels = mkwin_framebuffer(win);
			mkwin_begin_frame(win);

			if(frame == 0) {
				for(int32_t y = 0; y < win->win_h; ++y) {
					for(int32_t x = 0; x < win->win_w; ++x) {
						size_t index = (size_t)y * (size_t)win->win_w + (size_t)x;
						expected[view][index] = 0xff000000u | (uint32_t)x << 16 | (uint32_t)y << 8 | view * 127;
						pixels[index] = expected[view][index];

					}
				}

				mkwin_present(win);

			} else {
				uint32_t regions = frame == 10 ? 70 : 2;

				for(uint32_t region = 0; region < regions; ++region) {
					int32_t left = (int32_t)(region * 47 % (uint32_t)(win->win_w - 31));
					int32_t top = (int32_t)(region * 29 % (uint32_t)(win->win_h - 17));
					uint32_t color = 0xff000000u | frame * 0x120307u | region * 0x000080u;

					for(int32_t y = top; y < top + 17; ++y) {
						for(int32_t x = left; x < left + 31; ++x) {
							size_t index = (size_t)y * (size_t)win->win_w + (size_t)x;
							pixels[index] = color;
							expected[view][index] = color;

						}
					}

					mkwin_present_region(win, left, top, 31, 17);

				}
			}

			mkwin_flush(win);
			mkwin_begin_frame(win);
			memset(pixels, 0x5a, (size_t)win->win_w * (size_t)win->win_h * sizeof(*pixels));
			mkwin_sync(win);
			opengl_check(&win->gl, expected[view]);
			memcpy(pixels, expected[view], (size_t)win->win_w * (size_t)win->win_h * sizeof(*pixels));

		}
	}

	for(uint32_t step = 0; step < 4; ++step) {
		int32_t width = step % 2 ? 217 : 389;
		int32_t height = step % 2 ? 173 : 287;
#ifndef _WIN32
		XSyncValue previous_value;
		XSyncValue requested_value;

		XSyncQueryCounter(first->dpy, first->resize_counter, &previous_value);

		for(uint32_t request = 0; request < 2; ++request) {
			uint64_t serial = 0x1234567800000010ull + step * 2 + request;
			XEvent message = { .xclient = { .type = ClientMessage, .window = first->win, .message_type = first->atoms.wm_protocols, .format = 32 } };

			message.xclient.data.l[0] = (long)first->atoms.net_wm_sync_request;
			message.xclient.data.l[2] = (long)(uint32_t)serial;
			message.xclient.data.l[3] = (long)(uint32_t)(serial >> 32);
			XSyncIntsToValue(&requested_value, (uint32_t)serial, (int32_t)(serial >> 32));
			XSendEvent(first->dpy, first->win, False, NoEventMask, &message);

		}

		XSync(first->dpy, False);

		struct mkwin_event event;

		while(mkwin_poll(first, &event)) {
		}

		mkwin_flush(first);
		opengl_resize_counter(first, previous_value, "before ConfigureNotify");
#endif

		mkwin_resize(first, width, height);
		mkwin_flush(first);

		for(uint32_t attempt = 0; attempt < 200; ++attempt) {
			struct mkwin_event event;
			mkwin_wait(first, 1000000);

			while(mkwin_poll(first, &event)) {
			}

			if(first->win_w == width && first->win_h == height) {
				break;

			}

			mkwin_sleep_ns(1000000);

		}

#ifdef _WIN32
		struct mkwin_event event;

		while(mkwin_poll(first, &event)) {
		}
#endif

		if(first->win_w != width || first->win_h != height || mkwin_begin_frame(first) != 0) {
			fprintf(stderr, "FAIL: native OpenGL resize or framebuffer invalidation\n");
			++failures;

		}

#ifndef _WIN32
		mkwin_flush(first);
		opengl_resize_counter(first, previous_value, "before painting");
#endif

		for(size_t i = 0; i < (size_t)first->win_w * (size_t)first->win_h; ++i) {
			expected[0][i] = 0xff215487u + step;
			first->pixels[i] = expected[0][i];

		}

		mkwin_present(first);
		mkwin_flush(first);

#ifndef _WIN32
		opengl_resize_counter(first, requested_value, "after presentation");
#endif

		opengl_check(&first->gl, expected[0]);

	}

#ifndef _WIN32
	for(uint32_t step = 0; step < 2; ++step) {
		XSyncValue previous_value;
		XSyncValue requested_value;
		uint64_t serial = 0x1234567800000100ull + step;
		XEvent message = { .xclient = { .type = ClientMessage, .window = first->win, .message_type = first->atoms.wm_protocols, .format = 32 } };
		struct mkwin_event event;
		uint32_t recovered = 0;

		XSyncQueryCounter(first->dpy, first->resize_counter, &previous_value);
		XSyncIntsToValue(&requested_value, (uint32_t)serial, (int32_t)(serial >> 32));
		message.xclient.data.l[0] = (long)first->atoms.net_wm_sync_request;
		message.xclient.data.l[2] = (long)(uint32_t)serial;
		message.xclient.data.l[3] = (long)(uint32_t)(serial >> 32);
		XSendEvent(first->dpy, first->win, False, NoEventMask, &message);
		XSync(first->dpy, False);

		for(uint32_t attempt = 0; !recovered && attempt < 10; ++attempt) {
			while(mkwin_poll(first, &event)) {
				if(event.type == MKWIN_EV_RESIZE) {
					recovered = event.width == 217 && event.height == 173;

				}
			}

			if(!recovered) {
				mkwin_wait(first, 100000000);

				if(first->resize_state == MKWIN_RESIZE_REQUESTED && mkwin_now_ns() >= first->resize_deadline) {
					++resize_checks;

					if(!mkwin_pending(first)) {
						fprintf(stderr, "FAIL: overdue resize recovery must appear pending\n");
						++failures;

					}
				}
			}
		}

		++resize_checks;

		if(!recovered || first->resize_state != MKWIN_RESIZE_CONFIGURED || mkwin_begin_frame(first) != 1) {
			fprintf(stderr, "FAIL: missing configure event must recover without invalidating retained pixels\n");
			++failures;

		}

		mkwin_flush(first);
		opengl_resize_counter(first, previous_value, "before no-op resize repaint");

		if(step) {
			mkwin_present_region(first, 0, 0, first->win_w, first->win_h);

		} else {
			mkwin_present(first);

		}

		mkwin_flush(first);
		opengl_resize_counter(first, requested_value, "after no-op resize repaint");
		opengl_check(&first->gl, expected[0]);

	}
#endif

	for(uint32_t frame = 0; frame < 3; ++frame) {
		struct mkwin_popup *popup = mkwin_popup_open(first, 50, 550, 73, 51);

		if(popup) {
			for(size_t i = 0; i < 73 * 51; ++i) {
				expected[1][i] = 0xff92b35du + frame;
				popup->pixels[i] = expected[1][i];

			}

			mkwin_popup_present(popup);
			mkwin_sync(first);
			opengl_check(&popup->gl, expected[1]);
			mkwin_popup_close(popup);

		} else {
			fprintf(stderr, "FAIL: OpenGL popup creation\n");
			++failures;

		}
	}

	struct mkwin_gl_binding previous;

	if(mkwin_gl_bind(&first->gl, &previous)) {
		glViewport(3, 5, 17, 19);
		mkwin_present(second);
		mkwin_flush(second);
		mkwin_sync(second);
		GLint viewport[4];
		glGetIntegerv(GL_VIEWPORT, viewport);

#ifdef _WIN32
		uint32_t restored = wglGetCurrentContext() == first->gl.context && wglGetCurrentDC() == first->gl.dc;
#else
		uint32_t restored = glXGetCurrentContext() == first->gl.context && glXGetCurrentDrawable() == first->gl.window && glXGetCurrentReadDrawable() == first->gl.window;
#endif

		if(!restored || viewport[0] != 3 || viewport[1] != 5 || viewport[2] != 17 || viewport[3] != 19) {
			fprintf(stderr, "FAIL: application GL binding or state was changed\n");
			++failures;

		}

		mkwin_gl_restore(&first->gl, &previous);

	} else {
		fprintf(stderr, "FAIL: application GL binding\n");
		++failures;

	}

	struct mkwin_glview *child = mkwin_glview_create(first, 16, 16, 64, 48);

	if(child) {
		struct mkwin_gl_surface application = { 0 };
#ifdef _WIN32
		application.window = child->hwnd;
#else
		application.display = first->dpy;
		application.window = child->xwin;
#endif

		if(mkwin_gl_create(&application, 64, 48)) {
			for(size_t i = 0; i < 64 * 48; ++i) {
				application.pixels[i] = 0xff319572u;
				expected[1][i] = application.pixels[i];

			}

			mkwin_gl_damage(&application, 0, 0, 64, 48);
			mkwin_gl_flush(&application);
			mkwin_present(first);
			mkwin_flush(first);
			mkwin_sync(first);
			mkwin_gl_finish(&application);
			opengl_check(&application, expected[1]);
			mkwin_gl_destroy(&application);

		} else {
			fprintf(stderr, "FAIL: GLView application context\n");
			++failures;

		}

		mkwin_glview_destroy(child);

	} else {
		fprintf(stderr, "FAIL: GLView child creation\n");
		++failures;

	}
}

// [=]===^=[ main ]==========================================================================[=]
int main(void) {
	struct mkwin_window *first = mkwin_open(NULL, "OpenGL presentation test", 257, 193, MKWIN_UNDECORATED, "mkgui-test", NULL);

	if(first) {
		struct mkwin_window *second = mkwin_open(NULL, "OpenGL presentation test", 257, 193, MKWIN_UNDECORATED, "mkgui-test", NULL);

		if(second) {
			if(first->gl.context && second->gl.context) {
#ifndef _WIN32
				XSetWindowAttributes attributes = { .override_redirect = True };
				XChangeWindowAttributes(first->dpy, first->win, CWOverrideRedirect, &attributes);
				XChangeWindowAttributes(second->dpy, second->win, CWOverrideRedirect, &attributes);
#endif
				mkwin_move(first, 40, 40);
				mkwin_move(second, 550, 40);
				mkwin_map(first);
				mkwin_map(second);
				mkwin_sync(first);
				struct mkwin_event event;

				while(mkwin_pending(first) || mkwin_pending(second)) {
					mkwin_poll(first, &event);
					mkwin_poll(second, &event);

				}

				opengl_exercise(first, second);

			} else {
				fprintf(stderr, "FAIL: run with MKWIN_PRESENT=opengl\n");
				++failures;

			}

			mkwin_destroy(second);

		} else {
			fprintf(stderr, "FAIL: second OpenGL window\n");
			++failures;

		}

		mkwin_destroy(first);

	} else {
		fprintf(stderr, "FAIL: first OpenGL window\n");
		++failures;

	}

	fprintf(stderr, "OpenGL presentation: %u readback comparisons, %u failures\n", comparisons, failures);
	fprintf(stderr, "Resize synchronization: %u counter checks\n", resize_checks);
	return failures ? 1 : 0;

}

#else

// [=]===^=[ main ]==========================================================================[=]
int main(void) {
	fprintf(stderr, "OpenGL presentation test requires MKWIN_OPENGL\n");
	return 1;

}

#endif
