// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#ifdef _WIN32
#define COBJMACROS
#include <initguid.h>
#include <dwrite_2.h>
#include <usp10.h>
#else
#include <hb.h>
#include <hb-ft.h>
#include <hb-ot.h>
#include <unicode/ubidi.h>
#include <unicode/ubrk.h>
#include <unicode/uscript.h>
#include <unicode/uchar.h>
#endif

// [=]===^=[ utf8_decode ]========================================[=]
static uint32_t utf8_decode(char *p, uint32_t *out_cp) {
	uint8_t b = (uint8_t)p[0];

	if(b < 0x80) {
		*out_cp = b;
		return 1;

	}

	if(b >= 0xc2 && b <= 0xdf && (p[1] & 0xc0) == 0x80) {
		*out_cp = ((uint32_t)(b & 0x1f) << 6) | (uint32_t)(p[1] & 0x3f);
		return 2;

	}

	if(b >= 0xe0 && b <= 0xef && (p[1] & 0xc0) == 0x80 && (p[2] & 0xc0) == 0x80 && (b != 0xe0 || (uint8_t)p[1] >= 0xa0) && (b != 0xed || (uint8_t)p[1] < 0xa0)) {
		*out_cp = ((uint32_t)(b & 0x0f) << 12) | ((uint32_t)(p[1] & 0x3f) << 6) | (uint32_t)(p[2] & 0x3f);
		return 3;

	}

	if(b >= 0xf0 && b <= 0xf4 && (p[1] & 0xc0) == 0x80 && (p[2] & 0xc0) == 0x80 && (p[3] & 0xc0) == 0x80 && (b != 0xf0 || (uint8_t)p[1] >= 0x90) && (b != 0xf4 || (uint8_t)p[1] < 0x90)) {
		*out_cp = ((uint32_t)(b & 0x07) << 18) | ((uint32_t)(p[1] & 0x3f) << 12) | ((uint32_t)(p[2] & 0x3f) << 6) | (uint32_t)(p[3] & 0x3f);
		return 4;

	}

	*out_cp = 0xfffd;
	return 1;

}

enum mkgui_caret_affinity {
	MKGUI_CARET_STRONG = 0,
	MKGUI_CARET_AFTER = 1,
	MKGUI_CARET_BEFORE = 2,
	MKGUI_CARET_ROW_RIGHT = 3
};

struct mkgui_text_stop {
	uint32_t offset;
	int32_t before;
	int32_t after;
	uint32_t flags;
	uint8_t before_level;
	uint8_t after_level;
};

struct mkgui_font_face {
#ifdef _WIN32
	struct mkgui_font_face *next;
	IDWriteFontFace *native;
#else
	struct mkwin_font *native;
	hb_font_t *shaper;
#endif
};

struct mkgui_text_glyph {
	struct mkgui_font_face *face;
	uint32_t index;
	int32_t x;
	int32_t y;
	uint32_t start;
	uint32_t end;
};

struct mkgui_text_style {
	uint32_t start;
	uint32_t flags;
};

struct mkgui_text_layout {
	uint32_t references;
	uint32_t length;
	uint32_t stop_count;
	uint32_t glyph_count;
	uint32_t glyph_capacity;
	uint32_t rtl;
	uint32_t style_count;
	struct mkgui_text_style *styles;
	struct mkgui_font_instance *fonts[4];
	int32_t width;
	char *text;
	struct mkgui_text_stop *stops;
	struct mkgui_text_glyph *glyphs;
};

struct mkgui_font_image {
	struct mkgui_font_image *next;
	struct mkgui_font_face *face;
	uint32_t index;
	struct mkgui_glyph glyph;
};

struct mkgui_font_resource {
	struct mkgui_ctx *ctx;
	struct mkgui_font_resource *next;
	struct mkgui_font_instance *instances;
	uint32_t id;
	uint32_t flags;
	float size;
	char *family;
};

struct mkgui_font_instance {
	struct mkgui_font_instance *next;
	struct mkgui_font_resource *resource;
	struct mkgui_font_metrics metrics;
	int32_t pixel_size;
	struct mkgui_glyph glyphs[MKGUI_GLYPH_COUNT];
	struct vm_arena atlas;
	size_t atlas_size;
	struct mkgui_font_image *images[1024];
	struct mkgui_text_layout *layouts[1024];
	uint8_t layout_next[256];
#ifdef _WIN32
	IDWriteFactory *factory;
	IDWriteFactory2 *factory2;
	IDWriteTextFormat *format;
	struct mkgui_font_face *primary;
	struct mkgui_font_face *faces;
#else
	FcFontSet *font_set;
	struct mkgui_font_face **faces;
	struct mkgui_font_face *ascii_faces[95];
	UBreakIterator *characters;
	UBreakIterator *lines;
	UBiDi *bidi;
	hb_buffer_t *buffer;
#endif
};

struct mkgui_font_scope {
	struct mkgui_window *win;
	struct mkgui_font_instance *font;
	struct mkgui_font_instance *text_font;
	struct mkgui_glyph *glyphs;
	int32_t ascent;
	int32_t height;
	int32_t width;
	int32_t row_height;
};

static struct mkgui_font_instance *text_font;

// [=]===^=[ text_to_utf16 ]====================================================================[=]
static uint16_t *text_to_utf16(char *text, uint32_t length, uint32_t **offsets, uint32_t *count) {
	if(length > INT32_MAX / 2) {
		return NULL;

	}

	uint16_t *units = malloc(((size_t)length + 1) * sizeof(*units));

	if(units) {
		uint32_t *map = malloc(((size_t)length + 1) * sizeof(*map));

		if(map) {
			uint32_t used = 0;
			uint32_t position = 0;

			while(position < length) {
				uint32_t cp;
				uint32_t bytes = utf8_decode(text + position, &cp);

				if(bytes > length - position) {
					cp = 0xfffd;
					bytes = 1;

				}

				map[used] = position;

				if(cp > 0xffff) {
					cp -= 0x10000;
					units[used++] = (uint16_t)(0xd800 + (cp >> 10));
					map[used] = position;
					units[used++] = (uint16_t)(0xdc00 + (cp & 0x3ff));

				} else {
					units[used++] = (uint16_t)cp;

				}

				position += bytes;

			}

			map[used] = length;
			units[used] = 0;
			*offsets = map;
			*count = used;
			return units;

		}

		free(units);

	}

	return NULL;

}

// [=]===^=[ text_pixel ]=======================================================================[=]
static int32_t text_pixel(int32_t value) {
	return value >= 0 ? (value + 32) / 64 : -(int32_t)((-(int64_t)value + 32) / 64);

}

// [=]===^=[ text_layout_release ]==============================================================[=]
static void text_layout_release(struct mkgui_text_layout *layout) {
	if(layout && --layout->references == 0) {
		free(layout->styles);
		free(layout->glyphs);
		free(layout->stops);
		free(layout->text);
		free(layout);

	}
}

// [=]===^=[ text_layout_glyph ]================================================================[=]
static uint32_t text_layout_glyph(struct mkgui_text_layout *layout, struct mkgui_font_face *face, uint32_t index, int32_t x, int32_t y, uint32_t start, uint32_t end) {
	if(layout->glyph_count == layout->glyph_capacity) {
		uint32_t capacity = layout->glyph_capacity ? layout->glyph_capacity * 2 : 32;
		struct mkgui_text_glyph *glyphs = realloc(layout->glyphs, (size_t)capacity * sizeof(*glyphs));

		if(!glyphs) {
			return 0;

		}

		layout->glyphs = glyphs;
		layout->glyph_capacity = capacity;

	}

	struct mkgui_text_glyph *glyph = &layout->glyphs[layout->glyph_count++];
	glyph->face = face;
	glyph->index = index;
	glyph->x = x;
	glyph->y = y;
	glyph->start = start;
	glyph->end = end;
	return 1;

}

// [=]===^=[ text_stop_index ]==================================================================[=]
static uint32_t text_stop_index(struct mkgui_text_layout *layout, uint32_t offset) {
	uint32_t low = 0;
	uint32_t high = layout->stop_count;

	while(low < high) {
		uint32_t middle = low + (high - low) / 2;

		if(layout->stops[middle].offset < offset) {
			low = middle + 1;

		} else {
			high = middle;

		}
	}

	return low;

}

// [=]===^=[ text_layout_cluster ]==============================================================[=]
static void text_layout_cluster(struct mkgui_text_layout *layout, uint32_t start, uint32_t end, int32_t left, int32_t right, uint8_t level) {
	uint32_t first = text_stop_index(layout, start);

	uint32_t last = first;

	while(last < layout->stop_count && layout->stops[last].offset < end) {
		++last;

	}

	if(last >= layout->stop_count) {
		last = layout->stop_count - 1;

	}

	for(uint32_t i = first; i <= last; ++i) {
		struct mkgui_text_stop *stop = &layout->stops[i];
		int32_t x = left + (int32_t)((int64_t)(right - left) * (i - first) / (last > first ? last - first : 1));

		if(level & 1) {
			x = right - (x - left);

		}

		if(stop->offset < end) {
			stop->after = x;
			stop->after_level = level;
			stop->flags |= 1;

		}

		if(stop->offset > start) {
			stop->before = x;
			stop->before_level = level;
			stop->flags |= 2;

		}
	}
}

#ifdef _WIN32
#include "mkgui_text_win32.c"
#else
#include "mkgui_text_linux.c"
#endif

// [=]===^=[ font_find ]========================================================================[=]
static struct mkgui_font_resource *font_find(struct mkgui_ctx *ctx, uint32_t id) {
	id = id ? id : ctx->default_font_id;

	for(struct mkgui_font_resource *font = ctx->fonts; font; font = font->next) {
		if(font->id == id) {
			return font;

		}
	}

	return NULL;

}

// [=]===^=[ font_image ]=======================================================================[=]
static struct mkgui_font_image *font_image(struct mkgui_font_instance *font, struct mkgui_font_face *face, uint32_t index) {
	uint32_t slot = (uint32_t)(((uintptr_t)face >> 4) ^ (index * 2654435761u)) % 1024;

	for(struct mkgui_font_image *image = font->images[slot]; image; image = image->next) {
		if(image->face == face && image->index == index) {
			return image;

		}
	}

	struct mkgui_font_image *image = calloc(1, sizeof(*image));

	if(image) {
		if(text_native_image(font, face, index, &image->glyph)) {
			image->glyph.raster_serial = ++raster_serial;
			image->face = face;
			image->index = index;
			image->next = font->images[slot];
			font->images[slot] = image;
			return image;

		}

		free(image);

	}

	return NULL;

}

// [=]===^=[ font_resource_load ]===============================================================[=]
static uint32_t font_resource_load(struct mkgui_ctx *ctx, char *family, float size, uint32_t flags) {
	family = family ? family : "";

	if(!isfinite(size) || size < 1.0f || size > 4096.0f || (flags & ~(MKGUI_FONT_BOLD | MKGUI_FONT_ITALIC))) {
		return 0;

	}

	for(struct mkgui_font_resource *font = ctx->fonts; font; font = font->next) {
		if(font->size == size && font->flags == flags && strcmp(font->family, family) == 0) {
			return font->id;

		}
	}

	if(ctx->next_font_id == UINT32_MAX) {
		return 0;

	}

	struct mkgui_font_resource *font = calloc(1, sizeof(*font));

	if(font) {
		font->family = malloc(strlen(family) + 1);

		if(font->family) {
			memcpy(font->family, family, strlen(family) + 1);
			font->ctx = ctx;
			font->size = size;
			font->flags = flags;
			font->id = ++ctx->next_font_id;
			font->next = ctx->fonts;
			ctx->fonts = font;
			return font->id;

		}

		free(font);

	}

	return 0;

}

// [=]===^=[ font_instance ]====================================================================[=]
static struct mkgui_font_instance *font_instance(struct mkgui_font_resource *resource, float scale) {
	int32_t pixels = (int32_t)(resource->size * scale + 0.5f);
	pixels = pixels > 0 ? pixels : 1;

	for(struct mkgui_font_instance *font = resource->instances; font; font = font->next) {
		if(font->pixel_size == pixels) {
			return font;

		}
	}

	struct mkgui_font_instance *font = calloc(1, sizeof(*font));

	if(font) {
		font->resource = resource;
		font->pixel_size = pixels;

		if(text_native_open(font)) {
			for(uint32_t cp = MKGUI_GLYPH_FIRST; cp <= MKGUI_GLYPH_LAST; ++cp) {
				struct mkgui_font_face *face;
				uint32_t index = text_native_character(font, cp, &face);
				struct mkgui_font_image *image = font_image(font, face, index);

				if(image) {
					font->glyphs[cp - MKGUI_GLYPH_FIRST] = image->glyph;

				}
			}

			font->next = resource->instances;
			resource->instances = font;
			return font;

		}

		free(font);

	}

	return NULL;

}

// [=]===^=[ text_layout_styled ]==============================================================[=]
static struct mkgui_text_layout *text_layout_styled(struct mkgui_font_instance *font, char *text, uint32_t length, struct mkgui_text_style *styles, uint32_t style_count) {
	uint32_t hash = 2166136261u;

	for(uint32_t i = 0; i < length; ++i) {
		hash = (hash ^ (uint8_t)text[i]) * 16777619u;

	}

	for(uint32_t i = 0; i < style_count; ++i) {
		hash = (hash ^ styles[i].start) * 16777619u;
		hash = (hash ^ styles[i].flags) * 16777619u;

	}

	uint32_t bucket = hash % 256;
	uint32_t slot = bucket * 4 + font->layout_next[bucket];
	struct mkgui_text_layout *layout;

	for(uint32_t i = 0; i < 4; ++i) {
		layout = font->layouts[bucket * 4 + i];

		if(layout && layout->style_count == style_count && (!style_count || memcmp(layout->styles, styles, (size_t)style_count * sizeof(*styles)) == 0) && layout->length == length && memcmp(layout->text, text, length) == 0) {
			++layout->references;
			return layout;

		}

		if(!layout) {
			slot = bucket * 4 + i;

		}
	}

	layout = calloc(1, sizeof(*layout));

	if(layout) {
		layout->references = 1;
		layout->length = length;
		layout->fonts[0] = font;
		layout->style_count = style_count;
		layout->styles = style_count ? malloc((size_t)style_count * sizeof(*styles)) : NULL;

		if(style_count && !layout->styles) {
			text_layout_release(layout);
			return NULL;

		}

		for(uint32_t i = 0; i < style_count; ++i) {
			layout->styles[i] = styles[i];
			uint32_t flags = styles[i].flags & (MKGUI_FONT_BOLD | MKGUI_FONT_ITALIC);

			if(!layout->fonts[flags]) {
				uint32_t id = font_resource_load(font->resource->ctx, font->resource->family, font->resource->size, font->resource->flags | flags);
				layout->fonts[flags] = id ? font_instance(font_find(font->resource->ctx, id), (float)font->pixel_size / font->resource->size) : NULL;

				if(!layout->fonts[flags]) {
					text_layout_release(layout);
					return NULL;

				}
			}
		}

		layout->text = malloc((size_t)length + 1);

		if(layout->text) {
			memcpy(layout->text, text, length);
			layout->text[length] = '\0';
			uint32_t count = 0;
			uint32_t *offsets = NULL;
			uint16_t *units = text_to_utf16(layout->text, length, &offsets, &count);

			if(units) {
				if(text_native_layout(font, layout, units, offsets, count)) {
					free(units);
					free(offsets);
					text_layout_release(font->layouts[slot]);
					font->layouts[slot] = layout;
					font->layout_next[bucket] = (uint8_t)((slot + 1) & 3);
					++layout->references;
					return layout;

				}

				free(units);
				free(offsets);

			}
		}

		text_layout_release(layout);

	}

	return NULL;

}

// [=]===^=[ text_layout_acquire ]==============================================================[=]
static struct mkgui_text_layout *text_layout_acquire(struct mkgui_font_instance *font, char *text, uint32_t length) {
	return text_layout_styled(font, text, length, NULL, 0);

}

// [=]===^=[ font_bind ]========================================================================[=]
static void font_bind(struct mkgui_window *win, struct mkgui_font_instance *font) {
	win->font = font;
	win->glyphs = font->glyphs;
	win->font_ascent = font->metrics.ascent;
	win->font_height = font->metrics.height;
	win->char_width = font->metrics.cell_width;
	win->row_height = win->font_height + sc(win, 2);

	if(win->row_height < sc(win, MKGUI_ROW_HEIGHT)) {
		win->row_height = sc(win, MKGUI_ROW_HEIGHT);

	}
	text_font = font;

}

// [=]===^=[ font_scope_leave ]=================================================================[=]
static void font_scope_leave(struct mkgui_font_scope *scope) {
	struct mkgui_window *win = scope->win;

	if(!win) {
		return;

	}

	win->font = scope->font;
	win->glyphs = scope->glyphs;
	win->font_ascent = scope->ascent;
	win->font_height = scope->height;
	win->char_width = scope->width;
	win->row_height = scope->row_height;
	text_font = scope->text_font;

}

// [=]===^=[ font_scope_enter ]=================================================================[=]
static struct mkgui_font_scope font_scope_enter(struct mkgui_window *win, struct mkgui_widget *widget) {
	struct mkgui_font_scope scope = {win, win->font, text_font, win->glyphs, win->font_ascent, win->font_height, win->char_width, win->row_height};
	uint32_t id = widget ? widget->font_id : 0;

	if(!win->ctx) {
		return scope;

	}

	uint32_t requested = id ? id : win->ctx->default_font_id;

	if(win->font && win->font->resource->id == requested && win->font->pixel_size == (int32_t)(win->font->resource->size * win->scale + 0.5f) && text_font == win->font) {
		return scope;

	}

	struct mkgui_font_resource *resource = font_find(win->ctx, id);

	if(!resource) {
		resource = font_find(win->ctx, 0);

	}

	if(resource) {
		struct mkgui_font_instance *font = font_instance(resource, win->scale);

		if(font) {
			font_bind(win, font);

		}
	}

	return scope;

}

// [=]===^=[ text_stop_x ]======================================================================[=]
static int32_t text_stop_x(struct mkgui_text_layout *layout, uint32_t index) {
	struct mkgui_text_stop *stop = &layout->stops[index];

	if((stop->flags & 1) && (!(stop->flags & 2) || (stop->after_level & 1) == layout->rtl)) {
		return stop->after;

	}

	return stop->before;

}

// [=]===^=[ text_cursor ]======================================================================[=]
static int32_t text_cursor(struct mkgui_text_layout *layout, uint32_t offset) {
	uint32_t low = 0;
	uint32_t high = layout->stop_count;

	while(low + 1 < high) {
		uint32_t middle = low + (high - low) / 2;

		if(layout->stops[middle].offset <= offset) {
			low = middle;

		} else {
			high = middle;

		}
	}

	return text_pixel(text_stop_x(layout, low));

}

// [=]===^=[ text_caret_x ]====================================================================[=]
static int32_t text_caret_x(struct mkgui_text_layout *layout, uint32_t offset, uint8_t affinity) {
	if(affinity == MKGUI_CARET_AFTER || affinity == MKGUI_CARET_BEFORE) {
		uint32_t index = text_stop_index(layout, offset);
		struct mkgui_text_stop *stop = &layout->stops[index];

		if(stop->flags & affinity) {
			return text_pixel(affinity == MKGUI_CARET_AFTER ? stop->after : stop->before);

		}
	}

	return text_cursor(layout, offset);

}

// [=]===^=[ text_selection_add ]==============================================================[=]
static uint32_t text_selection_add(struct mkgui_text_spans *spans, uint32_t start, uint32_t end) {
	if(spans->count && spans->items[spans->count - 1].end == start) {
		spans->items[spans->count - 1].end = end;
		return 1;

	}

	if(spans->count == spans->capacity) {
		uint32_t capacity = spans->capacity ? (spans->capacity > UINT32_MAX / 2 ? UINT32_MAX : spans->capacity * 2) : 8;
		struct mkgui_text_span *items = realloc(spans->items, (size_t)capacity * sizeof(*items));

		if(!items) {
			return 0;

		}

		spans->items = items;
		spans->capacity = capacity;

	}

	spans->items[spans->count++] = (struct mkgui_text_span){ start, end };
	return 1;

}

// [=]===^=[ text_select_row ]=================================================================[=]
static uint32_t text_select_row(struct mkgui_text_spans *spans, struct mkgui_text_layout *layout, uint32_t offset, int32_t left, int32_t right) {
	for(uint32_t j = 0; j + 1 < layout->stop_count; ++j) {
		int64_t middle = (int64_t)text_pixel(layout->stops[j].after) + text_pixel(layout->stops[j + 1].before);

		if(middle >= (int64_t)left * 2 && middle < (int64_t)right * 2) {
			if(!text_selection_add(spans, offset + layout->stops[j].offset, offset + layout->stops[j + 1].offset)) {
				return 0;

			}
		}
	}

	return 1;

}

// [=]===^=[ text_hit_affinity ]================================================================[=]
// NOTE(peter): Shared bidi carets can differ below one pixel; pointer affinity must use their rendered positions.
static uint32_t text_hit_affinity(struct mkgui_text_layout *layout, int32_t x, int32_t direction, int32_t *out_x, uint8_t *affinity) {
	uint32_t best = 0;
	uint32_t preferred = 0;
	int64_t distance = INT64_MAX;
	int64_t target = x;
	*affinity = 0;
	*out_x = 0;

	for(uint32_t i = 0; i + 1 < layout->stop_count; ++i) {
		struct mkgui_text_stop *first = &layout->stops[i];
		struct mkgui_text_stop *last = &layout->stops[i + 1];
		int64_t a = text_pixel(first->after);
		int64_t b = text_pixel(last->before);

		if(a == b) {
			continue;

		}

		int64_t from_first = target > a ? target - a : a - target;
		int64_t from_last = target > b ? target - b : b - target;
		uint32_t leading = from_first <= from_last;
		int64_t delta = leading ? from_first : from_last;
		int32_t side = leading == (a < b) ? 1 : -1;
		int64_t left = a < b ? a : b;
		int64_t right = a > b ? a : b;
		uint32_t prefer = direction ? side == direction : target >= left && target <= right;

		if(delta < distance || (delta == distance && prefer > preferred)) {
			best = leading ? first->offset : last->offset;
			*affinity = leading ? MKGUI_CARET_AFTER : MKGUI_CARET_BEFORE;
			*out_x = (int32_t)(leading ? a : b);
			preferred = prefer;
			distance = delta;

		}
	}

	return best;

}

// [=]===^=[ text_hit ]=========================================================================[=]
static uint32_t text_hit(struct mkgui_text_layout *layout, int32_t x) {
	int32_t position;
	uint8_t affinity;
	return text_hit_affinity(layout, x, 0, &position, &affinity);

}

// [=]===^=[ font_resources_destroy ]===========================================================[=]
static void font_resources_destroy(struct mkgui_ctx *ctx) {
	while(ctx->fonts) {
		struct mkgui_font_resource *resource = ctx->fonts;
		ctx->fonts = resource->next;

		while(resource->instances) {
			struct mkgui_font_instance *font = resource->instances;
			resource->instances = font->next;

			for(uint32_t i = 0; i < 1024; ++i) {
				text_layout_release(font->layouts[i]);

				while(font->images[i]) {
					struct mkgui_font_image *image = font->images[i];
					font->images[i] = image->next;
					free(image);

				}
			}

			vm_arena_destroy(&font->atlas);
			text_native_close(font);
			free(font);

		}

		free(resource->family);
		free(resource);

	}

	text_font = NULL;

}

// [=]===^=[ text_width_n ]=====================================================================[=]
static int32_t text_width_n(struct mkgui_window *win, char *text, uint32_t length) {
	if(!win->font) {
		uint32_t characters = 0;

		for(uint32_t i = 0; i < length;) {
			uint32_t cp;
			i += utf8_decode(text + i, &cp);
			++characters;

		}

		return (int32_t)characters * (win->char_width ? win->char_width : 7);

	}

	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);
	int32_t width = layout ? layout->width : 0;

	text_layout_release(layout);
	return width;

}

// [=]===^=[ text_position_x ]==================================================================[=]
static int32_t text_position_x(struct mkgui_window *win, char *text, uint32_t length, uint32_t offset) {
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);
	int32_t x = layout ? text_cursor(layout, offset) : 0;

	text_layout_release(layout);
	return x;

}

// [=]===^=[ text_position_at ]=================================================================[=]
static uint32_t text_position_at(struct mkgui_window *win, char *text, uint32_t length, int32_t x) {
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);
	uint32_t offset = layout ? text_hit(layout, x) : 0;

	text_layout_release(layout);
	return offset;

}

// [=]===^=[ text_character_step ]==============================================================[=]
static uint32_t text_character_step(struct mkgui_window *win, char *text, uint32_t position, int32_t direction) {
	if(direction < 0 && (!position || text[position - 1] == '\n')) {
		return position ? position - 1 : 0;

	}

	if(direction > 0 && (!text[position] || text[position] == '\n')) {
		return text[position] ? position + 1 : position;

	}

	uint32_t start = position;
	uint32_t end = position;

	while(start && text[start - 1] != '\n') {
		--start;

	}

	while(text[end] && text[end] != '\n') {
		++end;

	}

	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text + start, end - start);
	uint32_t result = position;

	if(layout) {
		for(uint32_t i = 0; i < layout->stop_count; ++i) {
			uint32_t offset = start + layout->stops[i].offset;

			if(direction < 0 && offset < position) {
				result = offset;

			}

			if(direction > 0 && offset > position) {
				result = offset;
				break;

			}
		}
	}

	text_layout_release(layout);
	return result;

}

// [=]===^=[ text_position_floor ]==============================================================[=]
static uint32_t text_position_floor(struct mkgui_window *win, char *text, uint32_t length, uint32_t offset) {
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);
	uint32_t result = 0;

	if(layout) {
		uint32_t index = text_stop_index(layout, offset);

		if(index == layout->stop_count || layout->stops[index].offset > offset) {
			index = index ? index - 1 : 0;

		}

		result = layout->stops[index].offset;
		text_layout_release(layout);

	}

	return result;

}

// [=]===^=[ utf8_copy ]========================================================================[=]
static uint32_t utf8_copy(char *destination, uint32_t capacity, char *source) {
	uint32_t used = 0;

	while(*source && used + 1 < capacity) {
		uint32_t cp;
		uint32_t bytes = utf8_decode(source, &cp);
		uint32_t copied = cp == 0xfffd && bytes == 1 ? 3 : bytes;

		if(copied >= capacity - used) {
			break;

		}

		if(copied != bytes) {
			memcpy(destination + used, "\xef\xbf\xbd", 3);

		} else {
			memcpy(destination + used, source, copied);

		}

		used += copied;
		source += bytes;

	}

	destination[used] = '\0';
	return used;

}

// [=]===^=[ text_visual_step ]=================================================================[=]
static uint32_t text_visual_step(struct mkgui_window *win, char *text, uint32_t position, int32_t direction) {
	uint32_t start = position;
	uint32_t end = position;

	while(start && text[start - 1] != '\n') {
		--start;

	}

	while(text[end] && text[end] != '\n') {
		++end;

	}

	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text + start, end - start);
	uint32_t result = position;

	if(layout) {
		uint32_t index = text_stop_index(layout, position - start);
		index = index < layout->stop_count ? index : layout->stop_count - 1;
		int32_t x = text_stop_x(layout, index);
		int64_t distance = INT64_MAX;

		for(uint32_t i = 0; i < layout->stop_count; ++i) {
			int64_t delta = ((int64_t)text_stop_x(layout, i) - x) * direction;

			if(delta > 0 && delta < distance) {
				distance = delta;
				result = start + layout->stops[i].offset;

			}
		}

		if(distance == INT64_MAX) {
			int32_t logical = layout->rtl ? -direction : direction;

			if(logical < 0 && start) {
				result = start - 1;

			} else if(logical > 0 && text[end]) {
				result = end + 1;

			}
		}

		text_layout_release(layout);

	}

	return result;

}

// [=]===^=[ text_wrap_fit ]====================================================================[=]
static uint32_t text_wrap_fit(struct mkgui_window *win, char *text, uint32_t length, int32_t width, uint32_t capacity) {
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);
	uint32_t fit = 0;

	if(layout) {
		uint32_t word = 0;
		int64_t advance = 0;

		for(uint32_t i = 1; i < layout->stop_count; ++i) {
			int32_t delta = layout->stops[i].before - layout->stops[i - 1].after;
			advance += delta < 0 ? -(int64_t)delta : delta;

			if(layout->stops[i].offset > capacity || (advance > (int64_t)width * 64 && fit)) {
				break;

			}

			fit = layout->stops[i].offset;

			if(layout->stops[i].flags & 4) {
				word = fit;

			}
		}

		if(fit < length && word) {
			fit = word;

		}

		text_layout_release(layout);

	}

	return fit;

}
