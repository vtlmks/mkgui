// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#define MKGUI_LOGVIEW_RUNS_PER_LINE   4
#define MKGUI_LOGVIEW_DEFAULT_FG      0x00000000u
#define MKGUI_LOGVIEW_DEFAULT_BG      0x00000000u

static uint32_t logview_ansi_palette[16] = {
	0xff000000u, 0xffcc0000u, 0xff4e9a06u, 0xffc4a000u,
	0xff3465a4u, 0xff75507bu, 0xff06989au, 0xffd3d7cfu,
	0xff555753u, 0xffef2929u, 0xff8ae234u, 0xfffce94fu,
	0xff729fcfu, 0xffad7fa8u, 0xff34e2e2u, 0xffeeeeecu,
};

#define MKGUI_LOGVIEW_ORIGIN (UINT64_C(1) << 63)
#define MKGUI_LOGVIEW_BLOCK_LINES 256u
#define MKGUI_LOGVIEW_CHUNK_BYTES (1024u * 1024u)
#define MKGUI_LOGVIEW_WRAP_BYTES (8u * 1024u * 1024u)

// [=]===^=[ logview_store ]============================================================[=]
static void *logview_store(struct mkgui_logview_data *lv, size_t bytes) {
	struct mkgui_logview_chunk *chunk = lv->chunks;

	if(bytes > SIZE_MAX - 7) {
		lv->failed = 1;
		return NULL;

	}

	bytes = (bytes + 7) & ~(size_t)7;

	if(chunk && bytes <= chunk->arena.reserved - chunk->used) {
		if(vm_arena_ensure(&chunk->arena, chunk->used + bytes)) {
			void *memory = chunk->arena.base + chunk->used;
			chunk->used += bytes;
			return memory;

		}

		lv->failed = 1;
		return NULL;

	}

	chunk = calloc(1, sizeof(*chunk));

	if(chunk) {
		size_t reserve = MKGUI_LOGVIEW_CHUNK_BYTES;

		if(bytes > reserve) {
			reserve = bytes;

		}

		if(reserve <= SIZE_MAX - 65535 && vm_arena_create(&chunk->arena, (reserve + 65535) & ~(size_t)65535)) {
			if(vm_arena_ensure(&chunk->arena, bytes)) {
				chunk->used = bytes;
				chunk->next = lv->chunks;
				lv->chunks = chunk;
				return chunk->arena.base;

			}

			vm_arena_destroy(&chunk->arena);

		}

		free(chunk);

	}

	lv->failed = 1;
	return NULL;

}

// [=]===^=[ logview_line_slot ]============================================================[=]
static struct mkgui_logview_line *logview_line_slot(struct mkgui_logview_data *lv, uint64_t seq, uint32_t create) {
	uint32_t side = seq < MKGUI_LOGVIEW_ORIGIN;
	uint64_t distance = side ? MKGUI_LOGVIEW_ORIGIN - 1 - seq : seq - MKGUI_LOGVIEW_ORIGIN;
	uint64_t block = distance / MKGUI_LOGVIEW_BLOCK_LINES;
	struct vm_arena *directory = &lv->directories[side];

	if(block >= SIZE_MAX / sizeof(struct mkgui_logview_line *)) {
		lv->failed = 1;
		return NULL;

	}

	size_t needed = ((size_t)block + 1) * sizeof(struct mkgui_logview_line *);

	if(needed > directory->committed) {
		if(!create || !vm_arena_grow(directory, needed)) {
			if(create) {
				lv->failed = 1;

			}

			return NULL;

		}
	}

	struct mkgui_logview_line **blocks = (struct mkgui_logview_line **)directory->base;

	if(!blocks[block] && create) {
		blocks[block] = logview_store(lv, MKGUI_LOGVIEW_BLOCK_LINES * sizeof(struct mkgui_logview_line));

		if(blocks[block]) {
			memset(blocks[block], 0, MKGUI_LOGVIEW_BLOCK_LINES * sizeof(struct mkgui_logview_line));

		}
	}

	return blocks[block] ? &blocks[block][seq % MKGUI_LOGVIEW_BLOCK_LINES] : NULL;

}

// [=]===^=[ logview_visual ]============================================================[=]
static struct mkgui_logview_vline *logview_visual(struct mkgui_logview_data *lv, size_t index) {
	return &lv->vlines[(lv->visual_start + index) % lv->vline_cap];

}

// [=]===^=[ logview_ansi_256 ]==================================[=]
static uint32_t logview_ansi_256(uint32_t idx) {
	if(idx < 16) {
		return logview_ansi_palette[idx];

	}

	if(idx >= 232) {
		uint32_t v = (idx - 232) * 10 + 8;
		return 0xff000000u | (v << 16) | (v << 8) | v;

	}

	idx -= 16;
	uint32_t r = idx / 36;
	uint32_t g = (idx / 6) % 6;
	uint32_t b = idx % 6;
	static uint32_t steps[6] = { 0, 95, 135, 175, 215, 255 };
	return 0xff000000u | (steps[r] << 16) | (steps[g] << 8) | steps[b];

}

// [=]===^=[ logview_text_at ]============================================================[=]
static char *logview_text_at(struct mkgui_logview_data *lv, struct mkgui_logview_line *line) {
	if(lv->growing) {
		return line->text;

	}

	if((size_t)line->len + 1 > lv->scratch_cap) {
		char *memory = realloc(lv->scratch, (size_t)line->len + 1);

		if(!memory) {
			return NULL;

		}

		lv->scratch = memory;
		lv->scratch_cap = (size_t)line->len + 1;

	}

	uint32_t phys = (uint32_t)(line->arena_off % lv->arena_bytes);
	uint32_t first = lv->arena_bytes - phys;

	if(first > line->len) {
		first = line->len;

	}

	memcpy(lv->scratch, &lv->text_arena[phys], first);
	memcpy(lv->scratch + first, lv->text_arena, line->len - first);
	lv->scratch[line->len] = '\0';
	return lv->scratch;

}

// [=]===^=[ logview_get_line ]============================================================[=]
static struct mkgui_logview_line *logview_get_line(struct mkgui_logview_data *lv, uint64_t seq) {
	if(seq < lv->line_seq_tail || seq >= lv->line_seq_head) {
		return NULL;

	}

	if(lv->growing) {
		return logview_line_slot(lv, seq, 0);

	}

	return &lv->lines[seq % lv->max_lines];

}

// [=]===^=[ logview_get_run ]============================================================[=]
static struct mkgui_logview_run *logview_get_run(struct mkgui_logview_data *lv, struct mkgui_logview_line *line, uint32_t index) {
	if(lv->growing) {
		return &line->styles[index];

	}

	return &lv->runs[(line->runs_off + index) % lv->max_runs];

}

// [=]===^=[ logview_evict_lines_to ]============================================================[=]
static void logview_evict_lines_to(struct mkgui_logview_data *lv, uint64_t new_tail) {
	if(new_tail > lv->line_seq_head) {
		new_tail = lv->line_seq_head;

	}

	for(uint64_t seq = lv->line_seq_tail; seq < new_tail; ++seq) {
		struct mkgui_logview_line *line = &lv->lines[seq % lv->max_lines];
		free(line->links);
		line->links = NULL;
		line->link_count = 0;
		line->wrap_off = 0;

	}

	if(new_tail > lv->wrap_last_seq) {
		lv->wrap_used = 0;

	}

	if(lv->line_seq_tail != new_tail) {
		lv->cached_width = -1;

	}

	lv->line_seq_tail = new_tail;

	while(lv->vline_count && logview_visual(lv, 0)->line_seq < new_tail) {
		if(!lv->stuck_to_end && lv->cached_row_h > 0) {
			lv->scroll_y -= lv->cached_row_h;

			if(lv->scroll_y < 0) {
				lv->scroll_y = 0;

			}
		}

		lv->visual_start = (lv->visual_start + 1) % lv->vline_cap;
		--lv->vline_count;

	}

	lv->vline_seq_tail = new_tail;

	if(lv->has_selection && (lv->sel_anchor_line_seq < new_tail || lv->sel_cursor_line_seq < new_tail)) {
		lv->has_selection = 0;

	}
}

// [=]===^=[ logview_make_room ]============================================================[=]
static uint32_t logview_make_room(struct mkgui_logview_data *lv, uint32_t need) {
	if(need > lv->arena_bytes) {
		return 0;

	}

	uint64_t after = lv->arena_head + need;
	uint64_t cutoff = after > lv->arena_bytes ? after - lv->arena_bytes : 0;
	uint64_t tail = lv->line_seq_tail;

	while(tail < lv->line_seq_head && lv->lines[tail % lv->max_lines].arena_off < cutoff) {
		++tail;

	}

	logview_evict_lines_to(lv, tail);
	return 1;

}

// [=]===^=[ logview_arena_write ]===============================[=]
static uint64_t logview_arena_write(struct mkgui_logview_data *lv, char *src, uint32_t len) {
	uint64_t start = lv->arena_head;

	if(!len) {
		return start;

	}

	uint32_t phys = (uint32_t)(start % lv->arena_bytes);

	if(phys + len <= lv->arena_bytes) {
		memcpy(&lv->text_arena[phys], src, len);

	} else {
		uint32_t first = lv->arena_bytes - phys;
		memcpy(&lv->text_arena[phys], src, first);
		memcpy(&lv->text_arena[0], &src[first], len - first);

	}

	lv->arena_head += len;
	return start;

}

// [=]===^=[ logview_pending_push_char ]=========================[=]
static void logview_pending_push_char(struct mkgui_logview_data *lv, char c) {
	if(lv->pending_len + 1 >= lv->pending_cap) {
		if(lv->pending_cap > UINT32_MAX / 2) {
			lv->failed = 1;
			return;

		}

		uint32_t nc = lv->pending_cap == 0 ? 256 : lv->pending_cap * 2;
		char *nt = (char *)realloc(lv->pending_text, nc);

		if(!nt) {
			lv->failed = 1;
			return;

		}

		lv->pending_text = nt;
		lv->pending_cap = nc;

	}

	lv->pending_text[lv->pending_len++] = c;

}

// [=]===^=[ logview_pending_push_run ]==========================[=]
static void logview_pending_push_run(struct mkgui_logview_data *lv) {
	if(lv->pending_runs_count > 0) {
		struct mkgui_logview_run *prev = &lv->pending_runs[lv->pending_runs_count - 1];

		if(prev->start == lv->pending_len) {
			prev->flags = lv->cur_flags;
			prev->fg = lv->cur_fg;
			prev->bg = lv->cur_bg;
			return;

		}

		if(prev->flags == lv->cur_flags && prev->fg == lv->cur_fg && prev->bg == lv->cur_bg) {
			return;

		}
	}

	if(lv->pending_runs_count >= lv->pending_runs_cap) {
		if(lv->pending_runs_cap > UINT32_MAX / 2 / sizeof(struct mkgui_logview_run)) {
			lv->failed = 1;
			return;

		}

		uint32_t nc = lv->pending_runs_cap == 0 ? 8 : lv->pending_runs_cap * 2;
		struct mkgui_logview_run *nr = (struct mkgui_logview_run *)realloc(lv->pending_runs, nc * sizeof(struct mkgui_logview_run));

		if(!nr) {
			lv->failed = 1;
			return;

		}

		lv->pending_runs = nr;
		lv->pending_runs_cap = nc;

	}

	struct mkgui_logview_run *r = &lv->pending_runs[lv->pending_runs_count++];
	r->flags = lv->cur_flags;
	r->start = lv->pending_len;
	r->fg = lv->cur_fg;
	r->bg = lv->cur_bg;

}

// [=]===^=[ logview_apply_sgr ]=================================[=]
static void logview_apply_sgr(struct mkgui_logview_data *lv, char *params, uint32_t plen) {
	uint32_t codes[32];
	uint32_t ncodes = 0;
	uint32_t cur = 0;
	uint32_t have_digit = 0;

	for(uint32_t i = 0; i <= plen; ++i) {
		if(i == plen || params[i] == ';') {
			if(ncodes < 32) {
				codes[ncodes++] = have_digit ? cur : 0;

			}

			cur = 0;
			have_digit = 0;

		} else if(params[i] >= '0' && params[i] <= '9') {
			cur = cur * 10 + (uint32_t)(params[i] - '0');
			have_digit = 1;

		}
	}

	if(ncodes == 0) {
		codes[ncodes++] = 0;

	}

	uint32_t i = 0;

	while(i < ncodes) {
		uint32_t c = codes[i];

		if(c == 0) {
			lv->cur_flags = 0;
			lv->cur_fg = MKGUI_LOGVIEW_DEFAULT_FG;
			lv->cur_bg = MKGUI_LOGVIEW_DEFAULT_BG;

		} else if(c == 1) {
			lv->cur_flags |= MKGUI_FONT_BOLD;

		} else if(c == 22) {
			lv->cur_flags &= ~MKGUI_FONT_BOLD;

		} else if(c >= 30 && c <= 37) {
			lv->cur_fg = logview_ansi_palette[c - 30];

		} else if(c == 38 && i + 1 < ncodes) {
			if(codes[i + 1] == 5 && i + 2 < ncodes) {
				lv->cur_fg = logview_ansi_256(codes[i + 2]);
				i += 2;

			} else if(codes[i + 1] == 2 && i + 4 < ncodes) {
				lv->cur_fg = 0xff000000u | (codes[i + 2] << 16) | (codes[i + 3] << 8) | codes[i + 4];
				i += 4;

			}
		} else if(c == 39) {
			lv->cur_fg = MKGUI_LOGVIEW_DEFAULT_FG;

		} else if(c >= 40 && c <= 47) {
			lv->cur_bg = logview_ansi_palette[c - 40];

		} else if(c == 48 && i + 1 < ncodes) {
			if(codes[i + 1] == 5 && i + 2 < ncodes) {
				lv->cur_bg = logview_ansi_256(codes[i + 2]);
				i += 2;

			} else if(codes[i + 1] == 2 && i + 4 < ncodes) {
				lv->cur_bg = 0xff000000u | (codes[i + 2] << 16) | (codes[i + 3] << 8) | codes[i + 4];
				i += 4;

			}
		} else if(c == 49) {
			lv->cur_bg = MKGUI_LOGVIEW_DEFAULT_BG;

		} else if(c >= 90 && c <= 97) {
			lv->cur_fg = logview_ansi_palette[c - 90 + 8];

		} else if(c >= 100 && c <= 107) {
			lv->cur_bg = logview_ansi_palette[c - 100 + 8];

		}

		++i;

	}
}

// [=]===^=[ logview_next_link ]============================================================[=]
static uint32_t logview_next_link(char *text, uint32_t len, uint32_t from, uint32_t *start, uint32_t *end) {
	for(uint32_t i = from; i < len; ++i) {
		uint32_t prefix = 0;

		if(i && text[i - 1] != ' ' && text[i - 1] != '\t' && text[i - 1] != '(' && text[i - 1] != '[' && text[i - 1] != '{' && text[i - 1] != '<' && text[i - 1] != '"' && text[i - 1] != '\'') {
			continue;

		}

		if(len - i >= 7 && memcmp(text + i, "http://", 7) == 0) {
			prefix = 7;

		} else if(len - i >= 8 && memcmp(text + i, "https://", 8) == 0) {
			prefix = 8;

		} else if(len - i >= 6 && memcmp(text + i, "irc://", 6) == 0) {
			prefix = 6;

		} else if(len - i >= 7 && memcmp(text + i, "ircs://", 7) == 0) {
			prefix = 7;

		}

		if(prefix) {
			uint32_t last = i + prefix;
			uint32_t parentheses = 0;
			uint32_t brackets = 0;

			while(last < len && (uint8_t)text[last] > ' ' && text[last] != '<' && text[last] != '>' && text[last] != '"' && text[last] != '\'') {
				char c = text[last];

				if((c == ')' && !parentheses) || (c == ']' && !brackets) || c == '}') {
					break;

				}

				if(c == '(') {
					++parentheses;

				} else if(c == ')') {
					--parentheses;

				} else if(c == '[') {
					++brackets;

				} else if(c == ']') {
					--brackets;

				}

				++last;

			}

			while(last > i + prefix && (text[last - 1] == '.' || text[last - 1] == ',' || text[last - 1] == ';' || text[last - 1] == '!' || text[last - 1] == '?')) {
				--last;

			}

			if(last > i + prefix) {
				*start = i;
				*end = last;
				return 1;

			}
		}
	}

	return 0;

}

// [=]===^=[ logview_commit_line ]============================================================[=]
static void logview_commit_line(struct mkgui_logview_data *lv) {
	uint32_t len = lv->pending_len;
	uint32_t count = lv->pending_runs_count;
	struct mkgui_logview_line *line;

	if(lv->failed || lv->line_seq_head == UINT64_MAX) {
		lv->failed = 1;
		return;

	}

	if(!lv->growing && len > lv->arena_bytes - 1) {
		len = lv->arena_bytes - 1;

	}

	uint32_t link_count = 0;
	uint32_t start;
	uint32_t end;
	uint32_t from = 0;

	while(logview_next_link(lv->pending_text, len, from, &start, &end)) {
		++link_count;
		from = end;

	}

	if(lv->growing) {
		line = logview_line_slot(lv, lv->line_seq_head, 1);
		size_t style_bytes = (size_t)count * sizeof(struct mkgui_logview_run);
		size_t link_bytes = (size_t)link_count * sizeof(struct mkgui_logview_link);
		uint8_t *data = logview_store(lv, style_bytes + link_bytes + (size_t)len + 1);

		if(!line || !data) {
			return;

		}

		line->styles = (struct mkgui_logview_run *)data;
		line->links = (struct mkgui_logview_link *)(data + style_bytes);
		line->text = (char *)(data + style_bytes + link_bytes);
		memcpy(line->styles, lv->pending_runs, style_bytes);

		if(len) {
			memcpy(line->text, lv->pending_text, len);

		}

		line->text[len] = '\0';

	} else {
		struct mkgui_logview_link *links = NULL;

		if(link_count) {
			links = malloc((size_t)link_count * sizeof(*links));

			if(!links) {
				lv->failed = 1;
				return;

			}
		}

		if(!logview_make_room(lv, len)) {
			free(links);
			lv->failed = 1;
			return;

		}

		if(lv->line_seq_head - lv->line_seq_tail >= lv->max_lines) {
			logview_evict_lines_to(lv, lv->line_seq_tail + 1);

		}

		if(count > lv->max_runs) {
			count = lv->max_runs;

		}

		while(lv->line_seq_tail < lv->line_seq_head) {
			struct mkgui_logview_line *oldest = logview_get_line(lv, lv->line_seq_tail);

			if(oldest->runs_count == 0 || lv->runs_head + count - oldest->runs_off <= lv->max_runs) {
				break;

			}

			logview_evict_lines_to(lv, lv->line_seq_tail + 1);

		}

		line = &lv->lines[lv->line_seq_head % lv->max_lines];
		line->links = links;
		line->arena_off = logview_arena_write(lv, lv->pending_text, len);
		line->runs_off = lv->runs_head;

		for(uint32_t i = 0; i < count; ++i) {
			struct mkgui_logview_run *run = &lv->runs[lv->runs_head++ % lv->max_runs];
			*run = lv->pending_runs[i];

			if(run->start > len) {
				run->start = len;

			}
		}
	}

	line->link_count = link_count;
	from = 0;

	for(uint32_t i = 0; i < link_count; ++i) {
		logview_next_link(lv->pending_text, len, from, &line->links[i].start, &line->links[i].end);
		from = line->links[i].end;

	}

	line->measured_generation = UINT32_MAX;
	line->wrap_off = 0;
	line->len = len;
	line->runs_count = count;
	++lv->line_seq_head;
	lv->pending_len = 0;
	lv->pending_runs_count = 0;

}

// [=]===^=[ logview_feed_byte ]======================================[=]
static void logview_feed_byte(struct mkgui_logview_data *lv, uint8_t c) {
	if(lv->pending_runs_count == 0) {
		logview_pending_push_run(lv);

	}

	if(lv->esc_state == 1) {
		if(c == '[') {
			lv->esc_state = 2;
			lv->esc_len = 0;

		} else if(c == ']') {
			lv->esc_state = 3;
			lv->esc_len = 0;

		} else {
			lv->esc_state = 0;

		}

		return;

	}

	if(lv->esc_state == 2) {
		if((c >= 0x40 && c <= 0x7e) || lv->esc_len >= sizeof(lv->esc_buf) - 1) {
			if(c == 'm') {
				lv->esc_buf[lv->esc_len] = '\0';
				logview_apply_sgr(lv, lv->esc_buf, lv->esc_len);
				logview_pending_push_run(lv);

			}

			lv->esc_state = 0;

		} else {
			lv->esc_buf[lv->esc_len++] = (char)c;

		}

		return;

	}

	if(lv->esc_state == 3) {
		if(c == 0x07 || c == 0x1b) {
			lv->esc_state = 0;

		}

		return;

	}

	if(c == 0x1b) {
		lv->esc_state = 1;
		return;

	}

	if(c == '\r') {
		return;

	}

	if(c == '\n') {
		logview_commit_line(lv);
		logview_pending_push_run(lv);
		return;

	}

	if(c < 0x20 && c != '\t') {
		return;

	}

	logview_pending_push_char(lv, (char)c);

}

// [=]===^=[ logview_wrap_width ]================================[=]
static int32_t logview_wrap_width(struct mkgui_window *win, int32_t rw) {
	int32_t pad = sc(win, 4);
	return rw - 2 - pad * 2 - win->scrollbar_w;

}

// [=]===^=[ logview_visual_reserve ]============================================================[=]
static uint32_t logview_visual_reserve(struct mkgui_logview_data *lv, size_t needed) {
	if(needed <= lv->vline_cap) {
		return 1;

	}

	size_t capacity = lv->vline_cap ? lv->vline_cap : 256;

	while(capacity < needed && capacity <= SIZE_MAX / 2) {
		capacity *= 2;

	}

	if(capacity < needed || capacity > SIZE_MAX / sizeof(struct mkgui_logview_vline)) {
		lv->failed = 1;
		return 0;

	}

	size_t bytes = capacity * sizeof(struct mkgui_logview_vline);

	if(bytes <= lv->visual_arena.reserved) {
		if(vm_arena_ensure(&lv->visual_arena, bytes)) {
			if(lv->visual_start + lv->vline_count > lv->vline_cap) {
				size_t wrapped = lv->visual_start + lv->vline_count - lv->vline_cap;
				memcpy(lv->vlines + lv->vline_cap, lv->vlines, wrapped * sizeof(*lv->vlines));

			}

			lv->vline_cap = capacity;
			return 1;

		}

		lv->failed = 1;
		return 0;

	}

	struct vm_arena replacement = {0};
	size_t reserve = bytes > 64u * 1024u * 1024u ? bytes : 64u * 1024u * 1024u;

	if(vm_arena_create(&replacement, reserve)) {
		if(vm_arena_ensure(&replacement, bytes)) {
			struct mkgui_logview_vline *visuals = (struct mkgui_logview_vline *)replacement.base;

			for(size_t i = 0; i < lv->vline_count; ++i) {
				visuals[i] = *logview_visual(lv, i);

			}

			vm_arena_destroy(&lv->visual_arena);
			lv->visual_arena = replacement;
			lv->vlines = visuals;
			lv->vline_cap = capacity;
			lv->visual_start = 0;
			return 1;

		}

		vm_arena_destroy(&replacement);

	}

	lv->failed = 1;
	return 0;

}

// [=]===^=[ logview_vline_push ]============================================================[=]
static void logview_vline_push(struct mkgui_logview_data *lv, uint64_t seq, uint32_t off, uint32_t len) {
	if(!logview_visual_reserve(lv, lv->vline_count + 1)) {
		return;

	}

	struct mkgui_logview_vline *visual = logview_visual(lv, lv->vline_count++);
	visual->line_seq = seq;
	visual->src_off = off;
	visual->len = len;

}

// [=]===^=[ logview_layout ]==================================================================[=]
static struct mkgui_text_layout *logview_layout(struct mkgui_window *win, struct mkgui_logview_data *lv, struct mkgui_logview_line *line, uint32_t start, uint32_t length) {
	struct mkgui_text_style *styles = line->runs_count ? malloc((size_t)line->runs_count * sizeof(*styles)) : NULL;

	if(line->runs_count && !styles) {
		return NULL;

	}

	uint32_t count = 0;
	uint32_t previous = 0;

	for(uint32_t i = 0; i < line->runs_count; ++i) {
		struct mkgui_logview_run *run = logview_get_run(lv, line, i);
		uint32_t end = i + 1 < line->runs_count ? logview_get_run(lv, line, i + 1)->start : line->len;

		if(end <= start || run->start >= start + length || run->flags == previous) {
			continue;

		}

		styles[count++] = (struct mkgui_text_style){run->start > start ? run->start - start : 0, run->flags};
		previous = run->flags;

	}

	struct mkgui_text_layout *layout = text_layout_styled(win->font, logview_text_at(lv, line) + start, length, styles, count);
	free(styles);
	return layout;

}

// [=]===^=[ logview_wrap_metric ]=============================================================[=]
static struct mkgui_logview_metric logview_wrap_metric(struct mkgui_logview_wrap *cached, struct mkgui_text_layout *layout, uint32_t index) {
	if(cached) {
		return cached->metrics[index];

	}

	int64_t advance = index ? (int64_t)layout->stops[index].before - layout->stops[index - 1].after : 0;
	return (struct mkgui_logview_metric){layout->stops[index].offset, (uint32_t)(advance < 0 ? -advance : advance)};

}

// [=]===^=[ logview_wrap_break ]==============================================================[=]
static uint32_t logview_wrap_break(struct mkgui_logview_wrap *cached, struct mkgui_text_layout *layout, uint32_t index) {
	if(cached) {
		uint8_t *breaks = (uint8_t *)(cached->metrics + cached->count);
		return (breaks[index / 8] >> (index % 8)) & 1;

	}

	return (layout->stops[index].flags & 4) != 0;

}

// [=]===^=[ logview_wrap_line ]================================================================[=]
static void logview_wrap_line(struct mkgui_window *win, struct mkgui_logview_data *lv, uint64_t seq, int32_t avail_w, uint32_t nowrap) {
	struct mkgui_logview_line *line = logview_get_line(lv, seq);

	if(!line) {
		return;

	}

	if(line->len == 0 || nowrap || avail_w <= 0) {
		logview_vline_push(lv, seq, 0, line->len);
		return;

	}

	if(line->measured_generation == lv->measure_generation && line->measured_width <= avail_w) {
		if(line->measured_width > lv->max_measured_width) {
			lv->max_measured_width = line->measured_width;

		}

		if(lv->wrap_min_width < (int64_t)line->measured_width * 64) {
			lv->wrap_min_width = (int64_t)line->measured_width * 64;

		}

		logview_vline_push(lv, seq, 0, line->len);
		return;

	}

	char *text = logview_text_at(lv, line);

	if(!text) {
		lv->failed = 1;
		return;

	}

	uint32_t total = line->len;
	struct mkgui_text_layout *layout = NULL;

	if(line->measured_generation != lv->measure_generation) {
		line->wrap_off = 0;
		layout = logview_layout(win, lv, line, 0, total);

		if(!layout) {
			lv->failed = 1;
			return;

		}

		line->measured_width = layout->width;
		line->measured_generation = lv->measure_generation;

	}

	if(line->measured_width > lv->max_measured_width) {
		lv->max_measured_width = line->measured_width;

	}

	if(line->measured_width <= avail_w) {
		if(lv->wrap_min_width < (int64_t)line->measured_width * 64) {
			lv->wrap_min_width = (int64_t)line->measured_width * 64;

		}

		logview_vline_push(lv, seq, 0, total);
		text_layout_release(layout);
		return;

	}

	if((int64_t)line->measured_width * 64 - 1 < lv->wrap_max_width) {
		lv->wrap_max_width = (int64_t)line->measured_width * 64 - 1;

	}

	struct mkgui_logview_wrap *cached = line->wrap_off ? (struct mkgui_logview_wrap *)(lv->wrap_arena.base + line->wrap_off - 1) : NULL;

	if(!cached) {
		if(!layout) {
			layout = logview_layout(win, lv, line, 0, total);

		}

		if(!layout) {
			lv->failed = 1;
			return;

		}

		size_t bytes = sizeof(*cached) + (size_t)layout->stop_count * sizeof(struct mkgui_logview_metric) + ((size_t)layout->stop_count + 7) / 8;
		bytes = (bytes + 7) & ~(size_t)7;

		if(bytes <= MKGUI_LOGVIEW_WRAP_BYTES - lv->wrap_used) { // NOTE(peter): Keep admitted metrics when full so reflow scans cannot evict their own working set.
			if(lv->wrap_arena.base || vm_arena_create(&lv->wrap_arena, MKGUI_LOGVIEW_WRAP_BYTES)) {
				if(vm_arena_ensure(&lv->wrap_arena, lv->wrap_used + bytes)) {
					cached = (struct mkgui_logview_wrap *)(lv->wrap_arena.base + lv->wrap_used);
					memset(cached, 0, bytes);
					cached->count = layout->stop_count;
					uint8_t *breaks = (uint8_t *)(cached->metrics + cached->count);

					for(uint32_t i = 0; i < cached->count; ++i) {
						cached->metrics[i] = logview_wrap_metric(NULL, layout, i);
						breaks[i / 8] |= (uint8_t)(logview_wrap_break(NULL, layout, i) << (i % 8));

					}

					line->wrap_off = lv->wrap_used + 1;
					lv->wrap_used += (uint32_t)bytes;

					if(seq > lv->wrap_last_seq) {
						lv->wrap_last_seq = seq;

					}
				}
			}
		}
	}

	uint32_t count = cached ? cached->count : layout->stop_count;

	if(cached) {
		text_layout_release(layout);
		layout = NULL;

	}

	uint32_t start = 0;
	uint32_t first = 0;

	while(start < total && !lv->failed) {
		uint32_t fit = first;
		uint32_t word = first;
		int64_t width = 0;

		while(fit + 1 < count) {
			uint32_t advance = logview_wrap_metric(cached, layout, fit + 1).advance;

			if(width + advance > (int64_t)avail_w * 64 && fit > first) {
				break;

			}

			width += advance;
			++fit;

			if(logview_wrap_break(cached, layout, fit)) {
				word = fit;

			}
		}

		if(fit + 1 < count && word > first) {
			fit = word;

		}

		if(fit == first && fit + 1 < count) {
			++fit;

		}

		int64_t extent = 0;

		for(uint32_t i = first; i + 1 < count; ++i) {
			extent += logview_wrap_metric(cached, layout, i + 1).advance;

			if(i + 1 == fit && fit > first + 1 && extent > lv->wrap_min_width) {
				lv->wrap_min_width = extent;

			}

			if(i + 1 > fit && (word == first || i + 2 == count || logview_wrap_break(cached, layout, i + 1))) {
				if(extent - 1 < lv->wrap_max_width) {
					lv->wrap_max_width = extent - 1;

				}

				break;

			}
		}

		while(fit > first + 1) {
			uint32_t end = logview_wrap_metric(cached, layout, fit).offset;
			int32_t measured = -1;

			for(uint32_t i = 0; cached && i < 4; ++i) {
				if(cached->widths[i].start == start && cached->widths[i].end == end) {
					measured = cached->widths[i].width;
					break;

				}
			}

			if(measured < 0) {
				struct mkgui_text_layout *part = logview_layout(win, lv, line, start, end - start);

				if(!part) {
					lv->failed = 1;
					text_layout_release(layout);
					return;

				}

				measured = part->width;
				text_layout_release(part);

				if(cached) {
					cached->widths[cached->next_width++ % 4] = (struct mkgui_logview_width){start, end, measured};

				}
			}

			uint32_t fits = measured <= avail_w;
			int64_t boundary = (int64_t)measured * 64;

			if(fits && boundary > lv->wrap_min_width) {
				lv->wrap_min_width = boundary;

			} else if(!fits && boundary - 1 < lv->wrap_max_width) {
				lv->wrap_max_width = boundary - 1;

			}

			if(fits) {
				break;

			}

			--fit;

		}

		uint32_t end = logview_wrap_metric(cached, layout, fit).offset;
		logview_vline_push(lv, seq, start, end - start);
		start = end;
		first = fit;

	}

	text_layout_release(layout);

}

// [=]===^=[ logview_rebuild_wrap ]============================================================[=]
static void logview_rebuild_wrap(struct mkgui_window *win, struct mkgui_logview_data *lv, int32_t rw, uint32_t nowrap) {
	uint32_t changed = lv->measured_font != win->font || lv->measured_advances[MKGUI_GLYPH_COUNT] != win->char_width;

	for(uint32_t i = 0; i < MKGUI_GLYPH_COUNT; ++i) {
		if(lv->measured_advances[i] != win->glyphs[i].advance) {
			changed = 1;

		}
	}

	if(changed) {
		lv->measured_font = win->font;
		++lv->measure_generation;
		lv->wrap_used = 0;
		lv->wrap_last_seq = 0;
		lv->cached_width = -1;
		lv->measured_advances[MKGUI_GLYPH_COUNT] = win->char_width;

		for(uint32_t i = 0; i < MKGUI_GLYPH_COUNT; ++i) {
			lv->measured_advances[i] = win->glyphs[i].advance;

		}
	}

	int32_t avail = nowrap ? 0 : logview_wrap_width(win, rw);

	if(lv->cached_width > 0 && avail > 0 && ((avail >= lv->max_measured_width && lv->vline_count == lv->line_seq_head - lv->line_seq_tail) || ((int64_t)avail * 64 >= lv->wrap_min_width && (int64_t)avail * 64 <= lv->wrap_max_width)) && lv->vline_seq_tail == lv->line_seq_tail && lv->cached_head == lv->line_seq_head) {
		lv->cached_width = avail;
		lv->cached_row_h = win->row_height;
		return;

	}

	if(lv->cached_width != avail || lv->cached_row_h != win->row_height || lv->vline_seq_tail > lv->line_seq_head) {
		lv->max_measured_width = 0;
		lv->wrap_min_width = 0;
		lv->wrap_max_width = INT64_MAX;
		lv->vline_count = 0;
		lv->visual_start = 0;
		lv->vline_seq_tail = lv->line_seq_tail;
		lv->cached_head = lv->line_seq_tail;
		lv->cached_width = avail;
		lv->cached_row_h = win->row_height;

	}

	if(lv->cached_head < lv->line_seq_tail) {
		lv->cached_head = lv->line_seq_tail;

	}

	while(lv->cached_head < lv->line_seq_head && !lv->failed) {
		size_t count = lv->vline_count;
		logview_wrap_line(win, lv, lv->cached_head, avail, nowrap);

		if(lv->failed) {
			lv->vline_count = count;

		}

		if(!lv->failed) {
			++lv->cached_head;

		}
	}
}

// [=]===^=[ logview_total_content_h ]===========================[=]
static int64_t logview_total_content_h(struct mkgui_window *win, struct mkgui_logview_data *lv) {
	return (int64_t)lv->vline_count * win->row_height;

}

// [=]===^=[ logview_clamp_scroll ]==============================[=]
static void logview_clamp_scroll(struct mkgui_logview_data *lv, int64_t content_h, int32_t view_h) {
	int64_t max_scroll = content_h - view_h;

	if(max_scroll < 0) {
		max_scroll = 0;

	}

	if(lv->scroll_y < 0) {
		lv->scroll_y = 0;

	}

	if(lv->scroll_y > max_scroll) {
		lv->scroll_y = max_scroll;

	}
}

// [=]===^=[ logview_apply_stick ]===============================[=]
static void logview_apply_stick(struct mkgui_window *win, struct mkgui_logview_data *lv, int32_t view_h) {
	if(lv->stuck_to_end) {
		int64_t content_h = logview_total_content_h(win, lv);
		int64_t max_scroll = content_h - view_h;
		lv->scroll_y = max_scroll < 0 ? 0 : max_scroll;

	}
}

// [=]===^=[ logview_recompute ]============================================================[=]
static void logview_recompute(struct mkgui_window *win, struct mkgui_logview_data *lv, int32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	uint64_t anchor_seq = 0;
	uint32_t anchor_off = 0;
	int32_t anchor_pixel = 0;
	uint32_t anchored = 0;

	if(!lv->stuck_to_end && lv->vline_count && lv->cached_row_h > 0 && lv->scroll_y >= 0) {
		size_t first = (size_t)(lv->scroll_y / lv->cached_row_h);

		if(first < lv->vline_count) {
			struct mkgui_logview_vline *visual = logview_visual(lv, first);
			anchor_seq = visual->line_seq;
			anchor_off = visual->src_off;
			anchor_pixel = (int32_t)(lv->scroll_y % lv->cached_row_h);
			anchored = 1;

		}
	}

	uint32_t nowrap = (win->widgets[idx].style & MKGUI_LOGVIEW_NOWRAP) != 0;
	logview_rebuild_wrap(win, lv, win->rects[idx].w, nowrap);

	if(anchored && anchor_seq >= lv->line_seq_tail) {
		size_t low = 0;
		size_t high = lv->vline_count;

		while(low < high) {
			size_t middle = low + (high - low) / 2;
			struct mkgui_logview_vline *visual = logview_visual(lv, middle);

			if(visual->line_seq < anchor_seq || (visual->line_seq == anchor_seq && visual->src_off <= anchor_off)) {
				low = middle + 1;

			} else {
				high = middle;

			}
		}

		if(low && logview_visual(lv, low - 1)->line_seq == anchor_seq) {
			lv->scroll_y = (int64_t)(low - 1) * win->row_height + anchor_pixel;

		}
	}

	int32_t view_h = win->rects[idx].h - 2;
	logview_apply_stick(win, lv, view_h);
	logview_clamp_scroll(lv, logview_total_content_h(win, lv), view_h);

}

// [=]===^=[ logview_first_visible_vline ]=======================[=]
static size_t logview_first_visible_vline(struct mkgui_logview_data *lv, int32_t row_height) {
	if(lv->scroll_y <= 0 || row_height <= 0) {
		return 0;

	}

	size_t first = (size_t)(lv->scroll_y / row_height);

	if(first >= lv->vline_count) {
		first = lv->vline_count;

	}

	return first;

}

// [=]===^=[ logview_hit_vline ]=================================[=]
static void logview_hit_vline(struct mkgui_window *win, struct mkgui_logview_data *lv, int32_t rx, int32_t ry, int32_t my, int32_t mx, int32_t affinity, size_t *out_vline, uint32_t *out_off, int32_t *out_x) {
	*out_vline = 0;
	*out_off = 0;
	*out_x = 0;

	if(lv->vline_count == 0) {
		return;

	}

	int64_t local_y = my - (ry + 1) + lv->scroll_y;
	int32_t row_height = win->row_height;
	int64_t hit = local_y / row_height;

	if(hit < 0) {
		hit = 0;

	}

	size_t v = (size_t)hit;
	uint32_t below = v >= lv->vline_count;

	if(below) {
		v = lv->vline_count - 1;

	}

	*out_vline = v;
	struct mkgui_logview_vline *vl = logview_visual(lv, v);
	struct mkgui_logview_line *line = logview_get_line(lv, vl->line_seq);

	if(!line) {
		return;

	}

	char *src = logview_text_at(lv, line);

	if(!src) {
		return;

	}

	int32_t text_pad = sc(win, 4);
	int32_t base_x = rx + text_pad - lv->scroll_x;
	uint32_t off = vl->src_off;
	uint32_t end = off + vl->len;

	if(end > line->len) {
		end = line->len;

	}

	struct mkgui_text_layout *layout = logview_layout(win, lv, line, off, end - off);

	if(layout) {
		*out_off = below ? end - off : text_hit_affinity(layout, mx - base_x, affinity, out_x);

		if(below) {
			*out_x = layout->width;

		}
	}

	text_layout_release(layout);

}

// [=]===^=[ logview_has_scrollbar ]==============================[=]
static uint32_t logview_has_scrollbar(struct mkgui_window *win, uint32_t idx, struct mkgui_logview_data *lv) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rh = win->rects[idx].h;
	int64_t content_h = logview_total_content_h(win, lv);
	return content_h > rh - 2;

}

// [=]===^=[ logview_sb_hit ]=====================================[=]
static int32_t logview_sb_hit(struct mkgui_window *win, uint32_t idx, struct mkgui_logview_data *lv, int32_t mx, int32_t my) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t sb_x = rx + rw - win->scrollbar_w;

	if(mx < sb_x || mx >= rx + rw) {
		return -1;

	}

	int64_t content_h = logview_total_content_h(win, lv);
	int32_t view_h = rh - 2;

	if(content_h <= view_h) {
		return -1;

	}

	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);

	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;

	}

	int64_t max_scroll = content_h - view_h;
	int32_t thumb_y = ry + 1 + (int32_t)((int64_t)lv->scroll_y * (view_h - thumb_h) / max_scroll);
	return my - thumb_y;

}

// [=]===^=[ logview_sb_drag ]====================================[=]
static void logview_sb_drag(struct mkgui_window *win, uint32_t idx, struct mkgui_logview_data *lv, int32_t my, int32_t offset) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	int32_t ry = win->rects[idx].y;
	int32_t rh = win->rects[idx].h;
	int64_t content_h = logview_total_content_h(win, lv);
	int32_t view_h = rh - 2;

	if(content_h <= view_h) {
		return;

	}

	int32_t min_thumb = sc(win, 20);
	int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);

	if(thumb_h < min_thumb) {
		thumb_h = min_thumb;

	}

	int64_t max_scroll = content_h - view_h;
	int32_t track = view_h - thumb_h;

	if(track <= 0) {
		return;

	}

	int32_t thumb_pos = my - offset - (ry + 1);

	if(thumb_pos < 0) {
		thumb_pos = 0;

	}

	if(thumb_pos > track) {
		thumb_pos = track;

	}

	lv->scroll_y = max_scroll / track * thumb_pos + max_scroll % track * thumb_pos / track;
	logview_clamp_scroll(lv, content_h, view_h);
	lv->stuck_to_end = (lv->scroll_y >= max_scroll) ? 1 : 0;
	dirty_widget(win, idx);

}

// [=]===^=[ logview_sel_range ]==================================[=]
static uint32_t logview_sel_range(struct mkgui_logview_data *lv, uint64_t *lo_seq, uint32_t *lo_off, uint64_t *hi_seq, uint32_t *hi_off) {
	if(!lv->has_selection) {
		return 0;

	}

	if(lv->sel_edge_count) {
		struct mkgui_logview_selection_edge *first = &lv->sel_edges[0];
		struct mkgui_logview_selection_edge *last = &lv->sel_edges[lv->sel_edge_count - 1];
		*lo_seq = first->line_seq;
		*lo_off = first->start;
		*hi_seq = last->line_seq;
		*hi_off = last->end;
		return 1;

	}

	uint64_t aseq = lv->sel_anchor_line_seq;
	uint32_t aoff = lv->sel_anchor_off;
	uint64_t cseq = lv->sel_cursor_line_seq;
	uint32_t coff = lv->sel_cursor_off;

	if(aseq < cseq || (aseq == cseq && aoff <= coff)) {
		*lo_seq = aseq;
		*lo_off = aoff;
		*hi_seq = cseq;
		*hi_off = coff;

	} else {
		*lo_seq = cseq;
		*lo_off = coff;
		*hi_seq = aseq;
		*hi_off = aoff;

	}

	return *lo_seq != *hi_seq || *lo_off != *hi_off;

}

// [=]===^=[ logview_selection_next ]==========================================================[=]
static uint32_t logview_selection_next(struct mkgui_logview_data *lv, uint64_t seq, uint32_t *position, uint32_t limit, uint32_t *start, uint32_t *end) {
	uint64_t lo_seq;
	uint64_t hi_seq;
	uint32_t lo_off;
	uint32_t hi_off;

	if(!logview_sel_range(lv, &lo_seq, &lo_off, &hi_seq, &hi_off) || seq < lo_seq || seq > hi_seq) {
		return 0;

	}

	uint32_t pos = *position;

	if(seq == lo_seq && pos < lo_off) {
		pos = lo_off;

	}

	if(seq == hi_seq && limit > hi_off) {
		limit = hi_off;

	}

	while(pos < limit) {
		struct mkgui_logview_selection_edge *inside = NULL;
		uint32_t next = limit;

		for(uint32_t i = 0; i < lv->sel_edge_count; ++i) {
			struct mkgui_logview_selection_edge *edge = &lv->sel_edges[i];

			if(edge->line_seq == seq) {
				if(pos >= edge->start && pos < edge->end) {
					inside = edge;
					break;

				}

				if(edge->start > pos && edge->start < next) {
					next = edge->start;

				}
			}
		}

		if(inside) {
			uint32_t low = 0;
			uint32_t high = inside->count;

			while(low < high) {
				uint32_t middle = low + (high - low) / 2;

				if(inside->spans[middle].end <= pos) {
					low = middle + 1;

				} else {
					high = middle;

				}
			}

			if(low == inside->count || inside->spans[low].start >= limit) {
				pos = inside->end;
				continue;

			}

			*start = inside->spans[low].start > pos ? inside->spans[low].start : pos;
			*end = inside->spans[low].end < limit ? inside->spans[low].end : limit;

		} else {
			*start = pos;
			*end = next;

		}

		*position = *end;
		return 1;

	}

	return 0;

}

// [=]===^=[ logview_select_visual ]===========================================================[=]
static void logview_select_visual(struct mkgui_window *win, struct mkgui_logview_data *lv, size_t cursor_row, int32_t cursor_x) {
	lv->has_selection = 0;
	lv->sel_edge_count = 0;

	if(cursor_row >= lv->vline_count || lv->sel_anchor_line_seq < lv->line_seq_tail) {
		return;

	}

	size_t low = 0;
	size_t high = lv->vline_count;

	while(low < high) {
		size_t middle = low + (high - low) / 2;
		struct mkgui_logview_vline *row = logview_visual(lv, middle);

		if(row->line_seq < lv->sel_anchor_line_seq || (row->line_seq == lv->sel_anchor_line_seq && row->src_off <= lv->sel_anchor_row_off)) {
			low = middle + 1;

		} else {
			high = middle;

		}
	}

	if(!low || logview_visual(lv, low - 1)->line_seq != lv->sel_anchor_line_seq) {
		return;

	}

	size_t anchor_row = low - 1;

	if(anchor_row == cursor_row && lv->sel_anchor_x == cursor_x) {
		return;

	}

	size_t first = anchor_row < cursor_row ? anchor_row : cursor_row;
	size_t last = anchor_row > cursor_row ? anchor_row : cursor_row;
	uint32_t count = first == last ? 1 : 2;
	int32_t first_x = first == anchor_row ? lv->sel_anchor_x : cursor_x;
	int32_t last_x = last == cursor_row ? cursor_x : lv->sel_anchor_x;

	for(uint32_t i = 0; i < count; ++i) {
		struct mkgui_logview_vline *row = logview_visual(lv, i ? last : first);
		struct mkgui_logview_line *line = logview_get_line(lv, row->line_seq);
		struct mkgui_logview_selection_edge *edge = &lv->sel_edges[i];
		struct mkgui_text_layout *layout = line ? logview_layout(win, lv, line, row->src_off, row->len) : NULL;

		if(!layout) {
			return;

		}

		edge->line_seq = row->line_seq;
		edge->start = row->src_off;
		edge->end = row->src_off + row->len;
		edge->count = 0;
		int32_t left = i ? INT32_MIN : first_x;
		int32_t right = i ? last_x : INT32_MAX;

		if(count == 1) {
			left = first_x < last_x ? first_x : last_x;
			right = first_x > last_x ? first_x : last_x;

		}

		for(uint32_t j = 0; j + 1 < layout->stop_count; ++j) {
			int64_t middle = (int64_t)text_pixel(layout->stops[j].after) + text_pixel(layout->stops[j + 1].before);

			if(middle < (int64_t)left * 2 || middle >= (int64_t)right * 2) {
				continue;

			}

			uint32_t start = row->src_off + layout->stops[j].offset;
			uint32_t end = row->src_off + layout->stops[j + 1].offset;

			if(edge->count && edge->spans[edge->count - 1].end == start) {
				edge->spans[edge->count - 1].end = end;
				continue;

			}

			if(edge->count == edge->capacity) {
				uint32_t capacity = edge->capacity ? (edge->capacity > UINT32_MAX / 2 ? UINT32_MAX : edge->capacity * 2) : 8;
				struct mkgui_logview_selection_span *spans = realloc(edge->spans, (size_t)capacity * sizeof(*spans));

				if(!spans) {
					text_layout_release(layout);
					return;

				}

				edge->spans = spans;
				edge->capacity = capacity;

			}

			edge->spans[edge->count++] = (struct mkgui_logview_selection_span){start, end};

		}

		text_layout_release(layout);

	}

	lv->sel_edge_count = count;
	lv->has_selection = lv->sel_edges[0].count || (count == 2 && (lv->sel_edges[1].count || lv->sel_edges[0].line_seq != lv->sel_edges[1].line_seq || lv->sel_edges[0].end < lv->sel_edges[1].start));

}

// [=]===^=[ logview_vline_to_pos ]==============================[=]
static void logview_vline_to_pos(struct mkgui_logview_data *lv, size_t vidx, uint32_t off, uint64_t *out_seq, uint32_t *out_off) {
	if(vidx >= lv->vline_count) {
		if(lv->line_seq_head > 0) {
			struct mkgui_logview_line *last = logview_get_line(lv, lv->line_seq_head - 1);
			*out_seq = lv->line_seq_head - 1;
			*out_off = last ? last->len : 0;

		} else {
			*out_seq = 0;
			*out_off = 0;

		}

		return;

	}

	struct mkgui_logview_vline *vl = logview_visual(lv, vidx);
	*out_seq = vl->line_seq;
	*out_off = vl->src_off + off;

}

// [=]===^=[ logview_link_hit ]============================================================[=]
static uint32_t logview_link_hit(struct mkgui_window *win, struct mkgui_logview_data *lv, uint32_t idx, uint64_t *seq, uint32_t *start, uint32_t *end) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_rect *rect = &win->rects[idx];
	int32_t right = rect->x + rect->w - 1 - (logview_has_scrollbar(win, idx, lv) ? win->scrollbar_w : 0);

	if(win->mouse_x < rect->x + 1 || win->mouse_x >= right || win->mouse_y < rect->y + 1 || win->mouse_y >= rect->y + rect->h - 1) {
		return 0;

	}

	size_t row = (size_t)((lv->scroll_y + win->mouse_y - rect->y - 1) / win->row_height);

	if(row >= lv->vline_count) {
		return 0;

	}

	struct mkgui_logview_vline *visual = logview_visual(lv, row);
	struct mkgui_logview_line *line = logview_get_line(lv, visual->line_seq);
	char *text = logview_text_at(lv, line);
	int32_t x = rect->x + sc(win, 4) - lv->scroll_x;

	if(!text || win->mouse_x < x) {
		return 0;

	}

	struct mkgui_text_layout *layout = logview_layout(win, lv, line, visual->src_off, visual->len);
	uint32_t found = 0;

	if(layout) {
		for(uint32_t i = 0; i < line->link_count && !found; ++i) {
			if(line->links[i].end <= visual->src_off || line->links[i].start >= visual->src_off + visual->len) {
				continue;

			}

			uint32_t first = line->links[i].start > visual->src_off ? line->links[i].start - visual->src_off : 0;
			uint32_t last = line->links[i].end < visual->src_off + visual->len ? line->links[i].end - visual->src_off : visual->len;
			uint32_t position = 0;
			int32_t left = 0;
			int32_t right = 0;

			while(first < last && text_span_next(layout, first, last, &position, &left, &right)) {
				if(win->mouse_x >= x + left && win->mouse_x < x + right) {
					*start = line->links[i].start;
					*end = line->links[i].end;
					*seq = visual->line_seq;
					found = 1;
					break;

				}
			}
		}

		text_layout_release(layout);

	}

	return found;

}

// [=]===^=[ handle_logview_release ]============================================================[=]
static uint32_t handle_logview_release(struct mkgui_window *win, struct mkgui_event *ev, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	struct mkgui_logview_data *lv = find_logview_data(win, id);
	int32_t idx = find_widget_idx(win, id);

	if(lv && idx >= 0 && lv->pressed_link_end && !lv->has_selection && !lv->link_dragged) {
		uint64_t seq;
		uint32_t start;
		uint32_t end;
		int32_t dx = win->mouse_x - lv->pressed_x;
		int32_t dy = win->mouse_y - lv->pressed_y;

		if(dx >= -sc(win, 4) && dx <= sc(win, 4) && dy >= -sc(win, 4) && dy <= sc(win, 4) && logview_link_hit(win, lv, (uint32_t)idx, &seq, &start, &end) && seq == lv->pressed_link_seq && start == lv->pressed_link_start && end == lv->pressed_link_end) {
			struct mkgui_logview_line *line = logview_get_line(lv, seq);
			char *text = logview_text_at(lv, line);
			char *url = malloc((size_t)(end - start) + 1);

			if(url) {
				memcpy(url, text + start, end - start);
				url[end - start] = '\0';
				free(lv->clicked_link);
				lv->clicked_link = url;
				lv->pressed_link_end = 0;
				ev->type = MKGUI_EVENT_LOGVIEW_LINK_CLICKED;
				ev->id = id;
				return 1;

			}
		}
	}

	if(lv) {
		lv->pressed_link_end = 0;

	}

	return 0;

}

// [=]===^=[ render_logview ]=====================================[=]
static void render_logview(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *w = &win->widgets[idx];
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	uint32_t disabled = (w->flags & MKGUI_DISABLED);
	uint32_t focused = (win->focus_id == w->id);
	uint32_t input_bg = disabled_blend(win->theme.input_bg, win->theme.bg, disabled);
	uint32_t border_color = disabled_blend(focused ? win->theme.highlight : win->theme.widget_border, win->theme.bg, disabled);
	draw_patch(win, MKGUI_STYLE_SUNKEN, rx, ry, rw, rh, input_bg, border_color);
	struct mkgui_logview_data *lv = find_logview_data(win, w->id);

	if(!lv || (!lv->growing && lv->max_lines == 0)) {
		return;

	}

	logview_recompute(win, lv, (int32_t)idx);
	int32_t clip_top = ry + 1;
	int32_t clip_bottom = ry + rh - 1;
	int32_t clip_left = rx + 1;
	int32_t clip_right = rx + rw - 1 - (logview_has_scrollbar(win, idx, lv) ? win->scrollbar_w : 0);
	uint32_t default_fg = disabled ? win->theme.text_disabled : win->theme.text;
	int32_t text_pad = sc(win, 4);
	size_t first = logview_first_visible_vline(lv, win->row_height);
	int32_t y = ry + 1 - (int32_t)(lv->scroll_y % win->row_height);

	for(size_t vi = first; vi < lv->vline_count && y < clip_bottom; ++vi) {
		struct mkgui_logview_vline *vl = logview_visual(lv, vi);
		struct mkgui_logview_line *line = logview_get_line(lv, vl->line_seq);

		if(!line) {
			y += win->row_height;
			continue;

		}

		char *src = logview_text_at(lv, line);

		if(!src) {
			break;

		}

		int32_t ty = y + (win->row_height - win->font_height) / 2;
		int32_t base_x = rx + text_pad - lv->scroll_x;
		uint32_t voff = vl->src_off;
		uint32_t vend = voff + vl->len;

		if(vend > line->len) {
			vend = line->len;

		}

		uint32_t length = vend - voff;
		struct mkgui_text_layout *layout = logview_layout(win, lv, line, voff, length);

		if(!layout) {
			y += win->row_height;
			continue;

		}

		for(uint32_t r = 0; r < line->runs_count; ++r) {
			struct mkgui_logview_run *run = logview_get_run(lv, line, r);
			uint32_t start = run->start > voff ? run->start : voff;
			uint32_t end = r + 1 < line->runs_count ? logview_get_run(lv, line, r + 1)->start : line->len;
			end = end < vend ? end : vend;

			if(run->bg && start < end) {
				draw_text_background(win, base_x, y, win->row_height, layout, start - voff, end - voff, run->bg, clip_left, clip_right);

			}
		}

		uint32_t position = voff;
		uint32_t selection_start;
		uint32_t selection_end;

		while(logview_selection_next(lv, vl->line_seq, &position, vend, &selection_start, &selection_end)) {
			draw_text_background(win, base_x, y, win->row_height, layout, selection_start - voff, selection_end - voff, win->theme.selection, clip_left, clip_right);

		}

		for(uint32_t r = 0; r < line->runs_count || (r == 0 && !line->runs_count); ++r) {
			struct mkgui_logview_run *run = line->runs_count ? logview_get_run(lv, line, r) : NULL;
			uint32_t start = run && run->start > voff ? run->start - voff : 0;
			uint32_t end = r + 1 < line->runs_count ? logview_get_run(lv, line, r + 1)->start : vend;
			end = end < vend ? end : vend;

			if(end <= voff || start >= end - voff) {
				continue;

			}

			end -= voff;
			uint32_t color = run && run->fg && !disabled ? run->fg : default_fg;
			position = start + voff;

			while(position < end + voff) {
				uint32_t previous = position;

				if(logview_selection_next(lv, vl->line_seq, &position, end + voff, &selection_start, &selection_end)) {
					push_text_layout_span(base_x, ty, win->font, layout, previous - voff, selection_start - voff, color, clip_left, clip_top, clip_right, clip_bottom);
					push_text_layout_span(base_x, ty, win->font, layout, selection_start - voff, selection_end - voff, win->theme.sel_text, clip_left, clip_top, clip_right, clip_bottom);

				} else {
					push_text_layout_span(base_x, ty, win->font, layout, previous - voff, end, color, clip_left, clip_top, clip_right, clip_bottom);
					break;

				}
			}
		}

		if(layout) {
			for(uint32_t i = 0; i < line->link_count; ++i) {
				uint32_t start = line->links[i].start > voff ? line->links[i].start : voff;
				uint32_t end = line->links[i].end < vend ? line->links[i].end : vend;
				uint32_t position = 0;
				int32_t left = 0;
				int32_t right = 0;

				while(start < end && text_span_next(layout, start - voff, end - voff, &position, &left, &right)) {
					left = base_x + left > clip_left ? base_x + left : clip_left;
					right = base_x + right < clip_right ? base_x + right : clip_right;
					draw_hline(win->pixels, win->win_w, win->win_h, left, ty + win->font_height - 1, right > left ? right - left : 0, win->theme.accent);

				}
			}

			text_layout_release(layout);

		}

		y += win->row_height;

	}

	if(logview_has_scrollbar(win, idx, lv)) {
		int32_t sb_x = rx + rw - win->scrollbar_w;
		draw_rect_fill(win->pixels, win->win_w, win->win_h, sb_x, ry + 1, win->scrollbar_w - 1, rh - 2, win->theme.scrollbar_bg);
		int64_t content_h = logview_total_content_h(win, lv);
		int32_t view_h = rh - 2;
		int32_t min_thumb = sc(win, 20);
		int32_t sb_inset = sc(win, 2);
		int32_t thumb_h = (int32_t)((int64_t)view_h * view_h / content_h);

		if(thumb_h < min_thumb) {
			thumb_h = min_thumb;

		}

		int32_t thumb_y = ry + 1 + (int32_t)((int64_t)lv->scroll_y * (view_h - thumb_h) / (content_h - view_h));
		draw_rounded_rect_fill(win->pixels, win->win_w, win->win_h, sb_x + sb_inset, thumb_y, win->scrollbar_w - sb_inset * 2 - 1, thumb_h, win->theme.scrollbar_thumb, win->theme.corner_radius);

	}
}

// [=]===^=[ logview_free_buffers ]============================================================[=]
static void logview_free_buffers(struct mkgui_logview_data *lv) {
	while(lv->chunks) {
		struct mkgui_logview_chunk *chunk = lv->chunks;
		lv->chunks = chunk->next;
		vm_arena_destroy(&chunk->arena);
		free(chunk);

	}

	vm_arena_destroy(&lv->directories[0]);
	vm_arena_destroy(&lv->directories[1]);
	vm_arena_destroy(&lv->visual_arena);
	vm_arena_destroy(&lv->wrap_arena);
	free(lv->text_arena);

	for(uint64_t seq = lv->line_seq_tail; !lv->growing && seq < lv->line_seq_head; ++seq) {
		free(lv->lines[seq % lv->max_lines].links);

	}

	free(lv->lines);
	free(lv->runs);
	free(lv->pending_text);
	free(lv->pending_runs);
	free(lv->scratch);
	free(lv->clicked_link);
	free(lv->sel_edges[0].spans);
	free(lv->sel_edges[1].spans);
	uint32_t id = lv->widget_id;
	memset(lv, 0, sizeof(*lv));
	lv->widget_id = id;
	lv->cached_width = -1;
	lv->cached_row_h = -1;
	lv->stuck_to_end = 1;

}

// [=]===^=[ mkgui_logview_setup ]============================================================[=]
MKGUI_API void mkgui_logview_setup(struct mkgui_window *win, uint32_t id, uint32_t max_lines, uint32_t arena_bytes) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(lv && max_lines && arena_bytes && max_lines <= UINT32_MAX / MKGUI_LOGVIEW_RUNS_PER_LINE) {
		struct mkgui_logview_data replacement = {0};
		replacement.widget_id = id;
		replacement.max_lines = max_lines;
		replacement.arena_bytes = arena_bytes;
		replacement.max_runs = max_lines * MKGUI_LOGVIEW_RUNS_PER_LINE;

		if(replacement.max_runs < 64) {
			replacement.max_runs = 64;

		}

		replacement.text_arena = calloc(1, arena_bytes);

		if(replacement.text_arena) {
			replacement.lines = calloc(max_lines, sizeof(*replacement.lines));

			if(replacement.lines) {
				replacement.runs = calloc(replacement.max_runs, sizeof(*replacement.runs));

				if(replacement.runs) {
					logview_free_buffers(lv);
					*lv = replacement;
					lv->cached_width = -1;
					lv->cached_row_h = -1;
					lv->stuck_to_end = 1;
					dirty_widget_id(win, id);
					return;

				} else {
					fprintf(stderr, "mkgui: cannot allocate logview styles\n");

				}

				free(replacement.lines);

			} else {
				fprintf(stderr, "mkgui: cannot allocate logview lines\n");

			}

			free(replacement.text_arena);

		} else {
			fprintf(stderr, "mkgui: cannot allocate logview text\n");

		}
	}
}

// [=]===^=[ mkgui_logview_setup_growing ]============================================================[=]
MKGUI_API uint32_t mkgui_logview_setup_growing(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(lv) {
		struct mkgui_logview_data replacement = {0};
		replacement.growing = 1;
		replacement.widget_id = id;
		replacement.line_seq_head = MKGUI_LOGVIEW_ORIGIN;
		replacement.line_seq_tail = MKGUI_LOGVIEW_ORIGIN;
		replacement.cached_head = MKGUI_LOGVIEW_ORIGIN;
		replacement.vline_seq_tail = MKGUI_LOGVIEW_ORIGIN;
		replacement.cached_width = -1;
		replacement.cached_row_h = -1;
		replacement.stuck_to_end = 1;

		if(logview_line_slot(&replacement, MKGUI_LOGVIEW_ORIGIN, 1)) {
			logview_free_buffers(lv);
			*lv = replacement;
			dirty_widget_id(win, id);
			return 1;

		}

		logview_free_buffers(&replacement);

	}

	return 0;

}

// [=]===^=[ mkgui_logview_set_history ]============================================================[=]
MKGUI_API void mkgui_logview_set_history(struct mkgui_window *win, uint32_t id, uint32_t more_history, uint32_t threshold_lines) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(lv && lv->growing) {
		lv->history_enabled = more_history != 0;
		lv->history_more = more_history != 0;
		lv->history_loading = 0;
		lv->history_threshold = threshold_lines;

	}
}

// [=]===^=[ mkgui_logview_prepend_n ]============================================================[=]
MKGUI_API uint32_t mkgui_logview_prepend_n(struct mkgui_window *win, uint32_t id, const char *text, uint32_t len, uint32_t more_history) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(!lv || !lv->growing || (len && (!text || text[len - 1] != '\n'))) {
		return 0;

	}

	uint64_t count = 0;

	for(uint32_t i = 0; i < len; ++i) {
		if(text[i] == '\n') {
			++count;

		}
	}

	if(count > lv->line_seq_tail) {
		return 0;

	}

	int32_t idx = find_widget_idx(win, id);
	lv->failed = 0;
	logview_recompute(win, lv, idx);

	if(lv->failed) {
		return 0;

	}

	struct mkgui_logview_data parser = *lv;
	parser.visual_arena = (struct vm_arena){0};
	parser.vlines = NULL;
	parser.vline_count = 0;
	parser.vline_cap = 0;
	parser.visual_start = 0;
	parser.failed = 0;
	parser.line_seq_head = lv->line_seq_tail - count;
	parser.line_seq_tail = parser.line_seq_head;
	parser.pending_text = NULL;
	parser.pending_len = 0;
	parser.pending_cap = 0;
	parser.pending_runs = NULL;
	parser.pending_runs_count = 0;
	parser.pending_runs_cap = 0;
	parser.cur_flags = 0;
	parser.cur_fg = 0;
	parser.cur_bg = 0;
	parser.esc_state = 0;
	parser.esc_len = 0;

	for(uint32_t i = 0; i < len && !parser.failed; ++i) {
		logview_feed_byte(&parser, (uint8_t)text[i]);

	}

	lv->chunks = parser.chunks;
	lv->directories[0] = parser.directories[0];
	lv->directories[1] = parser.directories[1];
	free(parser.pending_text);
	free(parser.pending_runs);

	if(parser.failed || parser.line_seq_head != lv->line_seq_tail) {
		return 0;

	}

	uint32_t nowrap = (win->widgets[idx].style & MKGUI_LOGVIEW_NOWRAP) != 0;

	for(uint64_t seq = parser.line_seq_tail; seq < parser.line_seq_head && !parser.failed; ++seq) {
		logview_wrap_line(win, &parser, seq, lv->cached_width, nowrap);

	}

	lv->wrap_arena = parser.wrap_arena;
	lv->wrap_used = parser.wrap_used;
	lv->wrap_last_seq = parser.wrap_last_seq;

	if(parser.failed || !logview_visual_reserve(lv, lv->vline_count + parser.vline_count)) {
		vm_arena_destroy(&parser.visual_arena);
		lv->failed = 0;
		return 0;

	}

	if(parser.vline_count) {
		lv->visual_start = (lv->visual_start + lv->vline_cap - parser.vline_count) % lv->vline_cap;

		for(size_t i = 0; i < parser.vline_count; ++i) {
			*logview_visual(lv, i) = *logview_visual(&parser, i);

		}

		lv->vline_count += parser.vline_count;

	}

	lv->vline_seq_tail = parser.line_seq_tail;
	lv->max_measured_width = parser.max_measured_width;
	lv->wrap_min_width = parser.wrap_min_width;
	lv->wrap_max_width = parser.wrap_max_width;

	if(!lv->stuck_to_end) {
		lv->scroll_y += (int64_t)parser.vline_count * win->row_height;

	}

	vm_arena_destroy(&parser.visual_arena);
	lv->line_seq_tail -= count;
	lv->history_more = more_history != 0;
	lv->history_loading = 0;
	logview_recompute(win, lv, idx);
	dirty_widget_id(win, id);
	return 1;

}

// [=]===^=[ mkgui_logview_prepend ]============================================================[=]
MKGUI_API uint32_t mkgui_logview_prepend(struct mkgui_window *win, uint32_t id, const char *text, uint32_t more_history) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	if(!text) {
		return mkgui_logview_prepend_n(win, id, NULL, 0, more_history);

	}

	size_t len = strlen(text);

	if(len > UINT32_MAX) {
		return 0;

	}

	return mkgui_logview_prepend_n(win, id, text, (uint32_t)len, more_history);

}

// [=]===^=[ mkgui_logview_get_line_count64 ]============================================================[=]
MKGUI_API uint64_t mkgui_logview_get_line_count64(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);
	struct mkgui_logview_data *lv = find_logview_data(win, id);
	return lv ? lv->line_seq_head - lv->line_seq_tail : 0;

}

// [=]===^=[ mkgui_logview_get_clicked_link ]============================================================[=]
MKGUI_API const char *mkgui_logview_get_clicked_link(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, NULL);
	struct mkgui_logview_data *lv = find_logview_data(win, id);
	return lv ? lv->clicked_link : NULL;

}

// [=]===^=[ mkgui_logview_append_n ]=============================[=]
MKGUI_API void mkgui_logview_append_n(struct mkgui_window *win, uint32_t id, const char *text, uint32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);

	if(!text || len == 0) {
		return;

	}

	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(!lv || (!lv->growing && lv->max_lines == 0)) {
		return;

	}

	lv->failed = 0;

	for(uint32_t i = 0; i < len && !lv->failed; ++i) {
		logview_feed_byte(lv, (uint8_t)text[i]);

	}

	if(lv->failed) {
		fprintf(stderr, "mkgui: cannot append logview text\n");

	}

	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_logview_append ]===============================[=]
MKGUI_API void mkgui_logview_append(struct mkgui_window *win, uint32_t id, const char *text) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);

	if(!text) {
		return;

	}

	mkgui_logview_append_n(win, id, text, (uint32_t)strlen(text));

}

// [=]===^=[ mkgui_logview_clear ]============================================================[=]
MKGUI_API void mkgui_logview_clear(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(lv) {
		struct mkgui_logview_data cleared = {0};
		cleared.widget_id = id;
		cleared.growing = lv->growing;
		cleared.cached_width = -1;
		cleared.cached_row_h = -1;
		cleared.stuck_to_end = 1;

		if(lv->growing) {
			cleared.line_seq_head = MKGUI_LOGVIEW_ORIGIN;
			cleared.line_seq_tail = MKGUI_LOGVIEW_ORIGIN;
			cleared.cached_head = MKGUI_LOGVIEW_ORIGIN;
			cleared.vline_seq_tail = MKGUI_LOGVIEW_ORIGIN;

		} else {
			cleared.max_lines = lv->max_lines;
			cleared.arena_bytes = lv->arena_bytes;
			cleared.max_runs = lv->max_runs;
			cleared.text_arena = lv->text_arena;
			cleared.lines = lv->lines;
			cleared.runs = lv->runs;

			for(uint64_t seq = lv->line_seq_tail; seq < lv->line_seq_head; ++seq) {
				free(lv->lines[seq % lv->max_lines].links);
				lv->lines[seq % lv->max_lines].links = NULL;

			}

			lv->text_arena = NULL;
			lv->lines = NULL;
			lv->runs = NULL;
			lv->line_seq_head = 0;
			lv->line_seq_tail = 0;

		}

		logview_free_buffers(lv);
		*lv = cleared;
		dirty_widget_id(win, id);

	}
}

// [=]===^=[ mkgui_logview_get_line_count ]============================================================[=]
MKGUI_API uint32_t mkgui_logview_get_line_count(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	uint64_t count = mkgui_logview_get_line_count64(win, id);
	return count > UINT32_MAX ? UINT32_MAX : (uint32_t)count;

}

// [=]===^=[ mkgui_logview_scroll_to_end ]========================[=]
MKGUI_API void mkgui_logview_scroll_to_end(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK(win);
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(!lv) {
		return;

	}

	lv->stuck_to_end = 1;
	int32_t idx = find_widget_idx(win, id);

	if(idx < 0) {
		return;

	}

	logview_recompute(win, lv, idx);
	dirty_widget_id(win, id);

}

// [=]===^=[ mkgui_logview_is_at_end ]=============================[=]
MKGUI_API uint32_t mkgui_logview_is_at_end(struct mkgui_window *win, uint32_t id) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 1);
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(!lv) {
		return 1;

	}

	return lv->stuck_to_end;

}

// [=]===^=[ mkgui_logview_get_selection_text ]====================[=]
MKGUI_API uint32_t mkgui_logview_get_selection_text(struct mkgui_window *win, uint32_t id, char *out, uint32_t out_size) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, id);

	MKGUI_CHECK_VAL(win, 0);

	if(!out || out_size == 0) {
		return 0;

	}

	out[0] = '\0';
	struct mkgui_logview_data *lv = find_logview_data(win, id);

	if(!lv) {
		return 0;

	}

	uint64_t lo_seq, hi_seq;
	uint32_t lo_off, hi_off;

	if(!logview_sel_range(lv, &lo_seq, &lo_off, &hi_seq, &hi_off)) {
		return 0;

	}

	uint32_t written = 0;

	for(uint64_t s = lo_seq; s <= hi_seq && written < out_size - 1; ++s) {
		struct mkgui_logview_line *line = logview_get_line(lv, s);

		if(!line) {
			continue;

		}

		char *src = logview_text_at(lv, line);

		if(!src) {
			break;

		}

		uint32_t position = 0;
		uint32_t start;
		uint32_t end;

		while(logview_selection_next(lv, s, &position, line->len, &start, &end)) {
			uint32_t want = end - start;
			uint32_t avail = out_size - 1 - written;

			if(want > avail) {
				want = avail;

				while(want && ((uint8_t)src[start + want] & 0xc0) == 0x80) {
					--want;

				}

				memcpy(&out[written], &src[start], want);
				written += want;
				out[written] = '\0';
				return written;

			}

			memcpy(&out[written], &src[start], want);
			written += want;

		}

		if(s < hi_seq && written < out_size - 1) {
			out[written++] = '\n';

		}
	}

	out[written] = '\0';
	return written;

}

// [=]===^=[ handle_logview_key ]============================================================[=]
static uint32_t handle_logview_key(struct mkgui_window *win, struct mkgui_event *ev, uint32_t ks, uint32_t keymod, char *buf, int32_t len) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_for_id(win, win->focus_id);

	struct mkgui_logview_data *lv = find_logview_data(win, win->focus_id);
	int32_t idx = find_widget_idx(win, win->focus_id);

	if(!lv || idx < 0 || (keymod & MKGUI_MOD_ALT)) {
		return 0;

	}

	logview_recompute(win, lv, idx);
	int32_t view_h = win->rects[idx].h - 2;
	int64_t maximum = logview_total_content_h(win, lv) - view_h;

	if(maximum < 0) {
		maximum = 0;

	}

	switch(ks) {
		case MKGUI_KEY_HOME: {
			lv->scroll_y = 0;

		} break;

		case MKGUI_KEY_END: {
			lv->scroll_y = maximum;

		} break;

		case MKGUI_KEY_UP: {
			lv->scroll_y -= win->row_height;

		} break;

		case MKGUI_KEY_DOWN: {
			lv->scroll_y += win->row_height;

		} break;

		case MKGUI_KEY_PAGE_UP: {
			lv->scroll_y -= view_h;

		} break;

		case MKGUI_KEY_PAGE_DOWN: {
			lv->scroll_y += view_h;

		} break;

		default: {
			return 0;

		}
	}

	logview_clamp_scroll(lv, logview_total_content_h(win, lv), view_h);
	lv->stuck_to_end = lv->scroll_y >= maximum;
	dirty_widget(win, (uint32_t)idx);
	return 0;

}

// [=]===^=[ handle_logview_click ]==============================[=]
static uint32_t handle_logview_click(struct mkgui_window *win, struct mkgui_event *ev, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);

	struct mkgui_widget *hw = &win->widgets[idx];
	struct mkgui_logview_data *lv = find_logview_data(win, hw->id);

	if(!lv) {
		return 0;

	}

	logview_recompute(win, lv, (int32_t)idx);

	if(logview_has_scrollbar(win, idx, lv)) {
		int32_t sb_off = logview_sb_hit(win, idx, lv, win->mouse_x, win->mouse_y);

		if(sb_off >= 0) {
			win->drag_scrollbar_id = hw->id;
			win->drag_scrollbar_offset = sb_off;
			return 0;

		}
	}

	lv->pressed_link_end = 0;
	lv->link_dragged = 0;
	lv->pressed_x = win->mouse_x;
	lv->pressed_y = win->mouse_y;
	logview_link_hit(win, lv, idx, &lv->pressed_link_seq, &lv->pressed_link_start, &lv->pressed_link_end);
	size_t vline;
	uint32_t off;
	int32_t hit_x;
	logview_hit_vline(win, lv, win->rects[idx].x, win->rects[idx].y, win->mouse_y, win->mouse_x, 0, &vline, &off, &hit_x);
	uint64_t seq;
	uint32_t soff;
	logview_vline_to_pos(lv, vline, off, &seq, &soff);
	lv->sel_anchor_line_seq = seq;
	lv->sel_anchor_off = soff;
	lv->sel_cursor_line_seq = seq;
	lv->sel_cursor_off = soff;
	logview_hit_vline(win, lv, win->rects[idx].x, win->rects[idx].y, win->mouse_y, win->mouse_x, -1, &vline, &off, &hit_x);
	logview_vline_to_pos(lv, vline, off, &seq, &lv->sel_anchor_left_off);
	logview_hit_vline(win, lv, win->rects[idx].x, win->rects[idx].y, win->mouse_y, win->mouse_x, 1, &vline, &off, &hit_x);
	logview_vline_to_pos(lv, vline, off, &seq, &lv->sel_anchor_right_off);
	lv->sel_anchor_row_off = lv->vline_count ? logview_visual(lv, vline)->src_off : 0;
	lv->sel_anchor_x = hit_x;
	logview_select_visual(win, lv, vline, hit_x);
	win->drag_select_id = hw->id;
	dirty_widget(win, idx);

	if(seq >= lv->line_seq_tail && seq < lv->line_seq_head) {
		ev->type = MKGUI_EVENT_LOGVIEW_LINE_CLICKED;
		ev->id = hw->id;
		ev->value = (int32_t)(seq - lv->line_seq_tail);
		return 1;

	}

	return 0;

}
