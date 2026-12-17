// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ bench_control_clip ]==============================================================[=]
static uint32_t bench_control_clip(struct mkgui_window *win, uint32_t idx, struct mkgui_rect *out) {
	struct mkgui_rect rect = win->rects[idx];
	int32_t left = 0;
	int32_t top = 0;
	int32_t right = win->win_w;
	int32_t bottom = win->win_h;
	uint32_t parent = win->layout_parent[idx];

	while(parent < win->widget_count) {
		struct mkgui_rect *clip = &win->rects[parent];

		left = clip->x > left ? clip->x : left;
		top = clip->y > top ? clip->y : top;
		right = clip->x + clip->w < right ? clip->x + clip->w : right;
		bottom = clip->y + clip->h < bottom ? clip->y + clip->h : bottom;
		parent = win->layout_parent[parent];

	}

	left = rect.x > left ? rect.x : left;
	top = rect.y > top ? rect.y : top;
	right = rect.x + rect.w < right ? rect.x + rect.w : right;
	bottom = rect.y + rect.h < bottom ? rect.y + rect.h : bottom;
	*out = (struct mkgui_rect){ left, top, right - left, bottom - top };
	return widget_visible(win, idx) && right > left && bottom > top;

}

// [=]===^=[ bench_visibility_count ]==========================================================[=]
static struct bench_visibility bench_visibility_count(struct mkgui_window *win) {
	struct bench_visibility count = { 0 };

	for(uint32_t i = 1; i < win->widget_count; ++i) {
		if(win->layout_first_child[i] < win->widget_count) {
			continue;

		}

		struct mkgui_rect visible;
		struct mkgui_rect *rect = &win->rects[i];

		++count.controls;

		if(!bench_control_clip(win, i, &visible)) {
			++count.culled;

		} else if(visible.x == rect->x && visible.y == rect->y && visible.w == rect->w && visible.h == rect->h) {
			++count.full;

		} else {
			++count.clipped;
			count.edges[0] += visible.x > rect->x;
			count.edges[1] += visible.x + visible.w < rect->x + rect->w;
			count.edges[2] += visible.y > rect->y;
			count.edges[3] += visible.y + visible.h < rect->y + rect->h;

		}
	}

	return count;

}

// [=]===^=[ bench_viewport_widgets ]==========================================================[=]
static struct mkgui_widget *bench_viewport_widgets(uint32_t items, uint32_t columns, uint32_t width, uint32_t height, uint32_t *count, uint32_t *target) {
	uint32_t rows = (items + columns - 1) / columns;
	size_t capacity = 3 + (size_t)rows + items;

	if(columns < 3 || width < 256 || height < 192 || rows < 3 || capacity > MKGUI_VM_MAX_WIDGETS) {
		return NULL;

	}

	struct mkgui_widget *widgets = calloc(capacity, sizeof(*widgets));

	if(widgets) {
		uint32_t cell_width = (width - 64) / (columns - 2);
		uint32_t types[] = { MKGUI_BUTTON, MKGUI_LABEL, MKGUI_CHECKBOX, MKGUI_PROGRESS, MKGUI_INPUT, MKGUI_SLIDER, MKGUI_IMAGE, MKGUI_BUTTON };

		cell_width = cell_width < 112 ? 112 : cell_width;
		*count = 0;
		bench_add_widget(widgets, count, MKGUI_WINDOW, 0);
		widgets[0].w = (int32_t)width;
		widgets[0].h = (int32_t)height;
		bench_add_widget(widgets, count, MKGUI_ROW, 1);
		widgets[1].flags = MKGUI_SCROLL;
		widgets[1].margin_l = 17;
		widgets[1].margin_r = 19;
		widgets[1].margin_t = 23;
		widgets[1].margin_b = 29;
		bench_add_widget(widgets, count, MKGUI_COLUMN, 2);
		widgets[2].flags = MKGUI_SCROLL | MKGUI_FIXED;
		widgets[2].w = (int32_t)(columns * (cell_width + MKGUI_BOX_GAP) + MKGUI_SCROLLBAR_W);
		uint32_t item = 0;

		for(uint32_t row = 0; row < rows; ++row) {
			uint32_t row_idx = bench_add_widget(widgets, count, MKGUI_ROW, 3);

			widgets[row_idx].flags = MKGUI_FIXED;
			widgets[row_idx].h = 48;

			for(uint32_t column = 0; column < columns && item < items; ++column, ++item) {
				uint32_t idx = bench_add_widget(widgets, count, types[(item + row) % 8], row_idx + 1);

				widgets[idx].flags = MKGUI_FIXED;
				widgets[idx].w = (int32_t)cell_width;
				widgets[idx].h = 48;
				widgets[idx].style = widgets[idx].type == MKGUI_IMAGE ? MKGUI_IMAGE_STRETCH | MKGUI_IMAGE_BORDER : 0;
				snprintf(widgets[idx].label, sizeof(widgets[idx].label), "Control %u", item);

				if(item == 0) {
					*target = idx;

				}
			}
		}
	}

	return widgets;

}

// [=]===^=[ bench_viewport_scroll ]===========================================================[=]
static void bench_viewport_scroll(struct bench_state *state, uint32_t phase) {
	struct mkgui_window *win = state->win;

	find_box_scroll(win, 2)->scroll_x = state->viewport.scroll_x;
	find_box_scroll(win, 3)->scroll_y = state->viewport.scroll_y + (int32_t)(phase & 1) * state->viewport.row_pitch;
	dirty_layout_widget(win, 1);

}

// [=]===^=[ bench_viewport_setup ]============================================================[=]
static uint32_t bench_viewport_setup(struct bench_state *state) {
	struct mkgui_window *win = state->win;

	for(uint32_t i = 0; i < 64 * 64; ++i) {
		bench_image[i] = ((i & 255) << 24) | ((i % 64) * 4 << 16) | ((i / 64) * 4 << 8) | 0x80;

	}

	for(uint32_t i = 0; i < win->widget_count; ++i) {
		uint32_t id = win->widgets[i].id;

		switch(win->widgets[i].type) {
			case MKGUI_BUTTON: {
				mkgui_set_icon(win, id, "document");

			} break;

			case MKGUI_INPUT: {
				mkgui_input_set(win, id, "Clipped editable text");

			} break;

			case MKGUI_CHECKBOX: {
				mkgui_checkbox_set(win, id, i & 1);

			} break;

			case MKGUI_PROGRESS: {
				mkgui_progress_setup(win, id, 100);
				mkgui_progress_set(win, id, 65);

			} break;

			case MKGUI_SLIDER: {
				mkgui_slider_setup(win, id, 0, 100, 65);

			} break;

			case MKGUI_IMAGE: {
				mkgui_image_set(win, id, bench_image, 64, 64);

			} break;
		}
	}

	layout_widgets(win);
	state->viewport.row_pitch = sc(win, 48) + win->box_gap;
	state->viewport.scroll_x = sc(win, win->widgets[state->target_idx].w / 2);
	state->viewport.scroll_y = state->viewport.row_pitch * (state->workload == BENCH_SCROLLED ? 2 : 0) + sc(win, 19);

	for(uint32_t attempt = 0; attempt < 48; ++attempt) {
		uint32_t found = 0;
		uint32_t progress_idx = 0;

		bench_viewport_scroll(state, 0);
		layout_widgets(win);

		for(uint32_t i = 1; i < win->widget_count; ++i) {
			struct mkgui_rect visible;
			struct mkgui_rect *rect = &win->rects[i];

			if(win->layout_first_child[i] < win->widget_count || !bench_control_clip(win, i, &visible)) {
				continue;

			}

			uint32_t x = visible.x > rect->x ? 0 : visible.x + visible.w < rect->x + rect->w ? 2 : 1;
			uint32_t y = visible.y > rect->y ? 0 : visible.y + visible.h < rect->y + rect->h ? 2 : 1;
			uint32_t slot = y * 3 + x;

			state->viewport.targets[slot] = i;
			found |= 1u << slot;

			if(slot == 4 && win->widgets[i].type == MKGUI_PROGRESS && !progress_idx) {
				progress_idx = i;

			}
		}

		if(found == 511) {
			if(state->mode == BENCH_FRAME_ONE || state->mode == BENCH_FRAME_ONE_DIRTY || state->mode >= BENCH_POLL_IDLE) {
				if(!progress_idx) {
					fprintf(stderr, "workload requires a fully visible progress bar\n");
					return 0;

				}

				state->target_idx = progress_idx;

				if(state->mode == BENCH_POLL_ANIMATION) {
					win->widgets[progress_idx].style |= MKGUI_PROGRESS_SHIMMER;

				}

			}

			return 1;

		}

		++state->viewport.scroll_x;
		++state->viewport.scroll_y;

	}

	fprintf(stderr, "viewport requires controls spanning all edges and an interior; increase items/columns or reduce height\n");
	return 0;

}
