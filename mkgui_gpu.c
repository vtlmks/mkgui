// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

struct mkgui_gpu_primitive {
	int32_t rectangle[4];
	int32_t clip[4];
	int32_t paint[4];
	int32_t shape[4];
	int32_t extra[4];
	uint8_t color[4];
};

struct mkgui_gpu_page {
	struct mkgui_gpu_page *next;
	GLuint texture;
	int32_t width, height;
	int32_t x, y, row_height;
};

struct mkgui_gpu_image {
	struct mkgui_gpu_image *next;
	struct mkgui_gpu_page *page;
	void *key;
	uint64_t version;
	uint32_t identity;
	int32_t x, y, width, height;
};

struct mkgui_gpu_store {
	struct mkgui_gpu_store *next;
	struct mkgui_gpu_primitive *mapped;
	GLuint buffer, array;
	uint32_t used, capacity, touched;
	GLsync fence;
};

struct mkgui_gpu_range {
	struct mkgui_gpu_store *store;
	struct mkgui_gpu_page *page;
	uint32_t first, count;
};

struct mkgui_gpu_ranges {
	struct mkgui_gpu_range *items;
	uint32_t count, capacity;
};

struct mkgui_gpu_command {
	uint32_t vertices, instances, first, base;
};

struct mkgui_gpu_snapshot {
	struct mkgui_widget widget;
	struct mkgui_rect rect;
	int32_t clip[4];
	uint32_t interaction;
	uint64_t epoch, icon_serial;
	size_t data_size;
	uint8_t data[];
};

struct mkgui_gpu_widget {
	struct mkgui_gpu_ranges body, text;
	struct mkgui_gpu_snapshot *snapshot;
	uint32_t aux_index, reused;
};

struct mkgui_gpu {
	struct mkwin_gl_surface *surface;
	struct mkwin_gl_binding previous;
	struct mkgui_gpu_page *pages;
	struct mkgui_gpu_page *batch_page;
	struct mkgui_gpu_page scroll;
	struct mkgui_gpu_image *images[1024];
	GLuint program, buffer, framebuffer, array;
	GLint screen_uniform;
	uint32_t primitive_count, batch_first;
	uint32_t failed;
	uint32_t stream_slot;
	struct mkgui_gpu_primitive *mapped;
	GLsync stream_fences[3];
	PFNGLBUFFERSTORAGEPROC buffer_storage;
	PFNGLMAPBUFFERRANGEPROC map_buffer_range;
	PFNGLUNMAPBUFFERPROC unmap_buffer;
	PFNGLFENCESYNCPROC fence_sync;
	PFNGLCLIENTWAITSYNCPROC client_wait_sync;
	PFNGLDELETESYNCPROC delete_sync;
	PFNGLDRAWARRAYSINSTANCEDBASEINSTANCEPROC draw_instances_base;
	struct mkgui_gpu_store *stores, *store;
	struct mkgui_gpu_ranges pending;
	struct mkgui_gpu_ranges background;
	struct mkgui_gpu_ranges *capture;
	struct mkgui_gpu_widget *owner, *widgets;
	uint32_t widget_capacity, retaining, retain_enabled;
	uint64_t retain_epoch, stored_primitives, last_primitives, frame_generated, frame_reused;
	struct mkgui_theme retained_theme;
	struct mkgui_font_instance *retained_font;
	float retained_scale;
	int32_t retained_width, retained_height;
	uint64_t background_epoch;
	struct mkgui_widget samples[8];
	struct mkgui_rect sample_rects[8];
	uint8_t sample_data[8][offsetof(struct mkgui_input_data, undo)];
	size_t sample_sizes[8];
	uint32_t samples_valid;
	int32_t sample_width, sample_height;
	struct mkgui_theme sample_theme;
	GLuint indirect_buffer;
	struct mkgui_gpu_command *indirect;
	uint32_t indirect_slot;
	GLsync indirect_fences[3];
	PFNGLMULTIDRAWARRAYSINDIRECTPROC multi_draw;
	uint64_t frame_indirect_bytes;
	uint64_t frame_primitives, frame_upload_bytes, frame_draws;
	PFNGLCREATESHADERPROC create_shader;
	PFNGLSHADERSOURCEPROC shader_source;
	PFNGLCOMPILESHADERPROC compile_shader;
	PFNGLGETSHADERIVPROC get_shader;
	PFNGLGETSHADERINFOLOGPROC shader_log;
	PFNGLDELETESHADERPROC delete_shader;
	PFNGLCREATEPROGRAMPROC create_program;
	PFNGLATTACHSHADERPROC attach_shader;
	PFNGLBINDATTRIBLOCATIONPROC bind_attribute;
	PFNGLLINKPROGRAMPROC link_program;
	PFNGLGETPROGRAMIVPROC get_program;
	PFNGLGETPROGRAMINFOLOGPROC program_log;
	PFNGLDELETEPROGRAMPROC delete_program;
	PFNGLUSEPROGRAMPROC use_program;
	PFNGLBLENDFUNCSEPARATEPROC blend_function;
	PFNGLGETUNIFORMLOCATIONPROC uniform_location;
	PFNGLUNIFORM2FPROC uniform_2f;
	PFNGLENABLEVERTEXATTRIBARRAYPROC enable_attribute;
	PFNGLVERTEXATTRIBPOINTERPROC attribute_pointer;
	PFNGLVERTEXATTRIBIPOINTERPROC integer_pointer;
	PFNGLVERTEXATTRIBDIVISORPROC attribute_divisor;
	PFNGLDRAWARRAYSINSTANCEDPROC draw_instances;
	PFNGLGENVERTEXARRAYSPROC gen_vertex_arrays;
	PFNGLDELETEVERTEXARRAYSPROC delete_vertex_arrays;
	PFNGLBINDVERTEXARRAYPROC bind_vertex_array;
	PFNGLGENFRAMEBUFFERSPROC gen_framebuffers;
	PFNGLDELETEFRAMEBUFFERSPROC delete_framebuffers;
	PFNGLBINDFRAMEBUFFERPROC bind_framebuffer;
	PFNGLFRAMEBUFFERTEXTURE2DPROC framebuffer_texture;
	PFNGLCHECKFRAMEBUFFERSTATUSPROC framebuffer_status;
};

static struct mkgui_gpu *gpu_active;
static struct mkgui_gpu_primitive gpu_primitives[32768];

static char gpu_vertex_source[] =
	"#version 330 core\n"
	"layout(location = 0) in ivec4 rectangle;\n"
	"layout(location = 1) in ivec4 clip;\n"
	"layout(location = 2) in ivec4 paint;\n"
	"layout(location = 3) in ivec4 shape;\n"
	"layout(location = 4) in ivec4 extra;\n"
	"layout(location = 5) in vec4 tint;\n"
	"uniform vec2 screen_size;\n"
	"flat out ivec4 rect_data, paint_data, shape_data, extra_data;\n"
	"flat out vec4 color;\n"
	"void main() {\n"
	" vec2 corner = vec2(gl_VertexID & 1, (gl_VertexID >> 1) & 1);\n"
	" vec2 position = mix(vec2(clip.xy), vec2(clip.zw), corner);\n"
	" gl_Position = vec4(position / screen_size * 2.0 - 1.0, 0.0, 1.0);\n"
	" rect_data = rectangle;\n"
	" paint_data = paint;\n"
	" shape_data = shape;\n"
	" extra_data = extra;\n"
	" color = tint;\n"
	"}\n";

static char gpu_fragment_source[] =
	"#version 330 core\n"
	"uniform sampler2D atlas;\n"
	"flat in ivec4 rect_data, paint_data, shape_data, extra_data;\n"
	"flat in vec4 color;\n"
	"layout(location = 0) out vec4 pixel_color;\n"
	"void main() {\n"
	" ivec2 p = ivec2(gl_FragCoord.xy) - rect_data.xy;\n"
	" int kind = shape_data.x;\n"
	" vec4 result = color;\n"
	" if(kind == 1 || kind == 3 || kind == 9) {\n"
	"  ivec2 pixel = ivec2(uvec2(p) * uvec2(paint_data.zw) / uvec2(rect_data.zw));\n"
	"  vec4 sample_color = texelFetch(atlas, paint_data.xy + pixel, 0);\n"
	"  if(kind == 1) {\n"
	"   result.a *= sample_color.r;\n"
	"  } else if(kind == 3) {\n"
	"   pixel_color = sample_color;\n"
	"   return;\n"
	"  } else {\n"
	"   result = sample_color;\n"
	"  }\n"
	" } else if(kind == 2) {\n"
	"  ivec2 corner = min(p, rect_data.zw - ivec2(1) - p);\n"
	"  int radius = shape_data.y;\n"
	"  if(corner.x < radius && corner.y < radius) {\n"
	"   int count = 0;\n"
	"   for(int sy = 0; sy < 4; ++sy) {\n"
	"    for(int sx = 0; sx < 4; ++sx) {\n"
	"     ivec2 d = 8 * (ivec2(radius) - corner) - ivec2(2 * sx + 1, 2 * sy + 1);\n"
	"     if(d.x * d.x + d.y * d.y <= 64 * radius * radius) {\n"
	"      ++count;\n"
	"     }\n"
	"    }\n"
	"   }\n"
	"   result.a *= float(count * 255 / 16) / 255.0;\n"
	"  }\n"
	" } else if(kind == 4) {\n"
	"  ivec2 a = shape_data.yz, b = ivec2(shape_data.w, extra_data.x), c = extra_data.yz;\n"
	"  int coverage = 0;\n"
	"  for(int sub = 0; sub < 4; ++sub) {\n"
	"   int y = p.y * 4 + sub;\n"
	"   if(y >= a.y * 4 && y < c.y * 4) {\n"
	"    int left = (c.x - a.x) * 8 * (y - a.y * 4) / ((c.y - a.y) * 4) + a.x * 8;\n"
	"    int right;\n"
	"    if(y < b.y * 4) {\n"
	"     right = (b.x - a.x) * 8 * (y - a.y * 4) / ((b.y - a.y) * 4) + a.x * 8;\n"
	"    } else {\n"
	"     right = (c.x - b.x) * 8 * (y - b.y * 4) / ((c.y - b.y) * 4) + b.x * 8;\n"
	"    }\n"
	"    coverage += max(0, min(max(left, right), p.x * 8 + 8) - max(min(left, right), p.x * 8));\n"
	"   }\n"
	"  }\n"
	"  result.a *= float(coverage * 255 / 32) / 255.0;\n"
	" } else if(kind == 10 || kind == 13) {\n"
	"  ivec2 d = p - ivec2(shape_data.y);\n"
	"  int outer_count = 0, inner_count = 0;\n"
	"  for(int sy = 0; sy < 4; ++sy) {\n"
	"   for(int sx = 0; sx < 4; ++sx) {\n"
	"    ivec2 sample_point = d * 8 + ivec2(2 * sx + 1, 2 * sy + 1);\n"
	"    int distance = sample_point.x * sample_point.x + sample_point.y * sample_point.y;\n"
	"    if(distance <= 64 * shape_data.y * shape_data.y) {\n"
	"     ++outer_count;\n"
	"    }\n"
	"    if(distance <= 64 * shape_data.z * shape_data.z) {\n"
	"     ++inner_count;\n"
	"    }\n"
	"   }\n"
	"  }\n"
	"  int count = kind == 13 ? (shape_data.w == 0 ? inner_count : outer_count - inner_count) : outer_count;\n"
	"  if(kind == 10 && d.x * d.x + d.y * d.y <= (shape_data.y - 1) * (shape_data.y - 1)) {\n"
	"   count = 16;\n"
	"  }\n"
	"  result.a *= float(count * 255 / 16) / 255.0;\n"
	" } else if(kind == 12) {\n"
	"  float remaining = 1.0;\n"
	"  int radius = extra_data.z;\n"
	"  int inner = max(0, radius - 8);\n"
	"  for(int i = 0; i <= extra_data.y * 8; ++i) {\n"
	"   ivec2 center = shape_data.yz * 8 + ivec2(shape_data.w * i / extra_data.y, extra_data.x * i / extra_data.y);\n"
	"   ivec2 delta = p * 8 + ivec2(4) - center;\n"
	"   int distance = delta.x * delta.x + delta.y * delta.y;\n"
	"   if(distance < radius * radius) {\n"
	"    int alpha = distance <= inner * inner ? 255 : (radius * radius - distance) * 255 / (radius * radius - inner * inner);\n"
	"    remaining *= 1.0 - float(alpha) / 255.0;\n"
	"   }\n"
	"  }\n"
	"  result.a *= 1.0 - remaining;\n"
	" } else if(kind == 5) {\n"
	"  int distance = abs(p.x - p.y - shape_data.y - shape_data.z);\n"
	"  result.a *= float(max(0, 30 * (shape_data.z - distance) / (shape_data.z + 1))) / 255.0;\n"
	" } else if(kind == 6 || kind == 7) {\n"
	"  float span = kind == 6 ? float(rect_data.w - 1 - p.y) / float(rect_data.w - 1) * float(rect_data.z) : float(p.x) / float(rect_data.z - 1) * float(rect_data.w);\n"
	"  int offset = kind == 6 ? p.x : p.y;\n"
	"  if(offset >= int(span)) {\n"
	"   result.a *= offset == int(span) && fract(span) > 0.01 ? float(int(fract(span) * 255.0)) / 255.0 : 0.0;\n"
	"  }\n"
	" }\n"
	" if(result.a == 0.0) {\n"
	"  discard;\n"
	" }\n"
	" pixel_color = vec4(result.rgb * result.a, result.a);\n"
	"}\n";

// [=]===^=[ gpu_shader ]======================================================================[=]
static GLuint gpu_shader(struct mkgui_gpu *gpu, GLenum type, char *source) {
	GLuint shader = gpu->create_shader(type);

	if(shader) {
		const char *text = source;
		GLint compiled = 0;

		gpu->shader_source(shader, 1, &text, NULL);
		gpu->compile_shader(shader);
		gpu->get_shader(shader, GL_COMPILE_STATUS, &compiled);

		if(compiled) {
			return shader;

		}

		char log[4096];

		gpu->shader_log(shader, sizeof(log), NULL, log);
		fprintf(stderr, "mkgui: GPU shader compilation failed: %s\n", log);
		gpu->delete_shader(shader);

	}

	return 0;

}

// [=]===^=[ gpu_ranges_add ]==================================================================[=]
__attribute__((always_inline))
static inline void gpu_ranges_add(struct mkgui_gpu *gpu, struct mkgui_gpu_ranges *ranges, struct mkgui_gpu_store *store, struct mkgui_gpu_page *page, uint32_t first, uint32_t count) {
	if(ranges->count) {
		struct mkgui_gpu_range *last = &ranges->items[ranges->count - 1];

		if(last->store == store && (!last->page || !page || last->page == page) && last->first + last->count == first) {
			last->count += count;

			if(page) {
				last->page = page;

			}
			return;

		}
	}

	if(ranges->count == ranges->capacity) {
		uint32_t capacity = ranges->capacity ? ranges->capacity * 2 : 2;
		struct mkgui_gpu_range *items = realloc(ranges->items, (size_t)capacity * sizeof(*items));

		if(!items) {
			gpu->failed = 1;
			return;

		}

		ranges->items = items;
		ranges->capacity = capacity;

	}

	ranges->items[ranges->count++] = (struct mkgui_gpu_range){ store, page, first, count };

}

// [=]===^=[ gpu_store_array ]=================================================================[=]
static void gpu_store_array(struct mkgui_gpu *gpu, GLuint buffer, GLuint array) {
	gpu->bind_vertex_array(array);
	gpu->surface->bind_buffer(GL_ARRAY_BUFFER, buffer);
	gpu->integer_pointer(0, 4, GL_INT, sizeof(*gpu_primitives), (void *)offsetof(struct mkgui_gpu_primitive, rectangle));
	gpu->integer_pointer(1, 4, GL_INT, sizeof(*gpu_primitives), (void *)offsetof(struct mkgui_gpu_primitive, clip));
	gpu->integer_pointer(2, 4, GL_INT, sizeof(*gpu_primitives), (void *)offsetof(struct mkgui_gpu_primitive, paint));
	gpu->integer_pointer(3, 4, GL_INT, sizeof(*gpu_primitives), (void *)offsetof(struct mkgui_gpu_primitive, shape));
	gpu->integer_pointer(4, 4, GL_INT, sizeof(*gpu_primitives), (void *)offsetof(struct mkgui_gpu_primitive, extra));
	gpu->attribute_pointer(5, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(*gpu_primitives), (void *)offsetof(struct mkgui_gpu_primitive, color));

	for(uint32_t i = 0; i < 6; ++i) {
		gpu->enable_attribute(i);
		gpu->attribute_divisor(i, 1);

	}
}

// [=]===^=[ gpu_ranges_draw ]=================================================================[=]
static void gpu_ranges_draw(struct mkgui_gpu *gpu, struct mkgui_gpu_ranges *ranges) {
	uint32_t i = 0;

	while(i < ranges->count) {
		struct mkgui_gpu_range *range = &ranges->items[i];
		uint32_t end = i + 1;

		while(end < ranges->count && end - i < 4096 && ranges->items[end].store == range->store && ranges->items[end].page == range->page) {
			++end;

		}

		gpu->bind_vertex_array(range->store->array);
		glBindTexture(GL_TEXTURE_2D, range->page ? range->page->texture : 0);

		if(end - i >= 4 && gpu->indirect) {
			uint32_t slot = gpu->indirect_slot;

			if(gpu->indirect_fences[slot]) {
				GLenum status = gpu->client_wait_sync(gpu->indirect_fences[slot], GL_SYNC_FLUSH_COMMANDS_BIT, GL_TIMEOUT_IGNORED);

				if(status == GL_WAIT_FAILED) {
					gpu->failed = 1;

				}

				gpu->delete_sync(gpu->indirect_fences[slot]);

			}

			for(uint32_t j = i; j < end; ++j) {
				struct mkgui_gpu_range *part = &ranges->items[j];

				gpu->indirect[slot * 4096 + j - i] = (struct mkgui_gpu_command){ 4, part->count, 0, part->first };
				gpu->frame_primitives += part->count;

			}

			gpu->surface->bind_buffer(GL_DRAW_INDIRECT_BUFFER, gpu->indirect_buffer);
			gpu->multi_draw(GL_TRIANGLE_STRIP, (void *)((uintptr_t)slot * 4096 * sizeof(*gpu->indirect)), (GLsizei)(end - i), 0);
			gpu->surface->bind_buffer(GL_DRAW_INDIRECT_BUFFER, 0);
			gpu->indirect_fences[slot] = gpu->fence_sync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
			gpu->indirect_slot = (slot + 1) % 3;
			gpu->frame_indirect_bytes += (end - i) * sizeof(*gpu->indirect);
			++gpu->frame_draws;

		} else {
			for(uint32_t j = i; j < end; ++j) {
				struct mkgui_gpu_range *part = &ranges->items[j];

				gpu->draw_instances_base(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)part->count, part->first);
				gpu->frame_primitives += part->count;
				++gpu->frame_draws;

			}
		}

		range->store->touched = 1;
		i = end;

	}

	ranges->count = 0;

}

// [=]===^=[ gpu_store_create ]================================================================[=]
static struct mkgui_gpu_store *gpu_store_create(struct mkgui_gpu *gpu, uint32_t capacity) {
	struct mkgui_gpu_store *store = calloc(1, sizeof(*store));

	if(store) {
		gpu->surface->gen_buffers(1, &store->buffer);

		if(store->buffer) {
			gpu->gen_vertex_arrays(1, &store->array);

			if(store->array) {
				GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;

				store->capacity = capacity;
				gpu->surface->bind_buffer(GL_ARRAY_BUFFER, store->buffer);
				gpu->buffer_storage(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)capacity * sizeof(*store->mapped)), NULL, flags);
				store->mapped = gpu->map_buffer_range(GL_ARRAY_BUFFER, 0, (GLsizeiptr)((size_t)capacity * sizeof(*store->mapped)), flags);

				if(store->mapped) {
					gpu_store_array(gpu, store->buffer, store->array);
					return store;

				} else {
					fprintf(stderr, "mkgui: cannot map retained GPU commands\n");
				}

				gpu->delete_vertex_arrays(1, &store->array);

			} else {
				fprintf(stderr, "mkgui: cannot allocate retained GPU vertex array\n");
			}

			gpu->surface->delete_buffers(1, &store->buffer);

		} else {
			fprintf(stderr, "mkgui: cannot allocate retained GPU commands\n");
		}

		free(store);

	} else {
		fprintf(stderr, "mkgui: cannot allocate retained GPU storage metadata\n");
	}

	gpu->failed = 1;
	return NULL;

}

// [=]===^=[ gpu_retain_begin ]================================================================[=]
static void gpu_retain_begin(struct mkgui_gpu *gpu) {
	if(!gpu->stores) {
		gpu->stores = calloc(1, sizeof(*gpu->stores));

		if(!gpu->stores) {
			gpu->failed = 1;
			return;

		}

		gpu->stores->mapped = gpu->mapped;
		gpu->stores->buffer = gpu->buffer;
		gpu->stores->array = gpu->array;
		gpu->stores->capacity = (uint32_t)(sizeof(gpu_primitives) / sizeof(*gpu_primitives)) * 3;

	}

	uint64_t capacity = 0;

	for(struct mkgui_gpu_store *store = gpu->stores; store; store = store->next) {
		capacity += store->capacity;

	}

	if(capacity < gpu->last_primitives * 3) {
		struct mkgui_gpu_store *last = gpu->stores;

		while(last->next) {
			last = last->next;

		}

		uint32_t additional = (uint32_t)(gpu->last_primitives * 3 - capacity);

		last->next = gpu_store_create(gpu, additional > 98304 ? additional : 98304);

		if(!last->next) {
			return;

		}

		capacity += last->next->capacity;

	}

	if(capacity - gpu->stored_primitives < gpu->last_primitives + 1024) {
		for(struct mkgui_gpu_store *store = gpu->stores; store; store = store->next) {
			if(store->fence) {
				GLenum status = gpu->client_wait_sync(store->fence, GL_SYNC_FLUSH_COMMANDS_BIT, GL_TIMEOUT_IGNORED);

				if(status == GL_WAIT_FAILED) {
					gpu->failed = 1;

				}

				gpu->delete_sync(store->fence);
				store->fence = NULL;

			}

			store->used = 0;

		}

		gpu->stored_primitives = 0;
		++gpu->retain_epoch;

	}

	gpu->store = gpu->stores;
	gpu->retaining = 1;

}

// [=]===^=[ gpu_batch ]=======================================================================[=]
static void gpu_batch(struct mkgui_gpu *gpu) {
	if(gpu->retaining) {
		if(gpu->primitive_count) {
			gpu_ranges_add(gpu, gpu->capture ? gpu->capture : &gpu->pending, gpu->store, gpu->batch_page, gpu->batch_first, gpu->primitive_count);
			gpu->primitive_count = 0;

		}

		if(!gpu->capture) {
			gpu_ranges_draw(gpu, &gpu->pending);

		}

		return;

	}

	if(gpu->primitive_count) {
		struct mkwin_gl_surface *surface = gpu->surface;

		surface->bind_buffer(GL_ARRAY_BUFFER, gpu->buffer);

		if(gpu->batch_page) {
			glBindTexture(GL_TEXTURE_2D, gpu->batch_page->texture);

		}

		if(gpu->mapped) {
			gpu->draw_instances_base(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)gpu->primitive_count, gpu->stream_slot * (uint32_t)(sizeof(gpu_primitives) / sizeof(*gpu_primitives)));
			gpu->stream_fences[gpu->stream_slot] = gpu->fence_sync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
			gpu->stream_slot = (gpu->stream_slot + 1) % 3;

		} else {
			surface->buffer_data(GL_ARRAY_BUFFER, (GLsizeiptr)(gpu->primitive_count * sizeof(*gpu_primitives)), gpu_primitives, GL_STREAM_DRAW);
			gpu->draw_instances(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)gpu->primitive_count);

		}

		gpu->frame_primitives += gpu->primitive_count;
		++gpu->frame_draws;
		gpu->primitive_count = 0;

	}
}

// [=]===^=[ gpu_create ]======================================================================[=]
static struct mkgui_gpu *gpu_create(struct mkwin_gl_surface *surface) {
	struct mkgui_gpu *gpu = calloc(1, sizeof(*gpu));

	if(gpu) {
		struct mkwin_gl_binding previous;

		gpu->surface = surface;
		char *retain = getenv("MKGUI_GL_RETAIN");

		gpu->retain_enabled = !retain || strcmp(retain, "0") != 0;
		gpu->retain_epoch = 1;

		if(mkwin_gl_bind(surface, &previous)) {
			gpu->create_shader = (PFNGLCREATESHADERPROC)mkwin_gl_proc("glCreateShader");
			gpu->shader_source = (PFNGLSHADERSOURCEPROC)mkwin_gl_proc("glShaderSource");
			gpu->compile_shader = (PFNGLCOMPILESHADERPROC)mkwin_gl_proc("glCompileShader");
			gpu->get_shader = (PFNGLGETSHADERIVPROC)mkwin_gl_proc("glGetShaderiv");
			gpu->shader_log = (PFNGLGETSHADERINFOLOGPROC)mkwin_gl_proc("glGetShaderInfoLog");
			gpu->delete_shader = (PFNGLDELETESHADERPROC)mkwin_gl_proc("glDeleteShader");
			gpu->create_program = (PFNGLCREATEPROGRAMPROC)mkwin_gl_proc("glCreateProgram");
			gpu->attach_shader = (PFNGLATTACHSHADERPROC)mkwin_gl_proc("glAttachShader");
			gpu->bind_attribute = (PFNGLBINDATTRIBLOCATIONPROC)mkwin_gl_proc("glBindAttribLocation");
			gpu->link_program = (PFNGLLINKPROGRAMPROC)mkwin_gl_proc("glLinkProgram");
			gpu->get_program = (PFNGLGETPROGRAMIVPROC)mkwin_gl_proc("glGetProgramiv");
			gpu->program_log = (PFNGLGETPROGRAMINFOLOGPROC)mkwin_gl_proc("glGetProgramInfoLog");
			gpu->delete_program = (PFNGLDELETEPROGRAMPROC)mkwin_gl_proc("glDeleteProgram");
			gpu->use_program = (PFNGLUSEPROGRAMPROC)mkwin_gl_proc("glUseProgram");
			gpu->blend_function = (PFNGLBLENDFUNCSEPARATEPROC)mkwin_gl_proc("glBlendFuncSeparate");
			gpu->uniform_location = (PFNGLGETUNIFORMLOCATIONPROC)mkwin_gl_proc("glGetUniformLocation");
			gpu->uniform_2f = (PFNGLUNIFORM2FPROC)mkwin_gl_proc("glUniform2f");
			gpu->enable_attribute = (PFNGLENABLEVERTEXATTRIBARRAYPROC)mkwin_gl_proc("glEnableVertexAttribArray");
			gpu->attribute_pointer = (PFNGLVERTEXATTRIBPOINTERPROC)mkwin_gl_proc("glVertexAttribPointer");
			gpu->integer_pointer = (PFNGLVERTEXATTRIBIPOINTERPROC)mkwin_gl_proc("glVertexAttribIPointer");
			gpu->attribute_divisor = (PFNGLVERTEXATTRIBDIVISORPROC)mkwin_gl_proc("glVertexAttribDivisor");
			gpu->draw_instances = (PFNGLDRAWARRAYSINSTANCEDPROC)mkwin_gl_proc("glDrawArraysInstanced");
			gpu->gen_vertex_arrays = (PFNGLGENVERTEXARRAYSPROC)mkwin_gl_proc("glGenVertexArrays");
			gpu->delete_vertex_arrays = (PFNGLDELETEVERTEXARRAYSPROC)mkwin_gl_proc("glDeleteVertexArrays");
			gpu->bind_vertex_array = (PFNGLBINDVERTEXARRAYPROC)mkwin_gl_proc("glBindVertexArray");
			gpu->gen_framebuffers = (PFNGLGENFRAMEBUFFERSPROC)mkwin_gl_proc("glGenFramebuffers");
			gpu->delete_framebuffers = (PFNGLDELETEFRAMEBUFFERSPROC)mkwin_gl_proc("glDeleteFramebuffers");
			gpu->bind_framebuffer = (PFNGLBINDFRAMEBUFFERPROC)mkwin_gl_proc("glBindFramebuffer");
			gpu->framebuffer_texture = (PFNGLFRAMEBUFFERTEXTURE2DPROC)mkwin_gl_proc("glFramebufferTexture2D");
			gpu->framebuffer_status = (PFNGLCHECKFRAMEBUFFERSTATUSPROC)mkwin_gl_proc("glCheckFramebufferStatus");

			if(gpu->create_shader && gpu->shader_source && gpu->compile_shader && gpu->get_shader && gpu->shader_log && gpu->delete_shader && gpu->create_program && gpu->attach_shader && gpu->bind_attribute && gpu->link_program && gpu->get_program && gpu->program_log && gpu->delete_program && gpu->use_program && gpu->blend_function && gpu->uniform_location && gpu->uniform_2f && gpu->enable_attribute && gpu->attribute_pointer && gpu->gen_framebuffers && gpu->delete_framebuffers && gpu->bind_framebuffer && gpu->framebuffer_texture && gpu->framebuffer_status && gpu->integer_pointer && gpu->attribute_divisor && gpu->draw_instances && gpu->gen_vertex_arrays && gpu->delete_vertex_arrays && gpu->bind_vertex_array && surface->gen_buffers && surface->delete_buffers && surface->bind_buffer && surface->buffer_data) {
				GLuint vertex = gpu_shader(gpu, GL_VERTEX_SHADER, gpu_vertex_source);

				if(vertex) {
					GLuint fragment = gpu_shader(gpu, GL_FRAGMENT_SHADER, gpu_fragment_source);

					if(fragment) {
						gpu->program = gpu->create_program();

						if(gpu->program) {
							char *attributes[] = { "rectangle", "clip", "paint", "shape", "extra", "tint" };

							gpu->attach_shader(gpu->program, vertex);
							gpu->attach_shader(gpu->program, fragment);

							for(uint32_t i = 0; i < 6; ++i) {
								gpu->bind_attribute(gpu->program, i, attributes[i]);

							}

							GLint linked = 0;

							gpu->link_program(gpu->program);
							gpu->get_program(gpu->program, GL_LINK_STATUS, &linked);

							if(linked) {
								surface->gen_buffers(1, &gpu->buffer);

								if(gpu->buffer) {
									gpu->gen_vertex_arrays(1, &gpu->array);

									if(gpu->array) {
										gpu->gen_framebuffers(1, &gpu->framebuffer);

										if(gpu->framebuffer) {
											gpu->bind_vertex_array(gpu->array);
											surface->bind_buffer(GL_ARRAY_BUFFER, gpu->buffer);

											char *stream = getenv("MKGUI_GL_STREAM");

											if((surface->version_major > 4 || (surface->version_major == 4 && surface->version_minor >= 4)) && (!stream || strcmp(stream, "orphan") != 0)) {
												gpu->buffer_storage = (PFNGLBUFFERSTORAGEPROC)mkwin_gl_proc("glBufferStorage");
												gpu->map_buffer_range = (PFNGLMAPBUFFERRANGEPROC)mkwin_gl_proc("glMapBufferRange");
												gpu->unmap_buffer = (PFNGLUNMAPBUFFERPROC)mkwin_gl_proc("glUnmapBuffer");
												gpu->fence_sync = (PFNGLFENCESYNCPROC)mkwin_gl_proc("glFenceSync");
												gpu->client_wait_sync = (PFNGLCLIENTWAITSYNCPROC)mkwin_gl_proc("glClientWaitSync");
												gpu->delete_sync = (PFNGLDELETESYNCPROC)mkwin_gl_proc("glDeleteSync");
												gpu->draw_instances_base = (PFNGLDRAWARRAYSINSTANCEDBASEINSTANCEPROC)mkwin_gl_proc("glDrawArraysInstancedBaseInstance");

												GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;

												gpu->buffer_storage(GL_ARRAY_BUFFER, sizeof(gpu_primitives) * 3, NULL, flags);
												gpu->mapped = gpu->map_buffer_range(GL_ARRAY_BUFFER, 0, sizeof(gpu_primitives) * 3, flags);

												if(!gpu->mapped) {
													fprintf(stderr, "mkgui: cannot map the GPU instance stream\n");
													gpu->failed = 1;

												}
											}

											if(gpu->mapped && gpu->retain_enabled) {
												gpu->multi_draw = (PFNGLMULTIDRAWARRAYSINDIRECTPROC)mkwin_gl_proc("glMultiDrawArraysIndirect");
												surface->gen_buffers(1, &gpu->indirect_buffer);

												if(gpu->indirect_buffer) {
													GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;

													surface->bind_buffer(GL_DRAW_INDIRECT_BUFFER, gpu->indirect_buffer);
													gpu->buffer_storage(GL_DRAW_INDIRECT_BUFFER, 4096 * 3 * sizeof(*gpu->indirect), NULL, flags);
													gpu->indirect = gpu->map_buffer_range(GL_DRAW_INDIRECT_BUFFER, 0, 4096 * 3 * sizeof(*gpu->indirect), flags);
													surface->bind_buffer(GL_DRAW_INDIRECT_BUFFER, 0);

													if(!gpu->indirect) {
														fprintf(stderr, "mkgui: cannot map GPU indirect commands\n");
														gpu->failed = 1;

													}
												} else {
													fprintf(stderr, "mkgui: cannot allocate GPU indirect commands\n");
													gpu->failed = 1;

												}
											}

											gpu_store_array(gpu, gpu->buffer, gpu->array);

											gpu->bind_vertex_array(0);
											surface->bind_buffer(GL_ARRAY_BUFFER, 0);
											gpu->screen_uniform = gpu->uniform_location(gpu->program, "screen_size");
											gpu->delete_shader(fragment);
											gpu->delete_shader(vertex);
											mkwin_gl_restore(surface, &previous);
											return gpu;

										}

										gpu->delete_vertex_arrays(1, &gpu->array);

									}

									surface->delete_buffers(1, &gpu->buffer);

								}
							} else {
								char log[4096];

								gpu->program_log(gpu->program, sizeof(log), NULL, log);
								fprintf(stderr, "mkgui: GPU program link failed: %s\n", log);

							}

							gpu->delete_program(gpu->program);

						}

						gpu->delete_shader(fragment);

					}

					gpu->delete_shader(vertex);

				}
			} else {
				fprintf(stderr, "mkgui: GPU renderer requires OpenGL shaders, buffers and framebuffer objects\n");

			}

			mkwin_gl_restore(surface, &previous);

		} else {
			fprintf(stderr, "mkgui: cannot bind GPU rendering context\n");

		}

		free(gpu);

	}

	return NULL;

}

// [=]===^=[ gpu_destroy ]=====================================================================[=]
static void gpu_destroy(struct mkgui_gpu *gpu) {
	struct mkwin_gl_binding previous;

	if(mkwin_gl_bind(gpu->surface, &previous)) {
		glDeleteTextures(1, &gpu->scroll.texture);

		for(struct mkgui_gpu_page *page = gpu->pages; page; page = page->next) {
			glDeleteTextures(1, &page->texture);

		}

		if(gpu->mapped) {
			gpu->surface->bind_buffer(GL_ARRAY_BUFFER, gpu->buffer);
			gpu->unmap_buffer(GL_ARRAY_BUFFER);
			gpu->surface->bind_buffer(GL_ARRAY_BUFFER, 0);

			for(uint32_t i = 0; i < 3; ++i) {
				if(gpu->stream_fences[i]) {
					gpu->delete_sync(gpu->stream_fences[i]);

				}
			}
		}

		for(struct mkgui_gpu_store *store = gpu->stores; store; store = store->next) {
			if(store->fence) {
				gpu->delete_sync(store->fence);

			}

			if(store->buffer != gpu->buffer) {
				gpu->surface->bind_buffer(GL_ARRAY_BUFFER, store->buffer);
				gpu->unmap_buffer(GL_ARRAY_BUFFER);
				gpu->surface->delete_buffers(1, &store->buffer);
				gpu->delete_vertex_arrays(1, &store->array);

			}
		}

		if(gpu->indirect_buffer) {
			gpu->surface->bind_buffer(GL_DRAW_INDIRECT_BUFFER, gpu->indirect_buffer);

			if(gpu->indirect) {
				gpu->unmap_buffer(GL_DRAW_INDIRECT_BUFFER);

			}

			gpu->surface->delete_buffers(1, &gpu->indirect_buffer);

			for(uint32_t i = 0; i < 3; ++i) {
				if(gpu->indirect_fences[i]) {
					gpu->delete_sync(gpu->indirect_fences[i]);

				}
			}
		}

		gpu->delete_vertex_arrays(1, &gpu->array);
		gpu->surface->delete_buffers(1, &gpu->buffer);
		gpu->delete_framebuffers(1, &gpu->framebuffer);
		gpu->delete_program(gpu->program);
		mkwin_gl_restore(gpu->surface, &previous);

	}

	while(gpu->pages) {
		struct mkgui_gpu_page *next = gpu->pages->next;

		free(gpu->pages);
		gpu->pages = next;

	}

	for(uint32_t i = 0; i < 1024; ++i) {
		while(gpu->images[i]) {
			struct mkgui_gpu_image *next = gpu->images[i]->next;

			free(gpu->images[i]);
			gpu->images[i] = next;

		}
	}

	while(gpu->stores) {
		struct mkgui_gpu_store *next = gpu->stores->next;

		free(gpu->stores);
		gpu->stores = next;

	}

	for(uint32_t i = 0; i < gpu->widget_capacity; ++i) {
		free(gpu->widgets[i].body.items);
		free(gpu->widgets[i].text.items);
		free(gpu->widgets[i].snapshot);

	}

	free(gpu->widgets);
	free(gpu->pending.items);
	free(gpu->background.items);

	free(gpu);

}

// [=]===^=[ gpu_begin ]=======================================================================[=]
static uint32_t gpu_begin(struct mkgui_gpu *gpu) {
	struct mkwin_gl_surface *surface = gpu->surface;

	if(gpu->failed || !mkwin_gl_bind(surface, &gpu->previous)) {
		return 0;

	}

	uint32_t resized = surface->texture_w != surface->width || surface->texture_h != surface->height;

	if(resized) {
		glBindTexture(GL_TEXTURE_2D, surface->texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, surface->width, surface->height, 0, GL_BGRA, GL_UNSIGNED_BYTE, NULL);
		surface->texture_w = surface->width;
		surface->texture_h = surface->height;

	}

	gpu->bind_framebuffer(GL_FRAMEBUFFER, gpu->framebuffer);
	gpu->framebuffer_texture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, surface->texture, 0);

	if(gpu->framebuffer_status(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		fprintf(stderr, "mkgui: incomplete GPU framebuffer\n");
		gpu->bind_framebuffer(GL_FRAMEBUFFER, 0);
		mkwin_gl_restore(surface, &gpu->previous);
		gpu->failed = 1;
		return 0;

	}

	if(resized) {
		glClearColor(0, 0, 0, 0);
		glClear(GL_COLOR_BUFFER_BIT);

	}

	glBindTexture(GL_TEXTURE_2D, 0);
	glViewport(0, 0, surface->width, surface->height);
	glEnable(GL_BLEND);
	gpu->blend_function(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_ONE); // NOTE(peter): Equivalent alpha factors avoid lost framebuffer writes on Navi31.
	gpu->use_program(gpu->program);
	gpu->uniform_2f(gpu->screen_uniform, (float)surface->width, (float)surface->height);
	gpu->bind_vertex_array(gpu->array);
	gpu->primitive_count = 0;
	gpu->batch_page = gpu->pages;
	gpu->frame_primitives = 0;
	gpu->frame_upload_bytes = 0;
	gpu->frame_draws = 0;
	gpu->frame_generated = 0;
	gpu->frame_indirect_bytes = 0;
	gpu->frame_reused = 0;
	gpu->retaining = 0;

	if(gpu->mapped && gpu->retain_enabled) {
		gpu_retain_begin(gpu);

	}
	surface->gpu_frame = 1;
	gpu_active = gpu;
	return 1;

}

// [=]===^=[ gpu_finish_draw ]=================================================================[=]
static void gpu_finish_draw(struct mkgui_gpu *gpu) {
	gpu_batch(gpu);

	if(gpu->retaining) {
		for(struct mkgui_gpu_store *store = gpu->stores; store; store = store->next) {
			if(store->touched) {
				if(store->fence) {
					gpu->delete_sync(store->fence);

				}

				store->fence = gpu->fence_sync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
				store->touched = 0;

			}
		}

		gpu->last_primitives = gpu->frame_primitives;

	}

	gpu->bind_vertex_array(0);
	gpu->surface->bind_buffer(GL_ARRAY_BUFFER, 0);
	gpu->use_program(0);
	glDisable(GL_BLEND);
	gpu->bind_framebuffer(GL_FRAMEBUFFER, 0);
	gpu_active = NULL;

}

// [=]===^=[ gpu_end ]=========================================================================[=]
static void gpu_end(struct mkgui_gpu *gpu) {
	gpu_finish_draw(gpu);
	mkwin_gl_restore(gpu->surface, &gpu->previous);

}

// [=]===^=[ gpu_page_allocate ]==============================================================[=]
static uint32_t gpu_page_allocate(struct mkgui_gpu_page *page) {
	if(!page->texture) {
		glGenTextures(1, &page->texture);

		if(!page->texture) {
			return 0;

		}
	}

	glBindTexture(GL_TEXTURE_2D, page->texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, page->width, page->height, 0, GL_BGRA, GL_UNSIGNED_BYTE, NULL);
	GLint width = 0;
	GLint height = 0;
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);

	if(width != page->width || height != page->height) {
		glDeleteTextures(1, &page->texture);
		page->texture = 0;
		return 0;

	}

	return 1;

}

// [=]===^=[ gpu_image ]=======================================================================[=]
static struct mkgui_gpu_image *gpu_image(void *key, uint32_t identity, uint64_t version, void *pixels, int32_t width, int32_t height, GLenum format) {
	struct mkgui_gpu *gpu = gpu_active;
	uint32_t slot = (uint32_t)(((uintptr_t)key >> 4) ^ identity * 2654435761u) % 1024;
	struct mkgui_gpu_image *image = gpu->images[slot];

	while(image && (image->key != key || image->identity != identity)) {
		image = image->next;

	}

	if(image && image->version == version && width == image->width && height == image->height) {
		return image;

	}

	if(width <= 0 || height <= 0 || width > gpu->surface->maximum_size || height > gpu->surface->maximum_size) {
		gpu->failed = 1;
		return NULL;

	}

	if(!image) {
		image = calloc(1, sizeof(*image));

		if(!image) {
			gpu->failed = 1;
			return NULL;

		}

		image->key = key;
		image->identity = identity;
		image->next = gpu->images[slot];
		gpu->images[slot] = image;

	}

	if(!image->page || width > image->width || height > image->height) {
		struct mkgui_gpu_page *page = gpu->pages;

		while(page) {
			if(page->x + width > page->width) {
				page->x = 0;
				page->y += page->row_height;
				page->row_height = 0;

			}

			if(width <= page->width && page->y + height <= page->height) {
				break;

			}

			page = page->next;

		}

		if(!page) {
			page = calloc(1, sizeof(*page));

			if(!page) {
				gpu->failed = 1;
				return NULL;

			}

			page->width = width > 1024 ? width : 1024;
			page->height = height > 1024 ? height : 1024;
			if(!gpu_page_allocate(page)) {
				free(page);
				gpu->failed = 1;
				return NULL;

			}

			page->next = gpu->pages;
			gpu->pages = page;

		}

		image->page = page;
		image->x = page->x;
		image->y = page->y;
		page->x += width;

		if(height > page->row_height) {
			page->row_height = height;

		}
	}

	gpu_batch(gpu);
	glBindTexture(GL_TEXTURE_2D, image->page->texture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, image->x, image->y, width, height, format, GL_UNSIGNED_BYTE, pixels);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	image->width = width;
	image->height = height;
	image->version = version;
	gpu->frame_upload_bytes += (uint64_t)(uint32_t)width * (uint32_t)height * (format == GL_RED ? 1u : 4u);
	return image;

}

// [=]===^=[ gpu_quad ]========================================================================[=]
static void gpu_quad(int32_t x, int32_t y, int32_t width, int32_t height, uint32_t color, uint32_t alpha, int32_t kind, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, struct mkgui_gpu_image *image, int32_t cx1, int32_t cy1, int32_t cx2, int32_t cy2) {
	struct mkgui_gpu *gpu = gpu_active;
	int32_t left = x > cx1 ? x : cx1;
	int32_t top = y > cy1 ? y : cy1;
	int32_t right = x + width < cx2 ? x + width : cx2;
	int32_t bottom = y + height < cy2 ? y + height : cy2;

	if(left < 0) {
		left = 0;

	}

	if(top < 0) {
		top = 0;

	}

	if(right > gpu->surface->width) {
		right = gpu->surface->width;

	}

	if(bottom > gpu->surface->height) {
		bottom = gpu->surface->height;

	}

	if(left >= right || top >= bottom || !alpha) {
		return;

	}

	if(gpu->primitive_count == sizeof(gpu_primitives) / sizeof(*gpu_primitives) || (image && gpu->batch_page != image->page)) {
		gpu_batch(gpu);

	}

	if(image) {
		gpu->batch_page = image->page;

	}

	struct mkgui_gpu_primitive primitive = { .rectangle = { x, y, width, height }, .clip = { left, top, right, bottom }, .shape = { kind, a, b, c }, .extra = { d, e, f, 0 }, .color = { (uint8_t)(color >> 16), (uint8_t)(color >> 8), (uint8_t)color, (uint8_t)alpha } };

	if(image) {
		primitive.paint[0] = image->x;
		primitive.paint[1] = image->y;
		primitive.paint[2] = image->width;
		primitive.paint[3] = image->height;

	}

	if(gpu->retaining) {
		if(gpu->store->used == gpu->store->capacity) {
			gpu_batch(gpu);

			while(gpu->store->used == gpu->store->capacity) {
				if(!gpu->store->next) {
					gpu->store->next = gpu_store_create(gpu, 98304);

					if(!gpu->store->next) {
						return;

					}
				}

				gpu->store = gpu->store->next;

			}
		}

		if(!gpu->primitive_count) {
			gpu->batch_first = gpu->store->used;

		}

		gpu->store->mapped[gpu->store->used++] = primitive;
		++gpu->primitive_count;
		++gpu->stored_primitives;
		++gpu->frame_generated;
		return;

	}

	if(gpu->mapped) {
		if(gpu->primitive_count == 0 && gpu->stream_fences[gpu->stream_slot]) {
			GLenum status = gpu->client_wait_sync(gpu->stream_fences[gpu->stream_slot], GL_SYNC_FLUSH_COMMANDS_BIT, GL_TIMEOUT_IGNORED);

			if(status == GL_WAIT_FAILED) {
				fprintf(stderr, "mkgui: GPU instance stream wait failed\n");
				gpu->failed = 1;
				return;

			}

			gpu->delete_sync(gpu->stream_fences[gpu->stream_slot]);
			gpu->stream_fences[gpu->stream_slot] = NULL;

		}

		gpu->mapped[gpu->stream_slot * (sizeof(gpu_primitives) / sizeof(*gpu_primitives)) + gpu->primitive_count] = primitive;

	} else {
		gpu_primitives[gpu->primitive_count] = primitive;

	}

	++gpu->primitive_count;
	++gpu->frame_generated;

}

// [=]===^=[ gpu_readback ]=====================================================================[=]
static void gpu_readback(struct mkgui_gpu *gpu, uint32_t *pixels) {
	struct mkwin_gl_binding previous;

	if(mkwin_gl_bind(gpu->surface, &previous)) {
		glBindTexture(GL_TEXTURE_2D, gpu->surface->texture);
		glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
		mkwin_gl_restore(gpu->surface, &previous);

	}
}

// [=]===^=[ gpu_popup_begin ]=================================================================[=]
static void gpu_popup_begin(struct mkgui_window *win, struct mkgui_popup *popup) {
	popup->mkwin->gl.gpu_frame = 0;

	if(win->gpu_enabled) {
		if(!popup->gpu) {
			popup->gpu = gpu_create(&popup->mkwin->gl);

		}

		if(popup->gpu) {
			gpu_begin(popup->gpu);

		}
	}
}
