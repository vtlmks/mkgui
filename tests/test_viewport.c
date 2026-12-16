// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#define main benchmark_main
#include "../benchmark.c"
#undef main

static uint32_t viewport_actual[641 * 397];
static uint32_t viewport_expected[641 * 397];
static uint32_t viewport_before[641 * 397];
static uint32_t viewport_patch[64 * 16];
static struct mkgui_render_desc viewport_renderers[MKGUI_WIDGET_COUNT];
static uint32_t viewport_calls[3 + 512 + 4096];
static uint32_t viewport_failures;
static uint32_t viewport_checks;

// [=]===^=[ viewport_render ]=================================================================[=]
static void viewport_render(struct mkgui_window *win, uint32_t idx) {
	++viewport_calls[idx];
	viewport_renderers[win->widgets[idx].type].fn(win, idx);

}

// [=]===^=[ viewport_check ]==================================================================[=]
static void viewport_check(uint32_t condition, char *name) {
	++viewport_checks;

	if(!condition) {
		fprintf(stderr, "FAIL: viewport %s\n", name);
		++viewport_failures;

	}
}

// [=]===^=[ viewport_culling_check ]===========================================================[=]
static void viewport_culling_check(struct mkgui_window *win) {
	uint32_t unexpected = 0;
	uint32_t missing = 0;

	for(uint32_t i = 1; i < win->widget_count; ++i) {
		if(win->layout_first_child[i] >= win->widget_count) {
			struct mkgui_rect clip;
			uint32_t visible = bench_control_clip(win, i, &clip);

			unexpected += !visible && viewport_calls[i] != 0;
			uint32_t reused = 0;
#ifdef MKWIN_OPENGL

			if(win->gpu && win->gpu->frame_reused && i < win->gpu->widget_capacity) {
				reused = win->gpu->widgets[i].reused;

			}
#endif

			missing += visible && viewport_calls[i] + reused != 1;

		}
	}

	viewport_check(!unexpected, "culled controls never enter widget renderers");
	viewport_check(!missing, "visible controls are generated or reused once");

}

// [=]===^=[ viewport_capture ]================================================================[=]
static void viewport_capture(struct mkgui_window *win, uint32_t *pixels) {
	mkwin_sync(win->mkwin);
#ifdef MKWIN_OPENGL

	if(win->mkwin->gl.context) {
		struct mkwin_gl_binding previous;

		if(mkwin_gl_bind(&win->mkwin->gl, &previous)) {
			glBindTexture(GL_TEXTURE_2D, win->mkwin->gl.texture);
			glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
			mkwin_gl_restore(&win->mkwin->gl, &previous);
			return;

		}

		viewport_check(0, "readback context");

	}
#endif

	memcpy(pixels, win->pixels, (size_t)win->win_w * (size_t)win->win_h * sizeof(*pixels));

}

// [=]===^=[ viewport_compare ]================================================================[=]
static void viewport_compare(struct mkgui_window *win, uint32_t *actual, uint32_t *expected, char *name) {
	uint32_t different = 0;
	uint32_t tolerance = 0;
	size_t first = 0;
	size_t count = (size_t)win->win_w * (size_t)win->win_h;
#ifdef MKWIN_OPENGL

	tolerance = win->gpu_enabled ? 2 : 0;
#endif

	for(size_t i = 0; i < count; ++i) {
		uint32_t mismatch = 0;

		for(uint32_t shift = 0; shift < 24; shift += 8) {
			int32_t delta = (int32_t)((actual[i] >> shift) & 255) - (int32_t)((expected[i] >> shift) & 255);

			mismatch |= (uint32_t)(delta < 0 ? -delta : delta) > tolerance;

		}

		if(mismatch) {
			first = different ? first : i;
			++different;

		}
	}

	++viewport_checks;

	if(different) {
		fprintf(stderr, "FAIL: viewport %s: %u pixels differ, first=(%zu,%zu) actual=%08x expected=%08x\n", name, different, first % (size_t)win->win_w, first / (size_t)win->win_w, actual[first], expected[first]);
		++viewport_failures;

	}
}

// [=]===^=[ viewport_reference ]==============================================================[=]
static void viewport_reference(struct mkgui_window *win) {
	uint32_t *pixels = win->pixels;

	win->pixels = viewport_expected;
	text_cmd_clear();
	text_font = win->font;
	render_clip_x1 = 0;
	render_clip_y1 = 0;
	render_clip_x2 = win->win_w;
	render_clip_y2 = win->win_h;
	draw_rect_fill(win->pixels, win->win_w, win->win_h, 0, 0, win->win_w, win->win_h, win->theme.bg);

	for(uint32_t i = 0; i < win->widget_count; ++i) {
		if(!widget_visible(win, i)) {
			continue;

		}

		render_clip_x1 = 0;
		render_clip_y1 = 0;
		render_clip_x2 = win->win_w;
		render_clip_y2 = win->win_h;
		uint32_t parent = win->layout_parent[i];

		while(parent < win->widget_count && win->widgets[parent].type != MKGUI_WINDOW) {
			struct mkgui_rect *rect = &win->rects[parent];

			render_clip_x1 = rect->x > render_clip_x1 ? rect->x : render_clip_x1;
			render_clip_y1 = rect->y > render_clip_y1 ? rect->y : render_clip_y1;
			render_clip_x2 = rect->x + rect->w < render_clip_x2 ? rect->x + rect->w : render_clip_x2;
			render_clip_y2 = rect->y + rect->h < render_clip_y2 ? rect->y + rect->h : render_clip_y2;
			parent = win->layout_parent[parent];

		}

		render_widget(win, i);

	}

	flush_text(win);
	render_clip_x1 = 0;
	render_clip_y1 = 0;
	render_clip_x2 = win->win_w;
	render_clip_y2 = win->win_h;
	win->pixels = pixels;

}

// [=]===^=[ viewport_damage ]=================================================================[=]
static void viewport_damage(struct mkgui_window *win, struct mkgui_rect rect) {
	for(uint32_t i = 0; i < (uint32_t)(rect.w * rect.h); ++i) {
		viewport_patch[i] = 0xffff00ff;

	}

#ifdef MKWIN_OPENGL
	if(win->gpu_enabled) {
		struct mkwin_gl_binding previous;

		if(mkwin_gl_bind(&win->mkwin->gl, &previous)) {
			glBindTexture(GL_TEXTURE_2D, win->mkwin->gl.texture);
			glTexSubImage2D(GL_TEXTURE_2D, 0, rect.x, rect.y, rect.w, rect.h, GL_BGRA, GL_UNSIGNED_BYTE, viewport_patch);
			mkwin_gl_restore(&win->mkwin->gl, &previous);

		} else {
			viewport_check(0, "damage context");

		}

		return;

	}
#endif

	for(int32_t y = 0; y < rect.h; ++y) {
		memcpy(win->pixels + (size_t)(rect.y + y) * (size_t)win->win_w + (size_t)rect.x, viewport_patch, (size_t)rect.w * sizeof(*viewport_patch));

	}
}

// [=]===^=[ viewport_exercise ]===============================================================[=]
static struct bench_visibility viewport_exercise(struct mkgui_ctx *ctx, uint32_t items, uint32_t width, uint32_t height, uint32_t workload) {
	struct bench_visibility visibility = { 0 };
	uint32_t count = 0;
	uint32_t target = 0;
	struct mkgui_widget *widgets = bench_viewport_widgets(items, 8, width, height, &count, &target);

	if(widgets) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, count, "mkgui viewport test", (int32_t)width, (int32_t)height);

		if(win) {
			struct bench_state state = { .win = win, .items = items, .target_idx = target, .workload = workload };

			if(win->win_w <= 641 && win->win_h <= 397 && bench_viewport_setup(&state)) {
#ifdef MKWIN_OPENGL
				char *renderer = getenv("MKGUI_RENDER");
				char *present = getenv("MKWIN_PRESENT");

				viewport_check(!renderer || strcmp(renderer, "gpu") != 0 || win->gpu_enabled, "requested GPU renderer selected");
				viewport_check(!renderer || strcmp(renderer, "software") != 0 || !win->gpu_enabled, "requested CPU renderer selected");
				viewport_check(!present || strcmp(present, "opengl") != 0 || win->mkwin->gl.context != NULL, "requested OpenGL presentation selected");
				viewport_check(!present || strcmp(present, "software") != 0 || win->mkwin->gl.context == NULL, "requested software presentation selected");
#endif

				uint32_t mismatches = 0;

				for(int32_t y = -1; y <= win->win_h; y += 17) {
					for(int32_t x = -1; x <= win->win_w; x += 19) {
						int32_t indexed = hit_test(win, x, y);
						win->hit_valid = 0;
						mismatches += indexed != hit_test(win, x, y);
						win->hit_valid = 1;

					}
				}

				viewport_check(!mismatches, "indexed hits match reverse traversal");
				struct mkgui_rect child_rect = win->rects[target];
				uint32_t parent = win->layout_parent[target];
				struct mkgui_rect parent_rect = win->rects[parent];

				win->rects[target] = (struct mkgui_rect){ 30, 30, 64, 24 };
				win->rects[parent] = (struct mkgui_rect){ 125, 100, 80, 50 };
				layout_visible_widgets(win);
				memset(viewport_calls, 0, sizeof(viewport_calls));
				win->dirty_full = 1;
				render_widgets(win);
				flush_text(win);
				viewport_check(!viewport_calls[target], "full repaint rejects control outside parent but inside window");
				memset(viewport_calls, 0, sizeof(viewport_calls));
				win->dirty_full = 0;
				win->dirty_count = 0;
				dirty_add(win, 30, 30, 64, 24);
				render_widgets(win);
				flush_text(win);
				viewport_check(!viewport_calls[target], "partial repaint rejects control outside parent but inside damage");
				win->rects[target] = (struct mkgui_rect){ 0, 0, win->win_w, win->win_h };
				win->rects[parent] = (struct mkgui_rect){ 0, 0, 1, 1 };
				layout_visible_widgets(win);
				memset(viewport_calls, 0, sizeof(viewport_calls));
				win->dirty_full = 1;
				render_widgets(win);
				flush_text(win);
				viewport_check(!viewport_calls[target], "disjoint ancestor clips reject spanning control");
				win->rects[parent] = (struct mkgui_rect){ 0, 0, win->win_w, win->win_h };
				win->rects[target] = (struct mkgui_rect){ 30, 30, 0, 24 };
				layout_visible_widgets(win);
				memset(viewport_calls, 0, sizeof(viewport_calls));
				render_widgets(win);
				flush_text(win);
				viewport_check(!viewport_calls[target], "empty control never enters widget renderer");
				win->rects[target] = child_rect;
				win->rects[parent] = parent_rect;
				layout_visible_widgets(win);
				memset(viewport_calls, 0, sizeof(viewport_calls));
				dirty_all(win);
				mkgui_flush(win);
				viewport_culling_check(win);
				visibility = bench_visibility_count(win);
				viewport_check(visibility.controls == items && visibility.full + visibility.clipped + visibility.culled == items, "leaf classification");
				viewport_check(visibility.full && visibility.clipped && visibility.culled, "full, clipped and culled controls present");
				viewport_check(visibility.edges[0] && visibility.edges[1] && visibility.edges[2] && visibility.edges[3], "all four edges clipped");
				viewport_capture(win, viewport_actual);
				viewport_reference(win);
				viewport_compare(win, viewport_actual, viewport_expected, "initial full redraw");
				size_t pixels = (size_t)win->win_w * (size_t)win->win_h;
				uint32_t culled_inside = 0;

				for(uint32_t i = 1; i < win->widget_count; ++i) {
					struct mkgui_rect visible;
					struct mkgui_rect *rect = &win->rects[i];
					uint32_t shown = bench_control_clip(win, i, &visible);

					if(win->layout_first_child[i] >= win->widget_count && (!shown || visible.w != rect->w || visible.h != rect->h)) {
						culled_inside += rect->x >= 0 && rect->y >= 0 && rect->x + rect->w <= win->win_w && rect->y + rect->h <= win->win_h;

					}

					if(win->layout_first_child[i] >= win->widget_count && !shown) {
						win->widgets[i].flags |= MKGUI_DISABLED;
						snprintf(win->widgets[i].label, sizeof(win->widgets[i].label), "OFFSCREEN CHANGED %u", i);

					}
				}

				viewport_check(culled_inside > 0, "parent clipping inside window bounds");
				dirty_all(win);
				mkgui_flush(win);
				viewport_capture(win, viewport_before);
				viewport_compare(win, viewport_before, viewport_actual, "off-screen mutations preserve frame");

				for(uint32_t slot = 0; slot < 9; ++slot) {
					uint32_t idx = state.viewport.targets[slot];
					struct mkgui_rect clip;
					struct mkgui_rect *rect = &win->rects[idx];

					viewport_check(bench_control_clip(win, idx, &clip), "dirty target visible");
					uint32_t x = clip.x > rect->x ? 0 : clip.x + clip.w < rect->x + rect->w ? 2 : 1;
					uint32_t y = clip.y > rect->y ? 0 : clip.y + clip.h < rect->y + rect->h ? 2 : 1;

					viewport_check(y * 3 + x == slot, "edge/corner/interior target classification");
					win->widgets[idx].flags ^= MKGUI_DISABLED;
					win->hover_id = win->widgets[idx].id;
					dirty_widget(win, idx);
					mkgui_flush(win);
					viewport_capture(win, viewport_actual);
					viewport_reference(win);
					viewport_compare(win, viewport_actual, viewport_expected, "dirty widget versus full redraw");
					uint32_t escaped = 0;

					for(size_t i = 0; i < pixels; ++i) {
						int32_t px = (int32_t)(i % (size_t)win->win_w);
						int32_t py = (int32_t)(i / (size_t)win->win_w);

						if(px < clip.x || py < clip.y || px >= clip.x + clip.w || py >= clip.y + clip.h) {
							escaped += (viewport_actual[i] & 0xffffff) != (viewport_before[i] & 0xffffff);

						}
					}

					viewport_check(!escaped, "dirty widget preserves pixels outside ancestor clip");
					memcpy(viewport_before, viewport_actual, pixels * sizeof(*viewport_before));
					struct mkgui_rect patch = { clip.x, clip.y, clip.w < 64 ? clip.w : 64, clip.h < 16 ? clip.h : 16 };

					viewport_damage(win, patch);
					dirty_add(win, patch.x, patch.y, patch.w, patch.h);
					mkgui_flush(win);
					viewport_capture(win, viewport_actual);
					viewport_compare(win, viewport_actual, viewport_expected, "partial repaint restores poisoned pixels");
					viewport_compare(win, viewport_actual, viewport_before, "partial repaint preserves retained frame");
					patch.x = (slot % 3 == 0 ? clip.x : slot % 3 == 2 ? clip.x + clip.w : clip.x + clip.w / 2) - 3;
					patch.y = (slot / 3 == 0 ? clip.y : slot / 3 == 2 ? clip.y + clip.h : clip.y + clip.h / 2) - 3;
					patch.w = 6;
					patch.h = 6;
					viewport_damage(win, patch);
					dirty_add(win, patch.x, patch.y, patch.w, patch.h);
					mkgui_flush(win);
					viewport_capture(win, viewport_actual);
					viewport_compare(win, viewport_actual, viewport_expected, "partial repaint crossing ancestor boundaries");
					viewport_compare(win, viewport_actual, viewport_before, "boundary repaint preserves retained frame");

				}

				for(uint32_t phase = 0; phase < 4; ++phase) {
					memset(viewport_calls, 0, sizeof(viewport_calls));
					bench_viewport_scroll(&state, phase);
					mkgui_flush(win);
					viewport_culling_check(win);
					viewport_capture(win, viewport_actual);
					viewport_reference(win);
					viewport_compare(win, viewport_actual, viewport_expected, "scrolled dirty viewport versus full redraw");

				}

				uint32_t shown_count = win->visible_count;
				mkgui_set_visible(win, 2, 0);
				mkgui_flush(win);
				viewport_check(win->visible_count == 1, "hidden scroll container removes all descendants");
				viewport_capture(win, viewport_actual);
				viewport_reference(win);
				viewport_compare(win, viewport_actual, viewport_expected, "hidden viewport versus full redraw");
				mkgui_set_visible(win, 2, 1);
				mkgui_flush(win);
				viewport_check(win->visible_count == shown_count, "showing scroll container restores visible entries");
				viewport_capture(win, viewport_actual);
				viewport_reference(win);
				viewport_compare(win, viewport_actual, viewport_expected, "restored viewport versus full redraw");

			} else {
				viewport_check(0, "fixture setup");

			}

			mkgui_window_destroy(win);

		} else {
			viewport_check(0, "window creation");

		}

		free(widgets);

	} else {
		viewport_check(0, "widget allocation");

	}

	return visibility;

}

// [=]===^=[ main ]============================================================================[=]
int main(void) {
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		memcpy(viewport_renderers, render_desc, sizeof(viewport_renderers));

		for(uint32_t type = 0; type < MKGUI_WIDGET_COUNT; ++type) {
			if(render_desc[type].fn) {
				render_desc[type].fn = viewport_render;

			}
		}

		for(uint32_t workload = BENCH_CLIPPED; workload <= BENCH_SCROLLED; ++workload) {
			for(uint32_t size = 0; size < 2; ++size) {
				uint32_t width = size ? 641 : 321;
				uint32_t height = size ? 397 : 243;
				struct bench_visibility small = viewport_exercise(ctx, 256, width, height, workload);
				struct bench_visibility large = viewport_exercise(ctx, 4096, width, height, workload);

				viewport_check(small.full == large.full && small.clipped == large.clipped && large.culled - small.culled == 4096 - 256, "fixed viewport as off-screen population grows");

			}
		}

		memcpy(render_desc, viewport_renderers, sizeof(viewport_renderers));
		mkgui_ctx_destroy(ctx);

	} else {
		viewport_check(0, "context creation");

	}

	fprintf(stderr, "Viewport rendering: %u checks, %u failures\n", viewport_checks, viewport_failures);
	return viewport_failures ? 1 : 0;

}
