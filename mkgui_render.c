// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

// ---------------------------------------------------------------------------
// SIMD runtime dispatch (SSE2 baseline, AVX2 optional)
// ---------------------------------------------------------------------------

static uint32_t cpu_has_avx2;

// [=]===^=[ detect_cpu ]===========================================[=]
static void detect_cpu(void) {
	uint32_t eax, ebx, ecx, edx;
	__asm__ __volatile__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(7), "c"(0));
	cpu_has_avx2 = (ebx >> 5) & 1;
}

// [=]===^=[ fill_pixels_sse2 ]=====================================[=]
static void fill_pixels_sse2(uint32_t *dst, uint32_t count, uint32_t color) {
	uint32_t i = 0;
	__m128i cv = _mm_set1_epi32((int32_t)color);
	for(; i + 4 <= count; i += 4) {
		_mm_storeu_si128((__m128i *)&dst[i], cv);
	}
	for(; i < count; ++i) {
		dst[i] = color;
	}
}

// [=]===^=[ fill_pixels_avx2 ]=====================================[=]
__attribute__((target("avx2")))
static void fill_pixels_avx2(uint32_t *dst, uint32_t count, uint32_t color) {
	uint32_t i = 0;
	__m256i cv = _mm256_set1_epi32((int32_t)color);
	for(; i + 8 <= count; i += 8) {
		_mm256_storeu_si256((__m256i *)&dst[i], cv);
	}
	__m128i cv4 = _mm_set1_epi32((int32_t)color);
	for(; i + 4 <= count; i += 4) {
		_mm_storeu_si128((__m128i *)&dst[i], cv4);
	}
	for(; i < count; ++i) {
		dst[i] = color;
	}
}

// [=]===^=[ blend_glyph_sse2 ]=====================================[=]
static void blend_glyph_sse2(uint32_t *buf, int32_t bw, uint8_t *bmp, int32_t glyph_width, int32_t row0, int32_t row1, int32_t col0, int32_t col1, int32_t gx, int32_t gy, uint32_t rb_src, uint32_t g_src) {
	__m128i src_rb = _mm_set1_epi32((int32_t)rb_src);
	__m128i src_g8 = _mm_set1_epi32((int32_t)(g_src >> 8));
	__m128i round_rb = _mm_set1_epi32(0x00800080);
	__m128i round_g = _mm_set1_epi32(0x00000080);
	__m128i mask_rb = _mm_set1_epi32(0x00ff00ff);
	__m128i mask_byte = _mm_set1_epi32(0x000000ff);
	__m128i mask_a = _mm_set1_epi32((int32_t)0xff000000u);
	__m128i val_255 = _mm_set1_epi32(255);
	__m128i zero = _mm_setzero_si128();
	for(int32_t row = row0; row < row1; ++row) {
		uint32_t *rowp = &buf[(gy + row) * bw];
		uint8_t *row_bmp = &bmp[row * glyph_width];
		int32_t col = col0;
		for(; col + 4 <= col1; col += 4) {
			__m128i alphas = _mm_cvtsi32_si128(*(int32_t *)&row_bmp[col]);
			alphas = _mm_unpacklo_epi8(alphas, zero);
			alphas = _mm_unpacklo_epi16(alphas, zero);
			__m128i any = _mm_cmpeq_epi32(alphas, zero);
			if(_mm_movemask_epi8(any) == 0xffff) {
				continue;
			}
			int32_t px = gx + col;
			__m128i dst = _mm_loadu_si128((__m128i *)&rowp[px]);
			__m128i ia = _mm_sub_epi32(val_255, alphas);
			__m128i a16 = _mm_or_si128(alphas, _mm_slli_epi32(alphas, 16));
			__m128i ia16 = _mm_or_si128(ia, _mm_slli_epi32(ia, 16));
			__m128i dst_rb = _mm_and_si128(dst, mask_rb);
			__m128i dst_g8 = _mm_and_si128(_mm_srli_epi32(dst, 8), mask_byte);
			__m128i rb = _mm_add_epi32(_mm_add_epi32(_mm_mullo_epi16(src_rb, a16), _mm_mullo_epi16(dst_rb, ia16)), round_rb);
			rb = _mm_and_si128(_mm_srli_epi32(_mm_add_epi32(rb, _mm_and_si128(_mm_srli_epi32(rb, 8), mask_rb)), 8), mask_rb);
			__m128i gv = _mm_add_epi32(_mm_add_epi32(_mm_mullo_epi16(src_g8, alphas), _mm_mullo_epi16(dst_g8, ia)), round_g);
			gv = _mm_slli_epi32(_mm_and_si128(_mm_srli_epi32(_mm_add_epi32(gv, _mm_and_si128(_mm_srli_epi32(gv, 8), mask_byte)), 8), mask_byte), 8);
			__m128i result = _mm_or_si128(_mm_or_si128(rb, gv), mask_a);
			__m128i skip = _mm_cmpeq_epi32(alphas, zero);
			result = _mm_or_si128(_mm_andnot_si128(skip, result), _mm_and_si128(skip, dst));
			_mm_storeu_si128((__m128i *)&rowp[px], result);
		}
		for(; col < col1; ++col) {
			uint32_t a = row_bmp[col];
			if(a == 0) {
				continue;
			}
			int32_t px = gx + col;
			uint32_t ia = 255 - a;
			uint32_t d = rowp[px];
			uint32_t rb = (rb_src * a + (d & 0x00ff00ff) * ia + 0x00800080);
			rb = ((rb + ((rb >> 8) & 0x00ff00ff)) >> 8) & 0x00ff00ff;
			uint32_t gv = (g_src * a + (d & 0x0000ff00) * ia + 0x00008000);
			gv = ((gv + ((gv >> 8) & 0x0000ff00)) >> 8) & 0x0000ff00;
			rowp[px] = 0xff000000 | rb | gv;
		}
	}
}

// [=]===^=[ blend_glyph_avx2 ]=====================================[=]
__attribute__((target("avx2")))
static void blend_glyph_avx2(uint32_t *buf, int32_t bw, uint8_t *bmp, int32_t glyph_width, int32_t row0, int32_t row1, int32_t col0, int32_t col1, int32_t gx, int32_t gy, uint32_t rb_src, uint32_t g_src) {
	__m256i src_rb = _mm256_set1_epi32((int32_t)rb_src);
	__m256i src_g8 = _mm256_set1_epi32((int32_t)(g_src >> 8));
	__m256i round_rb = _mm256_set1_epi32(0x00800080);
	__m256i round_g = _mm256_set1_epi32(0x00000080);
	__m256i mask_rb = _mm256_set1_epi32(0x00ff00ff);
	__m256i mask_byte = _mm256_set1_epi32(0x000000ff);
	__m256i mask_a = _mm256_set1_epi32((int32_t)0xff000000u);
	__m256i val_255 = _mm256_set1_epi32(255);
	__m256i zero = _mm256_setzero_si256();
	__m128i src_rb4 = _mm_set1_epi32((int32_t)rb_src);
	__m128i src_g84 = _mm_set1_epi32((int32_t)(g_src >> 8));
	__m128i round_rb4 = _mm_set1_epi32(0x00800080);
	__m128i round_g4 = _mm_set1_epi32(0x00000080);
	__m128i mask_rb4 = _mm_set1_epi32(0x00ff00ff);
	__m128i mask_byte4 = _mm_set1_epi32(0x000000ff);
	__m128i mask_a4 = _mm_set1_epi32((int32_t)0xff000000u);
	__m128i val_2554 = _mm_set1_epi32(255);
	__m128i zero4 = _mm_setzero_si128();
	for(int32_t row = row0; row < row1; ++row) {
		uint32_t *rowp = &buf[(gy + row) * bw];
		uint8_t *row_bmp = &bmp[row * glyph_width];
		int32_t col = col0;
		for(; col + 8 <= col1; col += 8) {
			__m128i alpha8 = _mm_loadl_epi64((__m128i *)&row_bmp[col]);
			__m128i alpha16 = _mm_unpacklo_epi8(alpha8, _mm_setzero_si128());
			__m256i alphas = _mm256_cvtepu16_epi32(alpha16);
			__m256i any = _mm256_cmpeq_epi32(alphas, zero);
			if(_mm256_movemask_epi8(any) == -1) {
				continue;
			}
			int32_t px = gx + col;
			__m256i dst = _mm256_loadu_si256((__m256i *)&rowp[px]);
			__m256i ia = _mm256_sub_epi32(val_255, alphas);
			__m256i a16 = _mm256_or_si256(alphas, _mm256_slli_epi32(alphas, 16));
			__m256i ia16 = _mm256_or_si256(ia, _mm256_slli_epi32(ia, 16));
			__m256i dst_rb = _mm256_and_si256(dst, mask_rb);
			__m256i dst_g8 = _mm256_and_si256(_mm256_srli_epi32(dst, 8), mask_byte);
			__m256i rb = _mm256_add_epi32(_mm256_add_epi32(_mm256_mullo_epi16(src_rb, a16), _mm256_mullo_epi16(dst_rb, ia16)), round_rb);
			rb = _mm256_and_si256(_mm256_srli_epi32(_mm256_add_epi32(rb, _mm256_and_si256(_mm256_srli_epi32(rb, 8), mask_rb)), 8), mask_rb);
			__m256i gv = _mm256_add_epi32(_mm256_add_epi32(_mm256_mullo_epi16(src_g8, alphas), _mm256_mullo_epi16(dst_g8, ia)), round_g);
			gv = _mm256_slli_epi32(_mm256_and_si256(_mm256_srli_epi32(_mm256_add_epi32(gv, _mm256_and_si256(_mm256_srli_epi32(gv, 8), mask_byte)), 8), mask_byte), 8);
			__m256i result = _mm256_or_si256(_mm256_or_si256(rb, gv), mask_a);
			__m256i skip = _mm256_cmpeq_epi32(alphas, zero);
			result = _mm256_or_si256(_mm256_andnot_si256(skip, result), _mm256_and_si256(skip, dst));
			_mm256_storeu_si256((__m256i *)&rowp[px], result);
		}
		for(; col + 4 <= col1; col += 4) {
			int32_t bmp4;
			memcpy(&bmp4, &row_bmp[col], 4);
			__m128i alphas4 = _mm_cvtsi32_si128(bmp4);
			alphas4 = _mm_unpacklo_epi8(alphas4, zero4);
			alphas4 = _mm_unpacklo_epi16(alphas4, zero4);
			__m128i any4 = _mm_cmpeq_epi32(alphas4, zero4);
			if(_mm_movemask_epi8(any4) == 0xffff) {
				continue;
			}
			int32_t px = gx + col;
			__m128i dst4 = _mm_loadu_si128((__m128i *)&rowp[px]);
			__m128i ia4 = _mm_sub_epi32(val_2554, alphas4);
			__m128i a164 = _mm_or_si128(alphas4, _mm_slli_epi32(alphas4, 16));
			__m128i ia164 = _mm_or_si128(ia4, _mm_slli_epi32(ia4, 16));
			__m128i dst_rb4 = _mm_and_si128(dst4, mask_rb4);
			__m128i dst_g84 = _mm_and_si128(_mm_srli_epi32(dst4, 8), mask_byte4);
			__m128i rb4 = _mm_add_epi32(_mm_add_epi32(_mm_mullo_epi16(src_rb4, a164), _mm_mullo_epi16(dst_rb4, ia164)), round_rb4);
			rb4 = _mm_and_si128(_mm_srli_epi32(_mm_add_epi32(rb4, _mm_and_si128(_mm_srli_epi32(rb4, 8), mask_rb4)), 8), mask_rb4);
			__m128i gv4 = _mm_add_epi32(_mm_add_epi32(_mm_mullo_epi16(src_g84, alphas4), _mm_mullo_epi16(dst_g84, ia4)), round_g4);
			gv4 = _mm_slli_epi32(_mm_and_si128(_mm_srli_epi32(_mm_add_epi32(gv4, _mm_and_si128(_mm_srli_epi32(gv4, 8), mask_byte4)), 8), mask_byte4), 8);
			__m128i result4 = _mm_or_si128(_mm_or_si128(rb4, gv4), mask_a4);
			__m128i skip4 = _mm_cmpeq_epi32(alphas4, zero4);
			result4 = _mm_or_si128(_mm_andnot_si128(skip4, result4), _mm_and_si128(skip4, dst4));
			_mm_storeu_si128((__m128i *)&rowp[px], result4);
		}
		for(; col < col1; ++col) {
			uint32_t a = row_bmp[col];
			if(a == 0) {
				continue;
			}
			int32_t px = gx + col;
			uint32_t ia = 255 - a;
			uint32_t d = rowp[px];
			uint32_t rb = (rb_src * a + (d & 0x00ff00ff) * ia + 0x00800080);
			rb = ((rb + ((rb >> 8) & 0x00ff00ff)) >> 8) & 0x00ff00ff;
			uint32_t gv = (g_src * a + (d & 0x0000ff00) * ia + 0x00008000);
			gv = ((gv + ((gv >> 8) & 0x0000ff00)) >> 8) & 0x0000ff00;
			rowp[px] = 0xff000000 | rb | gv;
		}
	}
}

// [=]===^=[ blend_icon_row_sse2 ]===================================[=]
// unlike glyph blending (alpha * src + (1-alpha) * dst), icons use
// premultiplied alpha: src + (1-alpha) * dst. the source pixels already
// have their RGB values scaled by alpha in the icon rasterizer
static void blend_icon_row_sse2(uint32_t *rowp, uint32_t *src, int32_t col0, int32_t col1, int32_t x) {
	int32_t col = col0;
	__m128i round_rb = _mm_set1_epi32(0x00800080);
	__m128i round_g = _mm_set1_epi32(0x00000080);
	__m128i mask_rb = _mm_set1_epi32(0x00ff00ff);
	__m128i mask_byte = _mm_set1_epi32(0x000000ff);
	__m128i mask_a = _mm_set1_epi32((int32_t)0xff000000u);
	__m128i val_255 = _mm_set1_epi32(255);
	__m128i zero = _mm_setzero_si128();
	for(; col + 4 <= col1; col += 4) {
		__m128i spx = _mm_loadu_si128((__m128i *)&src[col]);
		__m128i alphas = _mm_srli_epi32(spx, 24);
		__m128i any_zero = _mm_cmpeq_epi32(alphas, zero);
		if(_mm_movemask_epi8(any_zero) == 0xffff) {
			continue;
		}
		int32_t px = x + col;
		__m128i dst = _mm_loadu_si128((__m128i *)&rowp[px]);
		__m128i ia = _mm_sub_epi32(val_255, alphas);
		__m128i ia16 = _mm_or_si128(ia, _mm_slli_epi32(ia, 16));
		__m128i src_rb = _mm_and_si128(spx, mask_rb);
		__m128i src_g8 = _mm_and_si128(_mm_srli_epi32(spx, 8), mask_byte);
		__m128i dst_rb = _mm_and_si128(dst, mask_rb);
		__m128i dst_g8 = _mm_and_si128(_mm_srli_epi32(dst, 8), mask_byte);
		__m128i d_rb = _mm_add_epi32(_mm_mullo_epi16(dst_rb, ia16), round_rb);
		d_rb = _mm_and_si128(_mm_srli_epi32(_mm_add_epi32(d_rb, _mm_and_si128(_mm_srli_epi32(d_rb, 8), mask_rb)), 8), mask_rb);
		__m128i d_gv = _mm_add_epi32(_mm_mullo_epi16(dst_g8, ia), round_g);
		d_gv = _mm_slli_epi32(_mm_and_si128(_mm_srli_epi32(_mm_add_epi32(d_gv, _mm_and_si128(_mm_srli_epi32(d_gv, 8), mask_byte)), 8), mask_byte), 8);
		__m128i rb = _mm_add_epi32(src_rb, d_rb);
		__m128i gv = _mm_add_epi32(_mm_slli_epi32(src_g8, 8), d_gv);
		__m128i result = _mm_or_si128(_mm_and_si128(_mm_or_si128(rb, gv), _mm_set1_epi32(0x00ffffff)), mask_a);
		__m128i full = _mm_cmpeq_epi32(alphas, val_255);
		result = _mm_or_si128(_mm_and_si128(full, spx), _mm_andnot_si128(full, result));
		__m128i skip = _mm_cmpeq_epi32(alphas, zero);
		result = _mm_or_si128(_mm_andnot_si128(skip, result), _mm_and_si128(skip, dst));
		_mm_storeu_si128((__m128i *)&rowp[px], result);
	}
	for(; col < col1; ++col) {
		uint32_t spx = src[col];
		uint32_t a = spx >> 24;
		int32_t px = x + col;
		if(a == 255) {
			rowp[px] = spx;
		} else if(a > 0) {
			uint32_t ia = 255 - a;
			uint32_t d = rowp[px];
			uint32_t d_rb = (d & 0x00ff00ff) * ia + 0x00800080;
			d_rb = ((d_rb + ((d_rb >> 8) & 0x00ff00ff)) >> 8) & 0x00ff00ff;
			uint32_t d_g = (d & 0x0000ff00) * ia + 0x00008000;
			d_g = ((d_g + ((d_g >> 8) & 0x0000ff00)) >> 8) & 0x0000ff00;
			uint32_t s_rb = spx & 0x00ff00ff;
			uint32_t s_g = spx & 0x0000ff00;
			rowp[px] = 0xff000000 | ((s_rb + d_rb) & 0x00ff00ff) | ((s_g + d_g) & 0x0000ff00);
		}
	}
}

// [=]===^=[ blend_icon_row_avx2 ]===================================[=]
__attribute__((target("avx2")))
static void blend_icon_row_avx2(uint32_t *rowp, uint32_t *src, int32_t col0, int32_t col1, int32_t x) {
	int32_t col = col0;
	__m256i round_rb = _mm256_set1_epi32(0x00800080);
	__m256i round_g = _mm256_set1_epi32(0x00000080);
	__m256i mask_rb = _mm256_set1_epi32(0x00ff00ff);
	__m256i mask_byte = _mm256_set1_epi32(0x000000ff);
	__m256i mask_a = _mm256_set1_epi32((int32_t)0xff000000u);
	__m256i mask_rgb = _mm256_set1_epi32(0x00ffffff);
	__m256i val_255 = _mm256_set1_epi32(255);
	__m256i zero = _mm256_setzero_si256();
	for(; col + 8 <= col1; col += 8) {
		__m256i spx = _mm256_loadu_si256((__m256i *)&src[col]);
		__m256i alphas = _mm256_srli_epi32(spx, 24);
		__m256i any_zero = _mm256_cmpeq_epi32(alphas, zero);
		if(_mm256_movemask_epi8(any_zero) == -1) {
			continue;
		}
		int32_t px = x + col;
		__m256i dst = _mm256_loadu_si256((__m256i *)&rowp[px]);
		__m256i ia = _mm256_sub_epi32(val_255, alphas);
		__m256i ia16 = _mm256_or_si256(ia, _mm256_slli_epi32(ia, 16));
		__m256i src_rb = _mm256_and_si256(spx, mask_rb);
		__m256i src_g8 = _mm256_and_si256(_mm256_srli_epi32(spx, 8), mask_byte);
		__m256i dst_rb = _mm256_and_si256(dst, mask_rb);
		__m256i dst_g8 = _mm256_and_si256(_mm256_srli_epi32(dst, 8), mask_byte);
		__m256i d_rb = _mm256_add_epi32(_mm256_mullo_epi16(dst_rb, ia16), round_rb);
		d_rb = _mm256_and_si256(_mm256_srli_epi32(_mm256_add_epi32(d_rb, _mm256_and_si256(_mm256_srli_epi32(d_rb, 8), mask_rb)), 8), mask_rb);
		__m256i d_gv = _mm256_add_epi32(_mm256_mullo_epi16(dst_g8, ia), round_g);
		d_gv = _mm256_slli_epi32(_mm256_and_si256(_mm256_srli_epi32(_mm256_add_epi32(d_gv, _mm256_and_si256(_mm256_srli_epi32(d_gv, 8), mask_byte)), 8), mask_byte), 8);
		__m256i rb = _mm256_add_epi32(src_rb, d_rb);
		__m256i gv = _mm256_add_epi32(_mm256_slli_epi32(src_g8, 8), d_gv);
		__m256i result = _mm256_or_si256(_mm256_and_si256(_mm256_or_si256(rb, gv), mask_rgb), mask_a);
		__m256i full = _mm256_cmpeq_epi32(alphas, val_255);
		result = _mm256_or_si256(_mm256_and_si256(full, spx), _mm256_andnot_si256(full, result));
		__m256i skip = _mm256_cmpeq_epi32(alphas, zero);
		result = _mm256_or_si256(_mm256_andnot_si256(skip, result), _mm256_and_si256(skip, dst));
		_mm256_storeu_si256((__m256i *)&rowp[px], result);
	}
	// SSE2 tail
	__m128i round_rb4 = _mm_set1_epi32(0x00800080);
	__m128i round_g4 = _mm_set1_epi32(0x00000080);
	__m128i mask_rb4 = _mm_set1_epi32(0x00ff00ff);
	__m128i mask_byte4 = _mm_set1_epi32(0x000000ff);
	__m128i mask_a4 = _mm_set1_epi32((int32_t)0xff000000u);
	__m128i val_2554 = _mm_set1_epi32(255);
	__m128i zero4 = _mm_setzero_si128();
	for(; col + 4 <= col1; col += 4) {
		__m128i spx = _mm_loadu_si128((__m128i *)&src[col]);
		__m128i alphas = _mm_srli_epi32(spx, 24);
		__m128i any_zero = _mm_cmpeq_epi32(alphas, zero4);
		if(_mm_movemask_epi8(any_zero) == 0xffff) {
			continue;
		}
		int32_t px = x + col;
		__m128i dst = _mm_loadu_si128((__m128i *)&rowp[px]);
		__m128i ia = _mm_sub_epi32(val_2554, alphas);
		__m128i ia16 = _mm_or_si128(ia, _mm_slli_epi32(ia, 16));
		__m128i s_rb = _mm_and_si128(spx, mask_rb4);
		__m128i s_g8 = _mm_and_si128(_mm_srli_epi32(spx, 8), mask_byte4);
		__m128i dst_rb = _mm_and_si128(dst, mask_rb4);
		__m128i dst_g8 = _mm_and_si128(_mm_srli_epi32(dst, 8), mask_byte4);
		__m128i d_rb = _mm_add_epi32(_mm_mullo_epi16(dst_rb, ia16), round_rb4);
		d_rb = _mm_and_si128(_mm_srli_epi32(_mm_add_epi32(d_rb, _mm_and_si128(_mm_srli_epi32(d_rb, 8), mask_rb4)), 8), mask_rb4);
		__m128i d_gv = _mm_add_epi32(_mm_mullo_epi16(dst_g8, ia), round_g4);
		d_gv = _mm_slli_epi32(_mm_and_si128(_mm_srli_epi32(_mm_add_epi32(d_gv, _mm_and_si128(_mm_srli_epi32(d_gv, 8), mask_byte4)), 8), mask_byte4), 8);
		__m128i rb = _mm_add_epi32(s_rb, d_rb);
		__m128i gv = _mm_add_epi32(_mm_slli_epi32(s_g8, 8), d_gv);
		__m128i result = _mm_or_si128(_mm_and_si128(_mm_or_si128(rb, gv), _mm_set1_epi32(0x00ffffff)), mask_a4);
		__m128i full = _mm_cmpeq_epi32(alphas, val_2554);
		result = _mm_or_si128(_mm_and_si128(full, spx), _mm_andnot_si128(full, result));
		__m128i skip = _mm_cmpeq_epi32(alphas, zero4);
		result = _mm_or_si128(_mm_andnot_si128(skip, result), _mm_and_si128(skip, dst));
		_mm_storeu_si128((__m128i *)&rowp[px], result);
	}
	for(; col < col1; ++col) {
		uint32_t spx = src[col];
		uint32_t a = spx >> 24;
		int32_t px = x + col;
		if(a == 255) {
			rowp[px] = spx;
		} else if(a > 0) {
			uint32_t ia = 255 - a;
			uint32_t d = rowp[px];
			uint32_t d_rb = (d & 0x00ff00ff) * ia + 0x00800080;
			d_rb = ((d_rb + ((d_rb >> 8) & 0x00ff00ff)) >> 8) & 0x00ff00ff;
			uint32_t d_g = (d & 0x0000ff00) * ia + 0x00008000;
			d_g = ((d_g + ((d_g >> 8) & 0x0000ff00)) >> 8) & 0x0000ff00;
			uint32_t s_rb = spx & 0x00ff00ff;
			uint32_t s_g = spx & 0x0000ff00;
			rowp[px] = 0xff000000 | ((s_rb + d_rb) & 0x00ff00ff) | ((s_g + d_g) & 0x0000ff00);
		}
	}
}

// [=]===^=[ blend_image_rows_sse2_impl ]==========================================================[=]
__attribute__((always_inline))
static inline void blend_image_rows_sse2_impl(uint32_t *dst, uint32_t *src, uint32_t *columns, uint32_t count, uint32_t rows, int32_t stride) {
	uint32_t i = 0;
	__m128i full = _mm_set1_epi32(255);
	__m128i zero = _mm_setzero_si128();
	__m128i full16 = _mm_set1_epi16(255);
	__m128i round = _mm_set1_epi16(128);
	__m128i divide = _mm_set1_epi16(257);

	for(; i + 4 <= count; i += 4) {
		__m128i source = columns ? _mm_setr_epi32((int32_t)src[columns[i]], (int32_t)src[columns[i + 1]], (int32_t)src[columns[i + 2]], (int32_t)src[columns[i + 3]]) : _mm_loadu_si128((__m128i *)&src[i]);
		__m128i alpha = _mm_srli_epi32(source, 24);

		if(_mm_movemask_epi8(_mm_cmpeq_epi32(alpha, full)) == 0xffff) {
			for(uint32_t row = 0; row < rows; ++row) {
				_mm_storeu_si128((__m128i *)&dst[(size_t)row * (uint32_t)stride + i], source);

			}

			continue;

		}

		if(_mm_movemask_epi8(_mm_cmpeq_epi32(alpha, zero)) == 0xffff) {
			continue;

		}

		__m128i a16 = _mm_or_si128(alpha, _mm_slli_epi32(alpha, 16));
		__m128i alpha_lo = _mm_unpacklo_epi32(a16, a16);
		__m128i alpha_hi = _mm_unpackhi_epi32(a16, a16);
		__m128i inverse_lo = _mm_sub_epi16(full16, alpha_lo);
		__m128i inverse_hi = _mm_sub_epi16(full16, alpha_hi);
		__m128i source_lo = _mm_add_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(source, zero), alpha_lo), round);
		__m128i source_hi = _mm_add_epi16(_mm_mullo_epi16(_mm_unpackhi_epi8(source, zero), alpha_hi), round);
		__m128i skip = _mm_cmpeq_epi32(alpha, zero);

		for(uint32_t row = 0; row < rows; ++row) {
			uint32_t *target = &dst[(size_t)row * (uint32_t)stride + i];
			__m128i destination = _mm_loadu_si128((__m128i *)target);
			__m128i lo = _mm_add_epi16(source_lo, _mm_mullo_epi16(_mm_unpacklo_epi8(destination, zero), inverse_lo));
			__m128i hi = _mm_add_epi16(source_hi, _mm_mullo_epi16(_mm_unpackhi_epi8(destination, zero), inverse_hi));

			lo = _mm_mulhi_epu16(lo, divide);
			hi = _mm_mulhi_epu16(hi, divide);
			__m128i result = _mm_or_si128(_mm_packus_epi16(lo, hi), _mm_set1_epi32((int32_t)0xff000000u));

			result = _mm_or_si128(_mm_and_si128(skip, destination), _mm_andnot_si128(skip, result));
			_mm_storeu_si128((__m128i *)target, result);

		}

	}

	for(; i < count; ++i) {
		uint32_t source = src[columns ? columns[i] : i];
		uint32_t alpha = source >> 24;

		if(alpha == 255) {
			for(uint32_t row = 0; row < rows; ++row) {
				dst[(size_t)row * (uint32_t)stride + i] = source;

			}
		} else if(alpha) {
			uint32_t inverse = 255 - alpha;
			uint32_t source_rb = (source & 0x00ff00ff) * alpha + 0x00800080;
			uint32_t source_green = (source & 0x0000ff00) * alpha + 0x00008000;

			for(uint32_t row = 0; row < rows; ++row) {
				uint32_t *target = &dst[(size_t)row * (uint32_t)stride + i];
				uint32_t rb = source_rb + (*target & 0x00ff00ff) * inverse;
				uint32_t green = source_green + (*target & 0x0000ff00) * inverse;

				*target = 0xff000000u | (((rb + ((rb >> 8) & 0x00ff00ff)) >> 8) & 0x00ff00ff) | (((green + ((green >> 8) & 0x0000ff00)) >> 8) & 0x0000ff00);

			}
		}
	}
}

// [=]===^=[ blend_image_rows_sse2 ]==========================================================[=]
static void blend_image_rows_sse2(uint32_t *dst, uint32_t *src, uint32_t *columns, uint32_t count, uint32_t rows, int32_t stride) {
	if(rows == 1) {
		blend_image_rows_sse2_impl(dst, src, columns, count, 1, stride);

	} else {
		blend_image_rows_sse2_impl(dst, src, columns, count, rows, stride);

	}
}

// [=]===^=[ blend_image_row_sse2 ]==========================================================[=]
static void blend_image_row_sse2(uint32_t *dst, uint32_t *src, uint32_t count) {
	blend_image_rows_sse2_impl(dst, src, NULL, count, 1, 0);

}

// [=]===^=[ blend_image_rows_avx2_impl ]==========================================================[=]
__attribute__((target("avx2"), always_inline))
static inline void blend_image_rows_avx2_impl(uint32_t *dst, uint32_t *src, uint32_t *columns, uint32_t count, uint32_t rows, int32_t stride) {
	uint32_t i = 0;
	__m256i opaque = _mm256_set1_epi32((int32_t)0xff000000u);
	__m256i zero = _mm256_setzero_si256();
	__m256i full16 = _mm256_set1_epi16(255);
	__m256i round = _mm256_set1_epi16(128);
	__m256i divide = _mm256_set1_epi16(257);

	for(; i + 8 <= count; i += 8) {
		__m256i source = columns ? _mm256_setr_epi32((int32_t)src[columns[i]], (int32_t)src[columns[i + 1]], (int32_t)src[columns[i + 2]], (int32_t)src[columns[i + 3]], (int32_t)src[columns[i + 4]], (int32_t)src[columns[i + 5]], (int32_t)src[columns[i + 6]], (int32_t)src[columns[i + 7]]) : _mm256_loadu_si256((__m256i *)&src[i]);

		if(_mm256_testc_si256(source, opaque)) {
			for(uint32_t row = 0; row < rows; ++row) {
				_mm256_storeu_si256((__m256i *)&dst[(size_t)row * (uint32_t)stride + i], source);

			}

			continue;

		}

		if(_mm256_testz_si256(source, opaque)) {
			continue;

		}

		__m256i alpha = _mm256_srli_epi32(source, 24);
		__m256i a16 = _mm256_or_si256(alpha, _mm256_slli_epi32(alpha, 16));
		__m256i alpha_lo = _mm256_unpacklo_epi32(a16, a16);
		__m256i alpha_hi = _mm256_unpackhi_epi32(a16, a16);
		__m256i inverse_lo = _mm256_sub_epi16(full16, alpha_lo);
		__m256i inverse_hi = _mm256_sub_epi16(full16, alpha_hi);
		__m256i source_lo = _mm256_add_epi16(_mm256_mullo_epi16(_mm256_unpacklo_epi8(source, zero), alpha_lo), round);
		__m256i source_hi = _mm256_add_epi16(_mm256_mullo_epi16(_mm256_unpackhi_epi8(source, zero), alpha_hi), round);
		__m256i skip = _mm256_cmpeq_epi32(alpha, zero);

		for(uint32_t row = 0; row < rows; ++row) {
			uint32_t *target = &dst[(size_t)row * (uint32_t)stride + i];
			__m256i destination = _mm256_loadu_si256((__m256i *)target);
			__m256i lo = _mm256_add_epi16(source_lo, _mm256_mullo_epi16(_mm256_unpacklo_epi8(destination, zero), inverse_lo));
			__m256i hi = _mm256_add_epi16(source_hi, _mm256_mullo_epi16(_mm256_unpackhi_epi8(destination, zero), inverse_hi));

			lo = _mm256_mulhi_epu16(lo, divide);
			hi = _mm256_mulhi_epu16(hi, divide);
			__m256i result = _mm256_or_si256(_mm256_packus_epi16(lo, hi), opaque);

			result = _mm256_or_si256(_mm256_and_si256(skip, destination), _mm256_andnot_si256(skip, result));
			_mm256_storeu_si256((__m256i *)target, result);

		}

	}

	if(!columns && rows == 1) {
		blend_image_row_sse2(dst + i, src + i, count - i);

	} else {
		blend_image_rows_sse2(dst + i, columns ? src : src + i, columns ? columns + i : NULL, count - i, rows, stride);

	}

}

// [=]===^=[ blend_image_rows_avx2 ]==========================================================[=]
__attribute__((target("avx2")))
static void blend_image_rows_avx2(uint32_t *dst, uint32_t *src, uint32_t *columns, uint32_t count, uint32_t rows, int32_t stride) {
	if(rows == 1) {
		blend_image_rows_avx2_impl(dst, src, columns, count, 1, stride);

	} else {
		blend_image_rows_avx2_impl(dst, src, columns, count, rows, stride);

	}
}

// [=]===^=[ blend_image_row_avx2 ]==========================================================[=]
__attribute__((target("avx2")))
static void blend_image_row_avx2(uint32_t *dst, uint32_t *src, uint32_t count) {
	blend_image_rows_avx2_impl(dst, src, NULL, count, 1, 0);

}

typedef void (*fn_fill_pixels)(uint32_t *, uint32_t, uint32_t);
typedef void (*fn_blend_glyph)(uint32_t *, int32_t, uint8_t *, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t);
typedef void (*fn_blend_icon_row)(uint32_t *, uint32_t *, int32_t, int32_t, int32_t);

static void fill_pixels_resolve(uint32_t *dst, uint32_t count, uint32_t color);

// Dispatch pointers
static fn_fill_pixels fill_pixels = fill_pixels_resolve;
static fn_blend_glyph blend_glyph = blend_glyph_sse2;
static fn_blend_icon_row blend_icon_row = blend_icon_row_sse2;
static void (*blend_image_row)(uint32_t *dst, uint32_t *src, uint32_t count) = blend_image_row_sse2;
static void (*blend_image_rows)(uint32_t *dst, uint32_t *src, uint32_t *columns, uint32_t count, uint32_t rows, int32_t stride) = blend_image_rows_sse2;
static uint32_t image_columns[256];

#define MKGUI_IMAGE_ROW_BATCH 8

// [=]===^=[ fill_pixels_resolve ]===================================[=]
static void fill_pixels_resolve(uint32_t *dst, uint32_t count, uint32_t color) {
	detect_cpu();

	if(cpu_has_avx2) {
		fill_pixels = fill_pixels_avx2;
		blend_glyph = blend_glyph_avx2;
		blend_icon_row = blend_icon_row_avx2;
		blend_image_rows = blend_image_rows_avx2;
		blend_image_row = blend_image_row_avx2;

	} else {
		fill_pixels = fill_pixels_sse2;

	}

	fill_pixels(dst, count, color);

}

// ---------------------------------------------------------------------------
// Drawing primitives
// ---------------------------------------------------------------------------

// [=]===^=[ blend_pixel ]========================================[=]
static inline uint32_t blend_pixel(uint32_t dst, uint32_t color, uint8_t alpha) {
	if(alpha == 255) {
		return color;
	}
	uint32_t a = alpha;
	uint32_t ia = 255 - a;
	uint32_t rb_src = color & 0x00ff00ff;
	uint32_t g_src = color & 0x0000ff00;
	uint32_t rb_dst = dst & 0x00ff00ff;
	uint32_t g_dst = dst & 0x0000ff00;
	uint32_t rb = (rb_src * a + rb_dst * ia + 0x00800080);
	rb = ((rb + ((rb >> 8) & 0x00ff00ff)) >> 8) & 0x00ff00ff;
	uint32_t g = (g_src * a + g_dst * ia + 0x00008000);
	g = ((g + ((g >> 8) & 0x0000ff00)) >> 8) & 0x0000ff00;
	return 0xff000000 | rb | g;
}

// [=]===^=[ disabled_blend ]====================================[=]
// Blend fg toward bg by MKGUI_DISABLED_BLEND when disabled, else fg unchanged.
// Label text is NOT blended (widgets use theme.text_disabled directly) so it stays legible.
static inline uint32_t disabled_blend(uint32_t fg, uint32_t bg, uint32_t disabled) {
	if(!disabled) {
		return fg;
	}
	return blend_pixel(fg, bg, (uint8_t)(MKGUI_DISABLED_BLEND * 255.0f + 0.5f));
}

static int32_t render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2;

// [=]===^=[ draw_image_pixels ]======================================================================[=]
// Limit vertical reuse to avoid L1 set conflicts with large row strides.
static void draw_image_pixels(uint32_t *pixels, int32_t bw, int32_t bh, uint32_t *source, int32_t sw, int32_t sh, int32_t x, int32_t y, int32_t w, int32_t h, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2) {
	if(w <= 0 || h <= 0) {
		return;

	}

	int32_t left = x > cx1 ? x : cx1;
	int32_t top = y > cy1 ? y : cy1;
	int32_t right = x + w < cx2 ? x + w : cx2;
	int32_t bottom = y + h < cy2 ? y + h : cy2;

	if(left < 0) {
		left = 0;

	}

	if(top < 0) {
		top = 0;

	}

	if(right > bw) {
		right = bw;

	}

	if(bottom > bh) {
		bottom = bh;

	}

	if(left < render_clip_x1) {
		left = render_clip_x1;

	}

	if(top < render_clip_y1) {
		top = render_clip_y1;

	}

	if(right > render_clip_x2) {
		right = render_clip_x2;

	}

	if(bottom > render_clip_y2) {
		bottom = render_clip_y2;

	}

	if(left >= right || top >= bottom) {
		return;

	}

	if(sw == w && sh >= h) {
		for(int32_t py = top; py < bottom; ++py) {
			int32_t sy = sh == h ? py - y : (int32_t)((int64_t)(py - y) * sh / h);

			blend_image_row(&pixels[py * bw + left], &source[sy * sw + left - x], (uint32_t)(right - left));

		}

		return;

	}

	if(sw == w) {
		for(int32_t py = top; py < bottom;) {
			int32_t sy = (int32_t)((int64_t)(py - y) * sh / h);
			int32_t end = y + (int32_t)(((int64_t)(sy + 1) * h + sh - 1) / sh);

			if(end - py > MKGUI_IMAGE_ROW_BATCH) {
				end = py + MKGUI_IMAGE_ROW_BATCH;

			}

			if(end > bottom) {
				end = bottom;

			}

			blend_image_rows(&pixels[py * bw + left], &source[sy * sw + left - x], NULL, (uint32_t)(right - left), (uint32_t)(end - py), bw);
			py = end;

		}

		return;

	}

	int32_t step = sw / w;
	int32_t remainder = sw % w;
	int64_t start = (int64_t)(left - x) * sw;
	int32_t sx = (int32_t)(start / w);
	int32_t carry = (int32_t)(start % w);

	for(int32_t px = left; px < right;) {
		uint32_t count = (uint32_t)(right - px);

		if(count > sizeof(image_columns) / sizeof(image_columns[0])) {
			count = sizeof(image_columns) / sizeof(image_columns[0]);

		}

		for(uint32_t i = 0; i < count; ++i) {
			image_columns[i] = (uint32_t)sx;
			sx += step;
			carry += remainder;

			if(carry >= w) {
				carry -= w;
				++sx;

			}
		}

		for(int32_t py = top; py < bottom;) {
			int32_t sy = (int32_t)((int64_t)(py - y) * sh / h);
			int32_t end = y + (int32_t)(((int64_t)(sy + 1) * h + sh - 1) / sh);
			uint32_t *row = source + sy * sw;

			if(end - py > MKGUI_IMAGE_ROW_BATCH) {
				end = py + MKGUI_IMAGE_ROW_BATCH;

			}

			if(end > bottom) {
				end = bottom;

			}

			blend_image_rows(&pixels[py * bw + px], row, image_columns, count, (uint32_t)(end - py), bw);
			py = end;

		}

		px += (int32_t)count;

	}
}

// [=]===^=[ draw_image_pixels_cached ]========================================================[=]
static void draw_image_pixels_cached(uint32_t *pixels, int32_t bw, int32_t bh, uint32_t *source, int32_t sw, int32_t sh, int32_t x, int32_t y, int32_t w, int32_t h, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2, uint32_t identity, uint64_t version) {
#ifdef MKWIN_OPENGL
	if(gpu_active && pixels == gpu_active->surface->pixels) {
		struct mkgui_gpu_image *texture = gpu_image(source, identity, version, source, sw, sh, GL_BGRA);

		if(texture) {
			gpu_quad(x, y, w, h, 0xffffffff, 255, 9, 0, 0, 0, 0, 0, 0, texture, cx1 > render_clip_x1 ? cx1 : render_clip_x1, cy1 > render_clip_y1 ? cy1 : render_clip_y1, cx2 < render_clip_x2 ? cx2 : render_clip_x2, cy2 < render_clip_y2 ? cy2 : render_clip_y2);

		}

		return;

	}
#endif

	draw_image_pixels(pixels, bw, bh, source, sw, sh, x, y, w, h, cx1, cy1, cx2, cy2);

}

// [=]===^=[ draw_pixel ]========================================[=]
static void draw_pixel(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, uint32_t color) {
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(x, y, 1, 1, color, 255, 0, 0, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	if(x >= 0 && x < bw && y >= 0 && y < bh && x >= render_clip_x1 && x < render_clip_x2 && y >= render_clip_y1 && y < render_clip_y2) {
		buf[y * bw + x] = color;

	}
}

// [=]===^=[ draw_rect_fill ]====================================[=]
static void draw_rect_fill(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(x, y, w, h, color, 255, 0, 0, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	int32_t x0 = x < 0 ? 0 : x;
	int32_t y0 = y < 0 ? 0 : y;
	int32_t x1 = (x + w) > bw ? bw : (x + w);
	int32_t y1 = (y + h) > bh ? bh : (y + h);

	if(x0 < render_clip_x1) {
		x0 = render_clip_x1;

	}

	if(y0 < render_clip_y1) {
		y0 = render_clip_y1;

	}

	if(x1 > render_clip_x2) {
		x1 = render_clip_x2;

	}

	if(y1 > render_clip_y2) {
		y1 = render_clip_y2;

	}

	int32_t span = x1 - x0;

	if(span <= 0 || y0 >= y1) {
		return;

	}

	if(x0 == 0 && x1 == bw) {
		fill_pixels(&buf[y0 * bw], (uint32_t)(y1 - y0) * (uint32_t)bw, color);
		return;

	}

	for(int32_t row = y0; row < y1; ++row) {
		fill_pixels(&buf[row * bw + x0], (uint32_t)span, color);

	}
}

#define MKGUI_MAX_CORNER_RADIUS 48

static uint8_t rounded_coverage[MKGUI_MAX_CORNER_RADIUS + 1][MKGUI_MAX_CORNER_RADIUS][MKGUI_MAX_CORNER_RADIUS];
static uint8_t rounded_inset[MKGUI_MAX_CORNER_RADIUS + 1][MKGUI_MAX_CORNER_RADIUS];

// [=]===^=[ corner_coverage ]=====================================[=]
static uint32_t corner_coverage(int32_t col, int32_t crow, int32_t radius) {
	int32_t r8 = 8 * radius;
	int32_t r8sq = r8 * r8;
	int32_t base_dx8 = 8 * radius - 8 * col;
	int32_t base_dy8 = 8 * radius - 8 * crow;
	uint32_t count = 0;
#if defined(__SSE2__)
	__m128i dx_base = _mm_set_epi32(base_dx8 - 7, base_dx8 - 5, base_dx8 - 3, base_dx8 - 1);
	for(uint32_t sy = 0; sy < 4; ++sy) {
		int32_t dy8 = base_dy8 - 2 * (int32_t)sy - 1;
		int32_t remain = r8sq - dy8 * dy8;
		if(remain < 0) {
			continue;
		}
		__m128i rem = _mm_set1_epi32(remain);
		__m128i dx_lo = _mm_and_si128(dx_base, _mm_set1_epi32(0x0000ffff));
		__m128i dx2 = _mm_madd_epi16(dx_lo, dx_lo);
		__m128i cmp = _mm_or_si128(_mm_cmplt_epi32(dx2, rem), _mm_cmpeq_epi32(dx2, rem));
		count += (uint32_t)__builtin_popcount((uint32_t)_mm_movemask_epi8(cmp)) / 4;
	}
#else
	for(uint32_t sy = 0; sy < 4; ++sy) {
		int32_t dy8 = base_dy8 - 2 * (int32_t)sy - 1;
		int32_t remain = r8sq - dy8 * dy8;
		if(remain < 0) {
			continue;
		}
		for(uint32_t sx = 0; sx < 4; ++sx) {
			int32_t dx8 = base_dx8 - 2 * (int32_t)sx - 1;
			if(dx8 * dx8 <= remain) {
				++count;
			}
		}
	}
#endif
	return count;
}

// [=]===^=[ rounded_rect_init ]===================================[=]
static void rounded_rect_init(void) {
	for(int32_t radius = 1; radius <= MKGUI_MAX_CORNER_RADIUS; ++radius) {
		for(int32_t row = 0; row < radius; ++row) {
			int32_t dy = 2 * (radius - row) - 1;
			int32_t r2x4 = 4 * radius * radius;
			uint8_t inset = 0;
			for(int32_t col = 0; col < radius; ++col) {
				rounded_coverage[radius][row][col] = (uint8_t)corner_coverage(col, row, radius);
				int32_t dx = 2 * (radius - col) - 1;
				if(dx * dx + dy * dy > r2x4) {
					inset = (uint8_t)(col + 1);
				}
			}
			rounded_inset[radius][row] = inset;
		}
	}
}

// [=]===^=[ fill_span_clipped ]===================================[=]
static void fill_span_clipped(uint32_t *buf, int32_t bw, int32_t py, int32_t left, int32_t right, uint32_t color) {
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(left, py, right - left, 1, color, 255, 0, 0, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	if(left < 0) {
		left = 0;

	}

	if(left < render_clip_x1) {
		left = render_clip_x1;

	}

	if(right > bw) {
		right = bw;

	}

	if(right > render_clip_x2) {
		right = render_clip_x2;

	}

	if(left < right) {
		fill_pixels(&buf[py * bw + left], (uint32_t)(right - left), color);

	}
}

// [=]===^=[ draw_rounded_rect_fill ]==============================[=]
static void draw_rounded_rect_fill(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, int32_t radius) {
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		int32_t r = radius < 0 ? 0 : radius;

		r = r > w / 2 ? w / 2 : r;
		r = r > h / 2 ? h / 2 : r;
		r = r > MKGUI_MAX_CORNER_RADIUS ? MKGUI_MAX_CORNER_RADIUS : r;
		gpu_quad(x, y, w, h, color, 255, 2, r, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	if(w <= 0 || h <= 0) {
		return;

	}

	if(radius < 0) {
		radius = 0;

	}

	if(radius > w / 2) {
		radius = w / 2;

	}

	if(radius > h / 2) {
		radius = h / 2;

	}

	if(radius > MKGUI_MAX_CORNER_RADIUS) {
		radius = MKGUI_MAX_CORNER_RADIUS;

	}

	for(uint32_t row = 0; row < (uint32_t)h; ++row) {
		int32_t py = y + (int32_t)row;

		if(py < 0 || py >= bh || py < render_clip_y1 || py >= render_clip_y2) {
			continue;

		}

		int32_t crow = -1;

		if((int32_t)row < radius) {
			crow = (int32_t)row;

		} else if((int32_t)row >= h - radius) {
			crow = h - 1 - (int32_t)row;

		}

		if(crow >= 0 && radius > 0) {
			uint32_t *rowp = &buf[py * bw];

			for(uint32_t col = 0; col < (uint32_t)radius; ++col) {
				uint32_t cov = rounded_coverage[radius][crow][col];

				if(cov == 0) {
					continue;

				}

				int32_t pl = x + (int32_t)col;
				int32_t pr = x + w - 1 - (int32_t)col;

				if(cov >= 16) {
					if(pl >= 0 && pl < bw && pl >= render_clip_x1 && pl < render_clip_x2) {
						rowp[pl] = color;

					}

					if(pr >= 0 && pr < bw && pr != pl && pr >= render_clip_x1 && pr < render_clip_x2) {
						rowp[pr] = color;

					}
				} else {
					uint8_t alpha = (uint8_t)(cov * 255 / 16);

					if(pl >= 0 && pl < bw && pl >= render_clip_x1 && pl < render_clip_x2) {
						rowp[pl] = blend_pixel(rowp[pl], color, alpha);

					}

					if(pr >= 0 && pr < bw && pr != pl && pr >= render_clip_x1 && pr < render_clip_x2) {
						rowp[pr] = blend_pixel(rowp[pr], color, alpha);

					}
				}
			}

			fill_span_clipped(buf, bw, py, x + radius, x + w - radius, color);

		} else {
			fill_span_clipped(buf, bw, py, x, x + w, color);

		}
	}
}

// [=]===^=[ draw_rounded_rect ]===================================[=]
static void draw_rounded_rect(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t fill, uint32_t border, int32_t radius) {
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		int32_t r = radius < 0 ? 0 : radius;

		r = r > w / 2 ? w / 2 : r;
		r = r > h / 2 ? h / 2 : r;
		r = r > MKGUI_MAX_CORNER_RADIUS ? MKGUI_MAX_CORNER_RADIUS : r;
		gpu_quad(x, y, w, h, border, 255, 2, r, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		r = radius > 1 ? radius - 1 : 0;
		r = r > (w - 2) / 2 ? (w - 2) / 2 : r;
		r = r > (h - 2) / 2 ? (h - 2) / 2 : r;
		r = r > MKGUI_MAX_CORNER_RADIUS ? MKGUI_MAX_CORNER_RADIUS : r;
		gpu_quad(x + 1, y + 1, w - 2, h - 2, fill, 255, 2, r, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	if(w <= 0 || h <= 0) {
		return;

	}

	int32_t outer_r = radius;

	if(outer_r < 0) {
		outer_r = 0;

	}

	if(outer_r > w / 2) {
		outer_r = w / 2;

	}

	if(outer_r > h / 2) {
		outer_r = h / 2;

	}

	if(outer_r > MKGUI_MAX_CORNER_RADIUS) {
		outer_r = MKGUI_MAX_CORNER_RADIUS;

	}

	int32_t inner_w = w - 2;
	int32_t inner_h = h - 2;
	int32_t inner_r = radius > 1 ? radius - 1 : 0;

	if(inner_r > inner_w / 2) {
		inner_r = inner_w / 2;

	}

	if(inner_r > inner_h / 2) {
		inner_r = inner_h / 2;

	}

	if(inner_r > MKGUI_MAX_CORNER_RADIUS) {
		inner_r = MKGUI_MAX_CORNER_RADIUS;

	}

	int32_t edge = outer_r;

	if(inner_w > 0 && inner_h > 0 && inner_r + 1 > edge) {
		edge = inner_r + 1;

	}

	for(int32_t row = 0; row < h; ++row) {
		int32_t py = y + row;

		if(py < 0 || py >= bh || py < render_clip_y1 || py >= render_clip_y2) {
			continue;

		}

		int32_t outer_crow = -1;

		if(row < outer_r) {
			outer_crow = row;

		} else if(row >= h - outer_r) {
			outer_crow = h - 1 - row;

		}

		uint32_t inner_row = row > 0 && row < h - 1 && inner_w > 0 && inner_h > 0;
		int32_t inner_crow = -1;

		if(inner_row) {
			int32_t ir = row - 1;

			if(ir < inner_r) {
				inner_crow = ir;

			} else if(ir >= inner_h - inner_r) {
				inner_crow = inner_h - 1 - ir;

			}
		}

		uint32_t *rowp = &buf[py * bw];

		for(int32_t col = 0; col < edge; ++col) {
			uint32_t outer_cov = outer_crow >= 0 && col < outer_r ? rounded_coverage[outer_r][outer_crow][col] : 16;
			uint32_t inner_cov = 0;

			if(inner_row && col > 0) {
				int32_t inner_col = col - 1;

				inner_cov = inner_crow >= 0 && inner_col < inner_r ? rounded_coverage[inner_r][inner_crow][inner_col] : 16;

			}

			int32_t pl = x + col;
			int32_t pr = x + w - 1 - col;

			if(pl >= 0 && pl < bw && pl >= render_clip_x1 && pl < render_clip_x2) {
				uint32_t pixel = rowp[pl];

				if(outer_cov > 0) {
					pixel = blend_pixel(pixel, border, (uint8_t)(outer_cov * 255 / 16));

				}

				if(inner_cov > 0) {
					pixel = blend_pixel(pixel, fill, (uint8_t)(inner_cov * 255 / 16));

				}

				rowp[pl] = pixel;

			}

			if(pr >= 0 && pr < bw && pr != pl && pr >= render_clip_x1 && pr < render_clip_x2) {
				uint32_t pixel = rowp[pr];

				if(outer_cov > 0) {
					pixel = blend_pixel(pixel, border, (uint8_t)(outer_cov * 255 / 16));

				}

				if(inner_cov > 0) {
					pixel = blend_pixel(pixel, fill, (uint8_t)(inner_cov * 255 / 16));

				}

				rowp[pr] = pixel;

			}
		}

		fill_span_clipped(buf, bw, py, x + edge, x + w - edge, inner_row ? fill : border);

	}
}

// [=]===^=[ shade_color ]=========================================[=]
static inline uint32_t shade_color(uint32_t color, int32_t amount) {
	int32_t r = (int32_t)((color >> 16) & 0xff) + amount;
	int32_t g = (int32_t)((color >> 8) & 0xff) + amount;
	int32_t b = (int32_t)(color & 0xff) + amount;
	if(r < 0) {
		r = 0;

	} else if(r > 255) {
		r = 255;
	}

	if(g < 0) {
		g = 0;

	} else if(g > 255) {
		g = 255;
	}

	if(b < 0) {
		b = 0;

	} else if(b > 255) {
		b = 255;
	}
	return 0xff000000 | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

// [=]===^=[ draw_hline ]========================================[=]
static inline void draw_hline(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, uint32_t color) {
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(x, y, w, 1, color, 255, 0, 0, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	if(y < 0 || y >= bh || y < render_clip_y1 || y >= render_clip_y2) {
		return;

	}

	int32_t x0 = x < 0 ? 0 : x;
	int32_t x1 = (x + w) > bw ? bw : (x + w);

	if(x0 < render_clip_x1) {
		x0 = render_clip_x1;

	}

	if(x1 > render_clip_x2) {
		x1 = render_clip_x2;

	}

	int32_t cnt = x1 - x0;

	if(cnt > 0) {
		fill_pixels(&buf[y * bw + x0], (uint32_t)cnt, color);

	}
}

// [=]===^=[ draw_vline ]========================================[=]
static inline void draw_vline(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t h, uint32_t color) {
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(x, y, 1, h, color, 255, 0, 0, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	if(x < 0 || x >= bw || x < render_clip_x1 || x >= render_clip_x2) {
		return;

	}

	int32_t y0 = y < 0 ? 0 : y;
	int32_t y1 = (y + h) > bh ? bh : (y + h);

	if(y0 < render_clip_y1) {
		y0 = render_clip_y1;

	}

	if(y1 > render_clip_y2) {
		y1 = render_clip_y2;

	}

	for(int32_t i = y0; i < y1; ++i) {
		buf[i * bw + x] = color;

	}
}

// [=]===^=[ draw_aa_line ]========================================[=]
static void draw_aa_line(uint32_t *buf, int32_t bw, int32_t bh, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color, int32_t thickness) {
	int32_t dx = x1 - x0;
	int32_t dy = y1 - y0;
	int32_t steps = dx > 0 ? dx : -dx;
	int32_t ady = dy > 0 ? dy : -dy;

	if(ady > steps) {
		steps = ady;

	}

	if(steps == 0) {
		return;

	}

	int32_t half = thickness * 4;
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		int32_t left = (x0 < x1 ? x0 : x1) - thickness;
		int32_t top = (y0 < y1 ? y0 : y1) - thickness;
		int32_t right = (x0 > x1 ? x0 : x1) + thickness + 1;
		int32_t bottom = (y0 > y1 ? y0 : y1) + thickness + 1;

		gpu_quad(left, top, right - left, bottom - top, color, 255, 12, (x0 - left), (y0 - top), dx, dy, steps, half, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	for(uint32_t i = 0; i <= (uint32_t)(steps * 8); ++i) {
		int32_t cx8 = x0 * 8 + dx * (int32_t)i / steps;
		int32_t cy8 = y0 * 8 + dy * (int32_t)i / steps;
		int32_t px_lo = (cx8 - half) >> 3;
		int32_t px_hi = (cx8 + half) >> 3;
		int32_t py_lo = (cy8 - half) >> 3;
		int32_t py_hi = (cy8 + half) >> 3;

		if(py_lo < render_clip_y1) {
			py_lo = render_clip_y1;

		}

		if(py_hi >= render_clip_y2) {
			py_hi = render_clip_y2 - 1;

		}

		if(px_lo < render_clip_x1) {
			px_lo = render_clip_x1;

		}

		if(px_hi >= render_clip_x2) {
			px_hi = render_clip_x2 - 1;

		}

		if(py_lo < 0) {
			py_lo = 0;

		}

		if(py_hi >= bh) {
			py_hi = bh - 1;

		}

		if(px_lo < 0) {
			px_lo = 0;

		}

		if(px_hi >= bw) {
			px_hi = bw - 1;

		}

		for(int32_t py = py_lo; py <= py_hi; ++py) {
			for(int32_t px = px_lo; px <= px_hi; ++px) {
				int32_t ddx = px * 8 + 4 - cx8;
				int32_t ddy = py * 8 + 4 - cy8;
				int32_t dist2 = ddx * ddx + ddy * ddy;
				int32_t r8 = half;

				if(dist2 >= r8 * r8) {
					continue;

				}

				int32_t ri = r8 - 8;

				if(ri < 0) {
					ri = 0;

				}

				uint32_t a;

				if(dist2 <= ri * ri) {
					a = 255;

				} else {
					int32_t edge = r8 * r8 - ri * ri;
					int32_t d = r8 * r8 - dist2;

					a = (uint32_t)(d * 255 / edge);

					if(a > 255) {
						a = 255;

					}
				}

				uint32_t *dst = &buf[py * bw + px];
				uint32_t existing_a = (*dst >> 24) & 0xff;

				if(a > existing_a || *dst == buf[py * bw + px]) {
					*dst = blend_pixel(*dst, color, (uint8_t)a);

				}
			}
		}
	}
}

// [=]===^=[ draw_triangle_aa ]====================================[=]
static void draw_triangle_aa(uint32_t *buf, int32_t bw, int32_t bh, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color) {
	int32_t tmp;

	if(y0 > y1) {
		tmp = x0;
		x0 = x1;
		x1 = tmp;
		tmp = y0;
		y0 = y1;
		y1 = tmp;

	}

	if(y0 > y2) {
		tmp = x0;
		x0 = x2;
		x2 = tmp;
		tmp = y0;
		y0 = y2;
		y2 = tmp;

	}

	if(y1 > y2) {
		tmp = x1;
		x1 = x2;
		x2 = tmp;
		tmp = y1;
		y1 = y2;
		y2 = tmp;

	}

	if(y0 == y2) {
		return;

	}

	int32_t min_x = x0 < x1 ? x0 : x1;

	if(x2 < min_x) {
		min_x = x2;

	}

	int32_t max_x = x0 > x1 ? x0 : x1;

	if(x2 > max_x) {
		max_x = x2;

	}

	int32_t span = max_x - min_x + 2;

	if(span > 256) {
		span = 256;

	}

	int32_t min_y = y0 < render_clip_y1 ? render_clip_y1 : y0;
	int32_t max_y = (y2 + 1) > render_clip_y2 ? render_clip_y2 : (y2 + 1);

	if(min_y < 0) {
		min_y = 0;

	}

	if(max_y > bh) {
		max_y = bh;

	}
#ifdef MKWIN_OPENGL
	if(gpu_active && buf == gpu_active->surface->pixels) {
		gpu_quad(min_x, y0, span, y2 - y0 + 1, color, 255, 4, (x0 - min_x), 0, (x1 - min_x), (y1 - y0), (x2 - min_x), (y2 - y0), NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);
		return;

	}
#endif

	// 4x supersampling in Y (4 subrows per pixel), 8x in X (subpixel edge
	// precision). coverage per pixel accumulates over all 4 subrows; max
	// coverage is 32 (4 rows * 8 subpixel units width)
	int32_t y0_4 = y0 * 4;
	int32_t y1_4 = y1 * 4;
	int32_t y2_4 = y2 * 4;
	int32_t x0_8 = x0 * 8;
	int32_t x1_8 = x1 * 8;
	int32_t x2_8 = x2 * 8;

	for(int32_t sy = min_y; sy < max_y; ++sy) {
		int32_t cov[256];

		memset(cov, 0, (size_t)span * sizeof(int32_t));

		for(uint32_t sub = 0; sub < 4; ++sub) {
			int32_t sy4 = sy * 4 + (int32_t)sub;

			if(sy4 < y0_4 || sy4 >= y2_4) {
				continue;

			}

			int32_t el, er;
			int32_t la = (x2_8 - x0_8) * (sy4 - y0_4) / (y2_4 - y0_4) + x0_8;

			if(sy4 < y1_4) {
				if(y1_4 == y0_4) {
					continue;

				}

				int32_t s = (x1_8 - x0_8) * (sy4 - y0_4) / (y1_4 - y0_4) + x0_8;

				if(s < la) {
					el = s;
					er = la;

				} else {
					el = la;
					er = s;

				}
			} else {
				if(y2_4 == y1_4) {
					continue;

				}

				int32_t s = (x2_8 - x1_8) * (sy4 - y1_4) / (y2_4 - y1_4) + x1_8;

				if(s < la) {
					el = s;
					er = la;

				} else {
					el = la;
					er = s;

				}
			}

			int32_t px_l = el / 8;
			int32_t px_r = (er + 7) / 8;

			if(px_l < min_x) {
				px_l = min_x;

			}

			if(px_r > max_x + 2) {
				px_r = max_x + 2;

			}

			for(int32_t px = px_l; px < px_r; ++px) {
				int32_t ci = px - min_x;

				if(ci < 0 || ci >= span) {
					continue;

				}

				int32_t pl = px * 8;
				int32_t pr = pl + 8;
				int32_t cl = el > pl ? el : pl;
				int32_t cr = er < pr ? er : pr;

				if(cr > cl) {
					cov[ci] += cr - cl;

				}
			}
		}

		for(int32_t ci = 0; ci < span; ++ci) {
			if(cov[ci] <= 0) {
				continue;

			}

			int32_t px = min_x + ci;

			if(px < 0 || px >= bw || px < render_clip_x1 || px >= render_clip_x2) {
				continue;

			}

			uint32_t idx = (uint32_t)(sy * bw + px);
			int32_t alpha = cov[ci] * 255 / 32;

			if(alpha >= 255) {
				buf[idx] = color;

			} else {
				buf[idx] = blend_pixel(buf[idx], color, (uint8_t)alpha);

			}
		}
	}
}

// [=]===^=[ draw_rect_border ]==================================[=]
static void draw_rect_border(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
	draw_hline(buf, bw, bh, x, y, w, color);
	draw_hline(buf, bw, bh, x, y + h - 1, w, color);
	draw_vline(buf, bw, bh, x, y, h, color);
	draw_vline(buf, bw, bh, x + w - 1, y, h, color);
}

// [=]===^=[ draw_rect_dashed ]===================================[=]
static void draw_rect_dashed(uint32_t *buf, int32_t bw, int32_t bh, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, int32_t dash) {
	for(uint32_t i = 0; i < (uint32_t)w; ++i) {
		if(((int32_t)i / dash) & 1) {
			continue;

		}

		int32_t px = x + (int32_t)i;

		if(px >= 0 && px < bw && px >= render_clip_x1 && px < render_clip_x2) {
			if(y >= 0 && y < bh && y >= render_clip_y1 && y < render_clip_y2) {
				draw_pixel(buf, bw, bh, px, y, color);

			}

			int32_t by = y + h - 1;

			if(by >= 0 && by < bh && by >= render_clip_y1 && by < render_clip_y2) {
				draw_pixel(buf, bw, bh, px, by, color);

			}
		}
	}

	for(uint32_t i = 0; i < (uint32_t)h; ++i) {
		if(((int32_t)i / dash) & 1) {
			continue;

		}

		int32_t py = y + (int32_t)i;

		if(py >= 0 && py < bh && py >= render_clip_y1 && py < render_clip_y2) {
			if(x >= 0 && x < bw && x >= render_clip_x1 && x < render_clip_x2) {
				draw_pixel(buf, bw, bh, x, py, color);

			}

			int32_t rx = x + w - 1;

			if(rx >= 0 && rx < bw && rx >= render_clip_x1 && rx < render_clip_x2) {
				draw_pixel(buf, bw, bh, rx, py, color);

			}
		}
	}
}

// [=]===^=[ fill_rect ]=======================================================================[=]
static inline void fill_rect(struct mkgui_window *win, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
	draw_rect_fill(win->pixels, win->win_w, win->win_h, x, y, w, h, color);

}

// [=]===^=[ fill_rounded_rect ]===============================================================[=]
static inline void fill_rounded_rect(struct mkgui_window *win, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, int32_t radius) {
	draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, x, y, w, h, color, radius);

}

// [=]===^=[ draw_line_h ]=====================================================================[=]
static inline void draw_line_h(struct mkgui_window *win, int32_t x, int32_t y, int32_t w, uint32_t color) {
	draw_hline(win->pixels, win->win_w, win->win_h, x, y, w, color);

}

// [=]===^=[ draw_line_v ]=====================================================================[=]
static inline void draw_line_v(struct mkgui_window *win, int32_t x, int32_t y, int32_t h, uint32_t color) {
	draw_vline(win->pixels, win->win_w, win->win_h, x, y, h, color);

}

// [=]===^=[ draw_triangle ]===================================================================[=]
static inline void draw_triangle(struct mkgui_window *win, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t color) {
	draw_triangle_aa(win->pixels, win->win_w, win->win_h, x0, y0, x1, y1, x2, y2, color);

}

// [=]===^=[ draw_line ]=======================================================================[=]
static inline void draw_line(struct mkgui_window *win, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color, int32_t thickness) {
	draw_aa_line(win->pixels, win->win_w, win->win_h, x0, y0, x1, y1, color, thickness);

}

// [=]===^=[ draw_rounded_frame ]==============================================================[=]
static inline void draw_rounded_frame(struct mkgui_window *win, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t fill, uint32_t border, int32_t radius) {
	draw_rounded_rect(win->pixels, win->win_w, win->win_h, x, y, w, h, fill, border, radius);

}

// [=]===^=[ draw_border ]=====================================================================[=]
static inline void draw_border(struct mkgui_window *win, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
	draw_rect_border(win->pixels, win->win_w, win->win_h, x, y, w, h, color);

}

// [=]===^=[ draw_point ]======================================================================[=]
static inline void draw_point(struct mkgui_window *win, int32_t x, int32_t y, uint32_t color) {
	draw_pixel(win->pixels, win->win_w, win->win_h, x, y, color);

}

// [=]===^=[ draw_patch ]==========================================[=]
static void draw_patch(struct mkgui_window *win, uint32_t style, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t fill, uint32_t border) {
	int32_t r = win->theme.corner_radius;
	draw_rounded_frame(win, x, y, w, h, fill, border, r);

	if(w > 2 && h > 2) {
		int32_t inner_r = r > 1 ? r - 1 : 0;
		if(inner_r > MKGUI_MAX_CORNER_RADIUS) {
			inner_r = MKGUI_MAX_CORNER_RADIUS;
		}
		int32_t hl_inset = inner_r > 0 ? rounded_inset[inner_r][0] : 0;
		int32_t hl_y = y + 1;
		if(hl_y >= 0 && hl_y < win->win_h && hl_y >= render_clip_y1 && hl_y < render_clip_y2) {
			uint32_t hl;
			if(style == MKGUI_STYLE_SUNKEN) {
				hl = shade_color(fill, -6);
			} else {
				hl = shade_color(fill, 8);
			}
			fill_span_clipped(win->pixels, win->win_w, hl_y, x + 1 + hl_inset, x + w - 1 - hl_inset, hl);
		}
	}
}

// ---------------------------------------------------------------------------
// Software text renderer
// ---------------------------------------------------------------------------

// [=]===^=[ draw_input_frame ]================================================================[=]
static void draw_input_frame(struct mkgui_window *win, struct mkgui_rect rect, uint32_t disabled, uint32_t focused) {
	uint32_t input_bg = disabled_blend(win->theme.input_bg, win->theme.bg, disabled);
	uint32_t border_color = disabled_blend(focused ? win->theme.highlight : win->theme.widget_border, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_SUNKEN, rect.x, rect.y, rect.w, rect.h, input_bg, border_color);

}

// [=]===^=[ draw_text_sw ]=====================================================================[=]
static void draw_text_sw(struct mkgui_font_instance *font, struct mkgui_text_layout *layout, uint32_t *buf, int32_t bw, int32_t x, int32_t y, uint32_t color, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2, uint32_t start, uint32_t end) {
	for(uint32_t i = 0; i < layout->glyph_count; ++i) {
		struct mkgui_text_glyph *placed = &layout->glyphs[i];

		if(placed->end <= start || placed->start >= end) {
			continue;

		}

		int32_t clip_left = cx1;
		int32_t clip_right = cx2;

		if(start > placed->start || end < placed->end) {
			uint32_t first = text_stop_index(layout, start > placed->start ? start : placed->start);
			uint32_t last = text_stop_index(layout, end < placed->end ? end : placed->end);
			int32_t a = text_pixel(layout->stops[first].after) + x;
			int32_t b = text_pixel(layout->stops[last].before) + x;
			int32_t left = a < b ? a : b;
			int32_t right = a > b ? a : b;

			clip_left = left > clip_left ? left : clip_left;
			clip_right = right < clip_right ? right : clip_right;

		}

		struct mkgui_font_image *image = font_image(font, placed->face, placed->index);

		if(!image) {
			continue;

		}

		struct mkgui_glyph *glyph = &image->glyph;
		int32_t gx = x + text_pixel(placed->x) + glyph->bearing_x;
		int32_t gy = y + font->metrics.ascent + text_pixel(placed->y) - glyph->bearing_y;
		int32_t col0 = clip_left > gx ? clip_left - gx : 0;
		int32_t col1 = clip_right < gx + glyph->width ? clip_right - gx : glyph->width;
		int32_t row0 = cy1 > gy ? cy1 - gy : 0;
		int32_t row1 = cy2 < gy + glyph->height ? cy2 - gy : glyph->height;

		if(col0 < col1 && row0 < row1) {
#ifdef MKWIN_OPENGL
			if(gpu_active && buf == gpu_active->surface->pixels) {
				struct mkgui_gpu_image *texture = gpu_image(image, 0, glyph->raster_serial, font->atlas.base + glyph->atlas_offset, glyph->width, glyph->height, GL_RED);

				if(texture) {
					gpu_quad(gx, gy, glyph->width, glyph->height, color, 255, 1, 0, 0, 0, 0, 0, 0, texture, clip_left, cy1, clip_right, cy2);

				}

				continue;

			}
#endif

			blend_glyph(buf, bw, font->atlas.base + glyph->atlas_offset, glyph->width, row0, row1, col0, col1, gx, gy, color & 0x00ff00ff, color & 0x0000ff00);

		}
	}
}

// ---------------------------------------------------------------------------
// Text command buffer
// ---------------------------------------------------------------------------

struct mkgui_text_cmd {
#ifdef MKWIN_OPENGL
	struct mkgui_gpu_widget *gpu_owner;
#endif
	int32_t x, y;
	int32_t clip_x1, clip_y1, clip_x2, clip_y2;
	struct mkgui_text_layout *layout;
	struct mkgui_font_instance *font;
	uint32_t color;
	uint32_t start;
	uint32_t end;
};

static struct vm_arena text_cmd_arena;
static struct mkgui_text_cmd *text_cmds;
static uint32_t text_cmd_count;

// [=]===^=[ text_cmd_init ]======================================[=]
static uint32_t text_cmd_init(void) {
	rounded_rect_init();
	if(!vm_arena_create(&text_cmd_arena, (size_t)MKGUI_VM_MAX_TEXT_CMDS * sizeof(struct mkgui_text_cmd))) {
		return 0;
	}
	text_cmds = (struct mkgui_text_cmd *)text_cmd_arena.base;
	return 1;
}

// [=]===^=[ text_cmd_clear ]===================================================================[=]
static void text_cmd_clear(void) {
	for(uint32_t i = 0; i < text_cmd_count; ++i) {
		text_layout_release(text_cmds[i].layout);

	}

	text_cmd_count = 0;

}

// [=]===^=[ text_cmd_fini ]====================================================================[=]
static void text_cmd_fini(void) {
	text_cmd_clear();
	vm_arena_destroy(&text_cmd_arena);
	text_cmds = NULL;

}

// [=]===^=[ push_text_layout_clip ]============================================================[=]
static void push_text_layout_clip(int32_t x, int32_t y, struct mkgui_font_instance *font, struct mkgui_text_layout *layout, uint32_t color, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2) {
	if(text_cmd_count >= MKGUI_VM_MAX_TEXT_CMDS || !vm_arena_ensure(&text_cmd_arena, (size_t)(text_cmd_count + 1) * sizeof(struct mkgui_text_cmd))) {
		return;

	}

	cx1 = cx1 > render_clip_x1 ? cx1 : render_clip_x1;
	cy1 = cy1 > render_clip_y1 ? cy1 : render_clip_y1;
	cx2 = cx2 < render_clip_x2 ? cx2 : render_clip_x2;
	cy2 = cy2 < render_clip_y2 ? cy2 : render_clip_y2;

	if(cx1 >= cx2 || cy1 >= cy2) {
		return;

	}

	struct mkgui_text_cmd *cmd = &text_cmds[text_cmd_count++];
#ifdef MKWIN_OPENGL
	cmd->gpu_owner = gpu_active ? gpu_active->owner : NULL;
#endif
	cmd->x = x;
	cmd->y = y;
	cmd->clip_x1 = cx1;
	cmd->clip_y1 = cy1;
	cmd->clip_x2 = cx2;
	cmd->clip_y2 = cy2;
	cmd->color = color;
	cmd->font = font;
	cmd->start = 0;
	cmd->end = layout->length;
	cmd->layout = layout;
	++layout->references;

}

// [=]===^=[ push_text_layout_span ]============================================================[=]
static void push_text_layout_span(int32_t x, int32_t y, struct mkgui_font_instance *font, struct mkgui_text_layout *layout, uint32_t start, uint32_t end, uint32_t color, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2) {
	if(start < end) {
		uint32_t previous = text_cmd_count;
		push_text_layout_clip(x, y, font, layout, color, cx1, cy1, cx2, cy2);

		if(text_cmd_count > previous) {
			text_cmds[previous].start = start;
			text_cmds[previous].end = end;

		}
	}
}

// [=]===^=[ push_text_clip_n ]=================================================================[=]
static void push_text_clip_n(int32_t x, int32_t y, char *text, uint32_t length, uint32_t color, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2) {
	struct mkgui_text_layout *layout = text_font ? text_layout_acquire(text_font, text, length) : NULL;

	if(layout) {
		push_text_layout_clip(x, y, text_font, layout, color, cx1, cy1, cx2, cy2);
		text_layout_release(layout);

	}
}

// [=]===^=[ push_text_clip ]===================================================================[=]
static void push_text_clip(int32_t x, int32_t y, char *text, uint32_t color, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2) {
	push_text_clip_n(x, y, text, (uint32_t)strlen(text), color, cx1, cy1, cx2, cy2);

}

// [=]===^=[ draw_caption ]====================================================================[=]
static void draw_caption(struct mkgui_window *win, struct mkgui_widget *w, struct mkgui_rect rect, int32_t x) {
	int32_t y = rect.y + (rect.h - win->font_height) / 2;
	uint32_t color = (w->flags & MKGUI_DISABLED) ? win->theme.text_disabled : win->theme.text;
	push_text_clip(x, y, w->label, color, rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);

}

// [=]===^=[ push_text ]========================================================================[=]
static void push_text(int32_t x, int32_t y, char *text, uint32_t color) {
	push_text_clip(x, y, text, color, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);

}

// [=]===^=[ text_span_next ]===================================================================[=]
static uint32_t text_span_next(struct mkgui_text_layout *layout, uint32_t start, uint32_t end, uint32_t *position, int32_t *left, int32_t *right) {
	uint32_t found = 0;

	while(*position + 1 < layout->stop_count) {
		uint32_t i = (*position)++;
		struct mkgui_text_stop *first = &layout->stops[i];
		struct mkgui_text_stop *last = &layout->stops[i + 1];

		if(first->offset >= end || last->offset <= start) {
			continue;

		}

		int32_t a = first->after;
		int32_t b = last->before;
		int32_t x1 = (a < b ? a : b) / 64;
		int32_t x2 = ((a > b ? a : b) + 63) / 64;

		if(x1 >= x2) {
			continue;

		}

		if(found && (x1 > *right || x2 < *left)) {
			--*position;
			break;

		}

		*left = !found || x1 < *left ? x1 : *left;
		*right = !found || x2 > *right ? x2 : *right;
		found = 1;

	}

	return found;

}

// [=]===^=[ push_text_span_clip_n ]============================================================[=]
static void push_text_span_clip_n(int32_t x, int32_t y, char *text, uint32_t length, uint32_t start, uint32_t end, uint32_t color, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2) {
	struct mkgui_text_layout *layout = text_font ? text_layout_acquire(text_font, text, length) : NULL;

	if(layout) {
		push_text_layout_span(x, y, text_font, layout, start, end, color, cx1, cy1, cx2, cy2);
		text_layout_release(layout);

	}
}

// [=]===^=[ draw_text_background ]=============================================================[=]
static void draw_text_background(struct mkgui_window *win, int32_t x, int32_t y, int32_t height, struct mkgui_text_layout *layout, uint32_t start, uint32_t end, uint32_t color, int32_t cx1, int32_t cx2) {
	uint32_t position = 0;
	int32_t left = 0;
	int32_t right = 0;

	while(text_span_next(layout, start, end, &position, &left, &right)) {
		int32_t clip_left = x + left > cx1 ? x + left : cx1;
		int32_t clip_right = x + right < cx2 ? x + right : cx2;

		if(clip_left < clip_right) {
			fill_rect(win, clip_left, y, clip_right - clip_left, height, color);

		}
	}
}

// [=]===^=[ draw_text_background_n ]===========================================================[=]
static void draw_text_background_n(struct mkgui_window *win, int32_t x, int32_t y, int32_t height, char *text, uint32_t length, uint32_t start, uint32_t end, uint32_t color, int32_t cx1, int32_t cx2) {
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);

	if(layout) {
		draw_text_background(win, x, y, height, layout, start, end, color, cx1, cx2);
		text_layout_release(layout);

	}
}

// [=]===^=[ clip_intersect ]=====================================[=]
static void clip_intersect(int32_t *x1, int32_t *y1, int32_t *x2, int32_t *y2, int32_t bx1, int32_t by1, int32_t bx2, int32_t by2) {
	if(*x1 < bx1) {
		*x1 = bx1;
	}

	if(*y1 < by1) {
		*y1 = by1;
	}

	if(*x2 > bx2) {
		*x2 = bx2;
	}

	if(*y2 > by2) {
		*y2 = by2;
	}
}

// [=]===^=[ clip_save ]=======================================================================[=]
static struct mkgui_clip clip_save(void) {
	return (struct mkgui_clip){ render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2 };

}

// [=]===^=[ clip_push ]=======================================================================[=]
static struct mkgui_clip clip_push(int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
	struct mkgui_clip saved = clip_save();
	clip_intersect(&render_clip_x1, &render_clip_y1, &render_clip_x2, &render_clip_y2, x1, y1, x2, y2);
	return saved;

}

// [=]===^=[ clip_restore ]====================================================================[=]
static void clip_restore(struct mkgui_clip saved) {
	render_clip_x1 = saved.x1;
	render_clip_y1 = saved.y1;
	render_clip_x2 = saved.x2;
	render_clip_y2 = saved.y2;

}

// [=]===^=[ flush_text_to ]======================================[=]
// Text commands are queued in screen coords; ox/oy translate to the target buffer's local space (framebuffer or popup).
static void flush_text_to(struct mkgui_window *win, uint32_t *buf, int32_t bw, int32_t bh, int32_t ox, int32_t oy) {
	for(uint32_t i = 0; i < text_cmd_count; ++i) {
		struct mkgui_text_cmd *cmd = &text_cmds[i];
		int32_t cx1 = cmd->clip_x1 - ox, cy1 = cmd->clip_y1 - oy;
		int32_t cx2 = cmd->clip_x2 - ox, cy2 = cmd->clip_y2 - oy;

		clip_intersect(&cx1, &cy1, &cx2, &cy2, 0, 0, bw, bh);

		if(cx1 >= cx2 || cy1 >= cy2) {
			text_layout_release(cmd->layout);
			continue;

		}
#ifdef MKWIN_OPENGL
		struct mkgui_gpu_ranges *previous_capture = gpu_active ? gpu_active->capture : NULL;

		if(gpu_active && cmd->gpu_owner) {
			gpu_active->capture = &cmd->gpu_owner->text;
			gpu_active->batch_page = NULL;

		}
#endif
		draw_text_sw(cmd->font, cmd->layout, buf, bw, cmd->x - ox, cmd->y - oy, cmd->color, cx1, cy1, cx2, cy2, cmd->start, cmd->end);
#ifdef MKWIN_OPENGL
		if(gpu_active && cmd->gpu_owner) {
			gpu_batch(gpu_active);
			gpu_active->capture = previous_capture;

		}
#endif
		text_layout_release(cmd->layout);

	}

	text_cmd_count = 0;

}

// [=]===^=[ flush_text ]========================================[=]
static void flush_text(struct mkgui_window *win) {
	flush_text_to(win, win->pixels, win->win_w, win->win_h, 0, 0);
}

// [=]===^=[ popup_begin ]=====================================================================[=]
static struct mkgui_clip popup_begin(struct mkgui_window *win, struct mkgui_popup *p) {
#ifdef MKWIN_OPENGL
	gpu_popup_begin(win, p);
#endif

	struct mkgui_clip saved = clip_save();
	render_clip_x1 = 0;
	render_clip_y1 = 0;
	render_clip_x2 = INT32_MAX;
	render_clip_y2 = INT32_MAX;
	draw_rounded_rect(p->pixels, p->w, p->h, 0, 0, p->w, p->h, win->theme.menu_bg, win->theme.widget_border, win->theme.corner_radius);
	return saved;

}

// [=]===^=[ flush_text_popup ]==================================[=]
static void flush_text_popup(struct mkgui_window *win, struct mkgui_popup *p) {
	flush_text_to(win, p->pixels, p->w, p->h, p->x, p->y);
#ifdef MKWIN_OPENGL
	if(gpu_active && gpu_active == p->gpu) {
		gpu_end(p->gpu);

	}
#endif
}

// [=]===^=[ popup_present ]===================================================================[=]
static void popup_present(struct mkgui_window *win, struct mkgui_popup *p) {
	flush_text_popup(win, p);
	mkwin_popup_present(p->mkwin);

}

// [=]===^=[ text_width ]========================================[=]
static int32_t text_width(struct mkgui_window *win, char *text) {
	return text_width_n(win, text, (uint32_t)strlen(text));

}

// [=]===^=[ set_widget_label ]================================================================[=]
static void set_widget_label(struct mkgui_widget *w, char *text) {
	utf8_copy(w->label, sizeof(w->label), text ? text : "");
	w->label_tw = -1;

}

// [=]===^=[ label_text_width ]=====================================[=]
static int32_t label_text_width(struct mkgui_window *win, struct mkgui_widget *w) {
	if(w->label_tw >= 0) {
		return w->label_tw;
	}
	w->label_tw = text_width(win, w->label);
	return w->label_tw;
}

// [=]===^=[ text_truncate ]=====================================[=]
static char *text_truncate(struct mkgui_window *win, char *text, int32_t max_w) {
	static char buffer[MKGUI_MAX_TEXT];
	uint32_t length = (uint32_t)strlen(text);
	struct mkgui_text_layout *layout = text_layout_acquire(win->font, text, length);

	if(!layout || layout->width <= max_w) {
		text_layout_release(layout);
		return text;

	}

	uint32_t used = 0;

	for(uint32_t i = 0; i < layout->stop_count; ++i) {
		uint32_t offset = layout->stops[i].offset;

		if(offset + 4 > sizeof(buffer)) {
			break;

		}

		memcpy(buffer, text, offset);
		memcpy(buffer + offset, "...", 4);

		if(text_width(win, buffer) > max_w) {
			break;

		}

		used = offset + 3;

	}

	text_layout_release(layout);

	if(used) {
		memcpy(buffer, text, used - 3);
		memcpy(buffer + used - 3, "...", 4);

	} else {
		buffer[0] = '\0';

	}

	return buffer;

}
