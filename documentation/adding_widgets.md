# Adding a new widget to mkgui

Start with a widget that has the same interaction model. A divider draws one
line. A checkbox adds keyboard and mouse activation. A toggle also stores a
value outside the widget description.

## Drawing a horizontal divider

Here is the horizontal path from [the divider](../mkgui_divider.c), with
the same margins and color.

```c
// [=]===^=[ render_divider ]==================================================================[=]
static void render_divider(struct mkgui_window *win, uint32_t idx) {
	struct mkgui_rect rect = win->rects[idx];
	int32_t y = rect.y + rect.h / 2;
	draw_line_h(win, rect.x + sc(win, 2), y, rect.w - sc(win, 4), win->theme.widget_border);

}
```

The rectangle is already in pixels. Scale the design margins with `sc()`.
The full renderer reads `win->widgets[idx].flags` to choose between
`draw_line_h()` and `draw_line_v()`. The same code draws on both backends.

Look up `MKGUI_DIVIDER` in [mkgui.c](../mkgui.c) to follow the registration.
Its `widget_desc[]` entry sets `.fixed_h`, its natural size comes from
`natural_width()` and `natural_height()`, and `render_desc[]` selects
`render_divider`. It is excluded from `hit_candidate()` so pointer events
can pass through. It needs no private data, input handlers or polling code.

## Drawing a widget

`render_widget()` selects the widget font and restores the previous font
on return. The paint pass supplies the ancestor and damage clip. Start with
`win->widgets[idx]` and `win->rects[idx]`. A renderer can return early
without managing a font scope.

| Task | Helper or example |
|---|---|
| Fill a rectangle | `fill_rect(win, x, y, width, height, color)` |
| Draw a raised or sunken surface | `draw_patch()` in [button](../mkgui_button.c) |
| Draw an input background and focus border | `draw_input_frame(win, rect, disabled, focused)` |
| Draw a vertically centered, clipped label | `draw_caption(win, w, rect, x)` in [checkbox](../mkgui_checkbox.c) |
| Draw text at a specific position | `push_text_clip()` in [label](../mkgui_label.c) |
| Restrict drawing to a smaller region | Save the result of `clip_push(x1, y1, x2, y2)` and pass it to `clip_restore()` after drawing, as in [canvas](../mkgui_canvas.c) |

## Visual design

Follow the [visual design reference](design.md) for spacing, natural dimensions,
padding ownership, surfaces, theme roles, interaction states, text, and icons.
Choose the closest existing widget as the visual reference. Record any new
metric and its purpose, together with the widget's sizing, keyboard, and
overflow behavior in its API documentation.

## mkgui.h - public API

1. **Widget type enum**
   Append `MKGUI_YOURWIDGET` immediately before `MKGUI_WIDGET_COUNT`.
   Saved editor projects depend on the existing numeric values.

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
   - `render_yourwidget(win, idx)` rendering function.
   - Input handlers and public setters or getters as needed.

2. **Include it in `mkgui.c`**
   Add `#include "mkgui_yourwidget.c"` in the widget include block in mkgui.c
   (between the other `mkgui_*.c` includes).

3. **Register per-type traits and rendering**
   Register `[MKGUI_YOURWIDGET] = MKGUI_HAS_YOURWIDGET` in the enabled table
   in `mkgui_widget_type_enabled()`. Add the applicable descriptor entries
   under `#if MKGUI_HAS_YOURWIDGET`.
   - In `widget_desc[]`, set `.focusable` if the widget
     takes keyboard focus, and `.fixed_h` if it holds its natural height in a
     column rather than flexing to share leftover space.
   - In `render_desc[]`, set `.fn` to
     `render_yourwidget` (or a shared renderer). Set `.cell_overlay = 1` only if
     the widget hosts an inline cell editor drawn on top.

4. **Natural size**
   If the widget has a text-derived or font-derived natural height, add a case
   to `natural_height()` in mkgui.c. If it has a font-derived natural width for
   leaf widgets (label, button, checkbox, etc.), update `natural_width()` as
   well.

5. **Invalidation**
   Use `dirty_widget(win, idx)` or `dirty_widget_id(win, id)` when the
   change stays inside the current rectangle. Use `dirty_layout(win)`
   when sizing or visibility can affect other widgets. `dirty_all(win)`
   requests a full repaint and can reuse geometry. When changing label text,
   `set_widget_label()` copies UTF-8 and resets the cached width. The caller
   chooses the damage, as in [button](../mkgui_button.c) and [tabs](../mkgui_tabs.c).

## Optional behavior

### Input and focus

Check `hit_candidate()` for pointer eligibility. Custom hit bounds also
need matching handling in `hit_custom_bounds()` and `hit_test()`.
Share the state change and event between key and mouse handlers when
they perform the same action. In [checkbox](../mkgui_checkbox.c), both
paths call `activate_checkbox()`. The release path already schedules a
repaint, so only the Space handler marks the widget dirty itself.

Put handlers in the widget file and register them in the applicable tables
in `mkgui.c`.

- `press_desc[]` calls `handle_yourwidget_click(win, ev, idx)` on press.
  Set `.discrete = 1` when a nonzero result always emits an event. Use
  `0` if the widget can consume a press without emitting one.
- `key_desc[]` calls `handle_yourwidget_key(win, ev, ks, keymod, buf, len)`
  for the focused widget. A nonzero return consumes the key.
- `release_desc[]` handles the end of a drag.
- `click_desc[]` handles a release on the widget that received the press.

The press and motion paths in `mkgui_window_poll()` coordinate dragging,
focus, opening popups and the dropdown and combobox reopen guards.

For single-line text, use `textedit_navigate()` for arrow keys, Home, End
and Shift selection. Use `textedit_key()` if the field also accepts plain
insertion and deletion. [Input](../mkgui_input.c) handles edits separately
to apply its read-only, undo and numeric rules.

### Private state

Start with [toggle](../mkgui_toggle.c). Its `struct mkgui_toggle_data`
contains a `widget_id` and the current value. One declaration in
`mkgui.c` supplies two typed lookup functions.

```c
MKGUI_FIND_AUX(find_toggle_data, mkgui_toggle_data, toggles, toggle_count, (MKGUI_HAS_TOGGLE))
```

Use `find_toggle_data(win, id)` in a getter or setter that takes a widget
ID. In a renderer or event handler that already has the index of a known
toggle, use `find_toggle_data_at(win, idx)`. The index form assumes the
correct widget type. Both forms return `NULL` if the state is absent.

Declare the structure, window array, count, capacity and arena in
`mkgui_internal.h`. Follow the existing array through arena creation,
growth and teardown. In `init_widget_aux()`, record the new array slot in
`win->aux_index[idx]` when allocating the state. In `mkgui_remove_aux_()`,
release any separately owned storage and use `MKGUI_AUX_REMOVE` to move
the last entry and update its slot. Release owned storage on window
destruction as well.

### Scrolling and popups

For a fixed scrolling container, `dirty_layout_widget(win, idx)` updates
geometry while limiting damage to the container. For a scrolling list,
compute the content area and total size in the widget. See
[richlist](../mkgui_richlist.c) for `draw_view_scrollbar()` and how it uses
`view_track()` when content exceeds the viewport. The same geometry drives
`thumb_hit()`, `thumb_start()` and `drag_scroll_thumb()`.

For fixed-height rows, `navigate_rows()` handles vertical movement, paging,
Home and End. Pass the selected row to `scroll_to_row()` with the body
height after subtracting headers, borders and any horizontal scrollbar.
Use `clamp_scroll()` to limit an offset after the content size changes.

For a popup, `popup_begin(win, p)` saves the current clip, prepares the
drawing target and draws the background. Draw the contents and call
`clip_restore(saved)`. The caller uses `popup_present(win, p)` to flush
text and present the popup. When only the popup changes, set
`p->dirty = 1`. The next flush redraws it independently of the parent.
See [dropdown](../mkgui_dropdown.c).

### Animation and command reuse

For an animated widget, include its eligibility in `poll_prepare()` and
invalidate the active list when a state change starts or stops animation.
See the [event and rendering paths](architecture.md#events-and-loops).

New types draw without command reuse by default. To opt in, check
`gpu_widget_data()` in [mkgui_gpu_retain.c](../mkgui_gpu_retain.c).
The divider uses only state already in the snapshot. The toggle adds
its private value. Keep reuse off when the snapshot cannot capture what
changes the pixels.

## Feature configuration

Add `MKGUI_NO_YOURWIDGET` / `MKGUI_HAS_YOURWIDGET` resolution to
`mkgui_features.h`, including the `MKGUI_HAS_ALL` override. Gate descriptor
entries, layout handling, initialization, and events consistently. Update the
editor's Build Features names, dependency closure, and generated exclusions.

A new widget type changes the public interface and belongs to a new release tag. Each tag has its own headers and full-release runtime library.
Changes to private types shared with the editor also require a new private
bridge revision and a matching editor rebuild; see
[architecture](architecture.md#libraries-and-source-organization).

## editor.c - visual editor

Register the widget in the palette, preview and code generator. Add event
and data entries only for widgets that use them.

1. **Palette** (`ed_widgets[]` or `ed_containers[]`)
   Add `{ "YourWidget", MKGUI_YOURWIDGET }`. Use `ed_containers[]` only if the
   widget can host children; otherwise use `ed_widgets[]`.

2. **Event mapping** (`ed_type_events[]`)
   Map the widget type to the list of events it can emit:
   `{ MKGUI_YOURWIDGET, { MKGUI_EVENT_YOURWIDGET_CHANGED }, 1 }`.
   Only required if the widget fires events the user would handle.

3. **Event names** (`ed_event_names[]`)
   Add one entry per new event, for example
   `[MKGUI_EVENT_YOURWIDGET_CHANGED] = "YOURWIDGET_CHANGED",`.
   Both lookup directions use this table. Saved projects store an event mask.

4. **ID prefix** (`ed_gen_id_name()`)
   Add the ID prefix for the widget type so default IDs look like
   `ID_YOURWIDGET_1`:
   `case MKGUI_YOURWIDGET: { prefix = "ID_YOURWIDGET"; } break;`

5. **Default dimensions** (`ed_add_widget()`)
   Set sensible default width/height and any required label for the new
   widget when it is placed from the palette.

6. **Type name for code generation** (`ed_type_name_upper()`)
   Return the enum constant as a string for code generation:
   `case MKGUI_YOURWIDGET: { return "MKGUI_YOURWIDGET"; }`.

7. **Code generation setup** (`ed_generate_code()`)
   If the widget needs setup code beyond the widget array (e.g. populating
   items, setting a range, installing a callback), add a case in the code
   generation section that emits the setup call.

8. **Editor canvas rendering**
   - Add the type to `ed_real_render` in editor.c when `render_widget()` can
     draw the preview directly. For controls such as meters, supply sample
     data in `ed_render_canvas()` and restore the editor's state afterward.
   - For widgets that need a separate preview, use the theme's colors and
     metrics in `ed_draw_widget_fallback()`.

9. **Data panel** (`ed_sync_data()`, `ed_data_row_cb()`, and the `ED_DATA_*` event handlers)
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
