// Copyright (c) 2026 Peter Fors
// SPDX-License-Identifier: MIT

#define _GNU_SOURCE
#define GL_GLEXT_PROTOTYPES
#define VK_USE_PLATFORM_XLIB_KHR
#include <GL/glx.h>
#include <vulkan/vulkan.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

static uint64_t swap_time, bind_time;
static uint32_t disable_release_flush;
static PFNGLXCREATECONTEXTATTRIBSARBPROC create_glx;

// [=]===^=[ create_no_flush ]===================================================================[=]
static GLXContext create_no_flush(Display *display, GLXFBConfig config, GLXContext share, Bool direct, const int *attributes) {
	uint32_t n = 0;

	while(attributes[n] != None) {
		n += 2;

	}

	int list[n + 3];
	memcpy(list, attributes, n * sizeof(*list));
	list[n] = GLX_CONTEXT_RELEASE_BEHAVIOR_ARB;
	list[n + 1] = GLX_CONTEXT_RELEASE_BEHAVIOR_NONE_ARB;
	list[n + 2] = None;
	return create_glx(display, config, share, direct, list);

}

// [=]===^=[ context_proc ]======================================================================[=]
static __GLXextFuncPtr context_proc(const GLubyte *name) {
	__GLXextFuncPtr address = glXGetProcAddressARB(name);

	if(disable_release_flush && address && !strcmp((const char *)name, "glXCreateContextAttribsARB")) {
		create_glx = (PFNGLXCREATECONTEXTATTRIBSARBPROC)address;
		return (__GLXextFuncPtr)create_no_flush;

	}

	return address;

}

// [=]===^=[ clock_ns ]==========================================================================[=]
static uint64_t clock_ns(void) {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000000000 + (uint64_t)ts.tv_nsec;

}

// [=]===^=[ timed_swap ]========================================================================[=]
static void timed_swap(Display *display, GLXDrawable window) {
	uint64_t start = clock_ns();
	glXSwapBuffers(display, window);
	swap_time += clock_ns() - start;

}

// [=]===^=[ timed_bind ]========================================================================[=]
static Bool timed_bind(Display *display, GLXDrawable window, GLXContext context) {
	uint64_t start = clock_ns();
	Bool ok = glXMakeCurrent(display, window, context);
	bind_time += clock_ns() - start;
	return ok;

}

// [=]===^=[ timed_restore ]=====================================================================[=]
static Bool timed_restore(Display *display, GLXDrawable draw, GLXDrawable read, GLXContext context) {
	uint64_t start = clock_ns();
	Bool ok = glXMakeContextCurrent(display, draw, read, context);
	bind_time += clock_ns() - start;
	return ok;

}

#define glXGetProcAddressARB context_proc
#define glXMakeContextCurrent timed_restore
#define glXSwapBuffers timed_swap
#define glXMakeCurrent timed_bind
#define main mkguibench_main
#include "../benchmark.c"
#undef main
#undef glXSwapBuffers
#undef glXMakeCurrent
#undef glXMakeContextCurrent
#undef glXGetProcAddressARB

enum { WIDTH = 1920, HEIGHT = 1080, PIXELS = WIDTH * HEIGHT, SLOTS = 3, WARMUP = 32, FRAMES = 450, PASSES = 5, MAX_IMAGES = 8, MAX_INSTANCES = 32768 };

enum backend { OPENGL, SWAP_FLUSH, RECORD, REUSE };
enum scene { IDLE, FULL, REGION, COPY };
enum sample { BASE, LOW, HIGH };
enum binding_mode { NORMAL, SCOPED, HELD };

struct workload {
	char *name;
	enum scene scene;
	uint32_t present;
};

struct batch {
	uint32_t first, count;
	struct mkgui_rect damage;
	uint32_t reference[PIXELS];
};

struct duration {
	uint64_t wait, acquire, encode, submit, present, wall;
	double draw_ns, copy_ns;
};

static struct workload cases[] = {
	{ "empty", IDLE, 0 },
	{ "empty-swap", IDLE, 1 },
	{ "present-only", COPY, 1 },
	{ "full", FULL, 0 },
	{ "full-swap", FULL, 1 },
	{ "region", REGION, 0 },
	{ "region-swap", REGION, 1 }
};
static char *names[] = { "gl", "gl-swap-flush", "vk-record", "vk-reuse" };
static struct batch batches[3];
static struct mkgui_gpu_primitive instances[MAX_INSTANCES];
static uint32_t instance_count, pixels[PIXELS], atlas_width, atlas_height, device_id;
static uint32_t *atlas;
static struct batch *capture;
static struct mkgui_gpu *renderer;
static PFNGLDRAWARRAYSINSTANCEDBASEINSTANCEPROC original_draw;
static GLuint queries[3 * SLOTS], array, buffer;
static GLsync fences[SLOTS];

struct target {
	VkImage image;
	VkImageView view;
	VkDeviceMemory memory;
};

struct host_buffer {
	VkBuffer buffer;
	VkDeviceMemory memory;
	void *mapped;
};

struct frame {
	VkFence fence;
	VkSemaphore available;
	VkCommandBuffer commands[MAX_IMAGES][2];
};

struct vulkan {
	Display *display;
	Window window;
	VkInstance instance;
	VkPhysicalDevice physical;
	VkDevice device;
	VkSurfaceKHR surface;
	VkQueue queue;
	uint32_t family, count;
	double period;
	VkPhysicalDeviceMemoryProperties memory;
	VkSwapchainKHR swapchain;
	struct target images[MAX_IMAGES], canvas, glyphs;
	struct host_buffer geometry, staging;
	VkSampler sampler;
	VkDescriptorSetLayout bindings;
	VkDescriptorPool descriptors;
	VkDescriptorSet sets[2];
	VkPipelineLayout layout;
	VkPipeline pipelines[2];
	VkCommandPool pool;
	VkQueryPool queries;
	struct frame frames[SLOTS];
	VkSemaphore ready[MAX_IMAGES];
};

static struct vulkan vk;
static uint32_t widget_vert[] =
#include "submission_widgets_vert.inc"
;
static uint32_t widget_frag[] =
#include "submission_widgets_frag.inc"
;
static uint32_t present_vert[] =
#include "submission_present_vert.inc"
;
static uint32_t present_frag[] =
#include "submission_present_frag.inc"
;

// [=]===^=[ fail ]==============================================================================[=]
static void fail(char *message) {
	fprintf(stderr, "%s\n", message);
	exit(EXIT_FAILURE);

}

// [=]===^=[ check_vk ]==========================================================================[=]
static void check_vk(VkResult status, uint32_t line) {
	if(status != VK_SUCCESS) {
		fprintf(stderr, "Vulkan error %d at line %u\n", status, line);
		exit(EXIT_FAILURE);

	}
}

#define VK(call) check_vk((call), __LINE__)

// [=]===^=[ capture_draw ]======================================================================[=]
static void APIENTRY capture_draw(GLenum mode, GLint first, GLsizei vertices, GLsizei count, GLuint base) {
	GLint source;
	glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &source);

	if(mode != GL_TRIANGLE_STRIP || vertices != 4 || first || count <= 0 || (uint32_t)count > MAX_INSTANCES - instance_count || !source) {
		fail("Unexpected widget draw");

	}

	glGetNamedBufferSubData((GLuint)source, (GLintptr)(base * sizeof(*instances)), (GLsizeiptr)((size_t)count * sizeof(*instances)), &instances[instance_count]);
	instance_count += (uint32_t)count;
	capture->count += (uint32_t)count;
	original_draw(mode, first, vertices, count, base);

}

// [=]===^=[ compare_pixels ]====================================================================[=]
static void compare_pixels(uint32_t sample, char *path, uint32_t flip) {
	uint32_t errors = 0;

	for(uint32_t i = 0; i < PIXELS; ++i) {
		uint32_t j = flip ? (HEIGHT - 1 - i / WIDTH) * WIDTH + i % WIDTH : i;

		if(pixels[j] != batches[sample].reference[i]) {
			if(!errors) {
				fprintf(stderr, "%s sample %u pixel %u,%u got %08x expected %08x\n", path, sample, i % WIDTH, i / WIDTH, pixels[j], batches[sample].reference[i]);

			}

			++errors;

		}
	}

	if(errors) {
		fprintf(stderr, "%u mismatched pixels\n", errors);
		exit(EXIT_FAILURE);

	}
}

// [=]===^=[ live_frames ]=======================================================================[=]
static void live_frames(struct mkgui_window *win, uint32_t regional, char *name) {
	struct bench_state state = { .win = win, .mode = regional ? BENCH_FRAME_ONE_DIRTY : BENCH_FRAME, .workload = BENCH_MIXED, .target_idx = (uint32_t)find_widget_idx(win, win->progress[0].widget_id) };

	for(uint32_t pass = 0; pass <= PASSES; ++pass) {
		mkwin_sync(win->mkwin);
		swap_time = 0;
		bind_time = 0;
		state.acquire_us = state.layout_us = state.render_us = state.blit_us = 0;
		uint64_t start = clock_ns();

		for(uint32_t i = 0; i < (pass ? FRAMES : WARMUP); ++i) {
			bench_run_iteration(&state);

		}

		uint64_t binds = bind_time;
		mkwin_sync(win->mkwin);
		double total = (double)(clock_ns() - start) / FRAMES / 1000;

		if(pass) {
			printf("live %s %u %.3f %.3f %.3f %.3f %.3f %.3f %.3f\n", name, pass, total, state.layout_us / FRAMES, state.acquire_us / FRAMES, state.render_us / FRAMES, state.blit_us / FRAMES, (double)swap_time / FRAMES / 1000, (double)binds / FRAMES / 1000);

		}
	}
}

// [=]===^=[ gl_encode ]=========================================================================[=]
static void gl_encode(struct workload job, uint32_t sample, uint32_t slot, uint32_t profile) {
	struct mkwin_gl_surface *surface = renderer->surface;

	if(profile) {
		glQueryCounter(queries[3 * slot], GL_TIMESTAMP);

	}

	if(job.scene == FULL || job.scene == REGION) {
		struct batch *batch = &batches[sample];
		glBindFramebuffer(GL_FRAMEBUFFER, renderer->framebuffer);
		glEnable(GL_BLEND);
		glEnable(GL_SCISSOR_TEST);
		glScissor(batch->damage.x, batch->damage.y, batch->damage.w, batch->damage.h);
		glUseProgram(renderer->program);
		glBindVertexArray(array);
		glBindTexture(GL_TEXTURE_2D, renderer->pages->texture);
		glDrawArraysInstancedBaseInstance(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)batch->count, batch->first);
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_BLEND);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);

	}

	if(profile) {
		glQueryCounter(queries[3 * slot + 1], GL_TIMESTAMP);

	}

	if(job.present && job.scene != IDLE) {
		glBindTexture(GL_TEXTURE_2D, surface->texture);
		glUseProgram(surface->present_program);
		glBindVertexArray(surface->present_array);
		glDrawArrays(GL_TRIANGLES, 0, 3);

	}

	if(profile) {
		glQueryCounter(queries[3 * slot + 2], GL_TIMESTAMP);

	}
}

// [=]===^=[ allocate_memory ]===================================================================[=]
static void allocate_memory(VkDeviceMemory *memory, VkMemoryRequirements requirements, VkMemoryPropertyFlags flags) {
	for(uint32_t i = 0; i < vk.memory.memoryTypeCount; ++i) {
		if((requirements.memoryTypeBits & (1u << i)) && (vk.memory.memoryTypes[i].propertyFlags & flags) == flags) {
			VkMemoryAllocateInfo info = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = requirements.size, .memoryTypeIndex = i };
			VK(vkAllocateMemory(vk.device, &info, NULL, memory));
			return;

		}
	}

	fail("No matching Vulkan memory type");

}

// [=]===^=[ make_buffer ]=======================================================================[=]
static void make_buffer(struct host_buffer *storage, size_t size, VkBufferUsageFlags usage, VkMemoryPropertyFlags flags) {
	VkBufferCreateInfo info = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage };
	VkMemoryRequirements requirements;
	VK(vkCreateBuffer(vk.device, &info, NULL, &storage->buffer));
	vkGetBufferMemoryRequirements(vk.device, storage->buffer, &requirements);
	allocate_memory(&storage->memory, requirements, flags | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	VK(vkBindBufferMemory(vk.device, storage->buffer, storage->memory, 0));
	VK(vkMapMemory(vk.device, storage->memory, 0, size, 0, &storage->mapped));

}

// [=]===^=[ make_view ]=========================================================================[=]
static void make_view(struct target *target, VkFormat format) {
	VkImageViewCreateInfo info = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = target->image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
	VK(vkCreateImageView(vk.device, &info, NULL, &target->view));

}

// [=]===^=[ make_texture ]======================================================================[=]
static void make_texture(struct target *target, uint32_t width, uint32_t height, VkImageUsageFlags usage) {
	VkImageCreateInfo image = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = { width, height, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .usage = VK_IMAGE_USAGE_SAMPLED_BIT | usage };
	VkMemoryRequirements requirements;
	VK(vkCreateImage(vk.device, &image, NULL, &target->image));
	vkGetImageMemoryRequirements(vk.device, target->image, &requirements);
	allocate_memory(&target->memory, requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK(vkBindImageMemory(vk.device, target->image, target->memory, 0));
	make_view(target, image.format);

}

// [=]===^=[ make_pipeline ]=====================================================================[=]
static void make_pipeline(uint32_t pass, VkFormat format, uint32_t *vertex, size_t vertex_bytes, uint32_t *fragment, size_t fragment_bytes) {
	VkShaderModuleCreateInfo module = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = vertex_bytes, .pCode = vertex };
	VkPipelineShaderStageCreateInfo shaders[2] = { { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .pName = "main" }, { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .pName = "main" } };
	VK(vkCreateShaderModule(vk.device, &module, NULL, &shaders[0].module));
	module.pCode = fragment;
	module.codeSize = fragment_bytes;
	VK(vkCreateShaderModule(vk.device, &module, NULL, &shaders[1].module));
	VkVertexInputBindingDescription binding = { 0, sizeof(*instances), VK_VERTEX_INPUT_RATE_INSTANCE };
	VkVertexInputAttributeDescription attributes[6];

	for(uint32_t i = 0; i < 6; ++i) {
		attributes[i] = (VkVertexInputAttributeDescription){ i, 0, i == 5 ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_R32G32B32A32_SINT, i * 16 };

	}

	VkPipelineVertexInputStateCreateInfo inputs = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = pass ? 0u : 1u, .pVertexBindingDescriptions = &binding, .vertexAttributeDescriptionCount = pass ? 0u : 6u, .pVertexAttributeDescriptions = attributes };
	VkPipelineInputAssemblyStateCreateInfo assembly = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = pass ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP };
	VkViewport viewport = { 0, 0, WIDTH, HEIGHT, 0, 1 };
	VkPipelineViewportStateCreateInfo view = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1 };
	VkDynamicState scissor = VK_DYNAMIC_STATE_SCISSOR;
	VkPipelineDynamicStateCreateInfo dynamic = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 1, .pDynamicStates = &scissor };
	VkPipelineRasterizationStateCreateInfo raster = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1 };
	VkPipelineMultisampleStateCreateInfo samples = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT };
	VkPipelineColorBlendAttachmentState blend = { .blendEnable = !pass, .srcColorBlendFactor = VK_BLEND_FACTOR_ONE, .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA, .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE, .colorWriteMask = 15 };
	VkPipelineColorBlendStateCreateInfo color = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &blend };
	VkPipelineRenderingCreateInfo rendering = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &format };
	VkGraphicsPipelineCreateInfo pipeline = { .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = &rendering, .stageCount = 2, .pStages = shaders, .pVertexInputState = &inputs, .pInputAssemblyState = &assembly, .pViewportState = &view, .pRasterizationState = &raster, .pMultisampleState = &samples, .pColorBlendState = &color, .pDynamicState = &dynamic, .layout = vk.layout };
	VkResult status = vkCreateGraphicsPipelines(vk.device, VK_NULL_HANDLE, 1, &pipeline, NULL, &vk.pipelines[pass]);
	vkDestroyShaderModule(vk.device, shaders[0].module, NULL);
	vkDestroyShaderModule(vk.device, shaders[1].module, NULL);
	VK(status);

}

// [=]===^=[ transition ]========================================================================[=]
static void transition(VkCommandBuffer cmd, VkImage image, VkImageLayout before, VkImageLayout after, VkPipelineStageFlags src, VkAccessFlags writes, VkPipelineStageFlags dst, VkAccessFlags reads) {
	VkImageMemoryBarrier barrier = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = writes, .dstAccessMask = reads, .oldLayout = before, .newLayout = after, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
	vkCmdPipelineBarrier(cmd, src, dst, 0, 0, NULL, 0, NULL, 1, &barrier);

}

// [=]===^=[ begin_commands ]====================================================================[=]
static void begin_commands(VkCommandBuffer cmd) {
	VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	VK(vkBeginCommandBuffer(cmd, &begin));

}

// [=]===^=[ begin_pass ]========================================================================[=]
static void begin_pass(VkCommandBuffer cmd, uint32_t pass, VkImageView view, VkRect2D rect) {
	VkRenderingAttachmentInfo color = { .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = view, .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .loadOp = pass ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_LOAD, .storeOp = VK_ATTACHMENT_STORE_OP_STORE };
	VkRenderingInfo rendering = { .sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = rect, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &color };
	vkCmdBeginRendering(cmd, &rendering);
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.pipelines[pass]);
	vkCmdSetScissor(cmd, 0, 1, &rect);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, vk.layout, 0, 1, &vk.sets[pass], 0, NULL);

}

// [=]===^=[ vk_encode ]=========================================================================[=]
static void vk_encode(VkCommandBuffer cmd, struct workload job, uint32_t sample, uint32_t image, uint32_t slot, uint32_t profile, uint32_t readback) {
	uint32_t query = slot * 3;
	begin_commands(cmd);

	if(profile) {
		vkCmdResetQueryPool(cmd, vk.queries, query, 3);
		vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk.queries, query);

	}

	if(job.scene == FULL || job.scene == REGION) {
		struct batch *batch = &batches[sample];
		struct mkgui_rect r = batch->damage;
		VkRect2D rect = { { r.x, r.y }, { (uint32_t)r.w, (uint32_t)r.h } };
		float size[2] = { WIDTH, HEIGHT };
		VkDeviceSize offset = 0;
		transition(cmd, vk.canvas.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
		begin_pass(cmd, 0, vk.canvas.view, rect);
		vkCmdPushConstants(cmd, vk.layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(size), size);
		vkCmdBindVertexBuffers(cmd, 0, 1, &vk.geometry.buffer, &offset);
		vkCmdDraw(cmd, 4, batch->count, 0, batch->first);
		vkCmdEndRendering(cmd);
		transition(cmd, vk.canvas.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);

	}

	if(profile) {
		vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk.queries, query + 1);

	}

	if(job.present) {
		struct target *target = &vk.images[image];

		if(job.scene == IDLE) {
			transition(cmd, target->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0);

		} else {
			VkRect2D rect = { { 0, 0 }, { WIDTH, HEIGHT } };
			transition(cmd, target->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
			begin_pass(cmd, 1, target->view, rect);
			vkCmdDraw(cmd, 3, 1, 0, 0);
			vkCmdEndRendering(cmd);

			if(readback) {
				VkBufferImageCopy copy = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { WIDTH, HEIGHT, 1 } };
				transition(cmd, target->image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
				vkCmdCopyImageToBuffer(cmd, target->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vk.staging.buffer, 1, &copy);
				VkMemoryBarrier host = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT };
				vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &host, 0, NULL, 0, NULL);
				transition(cmd, target->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0);

			} else {
				transition(cmd, target->image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0);

			}
		}
	}

	if(profile) {
		vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, vk.queries, query + 2);

	}

	VK(vkEndCommandBuffer(cmd));

}

// [=]===^=[ vk_submit ]=========================================================================[=]
static void vk_submit(VkCommandBuffer cmd, uint32_t slot, uint32_t image, uint32_t present) {
	VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	VkSubmitInfo submit = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = present, .pWaitSemaphores = &vk.frames[slot].available, .pWaitDstStageMask = &stage, .commandBufferCount = 1, .pCommandBuffers = &cmd, .signalSemaphoreCount = present, .pSignalSemaphores = &vk.ready[image] };
	VK(vkQueueSubmit(vk.queue, 1, &submit, vk.frames[slot].fence));

}

// [=]===^=[ vk_present ]========================================================================[=]
static void vk_present(uint32_t image) {
	VkPresentInfoKHR present = { .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .pWaitSemaphores = &vk.ready[image], .swapchainCount = 1, .pSwapchains = &vk.swapchain, .pImageIndices = &image };
	VK(vkQueuePresentKHR(vk.queue, &present));

}

// [=]===^=[ vk_retire ]=========================================================================[=]
static void vk_retire(uint32_t slot) {
	VK(vkWaitForFences(vk.device, 1, &vk.frames[slot].fence, VK_TRUE, UINT64_MAX));
	VK(vkResetFences(vk.device, 1, &vk.frames[slot].fence));

}

// [=]===^=[ free_buffer ]=======================================================================[=]
static void free_buffer(struct host_buffer *storage) {
	vkDestroyBuffer(vk.device, storage->buffer, NULL);
	vkFreeMemory(vk.device, storage->memory, NULL);

}

// [=]===^=[ free_target ]=======================================================================[=]
static void free_target(struct target *target) {
	vkDestroyImageView(vk.device, target->view, NULL);
	vkDestroyImage(vk.device, target->image, NULL);
	vkFreeMemory(vk.device, target->memory, NULL);

}

// [=]===^=[ cleanup ]===========================================================================[=]
static void cleanup(void) {
	if(vk.device) {
		vkDeviceWaitIdle(vk.device);
		vkDestroyCommandPool(vk.device, vk.pool, NULL);
		vkDestroyQueryPool(vk.device, vk.queries, NULL);

		for(uint32_t i = 0; i < SLOTS; ++i) {
			vkDestroyFence(vk.device, vk.frames[i].fence, NULL);
			vkDestroySemaphore(vk.device, vk.frames[i].available, NULL);

		}

		for(uint32_t i = 0; i < vk.count; ++i) {
			vkDestroySemaphore(vk.device, vk.ready[i], NULL);
			vkDestroyImageView(vk.device, vk.images[i].view, NULL);

		}

		vkDestroyPipeline(vk.device, vk.pipelines[0], NULL);
		vkDestroyPipeline(vk.device, vk.pipelines[1], NULL);
		vkDestroyPipelineLayout(vk.device, vk.layout, NULL);
		vkDestroyDescriptorPool(vk.device, vk.descriptors, NULL);
		vkDestroyDescriptorSetLayout(vk.device, vk.bindings, NULL);
		vkDestroySampler(vk.device, vk.sampler, NULL);
		free_target(&vk.glyphs);
		free_target(&vk.canvas);
		free_buffer(&vk.geometry);
		free_buffer(&vk.staging);
		vkDestroySwapchainKHR(vk.device, vk.swapchain, NULL);
		vkDestroyDevice(vk.device, NULL);

	}

	if(vk.instance) {
		vkDestroySurfaceKHR(vk.instance, vk.surface, NULL);
		vkDestroyInstance(vk.instance, NULL);

	}

	if(vk.display) {
		if(vk.window) {
			XDestroyWindow(vk.display, vk.window);

		}

		XCloseDisplay(vk.display);

	}

	free(atlas);

}

// [=]===^=[ run_cases ]=========================================================================[=]
static void run_cases(enum backend api) {
	for(uint32_t pass = 0; pass <= PASSES; ++pass) {
		for(uint32_t c = 0; c < sizeof(cases) / sizeof(*cases); ++c) {
			struct workload job = cases[c];

			if(api == SWAP_FLUSH && !job.present) {
				continue;

			}

			uint32_t profile = pass == PASSES;
			uint32_t variants = job.scene == REGION ? 2 : 1;

			if(api == REUSE) {
				for(uint32_t slot = 0; slot < SLOTS; ++slot) {
					for(uint32_t image = 0; image < (job.present ? vk.count : 1); ++image) {
						for(uint32_t variant = 0; variant < variants; ++variant) {
							vk_encode(vk.frames[slot].commands[image][variant], job, variants == 2 ? LOW + variant : BASE, image, slot, profile, 0);

						}
					}
				}
			}

			for(uint32_t timed = 0; timed < 2; ++timed) {
				struct duration d = { 0 };
				uint32_t frames = timed ? FRAMES : WARMUP;
				uint64_t cpu_start = bench_cpu_ns();
				uint64_t start = clock_ns();

				for(uint32_t i = 0; i < frames + SLOTS; ++i) {
					uint32_t slot = i % SLOTS;
					uint64_t t0 = clock_ns();

					if(i >= SLOTS) {
						uint64_t stamp[3];

						if(api <= SWAP_FLUSH) {
							if(glClientWaitSync(fences[slot], 0, GL_TIMEOUT_IGNORED) == GL_WAIT_FAILED) {
								fail("OpenGL fence failure");

							}

							glDeleteSync(fences[slot]);

							if(profile) {
								for(uint32_t q = 0; q < 3; ++q) {
									glGetQueryObjectui64v(queries[3 * slot + q], GL_QUERY_RESULT, &stamp[q]);

								}
							}

						} else {
							vk_retire(slot);

							if(profile) {
								VK(vkGetQueryPoolResults(vk.device, vk.queries, slot * 3, 3, sizeof(stamp), stamp, sizeof(*stamp), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));

							}
						}

						if(profile) {
							double period = api <= SWAP_FLUSH ? 1 : vk.period;
							d.draw_ns += (double)(stamp[1] - stamp[0]) * period;
							d.copy_ns += (double)(stamp[2] - stamp[1]) * period;

						}
					}

					uint64_t t1 = clock_ns();
					d.wait += t1 - t0;

					if(i >= frames) {
						continue;

					}

					uint32_t image = 0;

					if(api > SWAP_FLUSH && job.present) {
						VK(vkAcquireNextImageKHR(vk.device, vk.swapchain, UINT64_MAX, vk.frames[slot].available, VK_NULL_HANDLE, &image));

					}

					uint64_t t2 = clock_ns();
					uint32_t variant = i & (variants - 1);
					uint32_t sample = variants == 2 ? LOW + variant : BASE;
					VkCommandBuffer cmd = vk.frames[slot].commands[image][variant];

					if(api <= SWAP_FLUSH) {
						gl_encode(job, sample, slot, profile);

					} else if(api == RECORD) {
						vk_encode(cmd, job, sample, image, slot, profile, 0);

					}

					uint64_t t3 = clock_ns();

					if(api <= SWAP_FLUSH) {
						fences[slot] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);

						if(!fences[slot]) {
							fail("Cannot create GL fence");

						}

						if(api == OPENGL) {
							glFlush();

						}

					} else {
						vk_submit(cmd, slot, image, job.present);

					}

					uint64_t t4 = clock_ns();

					if(job.present) {
						if(api <= SWAP_FLUSH) {
							glXSwapBuffers(renderer->surface->display, renderer->surface->window);

						} else {
							vk_present(image);

						}
					}

					uint64_t t5 = clock_ns();
					d.acquire += t2 - t1;
					d.encode += t3 - t2;
					d.submit += t4 - t3;
					d.present += t5 - t4;

				}

				if(api <= SWAP_FLUSH) {
					glFinish();

					if(glGetError() != GL_NO_ERROR) {
						fail("OpenGL replay failure");

					}

				} else {
					VK(vkQueueWaitIdle(vk.queue));

				}

				d.wall = clock_ns() - start;
				uint64_t cpu = bench_cpu_ns() - cpu_start;

				if(timed) {
					double scale = 0.001 / frames;

					if(profile) {
						printf("gpu %s %s %.3f %.3f\n", names[api], job.name, d.draw_ns * scale, d.copy_ns * scale);

					} else {
						printf("cpu %s %s %u %.3f %.3f %.3f %.3f %.3f %.3f %.3f\n", names[api], job.name, pass + 1, (double)d.wall * scale, (double)d.wait * scale, (double)d.acquire * scale, (double)d.encode * scale, (double)d.submit * scale, (double)d.present * scale, (double)cpu * scale);

					}
				}
			}
		}
	}
}

// [=]===^=[ run_gl ]============================================================================[=]
static void run_gl(struct mkgui_window *win) {
	struct mkwin_gl_binding previous;
	renderer = win->gpu;

	if(!renderer || !renderer->mapped || !renderer->retain_enabled || win->win_w != WIDTH || win->win_h != HEIGHT || win->widget_count != 959) {
		fail("Expected 959 widgets and persistent OpenGL retention at 1920x1080");

	}

	for(uint32_t i = 0; i < win->widget_count; ++i) {
		struct mkgui_rect rect;

		if(!bench_control_clip(win, i, &rect) || memcmp(&rect, win->rects + i, sizeof(rect))) {
			fail("Mixed grid is clipped");

		}
	}

	struct mkwin_gl_surface *surface = renderer->surface;
	uint32_t interval = 1;
	glXQueryDrawable(surface->display, surface->window, GLX_SWAP_INTERVAL_EXT, &interval);

	if(interval || !mkwin_gl_bind(surface, &previous)) {
		fail("Need GLX swap interval zero and a current context");

	}

	PFNGLXQUERYCURRENTRENDERERINTEGERMESAPROC query = (PFNGLXQUERYCURRENTRENDERERINTEGERMESAPROC)mkwin_gl_proc("glXQueryCurrentRendererIntegerMESA");

	if(!query || !query(GLX_RENDERER_DEVICE_ID_MESA, &device_id)) {
		fail("Cannot identify GLX GPU");

	}

	printf("OpenGL %s %s device=%x interval=%u\n", glGetString(GL_VERSION), glGetString(GL_RENDERER), device_id, interval);
	mkwin_gl_restore(surface, &previous);
	printf("reference case pass wall layout begin generate blit swap bind_total (us/frame)\n");
	live_frames(win, 0, "full");
	live_frames(win, 0, "warm");

	if(!mkwin_gl_bind(surface, &previous)) {
		fail("Cannot keep GLX context current");

	}

	live_frames(win, 0, "bound");
	mkwin_gl_restore(surface, &previous);
	live_frames(win, 0, "unbound");
	original_draw = renderer->draw_instances_base;
	renderer->draw_instances_base = capture_draw;

	for(uint32_t i = 0; i < 3; ++i) {
		capture = &batches[i];
		capture->first = instance_count;

		if(i == BASE) {
			dirty_all(win);
			capture->damage = (struct mkgui_rect){ 0, 0, WIDTH, HEIGHT };

		} else {
			mkgui_progress_set(win, win->progress[0].widget_id, i == LOW ? 25 : 75);

			if(win->dirty_full || win->dirty_count != 1) {
				fail("Expected one progress rectangle");

			}

			capture->damage = win->dirty_rects[0];

		}

		mkgui_flush(win);
		mkwin_sync(win->mkwin);
		gpu_readback(renderer, capture->reference);
		printf("sample %u draws=%llu instances=%u rect=%d,%d %dx%d reused=%llu\n", i, (unsigned long long)renderer->frame_draws, capture->count, capture->damage.x, capture->damage.y, capture->damage.w, capture->damage.h, (unsigned long long)renderer->frame_reused);

		if(renderer->frame_draws != 1 || capture->count != renderer->frame_primitives || !capture->count || (i == BASE && renderer->frame_reused != 959)) {
			fail("Incomplete instance capture");

		}
	}

	renderer->draw_instances_base = original_draw;
	live_frames(win, 1, "region");

	if(!mkwin_gl_bind(surface, &previous) || !renderer->pages || renderer->pages->next || !memcmp(batches[LOW].reference, batches[HIGH].reference, sizeof(pixels))) {
		fail("Expected one atlas and distinct progress states");

	}

	live_frames(win, 1, "region-bound");
	atlas_width = (uint32_t)renderer->pages->width;
	atlas_height = (uint32_t)renderer->pages->height;
	atlas = malloc((size_t)atlas_width * atlas_height * 4);

	if(!atlas) {
		fail("Cannot allocate atlas");

	}

	glBindTexture(GL_TEXTURE_2D, renderer->pages->texture);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, atlas);
	glGenVertexArrays(1, &array);
	glGenBuffers(1, &buffer);
	gpu_store_array(renderer, buffer, array);
	glBufferStorage(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(*instances) * instance_count), instances, 0);
	glGenQueries(SLOTS * 3, queries);

	if(glGetError() != GL_NO_ERROR) {
		fail("OpenGL capture or buffer initialization failed");

	}

	for(uint32_t i = 0; i < 3; ++i) {
		gl_encode((struct workload){ .scene = i ? REGION : FULL, .present = 1 }, i, 0, 0);
		glReadPixels(0, 0, WIDTH, HEIGHT, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
		compare_pixels(i, "GL", 1);

	}

	printf("OpenGL verified, atlas=%ux%u\n", atlas_width, atlas_height);
	printf("timings: cpu api case pass wall wait acquire encode submit present thread (us/frame)\n");
	printf("timestamps: gpu api case widget_pass presentation_pass (us/frame)\n");
	run_cases(OPENGL);
	run_cases(SWAP_FLUSH);
	glDeleteQueries(SLOTS * 3, queries);
	glDeleteVertexArrays(1, &array);
	glDeleteBuffers(1, &buffer);
	mkwin_gl_restore(surface, &previous);

}

// [=]===^=[ context_frame ]=====================================================================[=]
static void context_frame(struct bench_state *state, enum binding_mode mode) {
	struct mkwin_gl_surface *surface = &state->win->mkwin->gl;
	struct mkwin_gl_binding previous;

	if(mode == SCOPED && !mkwin_gl_bind(surface, &previous)) {
		fail("Cannot bind frame context");

	}

	bench_run_iteration(state);

	if(mode == SCOPED) {
		mkwin_gl_restore(surface, &previous);

	}
}

// [=]===^=[ check_caller ]======================================================================[=]
static void check_caller(struct mkwin_gl_binding *caller) {
	if(glXGetCurrentDisplay() != caller->display || glXGetCurrentContext() != caller->context || glXGetCurrentDrawable() != caller->draw || glXGetCurrentReadDrawable() != caller->read) {
		fail("Lost caller context or drawable");

	}

	if(caller->context) {
		GLint viewport[4];
		glGetIntegerv(GL_VIEWPORT, viewport);

		if(viewport[0] != 3 || viewport[1] != 5 || viewport[2] != 17 || viewport[3] != 19 || glGetError() != GL_NO_ERROR) {
			fail("Changed caller GL state");

		}
	}
}

// [=]===^=[ context_groups ]====================================================================[=]
static void context_groups(struct mkgui_window *win, struct mkwin_gl_binding caller) {
	struct mkwin_gl_surface *surface = &win->mkwin->gl;
	char *policies[] = { "normal", "scoped", "held" };
	uint32_t modes = caller.context ? 2 : 3;
	struct bench_state state = { .win = win, .workload = BENCH_MIXED, .target_idx = (uint32_t)find_widget_idx(win, win->progress[0].widget_id) };

	for(uint32_t regional = 0; regional < 2; ++regional) {
		state.mode = regional ? BENCH_FRAME_ONE_DIRTY : BENCH_FRAME;

		for(uint32_t policy = 0; policy < modes; ++policy) {
			struct mkwin_gl_binding previous;

			if(policy == HELD && !mkwin_gl_bind(surface, &previous)) {
				fail("Cannot bind test context");

			}

			state.step = 0;

			for(uint32_t i = 0; i < (regional ? 2u : 1u); ++i) {
				uint32_t sample = regional ? LOW + i : BASE;
				context_frame(&state, policy);

				if(policy != HELD) {
					check_caller(&caller);

				}

				if(!win->gpu->surface->gpu_frame || win->gpu->frame_draws != 1 || (!regional && win->gpu->frame_reused != 959)) {
					fail("Unexpected mixed frame");

				}

				gpu_readback(win->gpu, pixels);

				if(!policy && !caller.context) {
					memcpy(batches[sample].reference, pixels, sizeof(pixels));

				} else {
					compare_pixels(sample, policies[policy], 0);

				}
			}

			if(policy == HELD) {
				mkwin_gl_restore(surface, &previous);

			}

			check_caller(&caller);

		}

		for(uint32_t pass = 0; pass < PASSES; ++pass) {
			for(uint32_t j = 0; j < modes; ++j) {
				enum binding_mode policy = (pass + j) % modes;
				struct mkwin_gl_binding previous;

				if(policy == HELD && !mkwin_gl_bind(surface, &previous)) {
					fail("Cannot bind batch context");

				}

				state.step = 0;

				for(uint32_t i = 0; i < WARMUP; ++i) {
					context_frame(&state, policy);

				}

				mkwin_sync(win->mkwin);
				bind_time = swap_time = 0;
				state.damage_pixels = 0;
				state.reused_widgets = 0;
				uint64_t cpu = bench_cpu_ns();
				uint64_t start = clock_ns();

				for(uint32_t i = 0; i < FRAMES; ++i) {
					context_frame(&state, policy);

				}

				uint64_t binds = bind_time;
				mkwin_sync(win->mkwin);
				uint64_t elapsed = clock_ns() - start;
				cpu = bench_cpu_ns() - cpu;

				if(policy == HELD) {
					mkwin_gl_restore(surface, &previous);

				}

				check_caller(&caller);

				if(state.damage_pixels != FRAMES * (regional ? 45 * 31 : PIXELS) || (!regional && state.reused_widgets != FRAMES * 959)) {
					fail("Unexpected damage or retained widget count");

				}

				double scale = 0.001 / FRAMES;
				printf("context %s %s %s %u %.3f %.3f %.3f %.3f\n", caller.context ? "child" : "none", regional ? "region" : "full", policies[policy], pass + 1, (double)elapsed * scale, (double)cpu * scale, (double)binds * scale, (double)swap_time * scale);

			}
		}
	}

	mkgui_progress_set(win, win->progress[0].widget_id, 0);
	mkgui_flush(win);
	check_caller(&caller);

}

// [=]===^=[ context_experiment ]================================================================[=]
static void context_experiment(struct mkgui_window *win) {
	struct mkwin_gl_surface *surface = &win->mkwin->gl;
	struct mkwin_gl_binding previous;
	uint32_t interval = 1;
	GLint release = -1;
	glXQueryDrawable(surface->display, surface->window, GLX_SWAP_INTERVAL_EXT, &interval);

	if(interval || !mkwin_gl_bind(surface, &previous)) {
		fail("Expected an uncapped GLX context");

	}

	glGetIntegerv(GL_CONTEXT_RELEASE_BEHAVIOR, &release);

	if(release != (disable_release_flush ? GL_NONE : GL_CONTEXT_RELEASE_BEHAVIOR_FLUSH)) {
		fail("Unexpected GLX context release behavior");

	}

	printf("OpenGL %s %s interval=%u release=%s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER), interval, disable_release_flush ? "none" : "flush");
	disable_release_flush = 0;
	mkwin_gl_restore(surface, &previous);
	live_frames(win, 0, "initial");
	printf("context caller case policy pass wall thread bind swap (us/frame)\n");
	context_groups(win, (struct mkwin_gl_binding){ 0 });

	if(!memcmp(batches[LOW].reference, batches[HIGH].reference, sizeof(pixels))) {
		fail("Progress frames did not change");

	}

	struct mkwin_window *second = mkwin_open(NULL, "Context check", 160, 96, MKWIN_UNDECORATED | MKWIN_OPENGL_PRESENT, "mkgui-test", NULL);

	if(second) {
		struct mkwin_glview *draw = mkwin_glview_create(second, 0, 0, 64, 48);

		if(draw) {
			struct mkwin_glview *read = mkwin_glview_create(second, 64, 0, 64, 48);

			if(read) {
				struct mkwin_gl_surface app = { .display = second->dpy, .window = draw->xwin };

				if(mkwin_gl_create(&app, 64, 48)) {
					struct mkwin_gl_binding caller = { .display = app.display, .context = app.context, .draw = draw->xwin, .read = read->xwin };

					if(glXMakeContextCurrent(app.display, caller.draw, caller.read, app.context)) {
						glViewport(3, 5, 17, 19);
						context_groups(win, caller);
						mkwin_present(second);
						mkwin_flush(second);
						mkwin_sync(second);
						check_caller(&caller);
						mkwin_gl_restore(&app, &previous);

					} else {
						fail("Cannot bind distinct GLView draw and read windows");

					}

					mkwin_gl_destroy(&app);

				} else {
					fail("Cannot create GLView application context");

				}

				mkwin_glview_destroy(read);

			} else {
				fail("Cannot create read GLView");

			}

			mkwin_glview_destroy(draw);

		} else {
			fail("Cannot create draw GLView");

		}

		mkwin_destroy(second);

	} else {
		fail("Cannot create second window");

	}

	printf("Verified both callers, full and regional pixels, GLX bindings and viewport\n");

}

// [=]===^=[ main ]==============================================================================[=]
int main(int argc, char **argv) {
	uint32_t count, target;
	disable_release_flush = argc == 2 && !strcmp(argv[1], "context-none");

	if(argc > 2 || (argc == 2 && !disable_release_flush && strcmp(argv[1], "context"))) {
		fail("Usage: benchmark_submission [context|context-none]");

	}

	if(atexit(cleanup)) {
		fail("Cannot register cleanup");

	}

	setvbuf(stdout, NULL, _IOLBF, 0);

	struct mkgui_widget *widgets = bench_widgets_create(BENCH_MIXED, 928, 32, WIDTH, HEIGHT, &count, &target);

	if(widgets) {
		struct mkgui_ctx *ctx = mkgui_ctx_create();

		if(ctx) {
			struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, count, NULL, WIDTH, HEIGHT);

			if(win) {
				dirty_all(win);
				mkgui_flush(win);
				layout_widgets(win);
				mkwin_sync(win->mkwin);

				if(argc == 2) {
					context_experiment(win);

				} else {
					run_gl(win);

				}

				mkgui_window_destroy(win);

			} else {
				fail("Cannot create mixed grid");

			}

			mkgui_ctx_destroy(ctx);

		} else {
			fail("Cannot create mkgui context");

		}

		free(widgets);

	} else {
		fail("Cannot allocate mixed grid");

	}

	if(argc == 2) {
		return 0;

	}

	vk.display = XOpenDisplay(NULL);

	if(!vk.display) {
		fail("Cannot open X11 display");

	}

	vk.window = XCreateSimpleWindow(vk.display, DefaultRootWindow(vk.display), 0, 0, WIDTH, HEIGHT, 0, 0, 0);

	if(!vk.window) {
		fail("Cannot create X11 window");

	}

	XStoreName(vk.display, vk.window, "mkgui benchmark");
	XSelectInput(vk.display, vk.window, StructureNotifyMask);
	XMapWindow(vk.display, vk.window);
	XEvent event;

	do {
		XNextEvent(vk.display, &event);

	} while(event.type != MapNotify);

	VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "mkgui benchmark", .apiVersion = VK_API_VERSION_1_3 };
	const char *extensions[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_XLIB_SURFACE_EXTENSION_NAME };
	VkInstanceCreateInfo instance = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app, .enabledExtensionCount = 2, .ppEnabledExtensionNames = extensions };
	VK(vkCreateInstance(&instance, NULL, &vk.instance));
	VkXlibSurfaceCreateInfoKHR surface = { .sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, .dpy = vk.display, .window = vk.window };
	VK(vkCreateXlibSurfaceKHR(vk.instance, &surface, NULL, &vk.surface));
	VkPhysicalDevice devices[16];
	count = 16;
	VK(vkEnumeratePhysicalDevices(vk.instance, &count, devices));

	for(uint32_t i = 0; i < count; ++i) {
		VkPhysicalDeviceDriverProperties driver = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES };
		VkPhysicalDeviceProperties2 properties = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver };
		vkGetPhysicalDeviceProperties2(devices[i], &properties);

		if(properties.properties.deviceID == device_id && properties.properties.apiVersion >= VK_API_VERSION_1_3) {
			vk.physical = devices[i];
			vk.period = properties.properties.limits.timestampPeriod;
			printf("Vulkan %u.%u.%u %s %s device=%x timestamp=%.2f ns\n", VK_API_VERSION_MAJOR(properties.properties.apiVersion), VK_API_VERSION_MINOR(properties.properties.apiVersion), VK_API_VERSION_PATCH(properties.properties.apiVersion), properties.properties.deviceName, driver.driverInfo, device_id, vk.period);
			break;

		}
	}

	if(!vk.physical) {
		fail("No matching Vulkan 1.3 device");

	}

	vkGetPhysicalDeviceMemoryProperties(vk.physical, &vk.memory);
	VkQueueFamilyProperties families[32];
	count = 32;
	vkGetPhysicalDeviceQueueFamilyProperties(vk.physical, &count, families);

	for(vk.family = 0; vk.family < count; ++vk.family) {
		VkBool32 present;
		VK(vkGetPhysicalDeviceSurfaceSupportKHR(vk.physical, vk.family, vk.surface, &present));

		if(present && (families[vk.family].queueFlags & VK_QUEUE_GRAPHICS_BIT) && families[vk.family].timestampValidBits == 64) {
			break;

		}
	}

	if(vk.family == count) {
		fail("No graphics and presentation queue with 64-bit timestamps");

	}

	float priority = 1;
	VkDeviceQueueCreateInfo queue = { .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = vk.family, .queueCount = 1, .pQueuePriorities = &priority };
	VkPhysicalDeviceDynamicRenderingFeatures rendering = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, .dynamicRendering = VK_TRUE };
	const char *swap_extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
	VkDeviceCreateInfo device = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &rendering, .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue, .enabledExtensionCount = 1, .ppEnabledExtensionNames = &swap_extension };
	VK(vkCreateDevice(vk.physical, &device, NULL, &vk.device));
	vkGetDeviceQueue(vk.device, vk.family, 0, &vk.queue);
	VkSurfaceCapabilitiesKHR caps;
	VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vk.physical, vk.surface, &caps));

	if(caps.currentExtent.width != WIDTH || caps.currentExtent.height != HEIGHT || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT)) {
		fail("Expected a readable 1920x1080 swapchain");

	}

	VkPresentModeKHR modes[32];
	count = 32;
	VK(vkGetPhysicalDeviceSurfacePresentModesKHR(vk.physical, vk.surface, &count, modes));
	uint32_t immediate = 0;

	for(uint32_t i = 0; i < count; ++i) {
		immediate |= modes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR;

	}

	VkSurfaceFormatKHR formats[64];
	count = 64;
	VK(vkGetPhysicalDeviceSurfaceFormatsKHR(vk.physical, vk.surface, &count, formats));
	uint32_t bgra = 0;

	for(uint32_t i = 0; i < count; ++i) {
		bgra |= formats[i].format == VK_FORMAT_B8G8R8A8_UNORM && formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;

	}

	if(!immediate || !bgra) {
		fail("Need immediate presentation and BGRA8 UNORM");

	}

	VkSwapchainCreateInfoKHR swap = { .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, .surface = vk.surface, .minImageCount = caps.minImageCount > SLOTS ? caps.minImageCount : SLOTS, .imageFormat = VK_FORMAT_B8G8R8A8_UNORM, .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, .imageExtent = caps.currentExtent, .imageArrayLayers = 1, .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, .preTransform = caps.currentTransform, .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, .presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR, .clipped = VK_TRUE };
	VK(vkCreateSwapchainKHR(vk.device, &swap, NULL, &vk.swapchain));
	VkImage images[MAX_IMAGES];
	vk.count = MAX_IMAGES;
	VK(vkGetSwapchainImagesKHR(vk.device, vk.swapchain, &vk.count, images));
	printf("immediate swapchain images=%u\n", vk.count);
	VkSemaphoreCreateInfo semaphore = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };

	for(uint32_t i = 0; i < vk.count; ++i) {
		vk.images[i].image = images[i];
		make_view(&vk.images[i], swap.imageFormat);
		VK(vkCreateSemaphore(vk.device, &semaphore, NULL, &vk.ready[i]));

	}

	VkCommandPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = vk.family };
	VK(vkCreateCommandPool(vk.device, &pool, NULL, &vk.pool));
	VkQueryPoolCreateInfo timestamps = { .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 3 * SLOTS };
	VK(vkCreateQueryPool(vk.device, &timestamps, NULL, &vk.queries));
	VkFenceCreateInfo fence = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	VkCommandBufferAllocateInfo allocate = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = vk.pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 2 };

	for(uint32_t i = 0; i < SLOTS; ++i) {
		VK(vkCreateFence(vk.device, &fence, NULL, &vk.frames[i].fence));
		VK(vkCreateSemaphore(vk.device, &semaphore, NULL, &vk.frames[i].available));

		for(uint32_t j = 0; j < vk.count; ++j) {
			VK(vkAllocateCommandBuffers(vk.device, &allocate, vk.frames[i].commands[j]));

		}
	}

	make_texture(&vk.glyphs, atlas_width, atlas_height, VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	make_texture(&vk.canvas, WIDTH, HEIGHT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
	size_t bytes = sizeof(*instances) * instance_count;
	size_t atlas_bytes = (size_t)atlas_width * atlas_height * 4;
	make_buffer(&vk.geometry, bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	make_buffer(&vk.staging, atlas_bytes > sizeof(pixels) ? atlas_bytes : sizeof(pixels), VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, 0);
	memcpy(vk.geometry.mapped, instances, bytes);
	memcpy(vk.staging.mapped, atlas, atlas_bytes);
	VkCommandBuffer upload = vk.frames[0].commands[0][0];
	begin_commands(upload);
	transition(upload, vk.glyphs.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
	VkBufferImageCopy copy = { .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, .imageExtent = { atlas_width, atlas_height, 1 } };
	vkCmdCopyBufferToImage(upload, vk.staging.buffer, vk.glyphs.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
	transition(upload, vk.glyphs.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
	transition(upload, vk.canvas.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
	VK(vkEndCommandBuffer(upload));
	vk_submit(upload, 0, 0, 0);
	vk_retire(0);

	VkSamplerCreateInfo sampler = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE };
	VK(vkCreateSampler(vk.device, &sampler, NULL, &vk.sampler));
	VkDescriptorSetLayoutBinding binding = { .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT };
	VkDescriptorSetLayoutCreateInfo bindings = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &binding };
	VK(vkCreateDescriptorSetLayout(vk.device, &bindings, NULL, &vk.bindings));
	VkDescriptorPoolSize pool_size = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2 };
	VkDescriptorPoolCreateInfo descriptors = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 2, .poolSizeCount = 1, .pPoolSizes = &pool_size };
	VK(vkCreateDescriptorPool(vk.device, &descriptors, NULL, &vk.descriptors));
	VkDescriptorSetLayout layouts[] = { vk.bindings, vk.bindings };
	VkDescriptorSetAllocateInfo sets = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = vk.descriptors, .descriptorSetCount = 2, .pSetLayouts = layouts };
	VK(vkAllocateDescriptorSets(vk.device, &sets, vk.sets));

	for(uint32_t i = 0; i < 2; ++i) {
		VkDescriptorImageInfo info = { vk.sampler, i ? vk.canvas.view : vk.glyphs.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		VkWriteDescriptorSet write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = vk.sets[i], .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &info };
		vkUpdateDescriptorSets(vk.device, 1, &write, 0, NULL);

	}

	VkPushConstantRange push = { VK_SHADER_STAGE_VERTEX_BIT, 0, 8 };
	VkPipelineLayoutCreateInfo layout = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &vk.bindings, .pushConstantRangeCount = 1, .pPushConstantRanges = &push };
	VK(vkCreatePipelineLayout(vk.device, &layout, NULL, &vk.layout));
	make_pipeline(0, VK_FORMAT_R8G8B8A8_UNORM, widget_vert, sizeof(widget_vert), widget_frag, sizeof(widget_frag));
	make_pipeline(1, swap.imageFormat, present_vert, sizeof(present_vert), present_frag, sizeof(present_frag));

	for(uint32_t i = 0; i < 3; ++i) {
		uint32_t image;
		VK(vkAcquireNextImageKHR(vk.device, vk.swapchain, UINT64_MAX, vk.frames[0].available, VK_NULL_HANDLE, &image));
		vk_encode(upload, (struct workload){ .scene = i ? REGION : FULL, .present = 1 }, i, image, 0, 0, 1);
		vk_submit(upload, 0, image, 1);
		vk_present(image);
		vk_retire(0);
		memcpy(pixels, vk.staging.mapped, sizeof(pixels));
		compare_pixels(i, "Vulkan", 0);

	}

	printf("Vulkan verified\n");
	run_cases(RECORD);
	run_cases(REUSE);
	return 0;

}
