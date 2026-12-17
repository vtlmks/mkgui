# Changelog

All notable changes to mkgui. Release tags are fixed snapshots.

## v2.1.0

- Both built-in themes use flat, square-cornered controls. Automatic form
  rows use widget font metrics, and keyboard focus has a visible outline.
- Fixed listview wheel scrolling in windows with ID zero, menu hit testing
  before the first resize, and selection changes while editing a list cell.

### Source migration

Layout names now describe the arrangement of children. Widget type numbers,
region flags, saved editor projects and the ABI 2 library interface are unchanged.

| Previous name | New name | Arrangement |
|---|---|---|
| `MKGUI_HBOX` | `MKGUI_ROW` | Left to right |
| `MKGUI_VBOX` | `MKGUI_COLUMN` | Top to bottom |
| `MKGUI_VSPLIT` | `MKGUI_SPLIT_LR` | Left and right panes |
| `MKGUI_HSPLIT` | `MKGUI_SPLIT_TB` | Top and bottom panes |

Use the new names in `MKGUI_NO_*` and `MKGUI_HAS_*` macros as well.
The border flags are now `MKGUI_ROW_BORDER` and `MKGUI_COLUMN_BORDER`.
Regenerate exported C and feature headers together or update both by hand.

## v2.0.1

### Fixed

- On Windows, input queued for a secondary window now wakes the event loop.
  Modal dialogs respond to Escape and close requests even when the parent
  window is idle. Unread parent input no longer keeps the dialog loop busy.

## v2.0.0

### Added

- Read and write UTF-8 text with `mkgui_clipboard_get()` and
  `mkgui_clipboard_set()`. On X11, middle-click pastes the primary selection
  at the pointer independently of the system clipboard.
- `mkgui_textarea_get_selection_text()` returns the highlighted text in
  source order, including disjoint ranges in mixed-direction paragraphs.
- Benchmark modes for one changing progress bar with full or regional damage
  and for idle polling, one animation and mouse motion.
- Optional `MKGUI_TREELIST_FIXED_SCROLL` style retains the viewport's scroll
  offset as live rankings change, while existing tree-tables retain node anchors.
- Incremental tree-table cell updates, subtree removal and moves, grouped
  updates, retained viewport anchors, and application-defined numeric sorting.
- Bulk selection restoration, column alignment, and row/cell colours for live
  listviews and tree-tables. Listviews can borrow long cell strings; tree-tables
  retain complete strings and update individual cells without rebuilding rows.
- Stacked meter segments with independent values and colours in both GPU and
  software rendering.

### Fixed

- Cut preserves the selection if writing to the clipboard fails. Oversized
  input and inline cell pastes leave the text, cursor and selection intact.
- Backspace at the start of a field and Delete at the end preserve redo
  history when nothing is selected. Textarea edits stop if an undo snapshot
  cannot be allocated.
- Tree-table scrollbar thumbs dispatch dragging to the tree-table handlers on
  both axes, restoring mouse dragging while retaining wheel and trough scrolling.
- Listview and tree-table column-width setters clamp to the logical minimum before scaling,
  preventing double scaling of narrow columns at non-unit display scales.
- List/grid column-width getters return logical pixels to match setup and
  setters. Existing list/grid/tree columns follow runtime scale changes,
  retaining fractional resize and auto-fit widths without cumulative rounding.
- Logview mouse selection follows visual order through mixed-direction text,
  including shared Arabic boundaries and adjacent punctuation. Copy preserves
  selected source spans in logical UTF-8 order through reflow and history loading.
- Demo clipboard shortcuts reach the focused input or textarea instead of being
  intercepted by placeholder menu accelerators. Selection copies preserve UTF-8
  boundaries when the destination buffer is small.

### Changed

- Linux now installs one toolkit library per ABI. The new `font_id` field
  changes the size of `struct mkgui_widget`. Rebuild against `mkgui2` to
  use `libmkgui.so.2`. Compatible 2.x updates replace the same files and
  leave v1.0.0 installations intact.
- Reuse per-window layout and clip bounds while geometry is unchanged.
  Software and GPU rendering traverse visible widgets. Retained GPU commands
  use compact range records and allocate comparison snapshots on demand.
- Track active animations, repeating spinboxes and scroll containers per
  window. Pointer hit tests use an index built during layout.
- Reuse Linux ICU analysis objects and HarfBuzz buffers, cache printable ASCII
  fallback faces, and retain shaping and kerning on the ASCII fast path.
- Use a four-way shaped-layout cache to avoid repeated shaping of colliding
  visible lines, and avoid rebinding a widget's already active font.
- Cache compact logview grapheme metrics and recent row widths for rewrapping,
  with lazy commitment and an 8 MiB limit per view. Uncached messages use native
  layout without limiting history; unchanged wrap intervals retain the row map.
- Document UTF-8 migration, per-widget fonts, visual log selection, cache
  ownership, and the distinction between initial and repeated resize costs.

## v1.0.0

First stable release. Each full release has independent Linux runtime and development files. Applications select their exact release; different releases can coexist without replacing one another's headers or libraries. See the [migration guide](documentation/migration_v1.0.0.md)
when updating a beta application.

### Breaking

- **Shared toolkit library by default.** Applications include `mkgui.h` and
  link `-lmkgui`. Linux builds provide `libmkgui.so.1.0.0` with SONAME
  `libmkgui.so.1.0.0`; Windows builds provide `mkgui.dll` and a MinGW import library.
  The demo and editor use the shared library. Static archives and source-level
  unity builds remain available.
- **One Fluent icon catalogue on both platforms.** `libmkguiicons.so.1` /
  `mkguiicons.dll` supplies 21,788 SVG designs exposed through 6,683 names.
  Desktop theme scanning, application icon directories, export lists, and
  legacy icon-name aliases are removed. Use canonical catalogue names or the
  generated `MKICON_*` constants. The icon browser returns a name instead of
  an SVG path. Custom SVG and raster icon registration remain available.
- **Toolkit implementation types are private.** Shared-library consumers use
  the public API. The bundled editor accesses rendering/layout internals through
  a separately revisioned private bridge and must match its toolkit build.

### Added

- Linux installation scripts for both libraries, public headers, and pkg-config
  metadata. Toolkit headers, archives, development symlinks, and pkg-config packages include the full release, such as `mkgui1.0.0`. The default prefix is `/usr`; `PREFIX` and `DESTDIR` are supported.
- Public icon enumeration, keywords, name groups, source sizes, and SVG lookup.
  The catalogue has an independent ABI and can serve multiple mkgui versions.
  Its Fluent source snapshot is vendored as ordinary files; Python 3 generates
  its build data.
- Widget and dialog exclusions through `MKGUI_NO_*`, with `MKGUI_HAS_ALL` to
  retain every feature. Editor Build Features settings generate a sibling
  configuration header for static/unity builds.
- Deterministic layout, full-render, dirty-render, presentation, and complete-frame
  benchmark modes, including buffer acquisition and final drain accounting.

### Changed

- Cached icon metadata, lookup slots, custom SVG records, and the glyph atlas
  grow through virtual memory arenas. The former fixed icon/source counts and
  per-glyph staging limit are removed. Failed replacements preserve existing data.
- PlutoVG's unused font and image-file implementations are excluded from the
  toolkit build; text continues to use FreeType/GDI.
- Linux presentation rotates two XShm framebuffers and waits for completion
  before reusing each image. Dirty rendering repairs damage missed by the
  acquired image. mkwin remains a source submodule pinned by each mkgui release.
- Generated applications link the shared library by default. `MKGUI_UNITY`
  selects source inclusion instead.

### Fixed

- Input, textarea, and editor undo histories stop at the oldest retained edit,
  preserve the latest redo state, and discard redo correctly after branching.
- File dialogs accept typed filenames and explicit paths. Typed directories
  navigate, and save extensions are checked against the basename.
- Editor saves preserve the existing project on write/close/replacement failure;
  invalid loads preserve the current document. Starting a new project releases undo snapshots.
- Generated C escapes labels/items, emits snippet margins in initializers, and
  uses the widget's own style constants.
- Modal dialogs and editor/preview loops return after dismissal without waiting
  for another event. Escape cancels the colour picker.
- Windows recurring timers wake idle waits and rearm at the next deadline.
  NULL callbacks produce timer events; zero intervals are rejected.
- GUI test harnesses report incomplete tests and unavailable displays as failures.

- HBox children retain vertical expansion for flexible widgets and containers,
  while fixed single-line controls keep their natural height.
- The editor canvas grows to the same content minimum as the running GUI.
  Manual shrinking respects that minimum, and undo/redo restores canvas size.
- Icons registered before the first window survive initialization, and cache
  storage is released when the last window or a windowless context is destroyed.
- Large glyphs are packed without truncation into a replacement atlas.

## v0.5.0-beta

### Breaking

- **The platform layer is now the separate `mkwin` library, pulled in as a git submodule.** The X11/Win32 windowing, input, framebuffer blit, clipboard, drag-and-drop, and font rasterisation moved into a standalone sibling project, [mkwin](https://github.com/vtlmks/mkwin), so bespoke applications can share the window layer without the widget toolkit. mkgui consumes it as source from the `mkwin/` submodule -- run `git submodule update --init` after cloning; building from source now passes `-Imkwin -DMKWIN_FONT -DMKWIN_GLVIEW`. Every `MKGUI_API` function is unchanged; only the build inputs change.
- **Environment variables renamed.** `MKGUI_SCALE` -> `MKWIN_SCALE` (DPI scale override) and `MKGUI_FONT` -> `MKWIN_FONT_FILE` (font-file override), since the mkwin layer now reads them.

### Changed

- **Windowing internals reorganised around mkwin handles.** `struct mkgui_window` holds a `struct mkwin_window *`; mkwin owns the framebuffer, dimensions, and DPI scale and publishes them back into the window's fields, leaving the software renderer and widget code untouched. Platform events arrive as a neutral `struct mkwin_event` drained via `mkwin_poll`; font rasterisation is a per-glyph mkwin primitive with the glyph atlas kept in mkgui. The old in-tree `platform_linux.c` / `platform_win32.c` and their type headers are gone.

## v0.4.0-beta

### Added

- **`mkgui_window_close` / `mkgui_ctx_reap_closed` (deferred window destroy).** `mkgui_window_close` flags a window for destruction instead of freeing it immediately, so a window can safely tear itself down from inside its own event or timer callback (`mkgui_window_destroy` there is a use-after-free -- the poll/timer loop is still walking the window). The flagged windows are reaped by `mkgui_ctx_reap_closed`, which `mkgui_ctx_run` calls at the top of its loop; host-owned loops call it once per iteration outside their polls. Closing the primary window ends `mkgui_ctx_run`.
- **`mkgui_dialog_folder` (directory picker).** A third file-dialog mode alongside open/save: lists directories only, hides the filename/filter row, and confirms with "Select". Returns the highlighted subfolder or the folder currently being browsed when nothing is highlighted. Same `mkgui_file_dialog_opts` / `mkgui_dialog_get_path` surface as the other two.
- **`MKGUI_TREELIST` widget (columned tree / tree-table).** A listview whose rows nest into an expandable hierarchy, with the disclosure twisty and indentation in column 0 and full listview column machinery (per-column cell types, sortable/resizable/reorderable headers, multi-select, horizontal + vertical scroll). Retained node model with stable handle-based selection that survives expand/collapse; sorting is per-parent (siblings reorder within their parent, never across parents). Set up with `mkgui_treelist_setup()` and populate with `mkgui_treelist_add()`; see `documentation/doc.md` for the full API.
- **`GRIDVIEW_SELECT` and `LOGVIEW_LINE_CLICKED` events.** The gridview now emits a selection event and the logview a line-click event, dispatched through the same path as the other widget events.
- **Win32 platform test harness and broader event-injection coverage.** A mingw-built, wine-run test exercises the divergent Win32 windowing and message-translation surface; the Linux event-injection suite was extended to cover every event type plus payload and negative-path cases.

### Changed

- **Clipboard size limit removed.** Internal selection storage no longer has the fixed 4 KB cap; it grows on demand, so copy and paste handle arbitrarily large text. The Linux backend now implements the X11 INCR protocol on both sides (owner and requestor), streaming selections that exceed a single X request in chunks; Win32 already handled arbitrary sizes via the OS clipboard.
- **X11 framebuffer reused across resizes.** The XShm-backed framebuffer is grown in place on resize instead of being torn down and recreated, avoiding a shared-memory segment allocation on every resize step.

### Fixed

- **Timers on non-primary windows now fire when the loop is idle.** The idle wait only folded the primary (anchor) window's timer fds into `ppoll` (Linux) / bounded `MsgWaitForMultipleObjects` by its timers (Win32), so a timer on a transient window (e.g. a progress dialog's heartbeat) silently stopped firing once other event traffic went quiet, blocking the loop indefinitely. The wait now spans every window on the ctx, so app timers can live on whichever window owns them.
- **Editor: the right inspector panel scrolls when its property groups overflow.**
- **Editor: inactive-tab container outlines and their nested children are no longer drawn.**

## v0.3.0-beta

### Breaking

- **Split `mkgui_ctx` into `mkgui_ctx` (application context) and `mkgui_window` (per-window state).** The previous "ctx" type was structurally a window pretending to be a context. One ctx per process now owns any number of windows via `ctx->windows[]`. Each window has a back-pointer reachable via `mkgui_window_get_ctx(win)`.
- **Lifecycle API replaced.** `mkgui_create` / `mkgui_destroy` / `mkgui_create_child` / `mkgui_destroy_child` are gone. New:
  - `mkgui_ctx_create()` / `mkgui_ctx_destroy(ctx)` — one ctx per process.
  - `mkgui_window_create(ctx, parent_or_NULL, widgets, count, title, w, h)` — unified for top-level and transient windows. `parent=NULL` for top-level; non-NULL for transient/dialog (sets X11 transient_for / Win32 owner). `title=NULL` and `w=h=0` inherit from the `MKGUI_WINDOW` widget in `widgets[]`.
  - `mkgui_window_destroy(win)` — single destroy for any window.
  - `mkgui_ctx_destroy` auto-destroys any windows still alive on the ctx, so callers that forget the explicit destroy don't leak platform resources.
- **Public API renamed for `mkgui_<subsystem>_<verb>` consistency.** Tab-completion now narrows productively: `mkgui_dialog_<TAB>`, `mkgui_window_<TAB>`, `mkgui_ctx_<TAB>` each return a handful of names instead of dumping ~170.

  | Old | New |
  |---|---|
  | `mkgui_set_app_class` | `mkgui_ctx_set_app_class` |
  | `mkgui_set_theme` | `mkgui_ctx_set_theme` (now applies to all windows) |
  | `mkgui_set_scale` / `mkgui_get_scale` | `mkgui_ctx_set_scale` / `mkgui_ctx_get_scale` |
  | `mkgui_run` | `mkgui_ctx_run` |
  | `mkgui_quit` / `mkgui_should_quit` | `mkgui_ctx_quit` / `mkgui_ctx_should_quit` |
  | `mkgui_wait` / `mkgui_wait_until` | `mkgui_ctx_wait` / `mkgui_ctx_wait_until` |
  | `mkgui_set_title` | `mkgui_window_set_title` |
  | `mkgui_set_callback` | `mkgui_window_set_callback` |
  | `mkgui_set_window_instance` | `mkgui_window_set_instance` |
  | `mkgui_set_window_icon` | `mkgui_window_set_icon` |
  | `mkgui_invalidate` | `mkgui_window_invalidate` |
  | `mkgui_poll` | `mkgui_window_poll` |
  | `mkgui_add_timer` / `mkgui_remove_timer` | `mkgui_window_add_timer` / `mkgui_window_remove_timer` |
  | `mkgui_add_widget` / `mkgui_remove_widget` | `mkgui_widget_add` / `mkgui_widget_remove` |
  | `mkgui_message_box` | `mkgui_dialog_message` |
  | `mkgui_confirm_dialog` | `mkgui_dialog_confirm` |
  | `mkgui_input_dialog` | `mkgui_dialog_input` |
  | `mkgui_open_dialog` | `mkgui_dialog_open` |
  | `mkgui_save_dialog` | `mkgui_dialog_save` |
  | `mkgui_color_dialog` | `mkgui_dialog_color` |
  | `mkgui_dialog_path` | `mkgui_dialog_get_path` |

- **Type and field renames.** `struct mkgui_ctx *` → `struct mkgui_window *` everywhere it referred to a window. Variable name `ctx` → `win` everywhere it pointed to a window. Internal field `close_requested` → `should_close`.
- **Callback signatures.** Every `mkgui_*_cb` callback's first parameter changed from `struct mkgui_ctx *` to `struct mkgui_window *`. Use `mkgui_window_get_ctx(win)` inside callbacks when you need to call a ctx-scoped function (`mkgui_ctx_quit`, etc.).

### Added

- **Host-owned main loop.** For game-style loops or custom pacing:
  - `mkgui_now_ns()` — monotonic clock in nanoseconds (`uint64_t`).
  - `mkgui_ctx_wait_until(ctx, deadline_ns)` — blocks until an event, an animation step, a tooltip/toast deadline, or the caller's absolute ns deadline, whichever fires first.
  - `mkgui_ctx_wait(ctx)` — convenience wrapper for `mkgui_ctx_wait_until(ctx, 0)` (no caller deadline).
  - `mkgui_window_poll(win, &ev)` — non-blocking event drain for a single window.
  - `mkgui_ctx_pump_others(ctx)` — drains every non-primary window's events through their registered callbacks (mirrors what `mkgui_ctx_run` does internally).
- **Per-window close cancellation.** X close button auto-sets `should_close` (same default as v0.2.x). New API to cancel from the event handler:
  - `mkgui_window_set_close(win, value)` — explicit setter, clears or sets the flag.
  - `mkgui_window_should_close(win)` — query.
- **Ctx-level quit cancellation.** Symmetric:
  - `mkgui_ctx_set_quit(ctx, value)` — clear or set the app-wide quit flag.
- **Window-to-ctx accessor.**
  - `mkgui_window_get_ctx(win)` — returns the owning ctx, for use inside callbacks.

### Changed

- **Platform wait timeout switched from `int32_t` ms to `int64_t` ns.** Internal `platform_wait_event` now takes nanoseconds; Linux uses `ppoll` for ns precision, Windows ceils to ms (sub-ms not available via `MsgWaitForMultipleObjects`).
- **`mkgui_ctx_set_theme` and `mkgui_ctx_set_scale` apply to all windows on the ctx.** Previously each window held its own theme/scale; new ctx-level setters iterate and update every window in the registry.
- **`mkgui_window_create` returns `NULL` when the window registry is full** (`MKGUI_MAX_WINDOWS` = 16). Previously it would silently create an untracked window.
- **Single nanosecond-only time API.** `mkgui_time_ms()`, `mkgui_time_us()`, and `mkgui_sleep_ms()` are gone. Use `mkgui_now_ns()` (monotonic ns, `uint64_t`) and `mkgui_sleep_ns(ns)`. Convert to other units at the call site: `(uint32_t)(mkgui_now_ns() / 1000000ull)` for ms, `(double)mkgui_now_ns() * 1e-3` for us. One time unit, one sleep function, no choice paralysis.

### Migration

See [`documentation/migration_v0.3.0-beta.md`](documentation/migration_v0.3.0-beta.md) for the full rename table, code transformation examples, and a sed script that handles ~95% of a typical migration mechanically. The remaining 5% (lifecycle pair in `main()`, child window creation, callbacks calling ctx-scoped functions) needs hand-fixing per the patterns documented.

## v0.2.0-beta

See git history.

## v0.1.0-beta

See git history.
