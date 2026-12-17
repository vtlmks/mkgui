// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

struct bench_case {
	char *name;
	uint32_t type;
	uint32_t data;
	uint32_t variant;
};

static struct bench_case bench_cases[] = {
	{"window", MKGUI_WINDOW, 0, 0},
	{"button", MKGUI_BUTTON, 0, 0},
	{"label", MKGUI_LABEL, 0, 0},
	{"input", MKGUI_INPUT, 0, 0},
	{"checkbox", MKGUI_CHECKBOX, 0, 0},
	{"dropdown", MKGUI_DROPDOWN, 1, 0},
	{"slider", MKGUI_SLIDER, 0, 0},
	{"listview", MKGUI_LISTVIEW, 1, 0},
	{"menu", MKGUI_MENU, 1, 0},
	{"menuitem", MKGUI_MENUITEM, 1, 0},
	{"tabs", MKGUI_TABS, 1, 0},
	{"tab", MKGUI_TAB, 1, 0},
	{"split-tb", MKGUI_SPLIT_TB, 1, 0},
	{"split-lr", MKGUI_SPLIT_LR, 1, 0},
	{"treeview", MKGUI_TREEVIEW, 1, 0},
	{"statusbar", MKGUI_STATUSBAR, 0, 0},
	{"toolbar", MKGUI_TOOLBAR, 1, 0},
	{"spinbox", MKGUI_SPINBOX, 0, 0},
	{"radio", MKGUI_RADIO, 0, 0},
	{"progress", MKGUI_PROGRESS, 0, 0},
	{"textarea", MKGUI_TEXTAREA, 1, 0},
	{"group", MKGUI_GROUP, 1, 0},
	{"spinner", MKGUI_SPINNER, 0, 0},
	{"itemview", MKGUI_ITEMVIEW, 1, MKGUI_VIEW_ICON},
	{"panel", MKGUI_PANEL, 1, 0},
	{"scrollbar", MKGUI_SCROLLBAR, 0, 0},
	{"image", MKGUI_IMAGE, 0, 0},
	{"glview", MKGUI_GLVIEW, 0, 0},
	{"canvas", MKGUI_CANVAS, 0, 0},
	{"column", MKGUI_COLUMN, 1, 0},
	{"row", MKGUI_ROW, 1, 0},
	{"form", MKGUI_FORM, 1, 0},
	{"spacer", MKGUI_SPACER, 0, 0},
	{"pathbar", MKGUI_PATHBAR, 0, 0},
	{"ipinput", MKGUI_IPINPUT, 0, 0},
	{"toggle", MKGUI_TOGGLE, 0, 0},
	{"combobox", MKGUI_COMBOBOX, 1, 0},
	{"datepicker", MKGUI_DATEPICKER, 0, 0},
	{"gridview", MKGUI_GRIDVIEW, 1, 0},
	{"richlist", MKGUI_RICHLIST, 1, 0},
	{"meter", MKGUI_METER, 0, 0},
	{"divider", MKGUI_DIVIDER, 0, 0},
	{"logview", MKGUI_LOGVIEW, 1, 0},
	{"treelist", MKGUI_TREELIST, 1, 0},
	{"icons", MKGUI_BUTTON, 0, 1},
	{"image-alpha", MKGUI_IMAGE, 0, 1},
	{"item-thumbnail", MKGUI_ITEMVIEW, 1, MKGUI_VIEW_THUMBNAIL},
	{"item-compact", MKGUI_ITEMVIEW, 1, MKGUI_VIEW_COMPACT},
	{"item-detail", MKGUI_ITEMVIEW, 1, MKGUI_VIEW_DETAIL},
	{"tree-collapsed", MKGUI_TREEVIEW, 1, 1},
	{"treelist-collapsed", MKGUI_TREELIST, 1, 1},
};

static uint32_t bench_image[64 * 64];

// [=]===^=[ bench_cpu_ns ]=====================================================================[=]
static uint64_t bench_cpu_ns(void) {
#ifdef _WIN32
	FILETIME creation, exit_time, kernel, user;

	GetThreadTimes(GetCurrentThread(), &creation, &exit_time, &kernel, &user);
	return ((((uint64_t)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime) + (((uint64_t)user.dwHighDateTime << 32) | user.dwLowDateTime)) * 100;
#else
	struct timespec time;

	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
	return (uint64_t)time.tv_sec * 1000000000 + (uint64_t)time.tv_nsec;
#endif

}

// [=]===^=[ bench_cell ]=======================================================================[=]
static void bench_cell(uint32_t row, uint32_t col, char *buf, uint32_t size, void *userdata) {
	struct bench_state *state = userdata;

	++state->callbacks;

	if(col == 0) {
		snprintf(buf, size, "document\tItem %u", row);

	} else if(col == 2) {
		snprintf(buf, size, "%u", row % 101);

	} else {
		snprintf(buf, size, "Value %u:%u", row, col);

	}
}

// [=]===^=[ bench_label ]======================================================================[=]
static void bench_label(uint32_t item, char *buf, uint32_t size, void *userdata) {
	struct bench_state *state = userdata;

	++state->callbacks;
	snprintf(buf, size, "Item %u", item);

}

// [=]===^=[ bench_icon ]=======================================================================[=]
static void bench_icon(uint32_t item, char *buf, uint32_t size, void *userdata) {
	struct bench_state *state = userdata;

	++state->callbacks;
	snprintf(buf, size, "%s", item & 1 ? "folder" : "document");

}

// [=]===^=[ bench_thumbnail ]==================================================================[=]
static void bench_thumbnail(uint32_t item, uint32_t *pixels, int32_t w, int32_t h, void *userdata) {
	struct bench_state *state = userdata;

	++state->callbacks;
	memcpy(pixels, bench_image, (size_t)w * (size_t)h * sizeof(*pixels));

}

// [=]===^=[ bench_rich_row ]===================================================================[=]
static void bench_rich_row(uint32_t row, struct mkgui_richlist_row *out, void *userdata) {
	struct bench_state *state = userdata;

	++state->callbacks;
	snprintf(out->title, sizeof(out->title), "Record %u", row);
	snprintf(out->subtitle, sizeof(out->subtitle), "Representative subtitle for record %u", row);
	snprintf(out->right_text, sizeof(out->right_text), "%u", row);
	out->thumbnail = bench_image;
	out->thumb_w = 64;
	out->thumb_h = 64;

}

// [=]===^=[ bench_canvas ]=====================================================================[=]
static void bench_canvas(struct mkgui_window *win, uint32_t id, uint32_t *pixels, int32_t x, int32_t y, int32_t w, int32_t h, void *userdata) {
	struct bench_state *state = userdata;

	++state->callbacks;
	draw_rect_fill(pixels, win->win_w, win->win_h, x, y, w, h, 0xff203040);
	draw_hline(pixels, win->win_w, win->win_h, x, y + h / 2, w, 0xff80c0e0);

}

// [=]===^=[ bench_case_valid ]=================================================================[=]
static uint32_t bench_case_valid(struct bench_case *fixture, uint32_t mode, uint32_t items) {
	uint32_t type = fixture->type;

	if((!fixture->data && items > 256) || ((type == MKGUI_TABS || type == MKGUI_TAB || type == MKGUI_MENU || type == MKGUI_MENUITEM || type == MKGUI_TOOLBAR) && items > 32) || ((type == MKGUI_DROPDOWN || type == MKGUI_COMBOBOX) && items > MKGUI_MAX_DROPDOWN)) {
		return 0;

	}

	if(mode == BENCH_KEY) {
		return key_desc[type] != NULL;

	}

	if(mode == BENCH_EDIT) {
		return type == MKGUI_INPUT || type == MKGUI_TEXTAREA;

	}

	if(mode == BENCH_SCROLL) {
		return type == MKGUI_LISTVIEW || type == MKGUI_GRIDVIEW || type == MKGUI_RICHLIST || type == MKGUI_ITEMVIEW || type == MKGUI_TREEVIEW || type == MKGUI_TREELIST || type == MKGUI_TEXTAREA || type == MKGUI_LOGVIEW;

	}

	if(mode == BENCH_EXPAND) {
		return type == MKGUI_TREEVIEW || type == MKGUI_TREELIST || type == MKGUI_GROUP;

	}

	if(mode == BENCH_POPUP) {
		return type == MKGUI_DROPDOWN || type == MKGUI_COMBOBOX || type == MKGUI_DATEPICKER || type == MKGUI_MENU || type == MKGUI_MENUITEM;

	}

	return 1;

}

// [=]===^=[ bench_add_widget ]=================================================================[=]
static uint32_t bench_add_widget(struct mkgui_widget *widgets, uint32_t *count, uint32_t type, uint32_t parent) {
	uint32_t idx = (*count)++;
	struct mkgui_widget *widget = &widgets[idx];

	widget->type = type;
	widget->id = idx + 1;
	widget->parent_id = parent;
	snprintf(widget->label, sizeof(widget->label), "Widget %u", idx);
	return idx;

}

// [=]===^=[ bench_case_widgets ]===============================================================[=]
static struct mkgui_widget *bench_case_widgets(struct bench_case *fixture, uint32_t items, uint32_t width, uint32_t height, uint32_t *count, uint32_t *target) {
	uint32_t type = fixture->type;
	size_t capacity = 8 + (size_t)items * 3;

	if(fixture->data && (type == MKGUI_LISTVIEW || type == MKGUI_GRIDVIEW || type == MKGUI_RICHLIST || type == MKGUI_TREEVIEW || type == MKGUI_TREELIST || type == MKGUI_LOGVIEW || type == MKGUI_TEXTAREA || type == MKGUI_ITEMVIEW || type == MKGUI_DROPDOWN || type == MKGUI_COMBOBOX)) {
		capacity = 8;

	}

	if(capacity > MKGUI_VM_MAX_WIDGETS) {
		return NULL;

	}

	struct mkgui_widget *widgets = calloc(capacity, sizeof(*widgets));

	if(!widgets) {
		return NULL;

	}

	*count = 0;
	bench_add_widget(widgets, count, MKGUI_WINDOW, 0);
	widgets[0].w = (int32_t)width;
	widgets[0].h = (int32_t)height;
	*target = 0;

	if(type == MKGUI_WINDOW) {
		return widgets;

	}

	if(fixture->data) {
		uint32_t actual = type == MKGUI_TAB ? MKGUI_TABS : type == MKGUI_MENUITEM ? MKGUI_MENU : type;
		uint32_t container = bench_add_widget(widgets, count, actual, 1);

		*target = container;

		if(type == MKGUI_DROPDOWN || type == MKGUI_COMBOBOX || type == MKGUI_TOOLBAR || type == MKGUI_MENU || type == MKGUI_MENUITEM) {
			widgets[container].h = 28;
			widgets[container].flags = MKGUI_FIXED;

		}

		if(type == MKGUI_MENU || type == MKGUI_MENUITEM) {
			uint32_t menu = bench_add_widget(widgets, count, MKGUI_MENUITEM, container + 1);

			for(uint32_t i = 0; i < items; ++i) {
				bench_add_widget(widgets, count, MKGUI_MENUITEM, menu + 1);

			}
		} else if(type == MKGUI_TABS || type == MKGUI_TAB) {
			for(uint32_t i = 0; i < items; ++i) {
				uint32_t tab = bench_add_widget(widgets, count, MKGUI_TAB, container + 1);

				widgets[tab].style = MKGUI_TAB_CLOSABLE;
				bench_add_widget(widgets, count, MKGUI_LABEL, tab + 1);

			}
		} else if(type == MKGUI_SPLIT_LR || type == MKGUI_SPLIT_TB) {
			uint32_t first = bench_add_widget(widgets, count, MKGUI_BUTTON, container + 1);
			uint32_t second = bench_add_widget(widgets, count, MKGUI_BUTTON, container + 1);
			widgets[first].flags = type == MKGUI_SPLIT_LR ? MKGUI_REGION_LEFT : MKGUI_REGION_TOP;
			widgets[second].flags = type == MKGUI_SPLIT_LR ? MKGUI_REGION_RIGHT : MKGUI_REGION_BOTTOM;

		} else if(type == MKGUI_COLUMN || type == MKGUI_ROW || type == MKGUI_FORM || type == MKGUI_GROUP || type == MKGUI_PANEL || type == MKGUI_TOOLBAR) {
			uint32_t parent = container + 1;

			if(type == MKGUI_GROUP || type == MKGUI_PANEL) {
				parent = bench_add_widget(widgets, count, MKGUI_COLUMN, parent) + 1;

			}

			for(uint32_t i = 0; i < items; ++i) {
				bench_add_widget(widgets, count, type == MKGUI_FORM && !(i & 1) ? MKGUI_LABEL : MKGUI_BUTTON, parent);

			}
		}
	} else {
		uint32_t box = bench_add_widget(widgets, count, MKGUI_COLUMN, 1);
		uint32_t row = 0;

		for(uint32_t i = 0; i < items; ++i) {
			if(i % 4 == 0) {
				row = bench_add_widget(widgets, count, MKGUI_ROW, box + 1);

				if(type != MKGUI_IMAGE && type != MKGUI_CANVAS && type != MKGUI_GLVIEW) {
					widgets[row].h = type == MKGUI_SPINNER ? 48 : 28;
					widgets[row].flags = MKGUI_FIXED;

				}
			}

			uint32_t idx = bench_add_widget(widgets, count, type, row + 1);

			if(i == 0) {
				*target = idx;

			}

			if(type == MKGUI_IMAGE) {
				widgets[idx].style = MKGUI_IMAGE_STRETCH;

			} else if(type == MKGUI_GLVIEW) {
				widgets[idx].style = MKGUI_GLVIEW_BORDER;

			}
		}
	}

	return widgets;

}

// [=]===^=[ bench_case_setup ]=================================================================[=]
static uint32_t bench_case_setup(struct bench_state *state, struct bench_case *fixture) {
	struct mkgui_window *win = state->win;
	uint32_t type = fixture->type;
	uint32_t id = win->widgets[state->target_idx].id;
	struct mkgui_column columns[] = {{"Name", 240, MKGUI_CELL_ICON_TEXT}, {"Value", 180, MKGUI_CELL_TEXT}, {"Progress", 160, MKGUI_CELL_PROGRESS}, {"Description", 240, MKGUI_CELL_TEXT}};
	struct mkgui_grid_column grid[] = {{"Name", 240, 0}, {"Value", 180, 0}, {"Check", 160, 1}, {"Description", 240, 0}};
	const char *choices[] = {"Alpha", "Beta", "Gamma", "Delta", "Epsilon", "Zeta", "Eta", "Theta"};

	for(uint32_t i = 0; i < 64 * 64; ++i) {
		bench_image[i] = (type == MKGUI_IMAGE && fixture->variant ? (i & 255) << 24 : 0xff000000u) | ((i % 64) * 4 << 16) | ((i / 64) * 4 << 8) | 0x80;

	}

	switch(type) {
		case MKGUI_LISTVIEW: {
			mkgui_listview_setup(win, id, state->items, 4, columns, bench_cell, state);
			mkgui_listview_set_selected(win, id, 1);

		} break;

		case MKGUI_GRIDVIEW: {
			mkgui_gridview_setup(win, id, state->items, 4, grid, bench_cell, state);
			mkgui_gridview_set_selected(win, id, 1);

		} break;

		case MKGUI_RICHLIST: {
			mkgui_richlist_setup(win, id, state->items, 64, bench_rich_row, state);
			mkgui_richlist_set_selected(win, id, 1);

		} break;

		case MKGUI_ITEMVIEW: {
			mkgui_itemview_setup(win, id, state->items, fixture->variant, bench_label, bench_icon, state);
			mkgui_itemview_set_selected(win, id, 1);

			if(fixture->variant == MKGUI_VIEW_THUMBNAIL) {
				mkgui_itemview_set_thumbnail(win, id, bench_thumbnail, 64);

			}
		} break;

		case MKGUI_TREEVIEW: {
			mkgui_treeview_setup(win, id);

			for(uint32_t i = 0; i < state->items; ++i) {
				char label[64];

				snprintf(label, sizeof(label), "Node %u", i + 1);
				mkgui_treeview_add(win, id, i + 1, i % 16 ? i / 16 * 16 + 1 : 0, label);

			}

			if(!fixture->variant) {
				mkgui_treeview_expand_all(win, id);

			}

			mkgui_treeview_select(win, id, 2);

		} break;

		case MKGUI_TREELIST: {
			mkgui_treelist_setup(win, id, 4, columns);

			for(uint32_t i = 0; i < state->items; ++i) {
				char label[64];
				const char *cells[] = {label, "Value", "65", "Description"};

				snprintf(label, sizeof(label), "Node %u", i + 1);
				mkgui_treelist_add(win, id, i % 16 ? i / 16 * 16 + 1 : 0, cells, NULL);

			}

			if(!fixture->variant) {
				mkgui_treelist_expand_all(win, id);

			}

			mkgui_treelist_set_selected(win, id, 2);

		} break;

		case MKGUI_TEXTAREA:
		case MKGUI_LOGVIEW: {
			size_t line_size = 64;
			char *text = malloc((size_t)state->items * line_size + 1);

			if(!text) {
				return 0;

			}

			size_t offset = 0;

			for(uint32_t i = 0; i < state->items; ++i) {
				offset += (size_t)snprintf(text + offset, line_size, "Line %06u: representative text for editing and scrolling.\n", i);

			}

			if(type == MKGUI_TEXTAREA) {
				mkgui_textarea_set(win, id, text);

			} else {
				mkgui_logview_setup(win, id, state->items + 64, (uint32_t)offset + 4096);
				mkgui_logview_append(win, id, text);

			}

			free(text);

		} break;

		case MKGUI_DROPDOWN:
		case MKGUI_COMBOBOX: {
			if(type == MKGUI_DROPDOWN) {
				mkgui_dropdown_setup(win, id, choices, state->items < 8 ? state->items : 8);

			} else {
				mkgui_combobox_setup(win, id, choices, state->items < 8 ? state->items : 8);

			}

			for(uint32_t i = 8; i < state->items; ++i) {
				char label[64];

				snprintf(label, sizeof(label), "Choice %u", i);

				if(type == MKGUI_DROPDOWN) {
					mkgui_dropdown_add(win, id, label);

				} else {
					mkgui_combobox_add(win, id, label);

				}
			}
		} break;
	}

	for(uint32_t i = 0; i < win->widget_count; ++i) {
		struct mkgui_widget *widget = &win->widgets[i];

		if(widget->type != type) {
			continue;

		}

		uint32_t widget_id = widget->id;

		switch(type) {
			case MKGUI_INPUT: {
				mkgui_input_set(win, widget_id, "Editable representative text");
				mkgui_input_set_selection(win, widget_id, 2, 12);

			} break;

			case MKGUI_IMAGE: {
				mkgui_image_set(win, widget_id, bench_image, 64, 64);

			} break;

			case MKGUI_BUTTON: {
				if(fixture->variant) {
					mkgui_set_icon(win, widget_id, "document");

				}
			} break;

			case MKGUI_CHECKBOX: {
				mkgui_checkbox_set(win, widget_id, i & 1);

			} break;

			case MKGUI_RADIO: {
				mkgui_radio_set(win, widget_id, i & 1);

			} break;

			case MKGUI_TOGGLE: {
				mkgui_toggle_set(win, widget_id, i & 1);

			} break;

			case MKGUI_SLIDER: {
				mkgui_slider_setup(win, widget_id, 0, 100, 65);

			} break;

			case MKGUI_SPINBOX: {
				mkgui_spinbox_setup(win, widget_id, 0, 100, 65, 1);

			} break;

			case MKGUI_PROGRESS: {
				mkgui_progress_setup(win, widget_id, 100);
				mkgui_progress_set(win, widget_id, 65);

			} break;

			case MKGUI_METER: {
				mkgui_meter_setup(win, widget_id, 100);
				mkgui_meter_set(win, widget_id, 65);

			} break;

			case MKGUI_SCROLLBAR: {
				mkgui_scrollbar_setup(win, widget_id, 1000, 100);
				mkgui_scrollbar_set(win, widget_id, 300);

			} break;

			case MKGUI_PATHBAR: {
				mkgui_pathbar_set(win, widget_id, "/home/user/projects/mkgui/source");

			} break;

			case MKGUI_IPINPUT: {
				mkgui_ipinput_set(win, widget_id, "192.168.1.100");

			} break;

			case MKGUI_DATEPICKER: {
				mkgui_datepicker_set(win, widget_id, 2026, 10, 21);

			} break;

			case MKGUI_STATUSBAR: {
				int32_t widths[] = {200, 160, 120};

				mkgui_statusbar_setup(win, widget_id, 3, widths);
				mkgui_statusbar_set(win, widget_id, 0, "Ready");
				mkgui_statusbar_set(win, widget_id, 1, "Line 42");

			} break;

			case MKGUI_CANVAS: {
				mkgui_canvas_set_callback(win, widget_id, bench_canvas, state);

			} break;
		}
	}

	if(state->mode == BENCH_KEY && type == MKGUI_PATHBAR) {
		pathbar_enter_edit(find_pathbar_data(win, id));

	} else if(state->mode == BENCH_KEY && type == MKGUI_DATEPICKER) {
		struct mkgui_datepicker_data *date = find_datepicker_data(win, id);

		date->editing = 1;
		datepicker_format(date, date->edit_buf, sizeof(date->edit_buf));
		date->edit_cursor = (uint32_t)strlen(date->edit_buf);

	}

	win->focus_id = id;
	win->hover_id = id;
	return 1;

}

// [=]===^=[ bench_interact ]===================================================================[=]
static void bench_interact(struct bench_state *state) {
	struct mkgui_window *win = state->win;
	uint32_t idx = state->target_idx;
	uint32_t id = win->widgets[idx].id;
	uint32_t type = win->widgets[idx].type;
	uint32_t step = state->step++;
	struct mkgui_event event = {0};

	win->dirty = 0;
	win->dirty_full = 0;
	win->dirty_count = 0;

	switch(state->mode) {
		case BENCH_HIT: {
			int32_t x = (int32_t)((uint64_t)step * 7919 % (uint32_t)win->win_w);
			int32_t y = (int32_t)((uint64_t)step * 1543 % (uint32_t)win->win_h);

			state->handled += hit_test(win, x, y) >= 0;
			return;

		} break;

		case BENCH_KEY: {
			uint32_t key = step & 1 ? MKGUI_KEY_UP : MKGUI_KEY_DOWN;

			if(type == MKGUI_BUTTON || type == MKGUI_CHECKBOX || type == MKGUI_RADIO || type == MKGUI_TOGGLE) {
				key = MKGUI_KEY_SPACE;

			} else if(type == MKGUI_INPUT || type == MKGUI_TEXTAREA || type == MKGUI_PATHBAR || type == MKGUI_IPINPUT || type == MKGUI_TABS || type == MKGUI_SLIDER || type == MKGUI_DATEPICKER) {
				key = step & 1 ? MKGUI_KEY_LEFT : MKGUI_KEY_RIGHT;

			}

			state->handled += key_desc[type](win, &event, key, 0, "", 0);

		} break;

		case BENCH_EDIT: {
			uint32_t key = step & 1 ? MKGUI_KEY_BACKSPACE : 'x';

			state->handled += key_desc[type](win, &event, key, 0, step & 1 ? "" : "x", step & 1 ? 0 : 1);

		} break;

		case BENCH_SCROLL: {
			uint32_t row = step % 3 == 0 ? 0 : step % 3 == 1 ? state->items / 2 : state->items - 1;

			switch(type) {
				case MKGUI_LISTVIEW: {
					mkgui_listview_scroll_to(win, id, (int32_t)row);

				} break;

				case MKGUI_GRIDVIEW: {
					mkgui_gridview_scroll_to(win, id, (int32_t)row);

				} break;

				case MKGUI_RICHLIST: {
					mkgui_richlist_scroll_to(win, id, (int32_t)row);

				} break;

				case MKGUI_ITEMVIEW: {
					mkgui_itemview_scroll_to(win, id, (int32_t)row);

				} break;

				case MKGUI_TREEVIEW: {
					mkgui_treeview_scroll_to(win, id, row + 1);

				} break;

				case MKGUI_TREELIST: {
					mkgui_treelist_scroll_to(win, id, row + 1);

				} break;

				case MKGUI_TEXTAREA: {
					mkgui_textarea_set_cursor(win, id, row, 0);

				} break;

				case MKGUI_LOGVIEW: {
					struct mkgui_logview_data *log = find_logview_data(win, id);

					log->stuck_to_end = 0;
					log->scroll_y = (int32_t)row * win->row_height;
					dirty_widget(win, idx);

				} break;
			}
		} break;

		case BENCH_EXPAND: {
			if(type == MKGUI_TREEVIEW) {
				if(step & 1) {
					mkgui_treeview_expand(win, id, 1);

				} else {
					mkgui_treeview_collapse(win, id, 1);

				}
			} else if(type == MKGUI_TREELIST) {
				if(step & 1) {
					mkgui_treelist_expand(win, id, 1);

				} else {
					mkgui_treelist_collapse(win, id, 1);

				}
			} else {
				mkgui_group_set_collapsed(win, id, !(step & 1));

			}
		} break;

		case BENCH_RESIZE: {
			win->win_w = state->width - (step & 1 ? 16 : 0);
			win->win_h = state->height - (step & 1 ? 16 : 0);
			dirty_all(win);

		} break;

		case BENCH_POPUP: {
			if(type == MKGUI_DROPDOWN) {
				dropdown_open_popup(win, id);

			} else if(type == MKGUI_COMBOBOX) {
				combobox_open_popup(win, id, 0);

			} else if(type == MKGUI_DATEPICKER) {
				datepicker_open_popup(win, id);

			} else {
				menu_open_popup(win, id + 1);

			}

			state->handled += win->popup_count > 0;
			popup_destroy_all(win);
			return;

		} break;
	}

	if(win->dirty_full) {
		state->damage_pixels += (uint64_t)(uint32_t)win->win_w * (uint32_t)win->win_h;

	} else {
		for(uint32_t i = 0; i < win->dirty_count; ++i) {
			state->damage_pixels += (uint64_t)(uint32_t)win->dirty_rects[i].w * (uint32_t)win->dirty_rects[i].h;

		}
	}

	if(win->dirty_full || win->dirty_count) {
		layout_widgets(win);
		render_widgets(win);
		flush_text(win);

	}
}
