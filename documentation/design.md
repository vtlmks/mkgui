# mkgui visual design

mkgui is a compact desktop toolkit for applications operated with a mouse and
keyboard. Controls have visible boundaries, related controls have consistent
spacing, and the application gives most of its area to working content.
This document defines the visual rules for extending that design.

The [demo](../screenshots/demo.png) and [editor](../screenshots/editor.png) show
the overall appearance. The rules below explain the decisions behind it.
The [layout reference](layout.md) describes measurement and placement in detail;
the [widget integration checklist](adding_widgets.md) covers implementation.

## Density and hierarchy

Use compact controls with enough internal clearance for their text, icons, and
state indicators. Keep separation between neighboring controls: density comes
from restrained dimensions and predictable spacing, rather than touching edges.

Use alignment, labels, group frames, and small changes in surface color to show
structure. Ordinary actions remain ordinary buttons. Group titles use the UI
font at its normal size. Reserve larger areas for documents, tables, trees,
images, and other content that benefits from expansion. Extra window space
belongs to those views or remains background; it need not enlarge every control.

Spacing must have a purpose: separating siblings, clearing a frame, reserving an
indicator, or distinguishing groups. Choose the existing metric for that purpose
before introducing another value. A new widget should fit beside the existing
ones without requiring application-specific spacing corrections.

## Spacing and ownership

Values in this table are logical pixels at 100% scale. The constants live in
[mkgui.h](../mkgui.h); runtime code uses the corresponding scaled window metrics.

| Purpose | Default | Source |
|---|---:|---|
| Gap between siblings in a layout box or form | 6 | `MKGUI_BOX_GAP` |
| Interior padding of a region that owns padding | 6 | `MKGUI_BOX_PAD` |
| Extra tab-frame inset | 2 | `MKGUI_TAB_INSET` |
| Button icon-to-label gap | 4 | `MKGUI_NAT_BUTTON_ICON_GAP` |
| Input text inset | 4 | Input renderers |
| Checkbox indicator-to-label gap | 6 | Checkbox renderer |
| Tab label padding on each side | 10 | Tab renderer |

Padding belongs to the container that establishes a visual region:

- A window pads its body after reserving chrome. Menus, toolbars, pathbars, and
  statusbars occupy the full-width chrome region.
- Splitters reserve equal clearance on both sides of the divider. Nested splits
  preserve the other edges of their parent region.
- Plain VBox, HBox, and Form containers arrange children without adding insets.
  Wrapping a view in one of these containers preserves its surrounding spacing.
- Groups, panels, bordered boxes, and tab pages own their interior padding.
  Groups also reserve title space; tab pages also reserve the tab-frame inset.
- `MKGUI_NO_PAD` on the owner requests edge-to-edge content. Group titles and
  tab frames still need their structural space. Canvas-only windows are
  edge-to-edge by default.

This makes direct views and views wrapped in layout boxes agree. Do not add
spacer widgets or nested padding merely to recover the normal region inset.
Measurement, placement, minimum sizes, and editor previews must use the same
ownership rule. See [padding ownership](layout.md#13-padding-ownership).

## Control dimensions

Single-line controls derive their natural height from the active font where
appropriate. Here `F` is the font's measured pixel height; scale only the added
logical-pixel amount. Vertical padding values below are totals, rather than
amounts to add on each side.

| Control | Natural height |
|---|---|
| Button | `F + sc(12)` |
| Input, combobox, dropdown, spinbox, datepicker, IP input | `F + sc(10)` |
| Checkbox, radio, toggle | `F + sc(6)` |
| Label | `F + sc(4)` |
| Slider, scrollbar | `sc(24)` |
| Progress, meter | `sc(20)` |
| Divider | `sc(6)` |

Buttons reserve 16 logical pixels of total horizontal clearance around their
measured content. Include the icon width and the 4 px gap only when applicable;
an icon-only button has no label gap. Labels reserve 4 px total extra width.
Checkboxes and radios reserve 22 px before their label, and toggles reserve
44 px. The current checkbox indicator is 16 px; a toggle track is 38 by 20 px.
These dimensions keep the indicator compact independently of a wider label.

Single-line controls normally hold their natural height in a VBox. Views and
other content containers normally expand. HBox cross-axis sizing can stretch a
control; give compact action rows an appropriate height or explicit child
height/alignment. A Form currently uses `font_height + 10` device pixels per row,
with the normal box gap. It does not choose a separate height for each control.
See [natural sizes](layout.md#15-natural-sizes-leaf-defaults) and the container
rules before choosing size hints or flex weights.

| Chrome or view metric | Logical pixels at 100% |
|---|---:|
| Standard row minimum | 20 |
| Tab strip | 26 |
| Menu bar | 22 |
| Default toolbar / minimum button width | 28 / 28 |
| Toolbar separator slot | 8 |
| Window pathbar | 24 |
| Statusbar | 22 |
| Scrollbar width | 14 |
| Splitter drag region / minimum pane extent | 5 / 50 |
| Standard widget icon | 18 |

Font binding sets the standard row height to
`max(sc(20), font_height + sc(2))`. Use the effective row metric for drawing,
scrolling, hit testing, and popup sizing. Rich rows can choose a larger height
when thumbnails or multiple text lines require it. Toolbar height can adapt to
its display mode and loaded icons; 28 is the default metric.

## Surfaces, borders, and color

Use theme roles rather than copying palette literals into a widget. Dark and
light themes share geometry and state meanings. The full palette is documented
in the [theme reference](doc.md#theming) and implemented by `default_theme()` and
`light_theme()` in [mkgui.c](../mkgui.c).

| Visual role | Theme fields and treatment |
|---|---|
| Application surface | `bg` |
| Action surface | `widget_bg`, `widget_border`; raised patch |
| Editable or data surface | `input_bg`, `widget_border`; recessed patch |
| Action hover / press | `widget_hover` / `widget_press` |
| Keyboard focus and navigation emphasis | `highlight` |
| Selected content | `selection` with `sel_text` |
| Value or active indicator | `accent` |
| Primary / disabled text | `text` / `text_disabled` |
| Tabs | `tab_active`, `tab_inactive`, `tab_hover` |
| Menus and popups | `menu_bg` |
| Data headers / alternating rows | `header_bg` / `listview_alt` |
| Scrollbars | `scrollbar_bg`, `scrollbar_thumb`, `scrollbar_thumb_hover` |

Ordinary framed controls have a thin border and small rounded corners. The
built-in themes set `corner_radius` to 3. The current patch renderer consumes
this radius in device pixels and draws a one-device-pixel border. Its inner top
edge is shaded slightly lighter for raised controls and darker for recessed
controls. Reuse `draw_patch()` for those surfaces to keep the treatment shared.
Round indicators and toggle tracks use geometry appropriate to their shape.

Group surfaces are subtly separated from the surrounding window. The renderer
lifts a dark background by five RGB levels and softens its border; on a light
background it lowers the fill by ten levels. Keep this distinction restrained.

Toolbars have flat idle buttons, with a framed surface appearing on hover or
press. Tables and trees use contiguous rows rather than individually framed
cards. Popups use a compact bordered surface and the shared row metric.
Splitters retain a visible line and three-dot grip, with the full divider region
available for dragging.

## Interaction states

Define each applicable state when adding a widget, including combinations:

- **Idle:** the control's boundary or indicator makes its role apparent.
- **Hover:** local feedback identifies the target without changing its size.
- **Pressed:** action controls use the pressed fill; checked buttons retain their
  recessed treatment.
- **Focused:** keyboard focus remains visible, typically through a highlight
  border. Focus and selection are independent.
- **Selected or active:** use the established selection or accent role for the
  widget family. Preserve the marker when the pointer leaves.
- **Disabled:** suppress interaction feedback, use `text_disabled`, and blend
  non-text colors toward the background through `disabled_blend()`. Its default
  blend amount is `MKGUI_DISABLED_BLEND = 0.45f`.

Changing state must preserve layout and content alignment. Keep painting and
hit testing on the same geometry, including arrows, close buttons, splitter
grips, and popup rows. Keyboard operations should expose the same state changes
as their pointer equivalents. Follow the nearest existing widget's activation,
navigation, and dismissal behavior.

## Text and icons

Use the widget's active font for measurement and rendering. Center single-line
text vertically using measured font height; align input and data text to the
leading content inset. Center a button's icon and label as one combined unit.
Reserve arrow, close-button, and scrollbar areas before clipping text.

Use the shared UTF-8 shaping, measurement, and clipping paths. Enter the widget's
font scope when accessing font metrics. Choose wrapping, truncation, or scrolling
according to the widget's job, and keep text inside its content region.

Use the shared Fluent SVG catalogue and icon lookup/rasterization path.
Monochrome icons follow the theme text color; color icons retain their colors.
Use the scaled icon dimensions when measuring and centering, and preserve the
same content alignment for labels with and without icons.

## Scaling and rendering

Introduce new geometry in logical pixels, convert it with `sc(win, value)` once,
and reuse scaled window metrics where available. Font metrics and assigned
rectangles are already in device pixels. Share geometric formulas between
measurement, drawing, and input handling so fractional rounding cannot move a
hit target away from its drawing.

Some existing details use device-pixel offsets: patch borders and corner radii,
Form row clearance, and parts of toolbar placement. Those are current
implementation details, not a second spacing system for new widgets.

Use the toolkit drawing and text primitives so software and GPU rendering
preserve the same geometry, painter order, and clipping. Mark changed regions
dirty when state changes. A partial repaint must produce the same visible
result as a full repaint.

## Adding a widget

Before implementation, record the widget's natural dimensions, expansion
behavior, content insets, theme roles, interaction states, keyboard behavior,
and clipping or overflow policy in its widget reference. For a container,
also define padding ownership and minimum-size measurement. Choose an existing
widget as the visual reference and explain any new metric by the content or
interaction it accommodates.

Use the [integration checklist](adding_widgets.md) to connect the implementation,
editor, feature configuration, and public API. Review the result beside its
reference widget in both themes, at 100%, fractional, and larger scales, with
the default font and a larger font. Include short, long, and empty labels,
icon-only and text-only content where supported, constrained dimensions, and
all applicable interaction states.

Check direct placement and layout wrappers, normal and edge-to-edge regions,
minimum-size behavior, and editor/runtime agreement. Exercise partial redraws
and both renderers. Keep the API guide and this document in step with deliberate
changes to shared design rules; screenshots provide the visual overview.
