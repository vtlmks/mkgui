// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

// [=]===^=[ gpu_widget_data ]=================================================================[=]
static uint32_t gpu_widget_data(struct mkgui_window *win, uint32_t idx, struct mkgui_gpu_widget *cached, void **data, size_t *size) {
	struct mkgui_widget *widget = &win->widgets[idx];

	*data = NULL;
	*size = 0;

	switch(widget->type) {
		case MKGUI_BUTTON:
		case MKGUI_LABEL:
		case MKGUI_CHECKBOX:
		case MKGUI_RADIO:
		case MKGUI_PANEL:
		case MKGUI_DIVIDER:
		case MKGUI_GROUP:
		case MKGUI_SPACER:
		case MKGUI_WINDOW:
		case MKGUI_TAB:
		case MKGUI_MENUITEM: {
			return 1;

		}

		case MKGUI_INPUT: {
			struct mkgui_input_data *source = cached->aux_index < win->input_count && win->inputs[cached->aux_index].widget_id == widget->id ? &win->inputs[cached->aux_index] : find_input_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->inputs);

			}

			*size = offsetof(struct mkgui_input_data, undo);
			return 1;

		}

		case MKGUI_PROGRESS: {
			struct mkgui_progress_data *source = cached->aux_index < win->progress_count && win->progress[cached->aux_index].widget_id == widget->id ? &win->progress[cached->aux_index] : find_progress_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->progress);

			}

			*size = sizeof(struct mkgui_progress_data);
			return !(widget->style & MKGUI_PROGRESS_SHIMMER);

		}

		case MKGUI_SLIDER: {
			struct mkgui_slider_data *source = cached->aux_index < win->slider_count && win->sliders[cached->aux_index].widget_id == widget->id ? &win->sliders[cached->aux_index] : find_slider_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->sliders);

			}

			*size = sizeof(struct mkgui_slider_data);
			return 1;

		}

		case MKGUI_METER: {
			struct mkgui_meter_data *source = cached->aux_index < win->meter_count && win->meters[cached->aux_index].widget_id == widget->id ? &win->meters[cached->aux_index] : find_meter_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->meters);

			}

			*size = sizeof(struct mkgui_meter_data);
			return 1;

		}

		case MKGUI_IMAGE: {
			struct mkgui_image_data *source = cached->aux_index < win->image_count && win->images[cached->aux_index].id == widget->id ? &win->images[cached->aux_index] : find_image_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->images);

			}

			*size = sizeof(struct mkgui_image_data);
			return 1;

		}

		case MKGUI_TOGGLE: {
			struct mkgui_toggle_data *source = cached->aux_index < win->toggle_count && win->toggles[cached->aux_index].widget_id == widget->id ? &win->toggles[cached->aux_index] : find_toggle_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->toggles);

			}

			*size = sizeof(struct mkgui_toggle_data);
			return 1;

		}

		case MKGUI_IPINPUT: {
			struct mkgui_ipinput_data *source = cached->aux_index < win->ipinput_count && win->ipinputs[cached->aux_index].widget_id == widget->id ? &win->ipinputs[cached->aux_index] : find_ipinput_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->ipinputs);

			}

			*size = sizeof(struct mkgui_ipinput_data);
			return 1;

		}

		case MKGUI_SPINBOX: {
			struct mkgui_spinbox_data *source = cached->aux_index < win->spinbox_count && win->spinboxes[cached->aux_index].widget_id == widget->id ? &win->spinboxes[cached->aux_index] : find_spinbox_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->spinboxes);

			}

			*size = sizeof(struct mkgui_spinbox_data);
			return 1;

		}

		case MKGUI_SCROLLBAR: {
			struct mkgui_scrollbar_data *source = cached->aux_index < win->scrollbar_count && win->scrollbars[cached->aux_index].id == widget->id ? &win->scrollbars[cached->aux_index] : find_scrollbar_data(win, widget->id);

			*data = source;

			if(source) {
				cached->aux_index = (uint32_t)(source - win->scrollbars);

			}

			*size = sizeof(struct mkgui_scrollbar_data);
			return 1;

		}

		case MKGUI_VBOX:
		case MKGUI_HBOX:
		case MKGUI_FORM: {
			if(widget->flags & MKGUI_SCROLL) {
				*data = find_box_scroll(win, widget->id);
				*size = sizeof(struct mkgui_box_scroll);

			}

			return 1;

		}

		default: {
			return 0;

		}
	}
}

// [=]===^=[ gpu_ranges_queue ]================================================================[=]
static void gpu_ranges_queue(struct mkgui_gpu *gpu, struct mkgui_gpu_ranges *ranges) {
	for(uint32_t i = 0; i < ranges->count; ++i) {
		struct mkgui_gpu_range *range = &ranges->items[i];

		gpu_ranges_add(gpu, &gpu->pending, range->store, range->page, range->first, range->count);

	}
}

// [=]===^=[ gpu_damage_intersects ]===========================================================[=]
static uint32_t gpu_damage_intersects(struct mkgui_rect *rect, struct mkgui_rect *damage) {
	return rect->x < damage->x + damage->w && rect->y < damage->y + damage->h && rect->x + rect->w > damage->x && rect->y + rect->h > damage->y;

}

// [=]===^=[ render_widgets_retained ]==========================================================[=]
static void render_widgets_retained(struct mkgui_window *win) {
	struct mkgui_gpu *gpu = gpu_active;

	if(win->widget_count > gpu->widget_capacity) {
		uint32_t capacity = win->widget_count + win->widget_count / 2;
		struct mkgui_gpu_widget *widgets = realloc(gpu->widgets, (size_t)capacity * sizeof(*widgets));

		if(!widgets) {
			gpu->failed = 1;
			return;

		}

		memset(widgets + gpu->widget_capacity, 0, (size_t)(capacity - gpu->widget_capacity) * sizeof(*widgets));
		gpu->widgets = widgets;
		gpu->widget_capacity = capacity;

	}

	if(memcmp(&gpu->retained_theme, &win->theme, sizeof(win->theme)) || gpu->retained_font != win->font || gpu->retained_scale != win->scale || gpu->retained_width != win->win_w || gpu->retained_height != win->win_h) {
		gpu->retained_theme = win->theme;
		gpu->retained_font = win->font;
		gpu->retained_scale = win->scale;
		gpu->retained_width = win->win_w;
		gpu->retained_height = win->win_h;
		++gpu->retain_epoch;

	}

	render_base_clip_x1 = 0;
	render_base_clip_y1 = 0;
	render_base_clip_x2 = win->win_w;
	render_base_clip_y2 = win->win_h;
	render_clip_x1 = 0;
	render_clip_y1 = 0;
	render_clip_x2 = win->win_w;
	render_clip_y2 = win->win_h;

	if(gpu->background_epoch != gpu->retain_epoch) {
		gpu->background.count = 0;
		gpu->capture = &gpu->background;
		gpu->batch_page = NULL;
		draw_rect_fill(win->pixels, win->win_w, win->win_h, 0, 0, win->win_w, win->win_h, win->theme.bg);
		gpu_batch(gpu);
		gpu->capture = NULL;
		gpu->background_epoch = gpu->retain_epoch;

	}

	for(uint32_t i = 0; i < win->widget_count; ++i) {
		struct mkgui_gpu_widget *cached = &gpu->widgets[i];

		cached->reused = 0;
		cached->visible = set_parent_clip(win, i);

		if(!cached->visible) {
			continue;

		}

		if(!win->dirty_full) {
			uint32_t intersects = 0;

			for(uint32_t d = 0; d < win->dirty_count; ++d) {
				intersects |= gpu_damage_intersects(&win->rects[i], &win->dirty_rects[d]);

			}

			if(!intersects) {
				continue;

			}
		}

		struct mkgui_widget *widget = &win->widgets[i];
		uint32_t interaction = (win->hover_id == widget->id) | ((win->press_id == widget->id) << 1) | ((win->focus_id == widget->id) << 2);
		int32_t clip[4] = { render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2 };
		void *data;
		size_t size;
		uint32_t reusable = gpu_widget_data(win, i, cached, &data, &size);
		int32_t icon = widget->icon[0] ? widget_icon_idx(win, widget) : -1;
		uint64_t icon_serial = icon >= 0 ? icons[icon].raster_serial : 0;

		if(!data) {
			size = 0;

		}

		if(reusable && cached->epoch == gpu->retain_epoch && cached->interaction == interaction && cached->icon_serial == icon_serial && cached->data_size == size && !memcmp(&cached->widget, widget, sizeof(*widget)) && !memcmp(&cached->rect, &win->rects[i], sizeof(*win->rects)) && !memcmp(cached->clip, clip, sizeof(clip)) && (!size || !memcmp(cached->data, data, size))) {
			cached->reused = 1;
			++gpu->frame_reused;
			continue;

		}

		if(cached->data_size != size) {
			uint8_t *snapshot = size ? realloc(cached->data, size) : NULL;

			if(size && !snapshot) {
				gpu->failed = 1;
				return;

			}

			if(!size) {
				free(cached->data);

			}

			cached->data = snapshot;
			cached->data_size = size;

		}

		cached->body.count = 0;
		cached->text.count = 0;
		gpu->owner = cached;
		gpu->capture = &cached->body;
		gpu->batch_page = NULL;
		render_widget(win, i);
		gpu_batch(gpu);
		gpu->capture = NULL;
		gpu->owner = NULL;
		cached->widget = *widget;
		cached->rect = win->rects[i];
		memcpy(cached->clip, clip, sizeof(clip));
		cached->interaction = interaction;
		cached->icon_serial = icon_serial;
		cached->epoch = reusable ? gpu->retain_epoch : 0;

		if(size) {
			memcpy(cached->data, data, size);

		}
	}

	flush_text(win);
	uint32_t regions = win->dirty_full ? 1 : win->dirty_count;

	for(uint32_t d = 0; d < regions; ++d) {
		struct mkgui_rect *damage = win->dirty_full ? NULL : &win->dirty_rects[d];

		if(damage) {
			glEnable(GL_SCISSOR_TEST);
			glScissor(damage->x, damage->y, damage->w, damage->h);

		}

		gpu_ranges_queue(gpu, &gpu->background);

		for(uint32_t i = 0; i < win->widget_count; ++i) {
			struct mkgui_gpu_widget *cached = &gpu->widgets[i];

			if(cached->visible && (!damage || gpu_damage_intersects(&win->rects[i], damage))) {
				gpu_ranges_queue(gpu, &cached->body);

			}
		}

		for(uint32_t i = 0; i < win->widget_count; ++i) {
			struct mkgui_gpu_widget *cached = &gpu->widgets[i];

			if(cached->visible && (!damage || gpu_damage_intersects(&win->rects[i], damage))) {
				gpu_ranges_queue(gpu, &cached->text);

			}
		}

		if(damage) {
			gpu_ranges_draw(gpu, &gpu->pending);
			glDisable(GL_SCISSOR_TEST);

		}
	}

	render_clip_x1 = 0;
	render_clip_y1 = 0;
	render_clip_x2 = win->win_w;
	render_clip_y2 = win->win_h;

}
