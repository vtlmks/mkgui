# Benchmark harness

`benchmark.c` measures toolkit internals directly. It compiles the toolkit into the benchmark executable; the demo and editor use the shared library. Build the harness with `./build.sh core` or `./build.sh`.

## Arguments

```text
mkguibench <mode> <workload> <items> <width> <height> <iterations>
mkguibench --list
```

| Mode | Timed operation |
|---|---|
| `layout` | Force a rebuild of the tree index, geometry, paint list and hit-test index |
| `render` | Clear and draw the full framebuffer with existing geometry, including queued text |
| `dirty` | Mark a target control dirty and render its region, including queued text |
| `partial` | Repaint part of a target control, up to 64 by 16 pixels |
| `frame` | Request a full repaint, prepare layout if needed, acquire a buffer, draw and present |
| `frame-update` | Rotate through the progress controls, changing one value per full repaint |
| `frame-one` | Alternate one fully visible progress bar between 25% and 75%, then request a full repaint and present |
| `frame-one-dirty` | Make the same change and present with the damage from `mkgui_progress_set()` |
| `frame-resize` | Alternate actual native client sizes by 16 by 8 pixels, wait for each requested size, then repaint and present |
| `frame-cold` | Invalidate retained commands and rebuild the complete cache each frame, keeping layout and content fixed |
| `frame-rebuild` | Change every widget's disabled state and all progress/slider values, then repaint the complete window |
| `frame-dirty` | Repaint and present a target control's dirty region |
| `frame-partial` | Repaint and present up to 64 by 16 pixels of a target control |
| `present` | Submit the existing framebuffer without laying out or rendering widgets |
| `poll-idle` | Poll an empty event queue with no active animations |
| `poll-animation` | Poll with one shimmering progress bar and check its damage rectangle |
| `poll-motion` | Queue one mouse movement and poll for the resulting position and hover target |

`frame-one` and `frame-one-dirty` use `clipped` or `scrolled`. The three `poll-*` modes use `clipped` in the normal state. All five modes select the first fully visible progress bar during setup. If setup cannot find one, increase the grid size or adjust the viewport.

| Workload | Contents |
|---|---|
| `fill` | One window and no child widgets; `items` is ignored |
| `buttons` | Buttons in rows of up to eight |
| `text` | Labels in rows of up to eight |
| `mixed` | Repeating button, label, checkbox, progress, input, and slider widgets in rows of up to eight |
| `clipped` | Fixed-size mixed controls crossing every edge and corner of an inset, nested scroll viewport |
| `scrolled` | The same viewport, initially scrolled down by two additional rows, with off-screen controls above and below |

For `buttons`, `text` and `mixed`, the total widget count is `2 + ceil(items / columns) + items`, including the window, one Column and a Row for each group of controls. Each grid needs at least one control and must fit the toolkit's widget limit. Width and height arguments accept 64 through 16384. Iterations accept 1 through `UINT32_MAX`.

`MKGUI_BENCH_COLUMNS` changes the column count for the control grids, including the viewport workloads; it defaults to eight. In `buttons`, `text`, and `mixed`, the layout engine computes the cell sizes and preserves each control's minimum size. More rows can extend beyond the client area once they reach that minimum. Increase the column count for larger visible workloads and check `fully_visible_widgets` against `widgets`. Full `render` and `frame` runs of these original workloads fail when any widget is clipped. The output also reports `columns` and `rows`; these are zero for named fixtures and `fill`.

The output's `width` and `height` are the actual client dimensions used by the renderer. Layout, scaling, and content minimums can affect them; compare these fields when comparing runs. These original workloads contain no icons. Named widget fixtures and their interaction modes are described below.

## Running

Run from the repository root with a working display server. The following examples use CPU 9 and FIFO priority 99.

```sh
taskset -c 9 chrt -f 99 out/linux/mkguibench layout mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench render mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench dirty mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench frame mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench present fill 0 1920 1080 1000
```

Choose an available CPU and obtain permission to use the requested scheduling policy on your system. `MKWIN_SCALE=1` fixes the toolkit scale when comparing machines with different display settings. Windows builds provide `out/windows/mkguibench.exe` with the same arguments.

## Timing boundaries

A frame measures the flush path. A full repaint can reuse layout, the paint list and eligible GPU commands. Use `layout` to force a layout rebuild. Use `frame-one` and `frame-one-dirty` to compare full and regional damage with an identical setter call, then repeat each with `MKGUI_GL_RETAIN=0` to isolate command reuse. With persistent mapping enabled, partial damage below one eighth of the window uses direct generation even when retention is enabled.

Context/window creation, initial layout/rendering, and an initial synchronization occur before timing. The selected mode then runs 32 warm-up iterations. Presentation/frame warm-up work is synchronized before the measured batch.

`frame-resize` includes native resize requests, event processing and CPU framebuffer resizing in the outer timer. Component timers cover the repaint after the requested client size has arrived; `handled` must equal `iterations`. This mode requires dimensions of at least 80 pixels, and the smaller size must satisfy the window's minimum dimensions.

One timer covers all requested iterations. In `frame` and `present`, a final `mkwin_sync()` is included in that timer. On X11 this waits for the server to process the submitted requests; it does not measure scanout or guarantee that a compositor has displayed the frame. Framebuffer checksumming happens after timing.

With XShm presentation on Linux, `frame` reuses one image. Buffer acquisition waits for outstanding presentation reads before rendering into that image again. Presentation submits current damage. `render` repeatedly draws into the acquired framebuffer without acquisition or presentation.

Build with `./build.sh core`. The default renderer is GPU with OpenGL presentation. `MKWIN_PRESENT=software` selects CPU rendering with XShm/GDI; `MKGUI_RENDER=software MKWIN_PRESENT=opengl` selects CPU rendering with OpenGL upload. Use `MKWIN_SWAP_INTERVAL=0` for uncapped OpenGL throughput comparisons and `MKWIN_SCALE=1` for matching dimensions. Run both backends on the host display with the scheduling and affinity shown above. `frame-dirty` and `frame-partial` include presentation, unlike `dirty` and `partial`.

Software rendering with OpenGL presentation keeps a CPU framebuffer and uploads the current damage into a GPU texture, then draws and swaps once per frame. Full uploads use an orphaned pixel-unpack buffer; `MKWIN_GL_UPLOAD=direct` selects client-memory uploads for comparison. Partial uploads use client memory. The final synchronization includes `glFinish` for window and popup contexts, without waiting for compositor display or scanout. `present` uploads and swaps on every iteration, even though its CPU pixels remain unchanged.

`MKGUI_RENDER=gpu` selects GPU widget rendering and OpenGL presentation automatically. Compare it with the two software-rendering configurations using the same `frame`, `frame-dirty` and `frame-partial` workloads. GPU rendering retains the framebuffer in a texture and, with OpenGL 4.4+, retains unchanged widget commands in mapped GPU storage. It uploads changed commands and resources and skips the CPU framebuffer upload. `MKGUI_GL_RETAIN=0` disables command retention while preserving the same GPU rasterizer. Compare `frame`, `frame-update`, `frame-rebuild`, `frame-dirty` and `frame-partial` to distinguish reuse, sparse changes, widespread changes and partial damage. Small partial repaints and continuously changing scenes can generate commands directly without updating widget caches. This selection changes generation cost, not the widget renderer or output. GPU drawing and presentation modes include the final GPU drain. Framebuffer readback for checksumming happens afterward. In GPU `render`, `dirty` and `partial` modes, drawing includes GPU command submission and a final drain, without a window swap. CPU canvas callbacks retain software rendering.

### Event polling

Each timed iteration resets damage bookkeeping, calls `mkgui_window_poll()` once and checks the outcome. The warm-up includes initial polling index construction. Timed polls exclude repaint, presentation, GPU synchronization and blocking waits. The initial renderer and framebuffer still appear in the output.

- `poll-idle` expects no public event, animation or dirty window.
- `poll-animation` enables `MKGUI_PROGRESS_SHIMMER` at 65% and expects one dirty rectangle matching the target. The test stops before drawing the shimmer.
- `poll-motion` pushes a motion event into mkwin's queue and alternates between two adjacent pixels inside the same control. Timing includes injection, dispatch, hit testing and the position and hover checks. It excludes native input delivery. The pointer stays on one target after warm-up.

A run fails if `handled` differs from `iterations`. Compare `ns_iteration` across counts. The `hit` mode on named fixtures calls the hit tester directly and omits polling.

```sh
export MKWIN_SCALE=1 MKWIN_SWAP_INTERVAL=0 MKGUI_RENDER=gpu MKWIN_PRESENT=opengl MKGUI_BENCH_COLUMNS=8
for mode in frame-one frame-one-dirty poll-idle poll-animation poll-motion; do
	taskset -c 9 chrt --other 0 out/linux/mkguibench "$mode" clipped 4096 1920 1080 500
done
```

## Output

The harness prints one row of `key=value` fields:

| Field | Meaning |
|---|---|
| `mode`, `workload`, `items`, `widgets`, `width`, `height`, `iterations` | Requested operation and actual workload dimensions/counts |
| `columns`, `rows`, `fully_visible_widgets` | Grid shape and count of widget rectangles completely inside the window and all ancestor clips, including containers |
| `controls`, `fully_visible_controls`, `clipped_controls`, `culled_controls` | Leaf widget count and its partition into fully visible, partially clipped, and entirely outside the effective clip; excludes the window and populated containers |
| `clipped_left`, `clipped_right`, `clipped_top`, `clipped_bottom` | Partially visible leaf widgets clipped on each edge; corner controls contribute to two edges |
| `present` | Active presentation backend: `software` or `opengl` |
| `renderer` | Active widget renderer: `software` or `gpu` |
| `gl_version`, `gl_profile` | Actual context version and profile mask; OpenGL paths explicitly request version 3.3 core and require the core profile bit (`0x1`) |
| `gpu_stream` | `persistent` for the OpenGL 4.4+ coherent mapped instance buffer, `orphan` for the OpenGL 3.3 stream, or `none`; `MKGUI_GL_STREAM=orphan` forces the orphaned stream for comparison |
| `gpu_primitives`, `gpu_stream_bytes`, `gpu_upload_bytes`, `gpu_draws` | Last GPU frame's instance count, instance transfer bytes, resource pixel upload bytes and drawing batch count; zero for software rendering |
| `gpu_retained`, `gpu_reused_widgets`, `gpu_indirect_bytes` | Retained storage enabled, widgets reused in the last frame, and newly written indirect draw-command bytes; indirect bytes are separate from primitive and resource bytes |
| `gpu_stream_bytes_iteration`, `gpu_indirect_bytes_iteration`, `gpu_reused_widgets_iteration` | Per-frame means across the measured batch, including frames that regenerate rather than reuse |
| `total_ns` | Elapsed nanoseconds for the batch, including the final synchronization where applicable |
| `ns_iteration` | `total_ns / iterations` |
| `unit` | `widget` for layout, `operation` for polling and other interactions, `dirty_pixel` for regional damage modes and `pixel` for remaining modes |
| `ns_unit` | Time per iteration divided by the normalization-unit count |
| `minimum_gbps` | `4 * units / ns_iteration` in decimal GB/s for pixel units, zero for layout and operations |
| `handled` | Successful outcome checks for polling, completed requests for native resize, or the mode-specific interaction count |
| `buffer_acquire_us` | Mean buffer-acquisition/completion-wait time, in frame mode |
| `layout_us` | Mean layout preparation and OpenGL child synchronization time in frame modes, including the reuse check when geometry is unchanged |
| `render_us` | Mean drawing time, including text, render callback, notifications, and tooltip, in frame mode |
| `blit_submit_us` | Mean presentation submission time in frame mode |
| `drain_us` | Final synchronization time divided by iterations, in frame/present modes |
| `checksum` | Hash sampled from every 64th framebuffer pixel after timing |

The four frame-component fields are collected for frame modes and `scroll scrolled`. In `render` mode use `ns_iteration` for elapsed rendering time. Polling has no timed rendering or presentation, so `damage_pixels` and frame components stay zero even when animation marks a rectangle dirty.

Frame component sums need not equal `ns_iteration / 1000`: the outer timer also includes loop/instrumentation overhead, dirty marking, popup handling, and the final synchronization. `blit_submit_us` is submission time; buffer reuse and the final drain account for waits elsewhere.

For GPU rendering, `render_us` measures CPU command generation and resource uploads; `blit_submit_us` includes submitting those commands and presenting the retained texture. These are CPU timing boundaries, rather than separate GPU rasterization timestamps. `gpu_stream_bytes` counts newly generated primitive records, each `sizeof(struct mkgui_gpu_primitive)` bytes; replaying existing records contributes zero. `gpu_primitives` includes replayed records and can exceed the generated count. `gpu_indirect_bytes` counts the additional draw descriptors used when retained ranges become fragmented; `gpu_upload_bytes` counts glyph/image pixels separately. A warmed static frame of cacheable widgets should report zero primitive and resource upload bytes. These are payload counts, not measured PCIe or DRAM transactions; the GPU still fetches retained records and rasterizes the damaged regions.

`minimum_gbps` counts four bytes per normalized pixel. It is a framebuffer-throughput normalization, not measured memory-bus traffic. Drawing also reads and rewrites pixels, reads glyphs, and traverses widget data. Regional modes use the mean requested area, with the selected target depending on the workload.

Record the source revision, compiler flags, CPU, display path, scale, actual output dimensions and command. Frame and presentation comparisons need the target display server.

## Clipping, culling and scrolling

The `clipped` and `scrolled` workloads complement the fully visible grids. They place fixed-width controls in 48-logical-pixel rows inside a vertical scroll container, itself inside an inset horizontal scroll container. Controls include buttons with icons, labels, checkboxes, progress bars, inputs, sliders, and stretched alpha images. The layout engine positions them; the harness sets the containers' scroll offsets. Horizontal offsets and fractional row offsets ensure all four edges, all four corners, and an interior control are represented. Setup fails if the requested dimensions/count cannot provide all nine positions.

Cell width depends on window width and column count, with a minimum of 112 logical pixels. Adding rows preserves cell dimensions and the viewport size. Use the same dimensions, scale and column count when comparing 256, 1,024 and 4,096 controls: the visible population stays fixed while the off-screen population grows. These cases intentionally allow clipping. Their widget count is `3 + ceil(items / columns) + items`, including both scroll containers.

`dirty`, `partial`, `frame-dirty` and `frame-partial` cycle through the nine positions. Partial rectangles are selected from each control's visible intersection, so an off-screen first control cannot turn the operation into an empty repaint. `frame-dirty` requests the complete target rectangle, letting the normal renderer apply ancestor clipping. `scroll scrolled` alternates the vertical offset by one row pitch and repaints the viewport through the complete layout/render/presentation path, including final synchronization. It uses `unit=operation`. The three polling modes use the fixed `clipped` workload. The remaining interactions use named widget fixtures.

Leaf visibility counters are computed after timing using the window and every ancestor rectangle. They describe geometry, rather than proving which widget traversal work the implementation skipped. The four edge counts overlap at corners. `controls = fully_visible_controls + clipped_controls + culled_controls`; containers are excluded. The older widget visibility fields include containers and describe the initial layout.

The sweep uses FIFO 99 and CPU 9:

```sh
taskset -c 11 tools/benchmark_viewport.sh 200 1920 1080

MKWIN_SCALE=1 MKGUI_RENDER=gpu chrt -f 99 taskset -c 9 out/linux/mkguibench frame clipped 256 1920 1080 500
MKWIN_SCALE=1 MKGUI_RENDER=gpu chrt -f 99 taskset -c 9 out/linux/mkguibench scroll scrolled 4096 1920 1080 500
```

The sweep compares CPU/XShm, CPU/OpenGL upload, and GPU/OpenGL at 256, 1,024 and 4,096 controls, using layout, full/dirty/partial rendering, complete frames, dirty frames, partial frames and scrolling. Arguments select iterations, width and height. It prints results without saving logs; `MKGUI_BENCH` selects the executable. Check the reported renderer, presentation backend, context version and stream path when comparing results.

`test_viewport` compares indexed hits against a full reverse traversal and checks rendering after hiding and restoring the scroll container. It uses these same fixtures at two odd-sized resolutions and both 256 and 4,096 controls. It verifies the visibility partition and nine target classifications, fixed visible populations, parent clipping inside window bounds, off-screen mutations, and dirty/scroll frames against an independent CPU reference that renders every logically visible widget without geometric culling. Renderer call counts check that fully culled controls never enter their widget renderers, including controls inside the window or damage rectangle but outside an ancestor clip, disjoint ancestor clips, and empty rectangles. Partial repaint tests deliberately corrupt retained pixels both inside controls and across ancestor boundaries before requesting their restoration, then compare the entire image. Dirty widget changes must preserve pixels outside the target's ancestor clip. CPU comparisons are exact in RGB; GPU comparisons allow two channel levels for rasterization rounding.

```sh
MKWIN_SCALE=1 MKGUI_RENDER=software MKWIN_PRESENT=software out/linux/test_viewport
MKWIN_SCALE=1 MKGUI_RENDER=software MKWIN_PRESENT=opengl out/linux/test_viewport
MKWIN_SCALE=1 MKGUI_RENDER=gpu MKWIN_PRESENT=opengl out/linux/test_viewport
```

`./build.sh core` builds the test for Linux and Windows, including software-only builds. The Windows executable is `out/windows/test_viewport.exe`.

## Widget coverage and hotspot survey

`mkguibench --list` lists the two viewport workloads, named fixtures for all 44 widget types and seven variants: icon buttons, alpha images, the other three item-view modes, and collapsed tree/tree-list views. The original `fill`, `buttons`, `text`, and `mixed` workloads remain available.

```sh
# Its measured children use FIFO 99 and CPU 9; the controller uses CPU 11.
taskset -c 11 tools/benchmark_widgets.sh 200 1024 640

chrt -f 99 taskset -c 9 out/linux/mkguibench render image-alpha 16 1024 640 1000
chrt -f 99 taskset -c 9 out/linux/mkguibench scroll textarea 100000 1024 640 200
chrt -f 99 taskset -c 9 out/linux/mkguibench resize logview 100000 1024 640 50
MKGUI_BENCH_STATE=disabled chrt -f 99 taskset -c 9 out/linux/mkguibench render icons 16 1024 640 1000
```

The suite prints results to standard output without creating logs. `MKGUI_BENCH` selects another executable. Repeat selected expensive cases for decisions; the short sweep locates candidates.

| Fixture family | Meaning of `items` |
|---|---|
| Simple controls, images, canvases, spinners | Number of copies, arranged in rows of up to four; maximum 256 |
| List, grid, rich-list, item-view | Callback-backed records in one viewport |
| Textarea, log-view | Lines of approximately 58 bytes in one viewport |
| Tree, tree-list | Nodes, with groups of 15 children under each root |
| Tabs, menu, toolbar | Tabs, commands, or buttons; maximum 32 |
| Dropdown, combobox | Choices, up to the toolkit limit of 64 |
| `column`, `row`, form, group, panel | Child controls, with a Column inside each group or panel |
| `split-lr`, `split-tb` | One button per pane, independent of `items` |
| Window | Background only; `items` does not change this |

The earlier `hsplit` and `vsplit` fixtures omitted both buttons' region flags, so layout skipped them. The `split-tb` and `split-lr` fixtures now assign each button to its pane. For comparable results, rerun both builds with the corrected fixtures.

Ordinary controls use 28-pixel rows, spinners 48-pixel rows, and images/canvases/GL borders share available height. Dimensions scale with `MKWIN_SCALE`. The target is the first control or the main populated viewport. Its actual dimensions are printed as `target_w` and `target_h`. `visible_widgets` counts positive rectangles intersecting the window and all ancestor clips, including containers; it is not a record count. TAB and MENUITEM fixtures exercise their owning tabs/menu renderer because these types have no independent renderer.

Tree-view node lookup grows with the dataset. The rendering regression test checks a 4,096-node tree and missing-node lookup beyond the former fixed-table limit.

| Additional mode | Timed operation |
|---|---|
| `key` | Alternate navigation keys or activate controls, then lay out and render the invalidation produced by the handler |
| `edit` | Alternate inserting `x` and backspacing in input or textarea, including undo and repaint work |
| `scroll` | Cycle between start, middle, and end using each view's scroll-to API; textarea moves its cursor, log-view sets its scroll position |
| `expand` | Alternate collapse/expand of the first root or group, including repaint and group relayout |
| `resize` | Alternate original dimensions and dimensions reduced by 16 pixels on each axis, then lay out and render |
| `popup` | Create, render, submit, and destroy a dropdown, combobox, calendar, or menu popup |
| `hit` | Hit-test deterministic points across the existing widget tree, without repainting |

The table above describes named fixtures. The separate viewport modes are `poll-idle clipped`, `poll-animation clipped`, `poll-motion clipped` and `scroll scrolled`. `key` calls the toolkit's handler dispatch directly; pathbar and datepicker start in text-edit mode. This excludes OS event delivery and the outer event-poll loop. A handler returning zero can still change state and invalidate pixels. `handled` reports nonzero handler returns, hits, or successful popup creations, depending on mode.

`resize` measures CPU reflow and painting into existing framebuffer storage; it excludes native resize events, buffer allocation, and presentation.

For logview comparisons, distinguish a width where all messages fit from a width that changes wrapping. The initial layout and 32 warm-up iterations populate the wrapping cache, so timed resize results describe repeated resizing; `setup_cpu_us` includes initial shaping and cache population. The cache is capped at 8 MiB per logview, and a larger history can include uncached messages that need native reflow. For example, `resize logview 10000 320 640 50` exercises wrapping, while the same fixture at width 1024 normally keeps each message on one row.

Popup mode includes native popup creation, submission, and a final server synchronization. Other interaction modes exclude presentation. Updates that invalidate content include layout before painting, matching the CPU portion of a flush. `MKGUI_BENCH_STATE` accepts `normal` (default), `disabled`, or `pressed`; non-normal states are limited to non-interaction modes. Named fixtures normally focus and hover the target and initialize selections and control values.

Additional output fields:

| Field | Meaning |
|---|---|
| `cpu_ns_iteration` | Rendering thread CPU time per operation, separately from elapsed time; Windows accounting has coarser resolution |
| `setup_cpu_us` | One-time thread CPU cost of fixture allocation, context/window creation, content setup, initial layout and drawing; excludes warm-up |
| `callbacks_iteration` | Total content/thumbnail/canvas callbacks per operation, useful for detecting offscreen work |
| `damage_pixels` | Mean requested repaint area, summed across dirty rectangles; full invalidation uses window area |
| `state` | Requested normal/disabled/pressed state |

For interaction modes, `unit=operation`, `ns_unit=ns_iteration`, and `minimum_gbps=0`. Repaint-area accounting describes invalidation, not memory traffic. Content callbacks format short text; thumbnail callbacks copy a prepared 64-by-64 image. Asset creation and initial icon rasterization occur during setup, outside steady-state timing.

For AMD IBS profiling on the development host, use per-CPU recording without privilege filters:

```sh
taskset -c 11 perf record -q -B --no-buildid-cache -a -C 9 -e ibs_op// -c 262144 -o /tmp/mkgui-perf.data -- chrt -f 99 taskset -c 9 out/linux/mkguibench render image-alpha 16 1024 640 2000
perf report --stdio -i /tmp/mkgui-perf.data --no-children --percent-limit 1 --sort comm,symbol
rm -f /tmp/mkgui-perf.data
```

Use function attribution to select paths, then inspect source or supporting counters before assigning a cost to an individual instruction. Remove disposable recordings between cases. Profiles include setup and warm-up; make the measured batch long enough to dominate them.

Coverage stops at toolkit CPU work. The GLView fixture paints its border without creating a GL context; the canvas fixture uses a small known drawing callback. Application GL rendering, native event delivery, drag/drop, clipboard transfers, modal/file dialogs, filesystem enumeration, IME, platform-specific branches, and exhaustive style combinations require separate workloads. The suite covers every widget type, not every branch or application callback.

Rendering regressions are covered by `test_widget_rendering`: scalar/SSE2/AVX2 image comparisons, partial-damage equality in normal/disabled/pressed and selected style variants, keyboard invalidation, notifications/tooltips, multiline editing/undo, UTF-8 wrap and pointer-placement boundaries, font-metric cache invalidation, and large-tree lookup. Textarea line offsets and log-line width records grow with content; the additional logview grapheme and row-width cache is bounded at 8 MiB per view; image scaling uses a bounded shared column map and vertical batches of at most eight rows.
