// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

struct mkgui_linux_segment {
	uint32_t start;
	uint32_t end;
	UScriptCode script;
	struct mkgui_font_face *face;
};

// [=]===^=[ text_linux_face ]==================================================================[=]
static struct mkgui_font_face *text_linux_face(struct mkgui_font_instance *font, uint32_t index) {
	if(font->faces[index]) {
		return font->faces[index];

	}

	FcChar8 *path = NULL;

	if(FcPatternGetString(font->font_set->fonts[index], FC_FILE, 0, &path) != FcResultMatch) {
		return NULL;

	}

	struct mkgui_font_face *face = calloc(1, sizeof(*face));

	if(face) {
		face->native = mkwin_font_open((char *)path, font->pixel_size, NULL, NULL);

		if(face->native) {
			int face_index = 0;
			FcPatternGetInteger(font->font_set->fonts[index], FC_INDEX, 0, &face_index);

			if(face_index) {
				FT_Face replacement = NULL;

				if(FT_New_Face(face->native->lib, (char *)path, face_index, &replacement) == 0) {
					FT_Done_Face(face->native->face);
					face->native->face = replacement;
					FT_Set_Pixel_Sizes(replacement, 0, (FT_UInt)font->pixel_size);

				}
			}

			if(!face->native->face->size->metrics.y_ppem && face->native->face->num_fixed_sizes > 0) {
				FT_Select_Size(face->native->face, 0);

			}

			face->shaper = hb_ft_font_create_referenced(face->native->face);
			hb_ft_font_set_load_flags(face->shaper, FT_LOAD_DEFAULT | (FT_IS_SCALABLE(face->native->face) ? FT_LOAD_NO_BITMAP : 0));
			hb_font_set_scale(face->shaper, font->pixel_size * 64, font->pixel_size * 64);
			hb_font_set_ppem(face->shaper, (uint32_t)font->pixel_size, (uint32_t)font->pixel_size);
			font->faces[index] = face;
			return face;

		}

		free(face);

	}

	return NULL;

}

// [=]===^=[ text_native_open ]=================================================================[=]
static uint32_t text_native_open(struct mkgui_font_instance *font) {
	FcPattern *pattern = FcPatternCreate();

	if(pattern) {
		char *family = font->resource->family;
		char *path = !family[0] ? getenv("MKWIN_FONT_FILE") : NULL;
		FcPatternAddString(pattern, FC_FAMILY, (FcChar8 *)(family[0] ? family : "sans-serif"));
		FcPatternAddInteger(pattern, FC_WEIGHT, font->resource->flags & MKGUI_FONT_BOLD ? FC_WEIGHT_BOLD : FC_WEIGHT_NORMAL);
		FcPatternAddInteger(pattern, FC_SLANT, font->resource->flags & MKGUI_FONT_ITALIC ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
		FcPatternAddDouble(pattern, FC_PIXEL_SIZE, font->pixel_size);

		if(strcmp(family, "monospace") == 0) {
			FcPatternAddInteger(pattern, FC_SPACING, FC_MONO);

		}

		if(path) {
			FcPatternAddString(pattern, FC_FILE, (FcChar8 *)path);

		}

		FcConfigSubstitute(NULL, pattern, FcMatchPattern);
		FcDefaultSubstitute(pattern);
		FcResult result;
		font->font_set = FcFontSort(NULL, pattern, FcFalse, NULL, &result);
		FcPatternDestroy(pattern);

		if(font->font_set && font->font_set->nfont > 0) {
			font->faces = calloc((size_t)font->font_set->nfont, sizeof(*font->faces));

			if(font->faces) {
				struct mkgui_font_face *face = text_linux_face(font, 0);

				if(face) {
					font->metrics.ascent = (int32_t)(face->native->face->size->metrics.ascender >> 6);
					font->metrics.height = (int32_t)((face->native->face->size->metrics.ascender - face->native->face->size->metrics.descender) >> 6);
					font->metrics.cell_width = (hb_font_get_glyph_h_advance(face->shaper, FT_Get_Char_Index(face->native->face, 'M')) + 32) / 64;
					font->metrics.monospaced = 1;
					char sample[] = " MiW0.";
					int32_t advance = hb_font_get_glyph_h_advance(face->shaper, FT_Get_Char_Index(face->native->face, 'M'));

					for(uint32_t i = 0; sample[i]; ++i) {
						if(hb_font_get_glyph_h_advance(face->shaper, FT_Get_Char_Index(face->native->face, (uint32_t)(uint8_t)sample[i])) != advance) {
							font->metrics.monospaced = 0;

						}
					}
					return 1;

				}

				free(font->faces);

			}

			FcFontSetDestroy(font->font_set);

		}
	}

	return 0;

}

// [=]===^=[ text_native_close ]================================================================[=]
static void text_native_close(struct mkgui_font_instance *font) {
	if(font->characters) {
		ubrk_close(font->characters);

	}

	if(font->lines) {
		ubrk_close(font->lines);

	}

	if(font->bidi) {
		ubidi_close(font->bidi);

	}

	if(font->buffer) {
		hb_buffer_destroy(font->buffer);

	}

	for(int32_t i = 0; i < font->font_set->nfont; ++i) {
		struct mkgui_font_face *face = font->faces[i];

		if(face) {
			hb_font_destroy(face->shaper);
			mkwin_font_close(face->native);
			free(face);

		}
	}

	free(font->faces);
	FcFontSetDestroy(font->font_set);

}

// [=]===^=[ text_native_character ]============================================================[=]
static uint32_t text_native_character(struct mkgui_font_instance *font, uint32_t cp, struct mkgui_font_face **native_face) {
	struct mkgui_font_face *face = text_linux_face(font, 0);
	uint32_t index = FT_Get_Char_Index(face->native->face, cp);

	if(!index) {
		for(int32_t i = 1; i < font->font_set->nfont; ++i) {
			FcCharSet *characters = NULL;

			if(FcPatternGetCharSet(font->font_set->fonts[i], FC_CHARSET, 0, &characters) == FcResultMatch && FcCharSetHasChar(characters, cp)) {
				struct mkgui_font_face *fallback = text_linux_face(font, (uint32_t)i);

				if(fallback) {
					uint32_t glyph = FT_Get_Char_Index(fallback->native->face, cp);

					if(glyph) {
						face = fallback;
						index = glyph;
						break;

					}
				}
			}
		}
	}

	*native_face = face;
	return index;

}

// [=]===^=[ text_native_image ]================================================================[=]
static uint32_t text_native_image(struct mkgui_font_instance *font, struct mkgui_font_face *native_face, uint32_t index, struct mkgui_glyph *glyph) {
	struct mkgui_font_face *face = native_face;
	FT_Face ft = face->native->face;
	int32_t advance = (hb_font_get_glyph_h_advance(face->shaper, index) + 32) / 64; // NOTE(peter): The metric callback replaces the FreeType glyph slot.

	if(FT_Load_Glyph(ft, index, FT_LOAD_RENDER | FT_LOAD_COLOR | (FT_IS_SCALABLE(ft) ? FT_LOAD_NO_BITMAP : 0)) != 0) {
		return 0;

	}

	FT_GlyphSlot slot = ft->glyph;
	FT_Bitmap *bitmap = &slot->bitmap;
	double scale = ft->size->metrics.y_ppem ? (double)font->pixel_size / ft->size->metrics.y_ppem : 1.0;
	glyph->bearing_x = (int32_t)lround(slot->bitmap_left * scale);
	glyph->bearing_y = (int32_t)lround(slot->bitmap_top * scale);
	glyph->advance = advance;
	glyph->width = (int32_t)lround(bitmap->width * scale);
	glyph->height = (int32_t)lround(bitmap->rows * scale);
	size_t area = (size_t)glyph->width * (size_t)glyph->height;

	if(!area) {
		return 1;

	}

	if(area > UINT32_MAX - font->atlas_size || !vm_arena_grow(&font->atlas, font->atlas_size + area)) {
		return 0;

	}

	glyph->atlas_offset = (uint32_t)font->atlas_size;
	uint8_t *pixels = font->atlas.base + font->atlas_size;

	for(int32_t y = 0; y < glyph->height; ++y) {
		uint32_t sy = (uint32_t)((uint64_t)(uint32_t)y * bitmap->rows / (uint32_t)glyph->height);
		int32_t pitch = bitmap->pitch;
		uint8_t *row = bitmap->buffer + (size_t)(pitch < 0 ? bitmap->rows - 1 - sy : sy) * (size_t)(pitch < 0 ? -pitch : pitch);

		for(int32_t x = 0; x < glyph->width; ++x) {
			uint32_t sx = (uint32_t)((uint64_t)(uint32_t)x * bitmap->width / (uint32_t)glyph->width);
			uint8_t alpha = bitmap->pixel_mode == FT_PIXEL_MODE_MONO ? (row[sx / 8] & (0x80u >> (sx % 8)) ? 255 : 0) : bitmap->pixel_mode == FT_PIXEL_MODE_BGRA ? row[sx * 4 + 3] : row[sx];
			pixels[(size_t)y * (size_t)glyph->width + (size_t)x] = alpha;

		}
	}

	font->atlas_size += area;
	return 1;

}

// [=]===^=[ text_linux_cluster_face ]==========================================================[=]
static struct mkgui_font_face *text_linux_cluster_face(struct mkgui_font_instance *font, uint16_t *units, uint32_t start, uint32_t end) {
	uint32_t ascii = end == start + 1 && units[start] >= 32 && units[start] <= 126;

	if(ascii && font->ascii_faces[units[start] - 32]) {
		return font->ascii_faces[units[start] - 32];

	}

	for(int32_t i = 0; i < font->font_set->nfont; ++i) {
		FcCharSet *characters = NULL;
		uint32_t covered = 1;

		if(FcPatternGetCharSet(font->font_set->fonts[i], FC_CHARSET, 0, &characters) != FcResultMatch) {
			continue;

		}

		for(uint32_t j = start; j < end; ++j) {
			uint32_t cp = units[j];

			if(cp >= 0xd800 && cp <= 0xdbff && j + 1 < end) {
				cp = 0x10000 + ((cp - 0xd800) << 10) + units[++j] - 0xdc00;

			}

			if(!u_hasBinaryProperty((UChar32)cp, UCHAR_DEFAULT_IGNORABLE_CODE_POINT) && !FcCharSetHasChar(characters, cp)) {
				covered = 0;
				break;

			}
		}

		if(covered) {
			struct mkgui_font_face *face = text_linux_face(font, (uint32_t)i);

			if(face) {
				if(ascii) {
					font->ascii_faces[units[start] - 32] = face;

				}

				return face;

			}
		}
	}

	return text_linux_face(font, 0);

}

// [=]===^=[ text_linux_shape ]=================================================================[=]
static uint32_t text_linux_shape(struct mkgui_text_layout *layout, uint16_t *units, uint32_t *offsets, uint32_t unit_count, struct mkgui_linux_segment *segment, uint8_t level, int32_t *pen) {
	struct mkgui_font_instance *font = layout->fonts[0];

	if(!font->buffer) {
		font->buffer = hb_buffer_create();

	}

	hb_buffer_t *buffer = font->buffer;
	hb_buffer_clear_contents(buffer);
	hb_buffer_add_utf16(buffer, units, (int32_t)unit_count, segment->start, (int32_t)(segment->end - segment->start));
	hb_buffer_set_direction(buffer, level & 1 ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
	hb_buffer_set_script(buffer, hb_script_from_string(uscript_getShortName(segment->script), -1));
	hb_buffer_set_language(buffer, hb_language_from_string("und", -1));
	hb_buffer_set_cluster_level(buffer, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
	hb_shape(segment->face->shaper, buffer, NULL, 0);
	uint32_t count;
	hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buffer, &count);
	hb_glyph_position_t *positions = hb_buffer_get_glyph_positions(buffer, &count);
	uint32_t success = hb_buffer_allocation_successful(buffer) != 0;

	for(uint32_t i = 0; i < count && success;) {
		uint32_t cluster = info[i].cluster;
		uint32_t end = segment->end;
		uint32_t next = i + 1;

		while(next < count && info[next].cluster == cluster) {
			++next;

		}

		if(level & 1) {
			if(i) {
				end = info[i - 1].cluster;

			}
		} else if(next < count) {
			end = info[next].cluster;

		}

		int32_t left = *pen;

		for(uint32_t j = i; j < next && success; ++j) {
			success = text_layout_glyph(layout, segment->face, info[j].codepoint, *pen + positions[j].x_offset, -positions[j].y_offset, offsets[cluster], offsets[end]);
			*pen += positions[j].x_advance;

		}

		text_layout_cluster(layout, offsets[cluster], offsets[end], left, *pen, level);
		i = next;

	}

	hb_buffer_clear_contents(buffer);
	return success;

}

// [=]===^=[ text_native_layout ]===============================================================[=]
static uint32_t text_native_layout(struct mkgui_font_instance *font, struct mkgui_text_layout *layout, uint16_t *units, uint32_t *offsets, uint32_t count) {
	static uint16_t empty[1];
	UErrorCode error = U_ZERO_ERROR;
	uint32_t ascii = 1;

	for(uint32_t i = 0; i < count; ++i) {
		if(units[i] < 32 || units[i] > 126) {
			ascii = 0;
			break;

		}
	}

	layout->stops = calloc((size_t)count + 1, sizeof(*layout->stops));

	if(!layout->stops) {
		return 0;

	}

	if(ascii) {
		for(uint32_t i = 0; i <= count; ++i) {
			layout->stops[layout->stop_count++].offset = offsets[i];

		}

	} else {
		if(!font->characters) {
			font->characters = ubrk_open(UBRK_CHARACTER, "root", empty, 0, &error);

		}

		UBreakIterator *characters = font->characters;

		if(U_FAILURE(error)) {
			return 0;

		}

		ubrk_setText(characters, units, (int32_t)count, &error);

		if(U_FAILURE(error)) {
			error = U_ZERO_ERROR;
			ubrk_setText(characters, empty, 0, &error);
			return 0;

		}

		for(int32_t position = ubrk_first(characters); position != UBRK_DONE; position = ubrk_next(characters)) {
			layout->stops[layout->stop_count++].offset = offsets[position];

		}

		ubrk_setText(characters, empty, 0, &error);

	}

	if(!font->lines) {
		font->lines = ubrk_open(UBRK_LINE, "root", empty, 0, &error);

	}

	UBreakIterator *lines = font->lines;

	if(U_SUCCESS(error)) {
		ubrk_setText(lines, units, (int32_t)count, &error);

	}

	if(U_SUCCESS(error)) {
		uint32_t stop = 0;

		for(int32_t position = ubrk_first(lines); position != UBRK_DONE; position = ubrk_next(lines)) {
			while(stop < layout->stop_count && layout->stops[stop].offset < offsets[position]) {
				++stop;

			}

			if(stop < layout->stop_count && layout->stops[stop].offset == offsets[position]) {
				layout->stops[stop].flags |= 4;

			}
		}

		ubrk_setText(lines, empty, 0, &error);

	}

	if(!count) {
		return 1;

	}

	int32_t run_count = 1;
	error = U_ZERO_ERROR;

	if(!ascii) {
		if(!font->bidi) {
			font->bidi = ubidi_open();

		}

		if(!font->bidi) {
			return 0;

		}

		ubidi_setPara(font->bidi, units, (int32_t)count, UBIDI_DEFAULT_LTR, NULL, &error);
		run_count = ubidi_countRuns(font->bidi, &error);
		layout->rtl = ubidi_getParaLevel(font->bidi) & 1;

	}

	struct mkgui_linux_segment *segments = calloc((size_t)count, sizeof(*segments));
	uint32_t success = U_SUCCESS(error) && segments != NULL;
	int32_t pen = 0;

	for(int32_t run = 0; run < run_count && success; ++run) {
		int32_t start = 0;
		int32_t length = (int32_t)count;
		UBiDiDirection direction = ascii ? UBIDI_LTR : ubidi_getVisualRun(font->bidi, run, &start, &length);
		uint32_t end = (uint32_t)(start + length);
		uint8_t level = ascii ? 0 : ubidi_getLevelAt(font->bidi, start);
		uint32_t segment_count = 0;
		UScriptCode script = USCRIPT_COMMON;
		uint32_t position = (uint32_t)start;

		while(position < end) {
			uint32_t stop = ascii ? position + 1 : text_stop_index(layout, offsets[position] + 1);
			uint32_t next_byte = stop < layout->stop_count ? layout->stops[stop].offset : offsets[end];
			uint32_t next = position + 1;

			while(next < end && offsets[next] < next_byte) {
				++next;

			}

			uint32_t cp = units[position];

			if(cp >= 0xd800 && cp <= 0xdbff && position + 1 < next) {
				cp = 0x10000 + ((cp - 0xd800) << 10) + units[position + 1] - 0xdc00;

			}

			UErrorCode script_error = U_ZERO_ERROR;
			UScriptCode current = ascii ? ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ? USCRIPT_LATIN : USCRIPT_COMMON) : uscript_getScript((UChar32)cp, &script_error);

			if(current != USCRIPT_COMMON && current != USCRIPT_INHERITED && U_SUCCESS(script_error)) {
				script = current;

			}

			uint32_t flags = 0;

			for(uint32_t i = 0; i < layout->style_count && layout->styles[i].start <= offsets[position]; ++i) {
				flags = layout->styles[i].flags;

			}

			struct mkgui_font_face *face = text_linux_cluster_face(layout->fonts[flags], units, position, next);

			if(segment_count && segments[segment_count - 1].face == face && (segments[segment_count - 1].script == script || script == USCRIPT_COMMON || script == USCRIPT_INHERITED)) {
				segments[segment_count - 1].end = next;

			} else {
				segments[segment_count++] = (struct mkgui_linux_segment){position, next, script, face};

			}

			position = next;

		}

		for(uint32_t i = 0; i < segment_count && success; ++i) {
			uint32_t index = direction == UBIDI_RTL ? segment_count - 1 - i : i;
			success = text_linux_shape(layout, units, offsets, count, &segments[index], level, &pen);

		}
	}

	layout->width = (pen + 63) / 64;
	free(segments);

	if(!ascii) {
		error = U_ZERO_ERROR;
		ubidi_setPara(font->bidi, empty, 0, UBIDI_DEFAULT_LTR, NULL, &error);

	}

	return success;

}
