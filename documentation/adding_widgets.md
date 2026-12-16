# Adding a new widget to mkgui

Checklist of every location that must be updated when adding a new widget type.
Forgetting any of these will cause the widget to be missing from the editor
palette, code generation, rendering, or event handling.

## Visual design

Follow the [visual design reference](design.md) for spacing, natural dimensions,
padding ownership, surfaces, theme roles, interaction states, text, and icons.
Choose the closest existing widget as the visual reference. Record any new
metric and its purpose, together with the widget's sizing, keyboard, and
overflow behavior in its API documentation.

## mkgui.h - public API

1. **Widget type enum**
   Add `MKGUI_YOURWIDGET` to the widget type enum (near `MKGUI_BUTTON`,
   `MKGUI_LABEL`, etc.). Order is stable -- append at the end rather than
   inserting in the middle to avoid shifting existing values in saved editor
   project files.

2. **Event type enum** (if the widget emits events)
   Add any new events to the event type enum
   (e.g. `MKGUI_EVENT_YOURWIDGET_CHANGED`).

3. **Per-widget style flags** (if needed)
   Add `MKGUI_YOURWIDGET_*` style flags to the "Widget style flags" section.
   Each widget type has its own bit-0-based namespace in the `style` field, so
   start from `(1u << 0)`.

4. **Public API prototypes** (if the widget has a setup/getter/setter)
   Add `MKGUI_API void mkgui_yourwidget_setup(...)`, etc. under a
   `// YourWidget` comment divider.

## mkgui.c + mkgui_yourwidget.c - implementation

1. **Create `mkgui_yourwidget.c`**
   One file per widget type. It contains:
   - `find_yourwidget_data(win, widget_id)` aux lookup helper.
   - `render_yourwidget(win, idx)` rendering function.
   - Event/input handlers called from the main dispatch path.
   - `MKGUI_API` public setters/getters.

2. **Include it in `mkgui.c`**
   Add `#include "mkgui_yourwidget.c"` in the widget include block in mkgui.c
   (between the other `mkgui_*.c` includes).

3. **Register per-type traits and rendering**
   mkgui.c drives per-type behaviour from descriptor tables indexed by the type
   enum, not parallel switches. Add a row for your type to each that applies:
   - `widget_desc[]` (near `is_focusable`) -- set `.focusable` if the widget
     takes keyboard focus, and `.fixed_h` if it holds its natural height in a
     vbox rather than flexing to share leftover space.
   - `render_desc[]` (before `render_widget`) -- set `.render` to
     `render_yourwidget` (or a shared renderer). Set `.cell_overlay = 1` only if
     the widget hosts an inline cell editor drawn on top.

4. **Natural size**
   If the widget has a text-derived or font-derived natural height, add a case
   to `natural_height()` in mkgui.c. If it has a font-derived natural width for
   leaf widgets (label, button, checkbox, etc.), update `natural_width()` as
   well.

5. **Aux data initialization**
   If the widget has aux data, add a case to `init_widget_aux()` in mkgui.c
   that allocates and initializes the aux struct. Add a matching cleanup case
   to the per-type aux removal path so `mkgui_widget_remove` frees any
   allocations.

6. **Event dispatch**
   Put each handler in its widget's own `.c` file and register it in the
   descriptor tables (all defined just before `mkgui_window_poll`), as
   applicable:
   - `press_desc[]` -- button-press handler `handle_yourwidget_click(win, ev,
     idx)`. Set `.discrete = 1` if it returns nonzero only when it also set an
     event, or `0` if it may consume the press without emitting one.
   - `key_desc[]` -- keyboard handler for the focused widget, with the shared
     signature `handle_yourwidget_key(win, ev, ks, keymod, buf, len)` (ignore
     the trailing text-entry arguments if the widget only cares about `ks`).
   - `release_desc[]` -- if the widget finishes a drag on button-release.
   - `click_desc[]` -- if the widget's click fires when the release lands on the
     same widget that received the press.
   Widgets with special press behaviour (opening popups, focus juggling, the
   combobox/dropdown reopen guard) are handled explicitly in the press section
   of `mkgui_window_poll` rather than through `press_desc[]`. Motion/drag is a
   shared cross-widget state machine and also lives in `mkgui_window_poll`.

7. **Invalidation and polling**
   Call `dirty_widget_id(win, id)` for changes confined to a widget's existing
   rectangle. Use `dirty_layout(win)` when sizing or visibility can affect
   other widgets. `dirty_all(win)` requests a full repaint and can reuse
   geometry. For scrolling within a fixed container, `dirty_layout_widget(win, idx)`
   updates geometry while limiting damage to the container.

   Check `hit_candidate()` for pointer eligibility. Widgets with custom hit
   bounds also need matching handling in `hit_custom_bounds()` and `hit_test()`.
   For an animated widget, include its eligibility in `poll_prepare()` and
   invalidate the active list when a state change starts or stops animation.
   See the [event and rendering paths](architecture.md#events-and-loops).

## Private state and feature configuration

Put auxiliary structure definitions and window-owned array fields in
`mkgui_internal.h`, before their implementation is included. Add the corresponding
arena to `struct mkgui_window_arenas` and pair its initialization, growth, and
teardown with the existing auxiliary arrays.

Add `MKGUI_NO_YOURWIDGET` / `MKGUI_HAS_YOURWIDGET` resolution to
`mkgui_features.h`, including the `MKGUI_HAS_ALL` override. Gate descriptor
entries, layout handling, initialization, and events consistently. Update the
editor's Build Features names, dependency closure, and generated exclusions.

A new widget type changes the public interface and belongs to a new release tag. Each tag has its own headers and full-release runtime library.
Changes to private types shared with the editor also require a new private
bridge revision and a matching editor rebuild; see
[architecture](architecture.md#libraries-and-source-organization).

## editor.c - visual editor

All of these are required for the widget to appear in the editor and for code
generation to work correctly.

1. **Palette** (`ed_widgets[]` or `ed_containers[]`)
   Add `{ "YourWidget", MKGUI_YOURWIDGET }`. Use `ed_containers[]` only if the
   widget can host children; otherwise use `ed_widgets[]`.

2. **Event mapping** (`ed_type_events[]`)
   Map the widget type to the list of events it can emit:
   `{ MKGUI_YOURWIDGET, { MKGUI_EVENT_YOURWIDGET_CHANGED }, 1 }`.
   Only required if the widget fires events the user would handle.

3. **Event name switch** (`ed_event_name()`)
   Add a case for each new event returning its string name:
   `case MKGUI_EVENT_YOURWIDGET_CHANGED: { return "YOURWIDGET_CHANGED"; }`.

4. **Event name reverse lookup** (`ed_event_from_name()`)
   Add the reverse mapping so loaded project files resolve event names back to
   constants.

5. **ID prefix** (`ed_gen_id_name()`)
   Add the ID prefix for the widget type so default IDs look like
   `ID_YOURWIDGET_1`:
   `case MKGUI_YOURWIDGET: { prefix = "ID_YOURWIDGET"; } break;`

6. **Default dimensions** (`ed_add_widget()`)
   Set sensible default width/height and any required label for the new
   widget when it is placed from the palette.

7. **Type name for code generation** (`ed_type_name_upper()`)
   Return the enum constant as a string for code generation:
   `case MKGUI_YOURWIDGET: { return "MKGUI_YOURWIDGET"; }`.

8. **Code generation setup** (`ed_generate_code()`)
   If the widget needs setup code beyond the widget array (e.g. populating
   items, setting a range, installing a callback), add a case in the code
   generation section that emits the setup call.

9. **Editor canvas rendering**
   - If the widget can render using the real `render_widget()` with no aux
     data, add its type to the `ed_real_render` bitfield in editor.c.
   - Otherwise add a case to `ed_draw_widget_fallback()` that draws a
     simplified preview.

10. **Data panel** (`ed_sync_data()`, `ed_data_row_cb()`, and the `ED_DATA_*` event handlers)
    If the widget has pre-populated items, extend its data storage, panel visibility, row display, and editing handlers.

## documentation/doc.md

Add the widget to the widget reference section with its events, style flags,
and public API. Include a minimal `MKGUI_W(...)` example and describe any
required setup calls.

## Quick sanity check

After adding everything, verify:

- The widget appears in the editor palette.
- You can drag it onto the canvas and the preview renders correctly.
- Its events appear in the event picker panel.
- Saving and reloading an editor project preserves the widget.
- Code generation produces a compilable output file that actually uses the
  widget (including any setup calls).
- `./build.sh` completes with zero warnings.
- `out/linux/test_layout` and `out/linux/test_widgets` still pass.
- The widget follows the [visual review criteria](design.md#adding-a-widget):
  both themes, fractional and larger scales, larger fonts, applicable states,
  constrained content, editor/runtime agreement, and partial/full redraws with
  both renderers.
