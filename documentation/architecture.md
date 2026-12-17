# Internal architecture

This page describes toolkit internals. Application code uses the opaque context/window handles and declarations in [mkgui.h](../mkgui.h). Build and deployment instructions are in [getting started](getting_started.md).

## Libraries and source organization

`build.sh` builds `libmkgui.so`/`mkgui.dll`, static toolkit archives, and the independent `mkguiicons` shared library. The demo and editor link the shared toolkit. Applications select the toolkit ABI through its pkg-config package, such as `mkgui2`. Within a checkout, `-Lout/linux -lmkgui` selects the local library. Applications calling `mkguiicons_*()` directly also link the catalogue.

The toolkit's implementation compiles as one translation unit, `mkgui.c`, which includes the widget sources, mkwin backend, and embedded PlutoSVG/PlutoVG. This internal organization does not require applications to include implementation sources. Optional source-inclusion builds remain available.

| Source | Responsibility |
|---|---|
| `mkgui.h` | Public types, constants, and API |
| `mkgui_glview.h` | Public native-handle accessors for OpenGL child windows |
| `mkgui.c` | Context/window lifecycle, arenas, layout, dispatch tables, event loop |
| `mkgui_internal.h` | Private window, widget-state, and rendering structures |
| `mkgui_text.c`, `mkgui_text_linux.c`, `mkgui_text_win32.c` | Context-owned fonts, shaped layouts, fallback, caret geometry, glyph cache |
| `mkgui_render.c` | Window drawing helpers, clipping, popup presentation, text queue and glyph rendering |
| `mkgui_scrollbar.c` | Scrollbar widget and shared track geometry, hit testing and dragging for scrolling views |
| `mkgui_listview.c` | Listview and shared table headers, cell measurement, rendering and selection for listview and treelist |
| `mkgui_gpu.c`, `mkgui_gpu_retain.c` | GPU storage, widget snapshots, command generation and replay |
| `mkgui_icon.c` | Catalogue resolution, custom icons, SVG rasterization, cache |
| `mkgui_textedit.c`, `mkgui_undo.c` | Shared text-edit operations and undo history |
| `mkgui_<widget>.c` | Per-widget rendering, interaction, and public setters/getters |
| `mkgui_dialogs.c`, `mkgui_filedialog.c`, `mkgui_colorpicker.c`, `mkgui_iconbrowser.c` | Built-in dialogs |
| `mkwin/` | Pinned source submodule: native windows, fonts, events, framebuffers, drag-and-drop |
| `plutosvg/`, `plutovg/` | Embedded SVG parser and vector rasterizer |
| `mkgui_editor.h`, `mkgui_editor_api.c` | Private bridge used by the matching editor build |
| `mkguiicons.c`, `mkguiicons_data.S` | Independent SVG catalogue and lookup ABI |
| `tools/generate_icon_library.py` | Catalogue generation from the vendored Fluent snapshot |

`MKGUI_LIBRARY` exports public definitions when building the toolkit. ELF internals use hidden visibility; Windows uses explicit export/import declarations. `MKGUI_STATIC` selects static-archive linkage for consumers.

`mkgui.version` supplies the full pkg-config version. Its major number determines the Linux SONAME, installed header directory, archive, development symlink and package name. Increment the major number only for public ABI breaks. `mkguiicons.version` versions the catalogue independently. The editor uses `mkgui_editor_api_v8()` for private drawing/layout access. Changes to shared internal types or the bridge table require a new bridge revision and a matching editor rebuild. This is separate from the public ABI. GPU state fields remain present in both build modes so the editor and library share the same structure layouts regardless of their OpenGL compiler flags.

PlutoVG font and image-file code is excluded through `PLUTOVG_NO_FONT` and `PLUTOVG_NO_IMAGE_IO`. Widget text uses the platform font backend. The toolkit does not need separate PlutoSVG/PlutoVG runtime libraries.

## Context and window state

One application context owns defaults, the quit flag, the primary window, and the window registry. Each window owns widget definitions, auxiliary state, layout rectangles, event state, timers, accelerators, popups, and damage tracking. mkwin owns native handles and framebuffer resources.

`struct mkgui_widget` is public and passed by value in arrays. It contains IDs, parent IDs, size hints, flags/style, weight, margins, cached label width, label text, an icon name and a font ID. It has no x/y coordinates. Computed rectangles are private window state.

Inputs, lists, trees and other stateful widgets have per-type auxiliary arrays. For widgets using `MKGUI_FIND_AUX`, `aux_index[idx]` holds the slot in the corresponding array or `UINT32_MAX` if no state exists. Renderers and handlers that know the widget type and index use `find_*_data_at()` directly. ID-based helpers use the existing widget ID table and check the entry's ID. Empty and single-entry arrays skip the table.

Listview, gridview, richlist and itemview use `MKGUI_FIND_VIEW` because setup can precede widget insertion. Setup binds the slot to an existing matching widget or leaves the state pending until `init_widget_aux()` attaches it. While any views are pending, a missed ID lookup in these four families also searches the corresponding array.

## Allocation and ownership

`vm_arena` reserves virtual address space and commits pages as arrays grow. Linux uses `mmap`, `mprotect`, and `munmap`; Windows uses `VirtualAlloc` and `VirtualFree`.

Each window starts with space for its initial widgets rounded up to a multiple of 256, with a minimum of 256. The widget array and its parallel arrays grow by 256 slots. Each auxiliary array reserves address space on first use and grows by 16 slots, including the first allocation. Both kinds of array keep their base addresses and retain capacity until window destruction.

Listviews and treelists allocate space for all 32 columns on first setup and reuse it across setup calls. Each view holds 64 selections inline. The first larger selection allocates space for 4,096 entries, which the view keeps until removal.

The slot map occupies the start of the polling arena. It stays in place during growth and shifts with the widgets on insertion and removal. Removing an auxiliary entry moves the last entry into the gap and updates its owner's slot.

Icon metadata, icon hash slots, custom SVG records, and glyph pixels use growing reservations. A larger mapping can replace a full reservation; callers retain icon indices rather than pointers into the metadata. The editor bridge follows the current metadata pointer.

Queued text, fonts, and icon caches are process-private state used by windows in that process. Loading the shared library in another process creates independent writable state. Library code and immutable catalogue data can be shared between processes.

Textarea text, tree nodes, log storage, custom SVG text, and image/icon pixels have allocations appropriate to their individual lifetimes. These are released by their owning widgets or cache teardown. Last-window teardown releases shared rendering caches. Fonts and their glyph/layout caches live until context destruction; context destruction also releases icons preloaded before any window was created.

## Layout

`layout_build_index()` links parents, children and siblings in declaration order. It also builds the ID table used by widget lookup. Adding or removing widgets invalidates that index. Geometry changes such as a resize or scroll can reuse it. For subtree removal, the window uses the child links to mark descendants, releases their auxiliary state in declaration order and moves each surviving range once. The invalidated hit list provides scratch space for the traversal.

`layout_prepare()` runs `layout_geometry()` when dimensions or layout inputs change. `lc_layout_node()` measures and positions widgets, then `layout_visible_widgets()` builds two lists. The paint list stores each visible widget's index and effective ancestor clip. The input list stores potential pointer targets, which have different bounds. A repaint with unchanged geometry can reuse both lists. `lc_window_min_size()` supplies the content minimum for the runtime and editor.

`mkgui_label_set()` invalidates the cached text width and repaints the label. When its declared width scales to a positive pixel count, the label can reuse layout outside a form. Forms measure their label column from the text. A label with zero width can also depend on its text for sizing, even with `MKGUI_FIXED`.

The editor prepares runtime widget descriptions and calls the same layout functions through its private bridge. It has separate scratch arrays and disables runtime scrolling in the canvas preview. The designed window grows to the calculated content minimum.

The full sizing and alignment rules are in [layout.md](layout.md). Window chrome reserves space around the content; place a Column, Row, or other layout container in that content area to arrange ordinary children.

## Tree and list rows

Treeview stores nodes in preorder. Each node records its depth, subtree size and ID table slot. A zero size extends the branch to the end of the array. Appending closes only the branches that the new node leaves. Inserting a node or removing a leaf adjusts the ancestor sizes and updates the slots of shifted nodes. Removing several nodes rebuilds the ID table. A move rebuilds both the table and the branch links.

The visible row array stores node indices in ascending order and carries the connector lines for each row. When this array is current, expanding a branch inserts its visible descendants and collapsing it removes that range. Toggling a hidden branch only changes its expansion flag. Structural edits and bulk expansion invalidate the mapping. Painting and hit testing access rows directly. Keyboard navigation, selection and inline editing locate a node's row by binary search. Treelist keeps a reverse mapping because its rows can be sorted independently of node order.

Single selection changes in treeview, listview, treelist, gridview and richlist normally damage the old and new rows. Listview and treelist compare sorted multi-selection sets to identify changed rows. A Ctrl-click can damage one row directly. The renderer skips rows outside the clip before requesting cell data. Short richlist rows that cannot contain both text lines use whole-widget damage.

For a vertical listview scroll, the window remembers the original scroll and selection until the framebuffer is writable. Multiple scroll requests can share that origin. With a clean, fully visible list and no overlapping content, the software renderer copies scanlines in the direction that preserves the source. The GPU renderer copies the source into a reusable texture and draws it at the destination with blending disabled. Both redraw the exposed band, any selection rows that changed during keyboard scrolling, and the scrollbar. The presenter receives the whole list rectangle because the copied pixels also changed position. Other damage, inline editing, overlays, clipping or a jump of at least one viewport uses the ordinary paint path.

## Frame rendering and presentation

The internal `mkgui_flush()` processes a dirty window in six steps.

1. Prepare layout as needed and synchronize OpenGL child geometry.
2. Acquire the writable framebuffer through `mkgui_frame_begin()`, waiting for outstanding presentation reads and requesting a full redraw if its contents are undefined.
3. Clear/render affected regions, including queued text.
4. Run the render callback, notifications, and tooltip rendering.
5. Submit current damage through `mkgui_frame_present()`.
6. Render/present dirty popups.

Linux main windows retain one XShm image. Before drawing, buffer acquisition waits for completion events protecting presentation reads of that image. Windows uses a DIB section and GDI presentation. Popups have separate framebuffer resources.

The default `MKWIN_OPENGL` build uses OpenGL presentation; `MKWIN_PRESENT=software` selects XShm/GDI. When rasterization uses CPU memory, the presenter uploads damaged regions into a retained texture and draws/swaps once at frame submission. Main windows and popups own separate GL contexts; presentation restores the caller's context and drawable bindings. GLX/WGL manage native presentation, and XShm/GDI remain available in the same build. Full uploads use a pixel-unpack buffer with replaceable storage; partial uploads use client memory. `MKWIN_GL_UPLOAD=direct` disables the upload buffer.

Windows uses a dedicated presentation child window, with application GLView windows stacked above it. Wine requires a second draw/swap when realizing a resized drawable; ordinary frames retain one swap. Wine uses swap interval zero because synchronized swaps present the preceding frame on these surfaces.

X11 windows participate in `_NET_WM_SYNC_REQUEST`. A request becomes eligible for acknowledgment after its ConfigureNotify and presentation of the associated repaint. OpenGL rendering completes before the counter advances; the window manager can then advance its resize without positioning an older client image inside the new frame. This completion wait applies to resize acknowledgments, rather than every frame.

GPU widget rendering is the default and requests an OpenGL window from mkwin. `MKGUI_RENDER=software` selects CPU rendering; `MKWIN_PRESENT=software` selects CPU rendering and XShm/GDI unless GPU rendering is explicitly requested. The widget tree, layout, shaping and damage tracking remain in mkgui. Drawing primitives generate one integer attribute record per clipped primitive, rendered as instanced triangle strips in an OpenGL 3.3 core context; GLSL shaders rasterize rectangles, rounded corners, circles, antialiased lines, triangles, slider wedges and shimmer. Spinner edge coverage is computed by its existing span generator and blended on the GPU. Glyph coverage, icons and image pixels are stored in per-context texture atlases with resource revisions. Callback thumbnails are uploaded when repainted because their producers can change the pixels on each call.

The renderer draws into the presenter's retained texture through a framebuffer object. Dirty regions update that texture in place; presentation draws it without a CPU framebuffer upload. GPU commands preserve painter order and batch until the atlas page changes or the instance buffer fills. OpenGL 4.4+ uses a persistently mapped coherent instance buffer with three fenced regions; OpenGL 3.3 uses buffer orphaning. `MKGUI_GL_STREAM=orphan` selects the latter for comparison. The presenter uses its own shader and fullscreen triangle in the same core context. Windows and popups keep their own GL context current through the widget draw and the presentation swap. Restoring the caller between these steps can flush queued widget work prematurely. After presentation, mkgui restores the caller's context and draw and read surfaces. Offscreen draws restore the caller as soon as drawing finishes. CPU canvas callbacks and internal pixel rendering callbacks select software rendering for their window, preserving the writable framebuffer contract. Removing those callbacks allows the window to resume GPU rendering.

Partial redraws update the retained framebuffer and submit the current damage regions. Creating or resizing the image requests a full redraw. Structural changes also request a full redraw; setters and interaction paths can mark individual widgets dirty.

Both renderers traverse the paint list in declaration order. Layout excludes empty and off-screen rectangles, hidden subtrees, collapsed group contents and inactive tab contents. The direct path intersects each affected widget's cached clip with the damage rectangle. `render_widget()` selects the widget font, calls the renderer in `render_desc[]`, draws any inline cell editor, then restores the previous font. The editor preview uses this entry point too.

Widget renderers use window drawing helpers such as `fill_rect()` and `draw_input_frame()`. These pass the window framebuffer to the same primitives used by the software and GPU paths. Popups draw into their own buffers. See [Adding a widget](adding_widgets.md) for a worked example and the shared helpers.

### GPU command retention

With persistent mapping enabled, a widget's range record points to its body and text commands. The first retained draw allocates a separate snapshot of widget state, geometry, clip, interaction state, resource revisions and any relevant auxiliary data. A later draw can reuse the ranges when those inputs still match. The renderer queues body ranges in paint order, then text ranges in the same order. All three passes visit only entries in the paint list.

A full repaint can reuse commands. If a partial repaint covers less than one eighth of the window, the renderer generates commands directly. For a full repaint it samples up to eight visible entries to decide whether widespread changes favor direct generation. `MKGUI_GL_RETAIN=0` disables reuse independently of framebuffer retention and damage tracking.

## Text layout

Contexts own font descriptors; each descriptor owns instances for its pixel sizes. Windows bind their inherited font, and per-widget scopes select overrides for layout, rendering, and input. Linux combines Fontconfig, FreeType, HarfBuzz, and ICU. Windows uses DirectWrite and Uniscribe. Native text input and clipboard conversion preserve UTF-8, including supplementary characters and long XIM commits.

A font instance owns a growing glyph-mask arena and a 1,024-entry shaped-layout cache arranged in 256 four-way buckets. Linux instances reuse their ICU break and bidi objects and HarfBuzz buffers. Printable ASCII bypasses grapheme and bidi analysis while retaining native line breaks, font fallback, and HarfBuzz shaping.

Layouts retain source bytes, grapheme stops, line-break opportunities, bidirectional caret edges, and positioned glyphs referencing native faces. Text commands retain layout references until flush or cancellation, so cache eviction cannot invalidate queued rendering. ANSI weight changes participate in layout cache keys; colour changes retain the surrounding shaping context.

Foreground spans partition source ranges. A glyph is blended once for each covered portion, with consistent pixel boundaries when a ligature crosses a colour or selection boundary. Bold uses a font face rather than shifted overdraw. Measurement, wrapping, hit testing, selection, and caret placement use the same layouts.

Logview drag selection retains source spans for the two endpoint rows and includes complete intervening rows implicitly. This follows visual order through mixed-direction text while copying selected spans in logical UTF-8 order. Source identities and offsets preserve selections across reflow, font changes, and history insertion.

Each logview lazily commits up to 8 MiB for wrapping measurements. Cached messages retain an eight-byte offset/advance pair per grapheme stop, a line-break bitset, and four recent row widths. Reflow reuses these width-independent metrics and measures new row fragments with the native shaper. Font changes invalidate the cache. Once full, it retains admitted records so a scan larger than the budget cannot repeatedly evict its own cache; other messages use native layout. Clear, setup, and destruction release the arena, and bounded eviction reclaims its contents once all cached messages have expired. Width intervals also preserve the existing row map when a resize leaves every break unchanged.

## Events and loops

mkwin translates native events into `struct mkwin_event`, with `MKWIN_EV_*` kinds. `mkgui_window_poll()` handles timers, focus/hover transitions, and queued native events, returning public `struct mkgui_event` values. Per-type press, key, release, and click tables route widget interactions.

`poll_prepare()` builds lists of animation candidates and scrollable boxes using the existing auxiliary slots. Creation, insertion, removal and changes to `MKGUI_SCROLL` invalidate these lists. A forced `layout_widgets()` pass also invalidates them. Ordinary polling reuses them. Spinbox presses and releases maintain a separate list of repeating controls.

A treeview, listview or gridview press records the widget ID for row dragging. Motion and release look up that widget directly. Logviews count toward history polling only while history is enabled, more data is available and no request is outstanding. A zero count skips the scan.

Animation eligibility follows logical visibility, including ancestor flags, active tabs and collapsed groups. The active list includes spinners, GL views and shimmer progress bars strictly between zero and their maximum. Visibility or activity changes trigger reevaluation of the candidates. Each window keeps a 16 ms animation deadline across early wakeups. Polling marks only the active widgets dirty when their frame is due. Modal dialogs use the same deadline for their parent. Input, application timers and explicit redraws proceed independently.

`hit_test()` searches the input list in reverse declaration order and checks logical visibility at the hit. Group headers and split handles use custom bounds. Input before the first layout, after a structural edit pending layout, or outside the indexed window area uses the full reverse traversal. Timers, log history requests and type-specific handlers still have their own processing costs.

`mkgui_ctx_run()` provides the normal application loop. It dispatches primary-window events through the supplied callback and secondary-window events through their registered callbacks. It exits on quit, primary close, or when no windows are visible.

Host-owned loops use the public poll/wait API, with `mkgui_ctx_pump_others()` for registered secondary callbacks. `mkgui_ctx_wait_until()` flushes dirty windows and waits for an event or deadline. Its deadline is an absolute `mkgui_now_ns()` value.

`mkgui_window_close()` requests deferred destruction. `mkgui_ctx_reap_closed()` destroys flagged secondary windows at a point outside event polling; `mkgui_ctx_run()` calls it automatically. Direct `mkgui_window_destroy()` releases immediately.

Built-in modal dialogs run nested loops. They poll the dialog and keep their parent visually updated through the same rendering path. They do not run the application's ordinary event callbacks for the blocked parent.

## Icons

The catalogue library contains SVG bytes, names, source-size variants, and search metadata. It does not render. Name lookup selects a source design, then the toolkit rasterizes it at the requested pixel dimensions using PlutoSVG/PlutoVG.

The process caches rasterized icons by name and size. Monochrome SVG paint follows the current theme; colour icons retain their colours. Theme/scale changes refresh applicable cache entries. Explicit custom SVGs and ARGB pixels enter the same toolkit icon system.

Names are the persistent identity. Catalogue enumeration indices may change between compatible updates. See [icons.md](icons.md) for public lookup/enumeration contracts.

## Feature configuration

`mkgui_features.h` resolves `MKGUI_NO_<WIDGET>` exclusions into `MKGUI_HAS_<WIDGET>` constants. The default enables all widgets. `MKGUI_HAS_ALL` overrides exclusions. Public enum values and structure layouts remain the same across feature configurations.

Descriptor entries, auxiliary initialization/teardown, layout paths, and built-in dialogs are gated consistently. Disabled widget types are rejected during creation/insertion. Dialog availability also depends on the widget types needed to build it.

The editor emits a sibling `*_features.h` configuration. To specialize a source or static build, compile the implementation with that configuration. Defining exclusions in application code does not change an existing shared library or archive.

## Capacity constants

Public text, item, selection, and popup bounds are declared in `mkgui.h`. Window-count and auxiliary implementation details are in `mkgui_internal.h`; virtual reservations are defined in `mkgui.c`. Changing a consumer's copy of a constant cannot resize storage inside an already built shared library.

The editor's project capacity is `ED_MAX_WIDGETS` in `editor.c`. Icon cache storage grows on demand rather than using the former fixed metadata limits.
