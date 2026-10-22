# Benchmark harness

`benchmark.c` measures toolkit internals directly. It compiles the toolkit into the benchmark executable; the demo and editor use the shared library. Build the harness with `./build.sh core` or `./build.sh`.

## Arguments

```text
mkguibench <mode> <workload> <items> <width> <height> <iterations>
mkguibench --list
```

| Mode | Timed operation |
|---|---|
| `layout` | Recompute the layout of the existing widget tree |
| `render` | Clear and render the full framebuffer, including queued text; layout is already computed |
| `dirty` | Mark the first workload item dirty (the window for `fill`) and render its region, including queued text |
| `partial` | Repaint a centered portion of the first item, at most 64 by 16 pixels |
| `frame` | Mark the whole window dirty, lay out, acquire a writable buffer, render, and submit presentation |
| `present` | Submit the existing framebuffer without laying out or rendering widgets |

| Workload | Contents |
|---|---|
| `fill` | One window and no child widgets; `items` is ignored |
| `buttons` | Buttons in rows of up to eight |
| `text` | Labels in rows of up to eight |
| `mixed` | Repeating button, label, checkbox, progress, input, and slider widgets in rows of up to eight |

For the original non-fill workloads, the total widget count is `2 + ceil(items / 8) + items`: window, VBox, row HBoxes, and workload items. Such workloads require at least one item and must fit the toolkit's widget limit. Width and height arguments accept 64 through 16384; iterations accept 1 through `UINT32_MAX`.

The output's `width` and `height` are the actual client dimensions used by the renderer. Layout, scaling, and content minimums can affect them; compare these fields when comparing runs. These original workloads contain no icons. Named widget fixtures and their interaction modes are described below.

## Running

Run from the repository root with a working display server. The development host uses CPU 9 and FIFO priority 99:

```sh
taskset -c 9 chrt -f 99 out/linux/mkguibench layout mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench render mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench dirty mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench frame mixed 256 1920 1080 1000
taskset -c 9 chrt -f 99 out/linux/mkguibench present fill 0 1920 1080 1000
```

Choose an available CPU and obtain permission to use the requested scheduling policy on your system. `MKWIN_SCALE=1` fixes the toolkit scale when comparing machines with different display settings. Windows builds provide `out/windows/mkguibench.exe` with the same arguments.

## Timing boundaries

Context/window creation, initial layout/rendering, and an initial synchronization occur before timing. The selected mode then runs 32 warm-up iterations. Presentation/frame warm-up work is synchronized before the measured batch.

One timer covers all requested iterations. In `frame` and `present`, a final `mkwin_sync()` is included in that timer. On X11 this waits for the server to process the submitted requests; it does not measure scanout or guarantee that a compositor has displayed the frame. Framebuffer checksumming happens after timing.

On Linux, `frame` reuses one XShm image. Buffer acquisition waits for outstanding presentation reads before rendering into that image again. Presentation submits the current frame's damage. `render` repeatedly draws into its already acquired framebuffer, without buffer acquisition or presentation. The modes use the same image count, but only `frame` includes presentation and the wait before reuse.

## Output

The harness prints one row of `key=value` fields:

| Field | Meaning |
|---|---|
| `mode`, `workload`, `items`, `widgets`, `width`, `height`, `iterations` | Requested operation and actual workload dimensions/counts |
| `total_ns` | Elapsed nanoseconds for the batch, including the final synchronization where applicable |
| `ns_iteration` | `total_ns / iterations` |
| `unit` | `widget` for layout, `dirty_pixel` for dirty/partial rendering, otherwise `pixel` |
| `ns_unit` | Time per iteration divided by the normalization-unit count |
| `minimum_gbps` | `4 * units / ns_iteration`, in decimal GB/s; zero for layout |
| `buffer_acquire_us` | Mean buffer-acquisition/completion-wait time, in frame mode |
| `layout_us` | Mean layout time, including OpenGL-child synchronization, in frame mode |
| `render_us` | Mean drawing time, including text, render callback, notifications, and tooltip, in frame mode |
| `blit_submit_us` | Mean presentation submission time in frame mode |
| `drain_us` | Final synchronization time divided by iterations, in frame/present modes |
| `checksum` | Hash sampled from every 64th framebuffer pixel after timing |

The four frame-component fields are zero outside `frame` mode because those modes do not collect the component timers. In particular, `render_us=0.000` in `render` mode is expected; `ns_iteration` is its rendering measurement.

Frame component sums need not equal `ns_iteration / 1000`: the outer timer also includes loop/instrumentation overhead, dirty marking, popup handling, and the final synchronization. `blit_submit_us` is submission time; buffer reuse and the final drain account for waits elsewhere.

`minimum_gbps` counts four bytes per normalized pixel. It is a framebuffer-throughput normalization, not measured memory-bus traffic. Drawing also reads and rewrites pixels, reads glyphs, and traverses widget data. The dirty-pixel count is the first item's rectangle, rather than a hardware traffic counter.

No current performance baseline is published here. Comparisons should record the source revision, compiler flags, CPU, display path, scale, actual output dimensions, and command. Frame and presentation measurements need the target display server; a virtual X server does not characterize desktop presentation cost.

## Widget coverage and hotspot survey

`mkguibench --list` lists named fixtures for all 44 widget types and seven variants: icon buttons, alpha images, the other three item-view modes, and collapsed tree/tree-list views. The original `fill`, `buttons`, `text`, and `mixed` workloads remain available.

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
| VBox, HBox, form, group, panel | Child controls; group and panel contain a VBox |
| Splits | Two child controls; `items` does not change this |
| Window | Background only; `items` does not change this |

Ordinary controls use 28-pixel rows, spinners 48-pixel rows, and images/canvases/GL borders share available height. Dimensions scale with `MKWIN_SCALE`. The target is the first control or the main populated viewport. Its actual dimensions are printed as `target_w` and `target_h`. `visible_widgets` counts positive rectangles intersecting the window, including containers; it is not a record count. TAB and MENUITEM fixtures exercise their owning tabs/menu renderer because these types have no independent renderer.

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

Interaction modes require a named fixture supporting that operation. `key` calls the toolkit's handler dispatch directly; pathbar and datepicker start in text-edit mode. This excludes OS event delivery and the outer event-poll loop. A handler returning zero can still change state and invalidate pixels. `handled` reports nonzero handler returns, hits, or successful popup creations, depending on mode.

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
