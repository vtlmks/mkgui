// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

struct mkgui_windows_renderer {
	IDWriteTextRenderer renderer_object;
	ULONG references;
	struct mkgui_font_instance *font;
	struct mkgui_text_layout *layout;
	uint32_t *offsets;
};

// [=]===^=[ text_windows_face ]================================================================[=]
static struct mkgui_font_face *text_windows_face(struct mkgui_font_instance *font, IDWriteFontFace *native) {
	for(struct mkgui_font_face *face = font->faces; face; face = face->next) {
		if(face->native == native) {
			return face;

		}
	}

	struct mkgui_font_face *face = calloc(1, sizeof(*face));

	if(face) {
		IDWriteFontFace_AddRef(native);
		face->native = native;
		face->next = font->faces;
		font->faces = face;

	}

	return face;

}

// [=]===^=[ text_native_open ]=================================================================[=]
static uint32_t text_native_open(struct mkgui_font_instance *font) {
	char *family = font->resource->family;
	family = !family[0] || strcmp(family, "sans-serif") == 0 ? "Segoe UI" : strcmp(family, "monospace") == 0 ? "Consolas" : family;
	uint32_t *offsets = NULL;
	uint32_t count = 0;
	uint16_t *name = text_to_utf16(family, (uint32_t)strlen(family), &offsets, &count);
	free(offsets);

	if(name) {
		HRESULT created = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory, (IUnknown **)&font->factory);

		if(SUCCEEDED(created)) {
			DWRITE_FONT_WEIGHT weight = font->resource->flags & MKGUI_FONT_BOLD ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
			DWRITE_FONT_STYLE style = font->resource->flags & MKGUI_FONT_ITALIC ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;
			created = IDWriteFactory_CreateTextFormat(font->factory, name, NULL, weight, style, DWRITE_FONT_STRETCH_NORMAL, (FLOAT)font->pixel_size, L"", &font->format);

			if(SUCCEEDED(created)) {
				IDWriteFontCollection *collection = NULL;
				created = IDWriteFactory_GetSystemFontCollection(font->factory, &collection, FALSE);

				if(SUCCEEDED(created)) {
					UINT32 index = 0;
					BOOL exists = FALSE;
					IDWriteFontCollection_FindFamilyName(collection, name, &index, &exists);

					if(!exists) {
						WCHAR *mono[] = {L"Consolas", L"Liberation Mono", L"DejaVu Sans Mono", L"Courier New"};
						WCHAR *ui[] = {L"Segoe UI", L"Arial", L"Liberation Sans", L"Tahoma"};
						WCHAR **fallbacks = strcmp(font->resource->family, "monospace") == 0 ? mono : ui;

						for(uint32_t i = 0; i < 4 && !exists; ++i) {
							IDWriteFontCollection_FindFamilyName(collection, fallbacks[i], &index, &exists);

							if(exists) {
								IDWriteTextFormat_Release(font->format);
								created = IDWriteFactory_CreateTextFormat(font->factory, fallbacks[i], NULL, weight, style, DWRITE_FONT_STRETCH_NORMAL, (FLOAT)font->pixel_size, L"", &font->format);

								if(FAILED(created)) {
									IDWriteFontCollection_Release(collection);
									IDWriteFactory_Release(font->factory);
									free(name);
									return 0;

								}
							}
						}

						if(!exists) {
							index = 0;

						}
					}
					IDWriteFontFamily *native_family = NULL;
					created = IDWriteFontCollection_GetFontFamily(collection, index, &native_family);

					if(SUCCEEDED(created)) {
						IDWriteFont *native_font = NULL;
						created = IDWriteFontFamily_GetFirstMatchingFont(native_family, weight, DWRITE_FONT_STRETCH_NORMAL, style, &native_font);

						if(SUCCEEDED(created)) {
							IDWriteFontFace *native_face = NULL;
							created = IDWriteFont_CreateFontFace(native_font, &native_face);

							if(SUCCEEDED(created)) {
								font->primary = text_windows_face(font, native_face);
								IDWriteFontFace_Release(native_face);

								if(!font->primary) {
									IDWriteFont_Release(native_font);
									IDWriteFontFamily_Release(native_family);
									IDWriteFontCollection_Release(collection);
									IDWriteTextFormat_Release(font->format);
									IDWriteFactory_Release(font->factory);
									free(name);
									return 0;

								}

								DWRITE_FONT_METRICS metrics;
								IDWriteFontFace_GetMetrics(font->primary->native, &metrics);
								font->metrics.ascent = (int32_t)ceil((double)metrics.ascent * font->pixel_size / metrics.designUnitsPerEm);
								font->metrics.height = (int32_t)ceil((double)(metrics.ascent + metrics.descent) * font->pixel_size / metrics.designUnitsPerEm);
								UINT32 characters[] = {'M', 'i'};
								UINT16 indices[2];
								DWRITE_GLYPH_METRICS glyphs[2];
								IDWriteFontFace_GetGlyphIndices(font->primary->native, characters, 2, indices);
								IDWriteFontFace_GetDesignGlyphMetrics(font->primary->native, indices, 2, glyphs, FALSE);
								font->metrics.cell_width = (int32_t)lround((double)glyphs[0].advanceWidth * font->pixel_size / metrics.designUnitsPerEm);
								font->metrics.monospaced = glyphs[0].advanceWidth == glyphs[1].advanceWidth;
								IDWriteTextFormat_SetWordWrapping(font->format, DWRITE_WORD_WRAPPING_NO_WRAP);
								IDWriteFont_Release(native_font);
								IDWriteFontFamily_Release(native_family);
								IDWriteFontCollection_Release(collection);
								IDWriteFactory_QueryInterface(font->factory, &IID_IDWriteFactory2, (void **)&font->factory2);
								free(name);
								return 1;

							}

							IDWriteFont_Release(native_font);

						}

						IDWriteFontFamily_Release(native_family);

					}

					IDWriteFontCollection_Release(collection);

				}

				IDWriteTextFormat_Release(font->format);

			}

			IDWriteFactory_Release(font->factory);

		}

		free(name);

	}

	return 0;

}

// [=]===^=[ text_native_close ]================================================================[=]
static void text_native_close(struct mkgui_font_instance *font) {
	while(font->faces) {
		struct mkgui_font_face *face = font->faces;
		font->faces = face->next;
		IDWriteFontFace_Release(face->native);
		free(face);

	}
	if(font->factory2) {
		IDWriteFactory2_Release(font->factory2);

	}

	IDWriteTextFormat_Release(font->format);
	IDWriteFactory_Release(font->factory);

}

// [=]===^=[ text_native_character ]============================================================[=]
static uint32_t text_native_character(struct mkgui_font_instance *font, uint32_t cp, struct mkgui_font_face **face) {
	UINT16 index = 0;
	IDWriteFontFace_GetGlyphIndices(font->primary->native, &cp, 1, &index);
	*face = font->primary;
	return index;

}

// [=]===^=[ text_native_image ]================================================================[=]
static uint32_t text_native_image(struct mkgui_font_instance *font, struct mkgui_font_face *native_face, uint32_t index, struct mkgui_glyph *glyph) {
	IDWriteFontFace *face = native_face->native;
	UINT16 glyph_index = (UINT16)index;
	FLOAT advance = 0.0f;
	DWRITE_GLYPH_OFFSET offset = {0};
	DWRITE_GLYPH_RUN run = {face, (FLOAT)font->pixel_size, 1, &glyph_index, &advance, &offset, FALSE, 0};
	IDWriteGlyphRunAnalysis *analysis = NULL;
	HRESULT created;
	DWRITE_TEXTURE_TYPE texture = font->factory2 ? DWRITE_TEXTURE_ALIASED_1x1 : DWRITE_TEXTURE_CLEARTYPE_3x1;
	uint32_t channels = font->factory2 ? 1 : 3;

	if(font->factory2) {
		created = IDWriteFactory2_CreateGlyphRunAnalysis(font->factory2, &run, NULL, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DISABLED, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, 0.0f, 0.0f, &analysis);

	} else {
		created = IDWriteFactory_CreateGlyphRunAnalysis(font->factory, &run, 1.0f, NULL, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL, 0.0f, 0.0f, &analysis);

	}

	if(FAILED(created)) {
		return 0;

	}

	RECT bounds = {0};
	created = IDWriteGlyphRunAnalysis_GetAlphaTextureBounds(analysis, texture, &bounds);
	glyph->width = bounds.right - bounds.left;
	glyph->height = bounds.bottom - bounds.top;
	glyph->bearing_x = bounds.left;
	glyph->bearing_y = -bounds.top;
	DWRITE_GLYPH_METRICS metrics;
	DWRITE_FONT_METRICS font_metrics;
	IDWriteFontFace_GetMetrics(face, &font_metrics);
	IDWriteFontFace_GetDesignGlyphMetrics(face, &glyph_index, 1, &metrics, FALSE);
	glyph->advance = (int32_t)lround((double)metrics.advanceWidth * font->pixel_size / font_metrics.designUnitsPerEm);
	size_t area = (size_t)glyph->width * (size_t)glyph->height;
	uint32_t success = SUCCEEDED(created) && area <= UINT32_MAX - font->atlas_size && area <= UINT32_MAX / channels;

	if(success && area) {
		uint8_t *coverage = malloc(area * channels);

		if(coverage) {
			created = IDWriteGlyphRunAnalysis_CreateAlphaTexture(analysis, texture, &bounds, coverage, (UINT32)(area * channels));
			success = SUCCEEDED(created) && vm_arena_grow(&font->atlas, font->atlas_size + area);

			if(success) {
				glyph->atlas_offset = (uint32_t)font->atlas_size;
				uint8_t *pixels = font->atlas.base + font->atlas_size;

				for(size_t i = 0; i < area; ++i) {
					pixels[i] = channels == 1 ? coverage[i] : (uint8_t)(((uint32_t)coverage[i * 3] + coverage[i * 3 + 1] + coverage[i * 3 + 2] + 1) / 3);

				}

				font->atlas_size += area;

			}

			free(coverage);

		} else {
			success = 0;

		}
	}

	IDWriteGlyphRunAnalysis_Release(analysis);
	return success;

}

// [=]===^=[ text_windows_query ]===============================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_query(IDWriteTextRenderer *self, REFIID iid, void **object) {
	struct mkgui_windows_renderer *renderer = (struct mkgui_windows_renderer *)self;

	if(IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IDWriteTextRenderer) || IsEqualGUID(iid, &IID_IDWritePixelSnapping)) {
		*object = self;
		++renderer->references;
		return S_OK;

	}

	*object = NULL;
	return E_NOINTERFACE;

}

// [=]===^=[ text_windows_addref ]==============================================================[=]
static ULONG STDMETHODCALLTYPE text_windows_addref(IDWriteTextRenderer *self) {
	struct mkgui_windows_renderer *renderer = (struct mkgui_windows_renderer *)self;
	return ++renderer->references;

}

// [=]===^=[ text_windows_release ]=============================================================[=]
static ULONG STDMETHODCALLTYPE text_windows_release(IDWriteTextRenderer *self) {
	struct mkgui_windows_renderer *renderer = (struct mkgui_windows_renderer *)self;
	return --renderer->references;

}

// [=]===^=[ text_windows_snapping ]============================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_snapping(IDWriteTextRenderer *self, void *context, BOOL *disabled) {
	*disabled = TRUE;
	return S_OK;

}

// [=]===^=[ text_windows_transform ]===========================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_transform(IDWriteTextRenderer *self, void *context, DWRITE_MATRIX *transform) {
	*transform = (DWRITE_MATRIX){1, 0, 0, 1, 0, 0};
	return S_OK;

}

// [=]===^=[ text_windows_pixels ]==============================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_pixels(IDWriteTextRenderer *self, void *context, FLOAT *pixels) {
	*pixels = 1.0f;
	return S_OK;

}

// [=]===^=[ text_windows_run ]=================================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_run(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE mode, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *description, IUnknown *effect) {
	struct mkgui_windows_renderer *renderer = (struct mkgui_windows_renderer *)self;

	if(!run->glyphCount) {
		return S_OK;

	}

	struct mkgui_font_face *face = text_windows_face(renderer->font, run->fontFace);
	uint32_t *starts = face ? malloc((size_t)run->glyphCount * 2 * sizeof(*starts)) : NULL;

	if(!starts) {
		return E_OUTOFMEMORY;

	}

	uint32_t *ends = starts + run->glyphCount;

	for(uint32_t i = 0; i < run->glyphCount; ++i) {
		starts[i] = UINT32_MAX;
		ends[i] = 0;

	}

	for(uint32_t i = 0; i < description->stringLength; ++i) {
		uint32_t glyph = description->clusterMap[i];

		if(glyph < run->glyphCount) {
			if(i < starts[glyph]) {
				starts[glyph] = i;

			}

			ends[glyph] = i + 1;

		}
	}

	uint32_t start = 0;
	uint32_t end = description->stringLength;
	uint32_t success = 1;
	FLOAT cluster_x = x;

	for(uint32_t i = 0; i < run->glyphCount && success; ++i) {
		if(starts[i] != UINT32_MAX) {
			start = starts[i];
			end = ends[i];

		}

		FLOAT advance = run->glyphAdvances[i];

		if(run->bidiLevel & 1) {
			x -= advance;

		}

		FLOAT origin = x + (run->bidiLevel & 1 ? -run->glyphOffsets[i].advanceOffset : run->glyphOffsets[i].advanceOffset);
		success = text_layout_glyph(renderer->layout, face, run->glyphIndices[i], (int32_t)lroundf(origin * 64.0f), (int32_t)lroundf((y - renderer->font->metrics.ascent - run->glyphOffsets[i].ascenderOffset) * 64.0f), renderer->offsets[description->textPosition + start], renderer->offsets[description->textPosition + end]);


		if(!(run->bidiLevel & 1)) {
			x += advance;

		}

		if(i + 1 == run->glyphCount || starts[i + 1] != UINT32_MAX) {
			FLOAT left = x < cluster_x ? x : cluster_x;
			FLOAT right = x > cluster_x ? x : cluster_x;
			text_layout_cluster(renderer->layout, renderer->offsets[description->textPosition + start], renderer->offsets[description->textPosition + end], (int32_t)lroundf(left * 64.0f), (int32_t)lroundf(right * 64.0f), (uint8_t)run->bidiLevel);
			cluster_x = x;

		}
	}

	free(starts);
	return success ? S_OK : E_OUTOFMEMORY;

}

// [=]===^=[ text_windows_underline ]===========================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_underline(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y, const DWRITE_UNDERLINE *underline, IUnknown *effect) {
	return S_OK;

}

// [=]===^=[ text_windows_strike ]==============================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_strike(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y, const DWRITE_STRIKETHROUGH *strike, IUnknown *effect) {
	return S_OK;

}

// [=]===^=[ text_windows_inline ]==============================================================[=]
static HRESULT STDMETHODCALLTYPE text_windows_inline(IDWriteTextRenderer *self, void *context, FLOAT x, FLOAT y, IDWriteInlineObject *object, BOOL sideways, BOOL rtl, IUnknown *effect) {
	return E_NOTIMPL;

}

static IDWriteTextRendererVtbl text_windows_vtable = {text_windows_query, text_windows_addref, text_windows_release, text_windows_snapping, text_windows_transform, text_windows_pixels, text_windows_run, text_windows_underline, text_windows_strike, text_windows_inline};

// [=]===^=[ text_native_layout ]===============================================================[=]
static uint32_t text_native_layout(struct mkgui_font_instance *font, struct mkgui_text_layout *layout, uint16_t *units, uint32_t *offsets, uint32_t count) {
	IDWriteTextLayout *native = NULL;
	HRESULT created = IDWriteFactory_CreateTextLayout(font->factory, units, count, font->format, 16777216.0f, 16777216.0f, &native);

	if(FAILED(created)) {
		return 0;

	}

	for(uint32_t i = 0; i < layout->style_count; ++i) {
		uint32_t first = 0;
		uint32_t end = count;
		uint32_t last_byte = i + 1 < layout->style_count ? layout->styles[i + 1].start : layout->length;

		while(first < count && offsets[first] < layout->styles[i].start) {
			++first;

		}

		while(end > first && offsets[end - 1] >= last_byte) {
			--end;

		}

		DWRITE_TEXT_RANGE range = {first, end - first};
		uint32_t flags = font->resource->flags | layout->styles[i].flags;
		IDWriteTextLayout_SetFontWeight(native, flags & MKGUI_FONT_BOLD ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, range);
		IDWriteTextLayout_SetFontStyle(native, flags & MKGUI_FONT_ITALIC ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, range);

	}

	uint32_t isolate_depth = 0;

	for(uint32_t i = 0; i < count; ++i) {
		uint32_t cp = units[i];

		if(cp >= 0x2066 && cp <= 0x2068) {
			++isolate_depth;
			continue;

		}

		if(cp == 0x2069 && isolate_depth) {
			--isolate_depth;
			continue;

		}

		if(!isolate_depth) {
			WORD type[2] = {0};
			int32_t length = cp >= 0xd800 && cp <= 0xdbff && i + 1 < count ? 2 : 1;
			GetStringTypeW(CT_CTYPE2, units + i, length, type);

			if(type[0] == C2_RIGHTTOLEFT) {
				layout->rtl = 1;
				IDWriteTextLayout_SetReadingDirection(native, DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
				break;

			}

			if(type[0] == C2_LEFTTORIGHT) {
				break;

			}
		}
	}

	DWRITE_TEXT_METRICS extent;
	IDWriteTextLayout_GetMetrics(native, &extent);
	IDWriteTextLayout_SetMaxWidth(native, extent.widthIncludingTrailingWhitespace > 1.0f ? extent.widthIncludingTrailingWhitespace : 1.0f);

	SCRIPT_ITEM *items = calloc((size_t)count + 2, sizeof(*items));
	SCRIPT_LOGATTR *attributes = calloc((size_t)count + 1, sizeof(*attributes));
	DWRITE_CLUSTER_METRICS *clusters = calloc((size_t)count + 1, sizeof(*clusters));
	layout->stops = calloc((size_t)count + 1, sizeof(*layout->stops));
	uint32_t success = items && attributes && clusters && layout->stops;

	if(success) {
		int item_count = 0;
		created = count ? ScriptItemize(units, (int32_t)count, (int32_t)count + 1, NULL, NULL, items, &item_count) : S_OK;
		success = SUCCEEDED(created);

		for(int32_t i = 0; i < item_count && success; ++i) {
			created = ScriptBreak(units + items[i].iCharPos, items[i + 1].iCharPos - items[i].iCharPos, &items[i].a, attributes + items[i].iCharPos);
			success = SUCCEEDED(created);

		}

		for(uint32_t i = 0; i <= count && success; ++i) {
			if(i == 0 || i == count || (attributes[i].fCharStop && !(units[i] >= 0xdc00 && units[i] <= 0xdfff))) {
				struct mkgui_text_stop *stop = &layout->stops[layout->stop_count++];
				stop->offset = offsets[i];
				stop->flags = attributes[i].fSoftBreak ? 4 : 0;
				FLOAT x;
				FLOAT y;
				DWRITE_HIT_TEST_METRICS hit;

				if(i < count && SUCCEEDED(IDWriteTextLayout_HitTestTextPosition(native, i, FALSE, &x, &y, &hit))) {
					FLOAT fraction = hit.length ? (FLOAT)(i - hit.textPosition) / hit.length : 0.0f;
					stop->after = (int32_t)lroundf((hit.left + hit.width * (hit.bidiLevel & 1 ? 1.0f - fraction : fraction)) * 64.0f);
					stop->after_level = (uint8_t)hit.bidiLevel;
					stop->flags |= 1;

				}

				if(i && SUCCEEDED(IDWriteTextLayout_HitTestTextPosition(native, i - 1, TRUE, &x, &y, &hit))) {
					FLOAT fraction = hit.length ? (FLOAT)(i - hit.textPosition) / hit.length : 1.0f;
					stop->before = (int32_t)lroundf((hit.left + hit.width * (hit.bidiLevel & 1 ? 1.0f - fraction : fraction)) * 64.0f);
					stop->before_level = (uint8_t)hit.bidiLevel;
					stop->flags |= 2;

				}
			}
		}

		struct mkgui_windows_renderer renderer = {{&text_windows_vtable}, 1, font, layout, offsets};
		created = IDWriteTextLayout_Draw(native, NULL, &renderer.renderer_object, 0, 0);
		DWRITE_TEXT_METRICS metrics;
		IDWriteTextLayout_GetMetrics(native, &metrics);
		layout->width = (int32_t)ceilf(metrics.widthIncludingTrailingWhitespace);
		success = success && SUCCEEDED(created);
		UINT32 cluster_count = 0;
		created = IDWriteTextLayout_GetClusterMetrics(native, clusters, count, &cluster_count);
		success = success && SUCCEEDED(created);
		FLOAT width = 0.0f;

		for(uint32_t i = 0; i < cluster_count && success; ++i) {
			width += clusters[i].width;

		}

		uint32_t end = count;
		FLOAT trailing = 0.0f;

		for(uint32_t i = cluster_count; i > 0 && success && clusters[i - 1].isWhitespace; --i) {
			DWRITE_CLUSTER_METRICS *cluster = &clusters[i - 1];
			FLOAT left = layout->rtl ? trailing : width - trailing - cluster->width;
			FLOAT right = left + cluster->width;
			text_layout_cluster(layout, offsets[end - cluster->length], offsets[end], (int32_t)lroundf(left * 64.0f), (int32_t)lroundf(right * 64.0f), (uint8_t)layout->rtl);
			trailing += cluster->width;
			end -= cluster->length;

		}

	}

	free(items);
	free(attributes);
	free(clusters);
	IDWriteTextLayout_Release(native);
	return success;

}
