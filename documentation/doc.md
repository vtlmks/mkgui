# mkgui

Minimal GUI toolkit for Linux (X11) and Windows (Win32) with software rendering. Shared library with optional static and unity builds. Uses FreeType2, Fontconfig, HarfBuzz, ICU, and Xlib (Linux) or DirectWrite and Win32 (Windows), plus the shared mkguiicons catalogue. PlutoSVG/PlutoVG are embedded in the source tree, not external dependencies.

## Using the library

Applications include `mkgui.h` and select ABI 2 with `pkg-config --cflags --libs mkgui2` after installation, or `-Lout/linux -lmkgui` within this checkout. The [README example](../README.md#use-in-an-application) is a complete program. [Getting started](getting_started.md) covers build prerequisites, Linux installation, Windows DLLs, and optional static/source builds. [Icons](icons.md) describes the separate shared SVG catalogue.

The declarations in [mkgui.h](../mkgui.h), [mkgui_glview.h](../mkgui_glview.h), and [mkguiicons.h](../mkguiicons.h) define the public interfaces. `struct mkgui_ctx` and `struct mkgui_window` are opaque to shared/static consumers. The examples below use `ctx` for the application context and `win` for a window. Widget-array entries and event-handler cases are fragments to insert into an application, rather than standalone programs.

## Architecture

Your application includes `mkgui.h` and links the shared library. A unity build can include `mkgui.c` instead. You define widgets as a flat array of `struct mkgui_widget`, create an application context, a window on that context, provide an event callback, and call `mkgui_ctx_run`.

Widget hierarchy is expressed via `parent_id`. Every widget has a unique nonzero integer `id`; zero means no parent or no widget. The first widget must be `MKGUI_WINDOW` with `parent_id = 0`.

Create additional windows on the same context with `mkgui_window_create()`. Pass a parent window for a transient child, or NULL for an independent window. See [Multi-window](#multi-window) below.

### Parameter ownership

The toolkit copies widget definitions and ordinary setter strings. Text getters expose library-owned storage; some use shared scratch buffers that another getter call can overwrite. Copy returned text before subsequent API calls when it must remain stable. Do not retain window-owned pointers after window destruction.

List/grid column definitions, dropdown/combobox items, and image pixels are also copied. Registered callbacks and their `userdata` are retained; callback code and referenced application state must remain valid while registered. Callback output buffers are writable.

Explicit output parameters are writable. Examples include dialog results, window dimensions/position, selected-text buffers, icon-browser names, and selection arrays returned through output pointers. Selection-array getters expose internal arrays; the caller does not free them.

## Widget definition

```c
struct mkgui_widget {
	uint32_t type;        // MKGUI_BUTTON, MKGUI_INPUT, etc.
	uint32_t id;          // unique identifier
	uint32_t parent_id;   // parent widget id
	int32_t  w, h;        // size hint (0 = automatic under parent layout)
	uint32_t flags;       // universal layout flags (MKGUI_FIXED, MKGUI_HIDDEN, etc.)
	uint32_t style;       // per-widget-type flags (MKGUI_LABEL_TRUNCATE, MKGUI_CHECKBOX_CHECKED, etc.)
	uint32_t weight;      // layout weight (0=default flex, >0=explicit proportional)
	int32_t  margin_l, margin_r, margin_t, margin_b; // layout margins
	int32_t  label_tw;    // cached label text width; leave 0 (mkgui re-measures on first render)
	char     label[MKGUI_MAX_TEXT];  // display text
	char     icon[MKGUI_ICON_NAME_LEN];    // catalogue icon name (e.g. "folder-open")
};
```

The `MKGUI_W` macro provides a shorthand for widget initializers using the original logical field order:

```c
MKGUI_W(type, id, label, icon, parent_id, w, h, flags, style, weight)
```

The `flags` field holds universal layout and state flags: `MKGUI_FIXED`, `MKGUI_HIDDEN`, `MKGUI_DISABLED`, `MKGUI_SCROLL`, `MKGUI_NO_PAD`, `MKGUI_VERTICAL`, `MKGUI_REGION_*`, `MKGUI_ALIGN_*`. The `style` field holds per-widget-type appearance flags, named with the widget type prefix: `MKGUI_CHECKBOX_CHECKED`, `MKGUI_INPUT_PASSWORD`, `MKGUI_INPUT_READONLY`, `MKGUI_MENUITEM_SEPARATOR`, `MKGUI_MENUITEM_CHECK`, `MKGUI_MENUITEM_RADIO`, `MKGUI_PANEL_BORDER`, `MKGUI_PANEL_SUNKEN`, `MKGUI_SLIDER_MIXER`, `MKGUI_METER_TEXT`, `MKGUI_IMAGE_STRETCH`, `MKGUI_TAB_CLOSABLE`, `MKGUI_LISTVIEW_MULTI_SELECT`, `MKGUI_LABEL_TRUNCATE`, `MKGUI_TOOLBAR_ICONS_ONLY`, `MKGUI_TOOLBAR_TEXT_ONLY`, `MKGUI_LABEL_LINK`, `MKGUI_GROUP_COLLAPSIBLE`, `MKGUI_GROUP_COLLAPSED`, `MKGUI_LABEL_WRAP`, `MKGUI_INPUT_NUMERIC`.

There are no `x, y` fields. All positioning is handled by the container-based layout system. The `w` and `h` fields are size hints. Zero selects automatic sizing under the parent container: natural size and flex distribution depend on the widget, weight, flags, and layout axis. See [layout rules](layout.md).

## Widget types

| Type | Description |
|------|-------------|
| `MKGUI_WINDOW` | Root window. Must be first widget. |
| `MKGUI_BUTTON` | Push button. Emits `MKGUI_EVENT_CLICK`. Set `MKGUI_BUTTON_CHECKED` for a checked button with a highlighted border. |
| `MKGUI_LABEL` | Static text. |
| `MKGUI_INPUT` | Single-line text input. Emits `MKGUI_EVENT_INPUT_CHANGED`, `MKGUI_EVENT_INPUT_SUBMIT` on Enter. |
| `MKGUI_TEXTAREA` | Multi-line text editor. Emits `MKGUI_EVENT_TEXTAREA_CHANGED`, `MKGUI_EVENT_TEXTAREA_CURSOR` on cursor movement. |
| `MKGUI_LOGVIEW` | ANSI-colour log with bounded or growing storage, history prepends, clickable URLs, wrapping, and text selection. Requires bounded or growing setup before appending. |
| `MKGUI_CHECKBOX` | Toggle checkbox. Emits `MKGUI_EVENT_CHECKBOX_CHANGED`. |
| `MKGUI_RADIO` | Radio button (mutually exclusive within parent). Emits `MKGUI_EVENT_RADIO_CHANGED`. |
| `MKGUI_DROPDOWN` | Drop-down selector. Emits `MKGUI_EVENT_DROPDOWN_CHANGED`. |
| `MKGUI_SLIDER` | Horizontal slider. `MKGUI_VERTICAL` for vertical, `MKGUI_SLIDER_MIXER` for tapered volume style with meter. Emits `MKGUI_EVENT_SLIDER_START`, `MKGUI_EVENT_SLIDER_CHANGED`, `MKGUI_EVENT_SLIDER_END`. |
| `MKGUI_SPINBOX` | Numeric input with +/- buttons. Emits `MKGUI_EVENT_SPINBOX_CHANGED`. Click the text area to type directly, Enter to confirm (clears focus), Escape to cancel editing. |
| `MKGUI_PROGRESS` | Progress bar with animated shimmer effect. Per-widget color override via `mkgui_progress_set_color`. No events. |
| `MKGUI_METER` | Level meter with colored zones. `MKGUI_VERTICAL` for vertical, `MKGUI_METER_TEXT` for percentage text. No events. |
| `MKGUI_SPINNER` | Animated spinning arc indicator. No events, no setup needed. |
| `MKGUI_LISTVIEW` | Scrollable multi-column list with virtual rows and per-column cell types. Emits `MKGUI_EVENT_LISTVIEW_SELECT`, `_DBLCLICK`, `_SORT`, `_COL_REORDER`, `_REORDER`. |
| `MKGUI_GRIDVIEW` | Multi-column grid with per-cell checkboxes and resizable columns. Virtual data via callback. Emits `MKGUI_EVENT_GRID_CLICK`, `MKGUI_EVENT_GRID_CHECK`, `_GRIDVIEW_SELECT`, `_GRIDVIEW_REORDER`. |
| `MKGUI_RICHLIST` | Rich list with thumbnail, title, subtitle, and right-aligned text per row. Virtual data via callback. Emits `MKGUI_EVENT_RICHLIST_SELECT`, `_RICHLIST_DBLCLICK`. |
| `MKGUI_ITEMVIEW` | Multi-mode item view (icon, thumbnail, compact, detail). Emits `MKGUI_EVENT_ITEMVIEW_SELECT`, `_DBLCLICK`. |
| `MKGUI_TREEVIEW` | Hierarchical tree. Emits `MKGUI_EVENT_TREEVIEW_SELECT`, `_DBLCLICK`, `_EXPAND`, `_COLLAPSE`, `_MOVE`. |
| `MKGUI_TREELIST` | Columned tree (tree-table): listview columns whose rows nest into an expandable hierarchy, twisty and indent in column 0. Retained, handle-based, per-parent sort. Emits `MKGUI_EVENT_TREELIST_SELECT`, `_DBLCLICK`, `_EXPAND`, `_COLLAPSE`, `_SORT`, `_COL_REORDER`. |
| `MKGUI_TABS` | Tab container. Children must be `MKGUI_TAB`. Emits `MKGUI_EVENT_TAB_CHANGED`. |
| `MKGUI_TAB` | Individual tab page (parent must be `MKGUI_TABS`). |
| `MKGUI_MENU` | Menu bar. Children are top-level `MKGUI_MENUITEM`. |
| `MKGUI_MENUITEM` | Menu entry. Parent is `MKGUI_MENU` or another `MKGUI_MENUITEM` (submenu). Leaf items emit `MKGUI_EVENT_MENU`. |
| `MKGUI_TOOLBAR` | Toolbar bar. Children are `MKGUI_BUTTON`. Supports display modes: icons+text (default), icons only, text only. Height adapts to content. |
| `MKGUI_STATUSBAR` | Status bar with sections. |
| `MKGUI_SPLIT_TB` | Top and bottom panes. Children use `MKGUI_REGION_TOP` or `MKGUI_REGION_BOTTOM`. Dragging keeps each pane at least the scaled `MKGUI_SPLIT_MIN_PX` (50px). Programmatic ratios are clamped only to 0 through 1. |
| `MKGUI_SPLIT_LR` | Left and right panes. Children use `MKGUI_REGION_LEFT` or `MKGUI_REGION_RIGHT`. The same limits apply to dragging and programmatic ratios as for `MKGUI_SPLIT_TB`. |
| `MKGUI_GROUP` | Group box container. Draws a thin border with a label in the top edge. Children are inset inside the frame. |
| `MKGUI_PANEL` | Plain container that behaves as a COLUMN. No border by default. Use `MKGUI_PANEL_BORDER` for a border, `MKGUI_PANEL_SUNKEN` for a recessed look. Children are stacked vertically like COLUMN. |
| `MKGUI_SCROLLBAR` | Standalone scrollbar. Horizontal by default, `MKGUI_VERTICAL` for vertical. Emits `MKGUI_EVENT_SCROLL`. |
| `MKGUI_IMAGE` | Displays ARGB pixel data. Centered by default, `MKGUI_IMAGE_STRETCH` to fill. `MKGUI_IMAGE_BORDER` for a border. |
| `MKGUI_GLVIEW` | OpenGL viewport. Creates a native child window for GL rendering. The user creates their own GL context. Automatically triggers 60fps redraws when visible. |
| `MKGUI_CANVAS` | Custom drawing area. The callback receives the framebuffer and widget rectangle; clip direct writes to that area. Supports `MKGUI_CANVAS_BORDER`. |
| `MKGUI_TOGGLE` | On/off toggle switch. Emits `MKGUI_EVENT_TOGGLE_CHANGED`. |
| `MKGUI_COMBOBOX` | Editable dropdown with filtering. Emits `MKGUI_EVENT_COMBOBOX_CHANGED`, `MKGUI_EVENT_COMBOBOX_SUBMIT`. |
| `MKGUI_DATEPICKER` | Date picker with calendar popup. Emits `MKGUI_EVENT_DATEPICKER_CHANGED`. |
| `MKGUI_IPINPUT` | IP address input (four octets). Emits `MKGUI_EVENT_IPINPUT_CHANGED`. |
| `MKGUI_PATHBAR` | Breadcrumb path bar. Emits `MKGUI_EVENT_PATHBAR_NAV`, `MKGUI_EVENT_PATHBAR_SUBMIT`. |
| `MKGUI_DIVIDER` | Horizontal or vertical etched separator line. No events. |
| `MKGUI_SPACER` | Invisible spacer for layout padding. No events. |
| `MKGUI_COLUMN` | Vertical box layout. Stacks children top-to-bottom. Uses weight-based distribution. |
| `MKGUI_ROW` | Horizontal box layout. Stacks children left-to-right. Uses weight-based distribution. |
| `MKGUI_FORM` | Two-column form layout. Children are paired: odd=label, even=control. Label column auto-sizes to widest label. |

## Container-based layout

All layout is container-based. There are no `x, y` position fields on widgets. Every widget's position is determined by its parent container (COLUMN, ROW, FORM, PANEL, GROUP, TABS, or the WINDOW itself).

### How it works

- **WINDOW** reserves space for menu, toolbar, statusbar, and an automatic-height pathbar (see [Window chrome auto-layout](#window-chrome-auto-layout)). Ordinary children receive the remaining content rectangle. Use a single body container to arrange them; direct body siblings overlap.
- **PANEL** behaves as a COLUMN container. Children are stacked vertically.
- **COLUMN** stacks children top-to-bottom.
- **ROW** stacks children left-to-right.
- **FORM** pairs children into label+control rows.
- **GROUP** insets its content inside a bordered frame. Give it a child layout container to arrange multiple controls.
- **TABS/TAB** -- each TAB acts as a container for its children.
- **SPLIT_TB/SPLIT_LR** -- children use `MKGUI_REGION_*` flags to select their pane.

### Natural sizing

Zero width/height selects automatic sizing under the parent layout. A Column holds single-line controls at natural height when weight is zero; positive weight opts them into vertical flex. A Row distributes flexible widths and fills its cross-axis height unless explicit height, fixed sizing, or alignment selects a smaller height. See [layout rules](layout.md).

### Margins

Margins are applied by the generic fill path, including direct content children of WINDOW, GROUP, TABS, and TAB. Column/Row/Form child placement does not apply them. Put spacing in the relevant container or use spacers when arranging box/form children. See [layout rules](layout.md#12-generic-container-fallback).

### Common patterns

```c
// Menu, toolbar, and statusbar are auto-positioned by the layout engine.
// Just parent them to the window:
MKGUI_W(MKGUI_MENU,      ID_MENU, "",  "", ID_WINDOW, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_TOOLBAR,   ID_TB,   "",  "", ID_WINDOW, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_STATUSBAR, ID_SB,   "",  "", ID_WINDOW, 0, 0, 0, 0, 0),

// Other children of the window fill the remaining content area:
MKGUI_W(MKGUI_TABS, ID_TABS, "", "", ID_WINDOW, 0, 0, 0, 0, 0),

// A simple form inside a tab:
MKGUI_W(MKGUI_FORM,  ID_FORM, "", "", ID_TAB1, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_LABEL, ID_L1,   "Name:",  "", ID_FORM, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_INPUT, ID_I1,   "",       "", ID_FORM, 0, 0, 0, 0, 0),
```

## Flags

### Universal flags (`flags` field)

| Flag | Value | Description |
|------|-------|-------------|
| `MKGUI_REGION_TOP` | `1 << 4` | Top pane of `MKGUI_SPLIT_TB` |
| `MKGUI_REGION_BOTTOM` | `1 << 5` | Bottom pane of `MKGUI_SPLIT_TB` |
| `MKGUI_REGION_LEFT` | `1 << 6` | Left pane of `MKGUI_SPLIT_LR` |
| `MKGUI_REGION_RIGHT` | `1 << 7` | Right pane of `MKGUI_SPLIT_LR` |
| `MKGUI_HIDDEN` | `1 << 8` | Widget not visible |
| `MKGUI_DISABLED` | `1 << 9` | Widget not interactive |
| `MKGUI_SCROLL` | `1 << 10` | Enable scrollbar on COLUMN/ROW when content exceeds bounds. Without this flag, containers enforce their content's minimum size. |
| `MKGUI_NO_PAD` | `1 << 11` | Suppress automatic container padding |
| `MKGUI_ALIGN_START` | `1 << 12` | Align to start (left in COLUMN, top in ROW) |
| `MKGUI_ALIGN_CENTER` | `2 << 12` | Center in cross-axis |
| `MKGUI_ALIGN_END` | `3 << 12` | Align to end (right in COLUMN, bottom in ROW) |
| `MKGUI_FIXED` | `1 << 14` | Remove from box flex distribution. The main-axis size uses its explicit hint, or a measured/natural fallback. Weight is ignored; cross-axis sizing still follows the parent layout rules. |
| `MKGUI_VERTICAL` | `1 << 15` | Vertical orientation for scrollbar, slider, meter, divider |

Cross-axis alignment flags are used on children of ROW/COLUMN to control alignment perpendicular to the layout direction. Default is stretch (fill container).

Change toolbar display mode at runtime with `mkgui_toolbar_set_mode()`. The toolbar height adapts automatically.

### Style flags (`style` field)

Each widget type has its own flag namespace inside the `style` field, starting at bit 0. Different widget types reuse the same bit positions -- for example `MKGUI_CHECKBOX_CHECKED`, `MKGUI_BUTTON_CHECKED`, and `MKGUI_INPUT_PASSWORD` all live at bit 0, but that is harmless because the `style` field is interpreted relative to the widget's `type`. Use the named constants. Their meanings and values belong to the selected release's public interface; other tags may change them.

**Button:**

| Flag | Description |
|------|-------------|
| `MKGUI_BUTTON_CHECKED` | Checked button state |
| `MKGUI_BUTTON_SEPARATOR` | Toolbar button separator (draws a vertical divider, no click) |

**Checkbox / Radio / Toggle:**

| Flag | Description |
|------|-------------|
| `MKGUI_CHECKBOX_CHECKED` | Initial checked state |
| `MKGUI_RADIO_CHECKED` | Initial selected state |
| `MKGUI_TOGGLE_CHECKED` | Initial on state |

**Input:**

| Flag | Description |
|------|-------------|
| `MKGUI_INPUT_PASSWORD` | Render dots instead of text, disables copy |
| `MKGUI_INPUT_READONLY` | Not editable, disables paste |
| `MKGUI_INPUT_NUMERIC` | Filter keyboard input to digits, decimal point, sign, and scientific notation |

**Textarea / DatePicker:**

| Flag | Description |
|------|-------------|
| `MKGUI_TEXTAREA_READONLY` | Not editable |
| `MKGUI_DATEPICKER_READONLY` | Not editable |

**Logview:**

| Flag | Description |
|------|-------------|
| `MKGUI_LOGVIEW_NOWRAP` | Disable word wrap; long lines clip at the right edge |

**Label:**

| Flag | Description |
|------|-------------|
| `MKGUI_LABEL_TRUNCATE` | Clip overflow with "..." |
| `MKGUI_LABEL_LINK` | Clickable hyperlink style, emits `MKGUI_EVENT_CLICK` |
| `MKGUI_LABEL_WRAP` | Word-wrap multi-line text |

**Menu item / context menu item:**

| Flag | Description |
|------|-------------|
| `MKGUI_MENUITEM_SEPARATOR` | Render as separator line |
| `MKGUI_MENUITEM_CHECK` | Checkbox indicator |
| `MKGUI_MENUITEM_RADIO` | Radio indicator (auto-unchecks siblings) |
| `MKGUI_MENUITEM_CHECKED` | Initial check/radio state |

**Panel / Column / Row / Form / Canvas / Image / GLView:**

| Flag | Widget(s) | Description |
|------|-----------|-------------|
| `MKGUI_PANEL_BORDER` | Panel | Draw border |
| `MKGUI_PANEL_SUNKEN` | Panel | Recessed background |
| `MKGUI_COLUMN_BORDER` | Column | Draw border |
| `MKGUI_ROW_BORDER` | Row | Draw border |
| `MKGUI_FORM_BORDER` | Form | Draw border |
| `MKGUI_CANVAS_BORDER` | Canvas | Draw border |
| `MKGUI_CANVAS_SUNKEN` | Canvas | Recessed background |
| `MKGUI_IMAGE_BORDER` | Image | Draw border |
| `MKGUI_IMAGE_STRETCH` | Image | Stretch image to fill widget |
| `MKGUI_GLVIEW_BORDER` | GL View | Draw border |

**Slider / Meter / Progress:**

| Flag | Description |
|------|-------------|
| `MKGUI_SLIDER_MIXER` | Tapered volume style with optional meter overlay |
| `MKGUI_METER_TEXT` | Display centered percentage |
| `MKGUI_PROGRESS_SHIMMER` | Enable an animated shimmer sweep; off when style is zero |

**Toolbar (display mode):**

| Flag | Description |
|------|-------------|
| `MKGUI_TOOLBAR_ICONS_TEXT` | Icons and text (default, value 0) |
| `MKGUI_TOOLBAR_ICONS_ONLY` | Icons only |
| `MKGUI_TOOLBAR_TEXT_ONLY` | Text only |

The toolbar mode is selected by masking `MKGUI_TOOLBAR_MODE_MASK`. Change at runtime with `mkgui_toolbar_set_mode()`; the toolbar height adapts automatically.

**Tab:**

| Flag | Description |
|------|-------------|
| `MKGUI_TAB_CLOSABLE` | Show dismiss button (emits `MKGUI_EVENT_TAB_CLOSE`) |

**Listview / Treeview / TreeList / Gridview / Itemview:**

| Flag | Description |
|------|-------------|
| `MKGUI_LISTVIEW_MULTI_SELECT` | Enable multi-selection |
| `MKGUI_LISTVIEW_EDITABLE` | Enable F2 / slow-double-click cell editing |
| `MKGUI_TREEVIEW_MULTI_SELECT` | Enable multi-selection |
| `MKGUI_TREEVIEW_EDITABLE` | Enable F2 / slow-double-click cell editing |
| `MKGUI_TREELIST_MULTI_SELECT` | Enable multi-selection |
| `MKGUI_GRIDVIEW_MULTI_SELECT` | Enable multi-selection |
| `MKGUI_ITEMVIEW_EDITABLE` | Enable F2 / slow-double-click cell editing |

**Group:**

| Flag | Description |
|------|-------------|
| `MKGUI_GROUP_COLLAPSIBLE` | Header click toggles collapse state; adds arrow indicator |
| `MKGUI_GROUP_COLLAPSED` | Start collapsed (requires `MKGUI_GROUP_COLLAPSIBLE`) |

## Events

```c
struct mkgui_event {
	uint32_t type;    // MKGUI_EVENT_*
	uint32_t id;      // widget that triggered the event
	int32_t  value;   // event-specific value
	int32_t  col;     // column (listview events)
	uint32_t keysym;  // key code (key events)
	uint32_t keymod;  // modifier mask (key events)
};
```

| Event | Trigger | value | col |
|-------|---------|-------|-----|
| `MKGUI_EVENT_CLOSE` | Window dismiss | -- | -- |
| `MKGUI_EVENT_RESIZE` | Window resized | -- | -- |
| `MKGUI_EVENT_CLICK` | Button pressed | -- | -- |
| `MKGUI_EVENT_MENU` | Menu item selected | -- | -- |
| `MKGUI_EVENT_TAB_CHANGED` | Tab switched | tab id | -- |
| `MKGUI_EVENT_CHECKBOX_CHANGED` | Checkbox toggled | 0 or 1 | -- |
| `MKGUI_EVENT_RADIO_CHANGED` | Radio selected | -- | -- |
| `MKGUI_EVENT_DROPDOWN_CHANGED` | Dropdown changed | selected index | -- |
| `MKGUI_EVENT_SLIDER_CHANGED` | Slider moved | new value | -- |
| `MKGUI_EVENT_SPINBOX_CHANGED` | Spinbox changed | new value | -- |
| `MKGUI_EVENT_INPUT_CHANGED` | Input text changed | -- | -- |
| `MKGUI_EVENT_TEXTAREA_CHANGED` | Textarea changed | -- | -- |
| `MKGUI_EVENT_LISTVIEW_SELECT` | Row clicked | row index | column index |
| `MKGUI_EVENT_LISTVIEW_DBLCLICK` | Row double-clicked | row index | column index |
| `MKGUI_EVENT_LISTVIEW_SORT` | Column header clicked | sort direction | column index |
| `MKGUI_EVENT_LISTVIEW_COL_REORDER` | Column dragged to new position | -- | -- |
| `MKGUI_EVENT_LISTVIEW_REORDER` | Row dragged to new position | source row | target row |
| `MKGUI_EVENT_TREEVIEW_SELECT` | Tree node selected | node id | -- |
| `MKGUI_EVENT_TREEVIEW_EXPAND` | Tree node expanded | node id | -- |
| `MKGUI_EVENT_TREEVIEW_COLLAPSE` | Tree node collapsed | node id | -- |
| `MKGUI_EVENT_SPLIT_MOVED` | Splitter dragged | -- | -- |
| `MKGUI_EVENT_KEY` | Key pressed; read `keysym` and `keymod` fields | -- | -- |
| `MKGUI_EVENT_ITEMVIEW_SELECT` | Item selected | item index | -- |
| `MKGUI_EVENT_ITEMVIEW_DBLCLICK` | Item double-clicked | item index | -- |
| `MKGUI_EVENT_SCROLL` | Scrollbar value changed, or wheel over canvas | scrollbar position, or wheel delta in pixels for canvas | 0 = vertical wheel, 1 = horizontal wheel (canvas only) |
| `MKGUI_EVENT_CONTEXT` | Right-click on widget | row/node/item (-1 if empty) for views, mouse x otherwise | column for views, mouse y otherwise |
| `MKGUI_EVENT_CONTEXT_HEADER` | Right-click on column header | mouse x | column index |
| `MKGUI_EVENT_CONTEXT_MENU` | Context menu item selected (`id` is the item ID) | checked state (0/1) | -- |
| `MKGUI_EVENT_GRIDVIEW_SELECT` | Grid row selection changed via keyboard navigation (up/down/page/home/end); mouse cell clicks and left/right column moves emit `GRID_CLICK` | row | column |
| `MKGUI_EVENT_GRIDVIEW_REORDER` | Row drag-and-drop reorder | source row | target row |
| `MKGUI_EVENT_RICHLIST_SELECT` | Rich list row selected | row | -- |
| `MKGUI_EVENT_RICHLIST_DBLCLICK` | Rich list row double-clicked | row | -- |
| `MKGUI_EVENT_INPUT_SUBMIT` | Enter pressed in input | -- | -- |
| `MKGUI_EVENT_FOCUS` | Widget gained focus | -- | -- |
| `MKGUI_EVENT_UNFOCUS` | Widget lost focus | -- | -- |
| `MKGUI_EVENT_HOVER_ENTER` | Mouse entered widget | -- | -- |
| `MKGUI_EVENT_HOVER_LEAVE` | Mouse left widget | -- | -- |
| `MKGUI_EVENT_SLIDER_START` | Slider drag started | initial value | -- |
| `MKGUI_EVENT_SLIDER_END` | Slider drag ended | final value | -- |
| `MKGUI_EVENT_TREEVIEW_DBLCLICK` | Tree node double-clicked | node id | -- |
| `MKGUI_EVENT_TEXTAREA_CURSOR` | Textarea cursor moved | cursor position | -- |
| `MKGUI_EVENT_LOGVIEW_LINE_CLICKED` | Line in a logview clicked | 0-based index into the retained line buffer (matches `mkgui_logview_get_line_count`) | -- |
| `MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST` | Growing logview is near the top and needs older history | -- | -- |
| `MKGUI_EVENT_LOGVIEW_LINK_CLICKED` | URL activated on release; retrieve with `mkgui_logview_get_clicked_link()` | -- | -- |
| `MKGUI_EVENT_DRAG_START` | DnD drag started | source id/row | -- |
| `MKGUI_EVENT_DRAG_END` | DnD drag cancelled | -- | -- |
| `MKGUI_EVENT_TREEVIEW_MOVE` | Tree node moved via DnD | source node id | target node id |
| `MKGUI_EVENT_TREELIST_SELECT` | TreeList row selected | node handle | column index |
| `MKGUI_EVENT_TREELIST_DBLCLICK` | TreeList row double-clicked or Enter | node handle | column index |
| `MKGUI_EVENT_TREELIST_EXPAND` | TreeList node expanded | node handle | -- |
| `MKGUI_EVENT_TREELIST_COLLAPSE` | TreeList node collapsed | node handle | -- |
| `MKGUI_EVENT_TREELIST_SORT` | TreeList column header clicked | sort direction | column index |
| `MKGUI_EVENT_TREELIST_COL_REORDER` | TreeList column dragged to new position | -- | -- |
| `MKGUI_EVENT_TAB_CLOSE` | Tab dismiss button clicked | tab id | -- |
| `MKGUI_EVENT_TIMER` | Timer fired with NULL callback; `id` is the timer ID | -- | -- |
| `MKGUI_EVENT_ACCEL` | Keyboard accelerator matched (non-menu target) | -- | -- |
| `MKGUI_EVENT_FILE_DROP` | Files dropped on window from OS | file count | -- |
| `MKGUI_EVENT_CANVAS_PRESS` | Mouse button down on canvas | mouse x | mouse y |
| `MKGUI_EVENT_CANVAS_RELEASE` | Mouse button up on canvas | mouse x | mouse y |
| `MKGUI_EVENT_CANVAS_MOTION` | Mouse moved over canvas | mouse x | mouse y |
| `MKGUI_EVENT_PATHBAR_NAV` | Pathbar segment clicked | segment index | -- |
| `MKGUI_EVENT_PATHBAR_SUBMIT` | Pathbar edit-mode Enter pressed | -- | -- |
| `MKGUI_EVENT_IPINPUT_CHANGED` | IPv4 address octet changed | -- | -- |
| `MKGUI_EVENT_TOGGLE_CHANGED` | Toggle switched | 0 or 1 | -- |
| `MKGUI_EVENT_COMBOBOX_CHANGED` | Combobox selection or text changed | selected index (-1 if custom text) | -- |
| `MKGUI_EVENT_COMBOBOX_SUBMIT` | Enter pressed in combobox | -- | -- |
| `MKGUI_EVENT_DATEPICKER_CHANGED` | Date picker value changed | -- | -- |
| `MKGUI_EVENT_CELL_EDIT_COMMIT` | Cell edit confirmed (Enter or focus out) | row | column |

## API reference

### Lifecycle

```c
// Context lifecycle (one ctx per process)
MKGUI_API struct mkgui_ctx *mkgui_ctx_create(void);
MKGUI_API void mkgui_ctx_destroy(struct mkgui_ctx *ctx);
MKGUI_API void mkgui_ctx_set_app_class(struct mkgui_ctx *ctx, const char *app_class);

// Window lifecycle
MKGUI_API struct mkgui_window *mkgui_window_create(struct mkgui_ctx *ctx, struct mkgui_window *parent, const struct mkgui_widget *widgets, uint32_t count, const char *title, int32_t w, int32_t h);
MKGUI_API void mkgui_window_destroy(struct mkgui_window *win);
MKGUI_API struct mkgui_ctx *mkgui_window_get_ctx(struct mkgui_window *win);
MKGUI_API void mkgui_window_set_callback(struct mkgui_window *win, mkgui_event_cb cb, void *userdata);

// Main loop (ctx-scoped: covers every window on the ctx)
MKGUI_API void mkgui_ctx_run(struct mkgui_ctx *ctx, mkgui_event_cb cb, void *userdata);
MKGUI_API void mkgui_ctx_quit(struct mkgui_ctx *ctx);
MKGUI_API void mkgui_ctx_set_quit(struct mkgui_ctx *ctx, uint32_t value);
MKGUI_API uint32_t mkgui_ctx_should_quit(struct mkgui_ctx *ctx);
MKGUI_API void     mkgui_ctx_wait(struct mkgui_ctx *ctx);
MKGUI_API void     mkgui_ctx_wait_until(struct mkgui_ctx *ctx, uint64_t deadline_ns);
MKGUI_API void mkgui_ctx_pump_others(struct mkgui_ctx *ctx);
MKGUI_API void mkgui_ctx_reap_closed(struct mkgui_ctx *ctx);
MKGUI_API uint32_t mkgui_window_poll(struct mkgui_window *win, struct mkgui_event *ev);
MKGUI_API uint64_t mkgui_now_ns(void);

// Per-window close flag (default: X close button auto-sets this; app can clear)
MKGUI_API void mkgui_window_set_close(struct mkgui_window *win, uint32_t value);
MKGUI_API uint32_t mkgui_window_should_close(struct mkgui_window *win);

// Deferred self-destroy (safe to call from a window's own callback)
MKGUI_API void mkgui_window_close(struct mkgui_window *win);

MKGUI_API uint32_t mkgui_clipboard_set(struct mkgui_window *win, const char *text, uint32_t len);
MKGUI_API const char *mkgui_clipboard_get(struct mkgui_window *win, uint32_t *out_len);

// Window operations
MKGUI_API void mkgui_window_show(struct mkgui_window *win);
MKGUI_API void mkgui_window_hide(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_window_is_visible(struct mkgui_window *win);
MKGUI_API void mkgui_window_move(struct mkgui_window *win, int32_t x, int32_t y);
MKGUI_API void mkgui_window_get_position(struct mkgui_window *win, int32_t *x, int32_t *y);
MKGUI_API void mkgui_window_begin_drag(struct mkgui_window *win);
MKGUI_API void mkgui_window_set_shape(struct mkgui_window *win, const int32_t *xy_pairs, uint32_t point_count);
MKGUI_API void mkgui_window_set_shape_mask(struct mkgui_window *win, const uint32_t *argb, int32_t w, int32_t h, uint32_t alpha_threshold);
MKGUI_API void mkgui_window_clear_shape(struct mkgui_window *win);
MKGUI_API void mkgui_window_resize(struct mkgui_window *win, int32_t w, int32_t h);
MKGUI_API void mkgui_window_invalidate(struct mkgui_window *win);
MKGUI_API void mkgui_window_set_title(struct mkgui_window *win, const char *title);
MKGUI_API void mkgui_window_set_instance(struct mkgui_window *win, const char *instance);

// Per-window timers
MKGUI_API uint32_t mkgui_window_add_timer(struct mkgui_window *win, uint64_t interval_ns, mkgui_timer_cb cb, void *userdata);
MKGUI_API void mkgui_window_remove_timer(struct mkgui_window *win, uint32_t timer_id);
```

`mkgui_ctx_create` allocates the application context. Call once at startup; pair with `mkgui_ctx_destroy` at shutdown. The native display/window resources are acquired when a window is created.

`mkgui_window_create` creates a window on the ctx. Pass `parent=NULL` for top-level windows, `parent=existing_window` for transient/dialog windows (sets X11 transient-for hint / Win32 owner). `title=NULL` and `w=h=0` make the window inherit those values from the `MKGUI_WINDOW` widget in `widgets[]`.

`mkgui_window_destroy` destroys a window immediately and synchronously (it frees the window, so the pointer is dangling on return). Each window created via `mkgui_window_create` must be destroyed; destroying a window does not destroy its ctx. **Never call it on a window from inside that window's own event or timer callback** -- the poll/timer loop is still iterating the window and would touch freed memory. Use `mkgui_window_close` for that.

`mkgui_window_close` requests *deferred* destruction: it only flags the window, so it is safe to call from the window's own event or timer callback (e.g. a progress dialog that tears itself down when its worker finishes). The window is actually destroyed by `mkgui_ctx_reap_closed`, which runs at a point where nothing is polling a window. `mkgui_ctx_run` calls the reaper at the top of its loop automatically; a host-owned loop must call `mkgui_ctx_reap_closed(ctx)` itself once per iteration, outside its poll calls. Closing the primary window ends `mkgui_ctx_run` (like `should_close`); the primary is freed by `mkgui_ctx_destroy`, never reaped mid-loop.

`mkgui_clipboard_set` writes `len` bytes of UTF-8 text to the system clipboard. Exclude the terminating NUL and supply text without embedded NULs. The function returns one on success and zero on failure. When implementing cut, delete the selection only after a successful write.

`mkgui_clipboard_get` returns a NUL-terminated UTF-8 string or `NULL` if text is unavailable. The window owns the string until the next call on that window or until the window is destroyed. Pass `NULL` for `out_len` or supply a pointer to receive the byte count excluding the terminator. On failure the count is zero.

On X11 these functions use CLIPBOARD. Selecting text publishes it to PRIMARY, which middle-click reads independently. Password fields keep selected text private.

`mkgui_window_set_title` changes the window title bar text at runtime. Does not trigger a widget redraw.

`mkgui_ctx_set_app_class` sets the application class name used by window managers to group windows, match `.desktop` files, and select taskbar icons. On X11 this sets the `WM_CLASS` class field. The Win32 backend keeps its native class fixed. Call before creating any window for best results. The string is copied internally and applied to every existing window on the ctx.

`mkgui_window_set_instance` sets the per-window instance name in `WM_CLASS`. Useful when one application spawns several windows that window managers should treat as distinct (e.g. "editor", "preview", "icon-browser"). New top-level windows use instance `main`; transient children use `dialog`. Has no effect on Windows.

The shared icon catalogue is independent of the application WM class.

`mkgui_ctx_run` runs the event loop. It drains pending events for the ctx's primary window (the first one created), delivers each to `cb`, then pumps events for any other windows through their per-window callbacks set via `mkgui_window_set_callback`. It returns when **either** `mkgui_ctx_quit` is called (which sets the ctx-wide quit flag) **or** the primary window's `should_close` is set **or** no registered window is currently visible.

`mkgui_window_set_callback` registers a per-window event callback. The primary window's events flow into `mkgui_ctx_run`'s `cb` argument; secondary windows use the callback registered here, automatically pumped each `mkgui_ctx_run` iteration.

`mkgui_window_get_ctx` returns the owning ctx for a window. Use it inside event callbacks (which receive `win`) to call ctx-scoped functions like `mkgui_ctx_quit(mkgui_window_get_ctx(win))`.

`mkgui_ctx_run` handles frame pacing automatically. While a spinner, GL view or shimmering progress bar is active, the loop schedules the next animation frame 16 ms after the previous frame. Early wakeups process input, timers and explicit redraws without advancing or postponing that deadline. Shimmer requires `MKGUI_PROGRESS_SHIMMER` and a value strictly between zero and the maximum. A repeating spinbox also keeps the loop active. Hidden ancestors, collapsed groups and inactive tabs suppress child animations. Scrolling a widget outside the viewport only clips its drawing.

When idle, the loop waits for native events, registered timers or the next toolkit deadline. A host-owned loop can use `mkgui_ctx_wait_until()` to flush pending repaints and wait.

On Linux, blocking uses `ppoll()` on the X11 connection fd and timer fds. On Windows, it uses `MsgWaitForMultipleObjects`.

Mouse motion events are automatically compressed. When multiple consecutive motion events are queued, only the last position is delivered.

The [README example](../README.md#use-in-an-application) contains a complete single-window application. The following multi-window fragment assumes application-defined `plugin_widgets` and `plugin_count`.

**Multi-window example (e.g. plugin config opens a non-modal secondary window):**

```c
static struct mkgui_window *plugin_win;

static void plugin_event(struct mkgui_window *win, struct mkgui_event *ev, void *ud) {
	(void)ud;
	switch(ev->type) {
		case MKGUI_EVENT_CLOSE: {
			mkgui_window_close(win);
			plugin_win = NULL;
		} break;
	}
}

// Called from the main window's event callback
void open_plugin_config(struct mkgui_window *parent_win) {
	struct mkgui_ctx *ctx = mkgui_window_get_ctx(parent_win);
	plugin_win = mkgui_window_create(ctx, parent_win, plugin_widgets, plugin_count, "Plugin Config", 400, 300);
	if(plugin_win) {
		mkgui_window_set_callback(plugin_win, plugin_event, NULL);

	}
	// Returns immediately; the main mkgui_ctx_run() loop pumps this window
}
```

Dialogs (`mkgui_dialog_message`, `mkgui_dialog_open`, etc.) work normally when called from the event callback -- they spawn a child window internally and run their own nested event loop until the user dismisses them.

**Cancelling a window close** (e.g. unsaved-changes prompt):

```c
case MKGUI_EVENT_CLOSE: {
	if(!has_unsaved_changes ||
	   mkgui_dialog_confirm(win, "Discard changes?", "You have unsaved changes. Quit anyway?")) {
		mkgui_ctx_quit(mkgui_window_get_ctx(win));
	} else {
		mkgui_window_set_close(win, 0);   // cancel the auto-set close flag
	}
} break;
```

#### Window visibility

Windows are mapped immediately at create time by default. Two flags on the `MKGUI_WINDOW` widget's `style` field change this:

| Flag                          | Effect                                                                   |
|-------------------------------|--------------------------------------------------------------------------|
| `MKGUI_WINDOW_HIDDEN`         | Suppress the initial map. The context exists, but no window is shown.    |
| `MKGUI_WINDOW_HIDE_ON_CLOSE`  | When the WM dismiss button is clicked, hide the window instead of quitting. |
| `MKGUI_WINDOW_UNDECORATED`    | Remove all window manager decorations (title bar, borders). Uses `_MOTIF_WM_HINTS` on X11, `WS_POPUP` on Windows. |
| `MKGUI_WINDOW_CANVAS`         | Entire window is a user-drawn canvas. Suppresses all mkgui chrome; the canvas callback receives the full window surface. Requires one `MKGUI_CANVAS` widget as a child. |

Three runtime calls control visibility:

```c
MKGUI_API void mkgui_window_show(struct mkgui_window *win);
MKGUI_API void mkgui_window_hide(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_window_is_visible(struct mkgui_window *win);
```

Three runtime calls control window position:

```c
MKGUI_API void mkgui_window_move(struct mkgui_window *win, int32_t x, int32_t y);
MKGUI_API void mkgui_window_get_position(struct mkgui_window *win, int32_t *x, int32_t *y);
MKGUI_API void mkgui_window_begin_drag(struct mkgui_window *win);
```

`mkgui_window_move` sets the window position in screen coordinates. `mkgui_window_get_position` reads it. `mkgui_window_begin_drag` initiates a WM-managed move operation (`_NET_WM_MOVERESIZE` on X11, `WM_NCLBUTTONDOWN` on Windows); call it from a mouse press handler when the user clicks a drag region.

`mkgui_window_resize` changes the window's client area size and rebuilds the framebuffer. `mkgui_window_invalidate` marks the entire window dirty, triggering a full repaint on the next frame. Use it from timer callbacks to drive canvas animation.

`mkgui_ctx_run` returns when `mkgui_ctx_quit` has been called OR the primary window's `should_close` is set OR no registered window is currently visible. This makes the persistent-hidden-window pattern natural: keep a configuration window alive across the application lifetime, show it on demand, and let `mkgui_ctx_run` return when the user closes (i.e. hides) it.

A hidden window is fully functional. The X display connection stays open, additional windows created with `mkgui_window_create` work, and dialogs (`mkgui_dialog_open`, `mkgui_dialog_save`, ...) accept a hidden window as parent -- the WM treats `XSetTransientForHint` against an unmapped window as a hint only.

**Persistent-hidden pattern (e.g. a player whose main UI is not mkgui):**

```c
static struct mkgui_widget config_widgets[] = {
	{ MKGUI_WINDOW, 1, 0, 480, 320, 0,
	  MKGUI_WINDOW_HIDDEN | MKGUI_WINDOW_HIDE_ON_CLOSE, 0,
	  0, 0, 0, 0, 0, "Preferences", "" },
	/* ... config widgets ... */
};

int main(void) {
	struct mkgui_ctx *ctx = mkgui_ctx_create();
	struct mkgui_window *config = mkgui_window_create(ctx, NULL, config_widgets,
													   N, NULL, 0, 0);  // not mapped
	/* ... run player main loop ... */

	/* User chose "File -> Open" or "Edit -> Preferences": */
	mkgui_window_show(config);
	mkgui_ctx_run(ctx, on_event, NULL);   /* returns when user closes (= hides) */
	/* control resumes here, config window still alive */

	mkgui_window_destroy(config);
	mkgui_ctx_destroy(ctx);
}
```

The config window can also be used as the parent of file dialogs while it is hidden:

```c
char path[4096];
struct mkgui_file_dialog_opts opts = { .start_path = "." };
if(mkgui_dialog_open(config, &opts)) {
	snprintf(path, sizeof(path), "%s", mkgui_dialog_get_path(config, 0));
}
```

Without `MKGUI_WINDOW_HIDE_ON_CLOSE`, behavior is unchanged: a WM close button click sets the window's `should_close` flag and `mkgui_ctx_run` unwinds. With it, the close button hides the window and `mkgui_ctx_run` exits via the no-visible-windows rule.

#### Timers

```c
typedef void (*mkgui_timer_cb)(struct mkgui_window *win, uint32_t timer_id, void *userdata);

MKGUI_API uint32_t mkgui_window_add_timer(struct mkgui_window *win, uint64_t interval_ns, mkgui_timer_cb cb, void *userdata);
MKGUI_API void mkgui_window_remove_timer(struct mkgui_window *win, uint32_t timer_id);
```

`mkgui_window_add_timer` creates a repeating timer with its interval expressed in nanoseconds. Zero is rejected; actual wakeup resolution follows the platform. Returns a timer ID (0 on failure). Up to `MKGUI_MAX_TIMERS` (8) timers per window.

If `cb` is non-NULL, the callback fires during event processing. If `cb` is NULL, an `MKGUI_EVENT_TIMER` event is delivered to the event callback instead (with `ev->id` set to the timer ID).

Linux uses periodic `timerfd` timers on `CLOCK_MONOTONIC`. Windows rearms a waitable timer against its original epoch and includes the next deadline in idle waits. Timer events are returned by window polling. Callbacks run during event processing; the Win32 backend also services callback timers during native move/resize loops.

Call `mkgui_window_remove_timer` inside the callback to make a one-shot timer.

**Example** (periodic data refresh at 30Hz):

```c
void refresh(struct mkgui_window *win, uint32_t timer_id, void *data) {
	update_data();
	update_widgets(win);
}

mkgui_window_add_timer(win, 33333333, refresh, NULL);  // 33.3ms = 30Hz
```


### Window icon

```c
struct mkgui_icon_size {
	uint32_t *pixels;
	int32_t w, h;
};

MKGUI_API void mkgui_window_set_icon(struct mkgui_window *win, const struct mkgui_icon_size *sizes, uint32_t count);
```

Sets the application icon displayed in the window title bar, taskbar, and task switcher. Call after `mkgui_window_create`. For windows created with `MKGUI_WINDOW_HIDDEN`, call this before `mkgui_window_show` so the icon is in place when the window first maps. Pass one or more ARGB32 pixel buffers at different resolutions so the window manager can pick the best match for each context.

Provide the resolutions available in the application. The native backend selects window icons from those buffers; this API does not change the icon embedded in an executable file.

On X11, all sizes are packed into the `_NET_WM_ICON` property and the window manager selects the closest match. On Win32, the two closest matches to `SM_CXSMICON` and `SM_CXICON` are used for `ICON_SMALL` and `ICON_BIG`.

Pixel format is ARGB32 (same as the rest of mkgui): `0xAARRGGBB`.

**Example:**

```c
// icon_16, icon_32, icon_48 are uint32_t arrays with premade pixel data
struct mkgui_icon_size app_icons[] = {
	{ icon_16, 16, 16 },
	{ icon_32, 32, 32 },
	{ icon_48, 48, 48 },
};
mkgui_window_set_icon(win, app_icons, 3);
```

### Runtime widget management

```c
MKGUI_API uint32_t mkgui_widget_add(struct mkgui_window *win, struct mkgui_widget w, uint32_t after_id);
MKGUI_API uint32_t mkgui_widget_remove(struct mkgui_window *win, uint32_t id);
```

`mkgui_widget_add` inserts a widget into the window at runtime. The widget's `parent_id` determines which container it belongs to. The `after_id` parameter controls where it appears among its siblings:

| `after_id` | Behavior |
|------------|----------|
| `0` | Append as the last widget in the array |
| parent's ID | Insert as the first child of that container |
| sibling's ID | Insert immediately after that sibling |

Returns 1 on success, 0 if the widget type is disabled/unknown or the widget array cannot grow. Auxiliary state is initialized for the new widget. Growth is bounded by the implementation's arena reservations.

`mkgui_widget_remove` removes a widget and all its descendants. It cleans up aux data (frees textarea buffers, treeview nodes, image pixels, GL views), clears any references in focus/hover/drag state, and destroys open popups for the removed widgets. Returns 1 on success, 0 if the widget was not found. Removing a MKGUI_WINDOW widget is not allowed.

Use widget IDs with the public getters and setters after insertion or removal. Private lookup helpers and auxiliary structures are not part of the application API.

```c
// add a slider as the first child of a column
struct mkgui_widget slider = MKGUI_W(MKGUI_SLIDER, 500, "Volume", "", COLUMN_ID, 0, 0, 0, 0, 0);
mkgui_widget_add(win, slider, COLUMN_ID);

// add a button after an existing sibling
struct mkgui_widget btn = MKGUI_W(MKGUI_BUTTON, 501, "Mute", "", COLUMN_ID, 80, 0, MKGUI_FIXED, 0, 0);
mkgui_widget_add(win, btn, 500);  // after the slider

// remove the slider and anything nested inside it
mkgui_widget_remove(win, 500);
```

### Performance timing

Per-frame timing fields are private implementation state. Shared-library consumers have no public accessor for them. The [benchmark harness](benchmark.md) measures layout, rendering, presentation, complete frames and event polling.

### Utilities

```c
MKGUI_API uint64_t mkgui_now_ns(void);
MKGUI_API void mkgui_sleep_ns(uint64_t ns);
```

`mkgui_now_ns` -- monotonic clock in nanoseconds. Same epoch the library uses internally, so deadlines passed to `mkgui_ctx_wait_until` are commensurable. Effectively never wraps (`uint64_t` ns covers ~584 years).

`mkgui_sleep_ns` -- cross-platform sleep. Linux uses `nanosleep` (ns granularity). Windows uses `Sleep` (ms granularity; the ns argument is ceil-rounded up to the next millisecond).

If you specifically need milliseconds or microseconds, convert at the call site: `(uint32_t)(mkgui_now_ns() / 1000000ull)` for ms, `((double)mkgui_now_ns() * 1e-3)` for us.

### Base widget properties

These functions work on any widget type:

```c
MKGUI_API void mkgui_set_enabled(struct mkgui_window *win, uint32_t id, uint32_t enabled);
MKGUI_API uint32_t mkgui_get_enabled(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_set_visible(struct mkgui_window *win, uint32_t id, uint32_t visible);
MKGUI_API uint32_t mkgui_get_visible(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_set_focus(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_has_focus(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_get_geometry(struct mkgui_window *win, uint32_t id, int32_t *x, int32_t *y, int32_t *w, int32_t *h);
MKGUI_API void mkgui_get_min_size(struct mkgui_window *win, int32_t *out_w, int32_t *out_h);
MKGUI_API void mkgui_set_flags(struct mkgui_window *win, uint32_t id, uint32_t flags);
MKGUI_API uint32_t mkgui_get_flags(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_set_tooltip(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_get_tooltip(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_set_weight(struct mkgui_window *win, uint32_t id, uint32_t weight);
MKGUI_API void mkgui_set_icon(struct mkgui_window *win, uint32_t widget_id, const char *icon_name);
MKGUI_API uint32_t mkgui_is_shown(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_get_window_size(struct mkgui_window *win, int32_t *out_w, int32_t *out_h);
MKGUI_API double mkgui_get_anim_time(struct mkgui_window *win);
```

- `set_enabled` / `get_enabled` -- toggle `MKGUI_DISABLED` flag. Disabling clears focus.
- `set_visible` / `get_visible` -- toggle `MKGUI_HIDDEN` flag. Hiding clears focus.
- `set_focus` -- programmatic focus. Only works on focusable, enabled widgets.
- `get_geometry` -- returns the widget's computed layout rect (after layout). Any pointer may be NULL.
- `get_min_size` -- returns the layout engine's calculated content minimum, including padding and any scrollable-container minimums, without the platform's minimum-window floor. Useful after dynamically adding widgets.
- `set_flags` / `get_flags` -- raw flag access. Use for toggling multiple flags at once.
- `is_shown` returns 1 for a logically visible widget. It checks the widget and its ancestors for `MKGUI_HIDDEN`, collapsed groups and inactive tabs. A widget outside a scroll viewport can still be logically visible. Unknown IDs return 0.
- `get_window_size` -- returns the current window dimensions. Either out pointer may be NULL.
- `get_anim_time` -- monotonic time in seconds since `mkgui_window_create`, used internally by animated widgets (spinner, progress shimmer). Useful for driving custom drawing during an application-owned render loop or canvas callback.

### Button

```c
MKGUI_API void mkgui_button_set_text(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_button_get_text(struct mkgui_window *win, uint32_t id);
```

`MKGUI_BUTTON_CHECKED` gives a button a highlighted border when supplied in its initial style. Buttons do not toggle automatically. For an icon button, keep the state in the application and change its icon in the click handler:

```c
// Icon-only buttons center the icon automatically when label is empty
MKGUI_W(MKGUI_BUTTON, ID_MUTE, "", "speaker-2", ID_COLUMN, 28, 28, MKGUI_FIXED | MKGUI_ALIGN_CENTER, 0, 0),

// Application-owned state:
static uint32_t muted;

// In event callback:
case MKGUI_EVENT_CLICK: {
	if(ev->id == ID_MUTE) {
		muted ^= 1;
		mkgui_set_icon(win, ID_MUTE, muted ? "speaker-off" : "speaker-2");
	}
} break;
```

### Label

```c
MKGUI_API void mkgui_label_set(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_label_get(struct mkgui_window *win, uint32_t id);
```

Set `MKGUI_LABEL_TRUNCATE` to clip text that overflows the widget width, replacing the tail with "...". Without this flag, text is hard-clipped at the widget boundary. The full text is preserved in the widget -- only the rendered output is affected.

```c
MKGUI_W(MKGUI_LABEL, ID_NAME, "Very Long Channel Name", "", ID_PARENT, 80, 0,
  MKGUI_FIXED, MKGUI_LABEL_TRUNCATE, 0)
```

#### Link label

Set `MKGUI_LABEL_LINK` to make a label clickable. The text renders in the selection color with an underline. Hover changes color. Generates `MKGUI_EVENT_CLICK` when clicked.

```c
MKGUI_W(MKGUI_LABEL, ID_LINK, "Visit website", "", ID_PARENT, 0, 0, MKGUI_FIXED, MKGUI_LABEL_LINK, 0),
```

#### Wrapping label

Set `MKGUI_LABEL_WRAP` to word-wrap text across multiple lines. The label renders from the top and wraps at word boundaries to fit the widget width. Set an explicit height or use flex fill.

```c
MKGUI_W(MKGUI_LABEL, ID_DESC, "Long description text here...", "", ID_PARENT, 0, 80, MKGUI_FIXED, MKGUI_LABEL_WRAP, 0),
```

### Input

```c
MKGUI_API void mkgui_input_set(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_input_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_input_clear(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_input_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly);
MKGUI_API uint32_t mkgui_input_get_readonly(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_input_get_cursor(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_input_set_cursor(struct mkgui_window *win, uint32_t id, uint32_t pos);
MKGUI_API void mkgui_input_select_all(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_input_get_selection(struct mkgui_window *win, uint32_t id, uint32_t *start, uint32_t *end);
MKGUI_API void mkgui_input_set_selection(struct mkgui_window *win, uint32_t id, uint32_t start, uint32_t end);
```

Double-click on an input widget selects all text. Single click positions the cursor. Click-drag selects a range.

Supports Ctrl+C (copy) and Ctrl+V (paste). Newlines in pasted text are replaced with spaces. Copy is disabled when `MKGUI_INPUT_PASSWORD` is set. Paste is disabled when `MKGUI_INPUT_READONLY` is set.

`input_clear` resets text, cursor, and selection. `input_set_readonly` / `input_get_readonly` toggle the `MKGUI_INPUT_READONLY` flag at runtime. Cursor and selection positions are byte offsets into the text. Text is stored as UTF-8. Cursor movement follows shaped visual positions; backspace and delete operate on grapheme clusters. Font fallback, bidirectional text, combining marks, and supplementary characters are supported.

#### Numeric input

Set `MKGUI_INPUT_NUMERIC` to filter keyboard input to digits, decimal point, sign, and scientific notation (e/E). Non-numeric characters are rejected.

```c
MKGUI_W(MKGUI_INPUT, ID_AMOUNT, "", "", ID_FORM, 0, 0, 0, MKGUI_INPUT_NUMERIC, 0),
```

### Checkbox

```c
MKGUI_API uint32_t mkgui_checkbox_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_checkbox_set(struct mkgui_window *win, uint32_t id, uint32_t checked);
```

### Radio

```c
MKGUI_API uint32_t mkgui_radio_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_radio_set(struct mkgui_window *win, uint32_t id, uint32_t checked);
```

Radio buttons are mutually exclusive within the same parent. Clicking one unchecks siblings. `radio_set` with `checked=1` automatically unchecks all other radios in the same parent group.

### Toggle

```c
MKGUI_API void mkgui_toggle_set(struct mkgui_window *win, uint32_t id, uint32_t state);
MKGUI_API uint32_t mkgui_toggle_get(struct mkgui_window *win, uint32_t id);
```

On/off toggle switch. Emits `MKGUI_EVENT_TOGGLE_CHANGED`.

### Dropdown

```c
MKGUI_API void mkgui_dropdown_setup(struct mkgui_window *win, uint32_t id, const char *const *items, uint32_t count);
MKGUI_API int32_t mkgui_dropdown_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_dropdown_set(struct mkgui_window *win, uint32_t id, int32_t index);
MKGUI_API const char *mkgui_dropdown_get_text(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_dropdown_get_count(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_dropdown_get_item_text(struct mkgui_window *win, uint32_t id, uint32_t index);
MKGUI_API void mkgui_dropdown_add(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_dropdown_remove(struct mkgui_window *win, uint32_t id, uint32_t index);
MKGUI_API void mkgui_dropdown_clear(struct mkgui_window *win, uint32_t id);
```

`dropdown_set` selects an item by index (-1 to deselect). `dropdown_add` / `dropdown_remove` / `dropdown_clear` modify items at runtime without a full re-setup. Maximum 64 items.

### ComboBox

```c
MKGUI_API void mkgui_combobox_setup(struct mkgui_window *win, uint32_t id, const char *const *items, uint32_t count);
MKGUI_API int32_t mkgui_combobox_get(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_combobox_get_text(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_combobox_set(struct mkgui_window *win, uint32_t id, int32_t index);
MKGUI_API void mkgui_combobox_set_text(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API uint32_t mkgui_combobox_get_count(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_combobox_get_item_text(struct mkgui_window *win, uint32_t id, uint32_t index);
MKGUI_API void mkgui_combobox_add(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_combobox_remove(struct mkgui_window *win, uint32_t id, uint32_t index);
MKGUI_API void mkgui_combobox_clear(struct mkgui_window *win, uint32_t id);
```

Editable dropdown with text input and filtering. The user can type to filter the item list or enter custom text. `combobox_get` returns the selected item index (-1 if custom text). `combobox_get_text` returns the current text (whether from the list or typed). Emits `MKGUI_EVENT_COMBOBOX_CHANGED` on selection and `MKGUI_EVENT_COMBOBOX_SUBMIT` on Enter.

### Slider

```c
MKGUI_API void mkgui_slider_setup(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val, int32_t value);
MKGUI_API int32_t mkgui_slider_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_slider_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API void mkgui_slider_get_range(struct mkgui_window *win, uint32_t id, int32_t *min_val, int32_t *max_val);
MKGUI_API void mkgui_slider_set_range(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val);
MKGUI_API void mkgui_slider_set_meter(struct mkgui_window *win, uint32_t id, float pre, float post, uint32_t pre_color, uint32_t post_color);
```

The slider renders a horizontal track with a draggable thumb. Set `MKGUI_VERTICAL` for vertical orientation. It does not display any text -- add your own label and/or value display if needed (e.g. using a FORM row or a ROW with a label widget).

`slider_set` changes the value without a full re-setup. `slider_set_range` changes min/max at runtime (clamps value). `slider_get_range` reads the current min/max. Either output pointer may be NULL.

Set `MKGUI_SLIDER_MIXER` for a tapered volume-style slider (like the Windows volume mixer). The track becomes a triangle shape, narrow at the quiet end and wide at the loud end. Use `mkgui_slider_set_meter()` to overlay RMS/peak meter fill colors on the mixer track.

Meter values are 0.0--1.0 (clamped). The `pre` layer is drawn first, then `post` on top. Only active when `MKGUI_SLIDER_MIXER` is set.

### Spinbox

```c
MKGUI_API void mkgui_spinbox_setup(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val, int32_t value, int32_t step);
MKGUI_API int32_t mkgui_spinbox_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_spinbox_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API void mkgui_spinbox_set_range(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val);
MKGUI_API void mkgui_spinbox_get_range(struct mkgui_window *win, uint32_t id, int32_t *min_val, int32_t *max_val);
MKGUI_API void mkgui_spinbox_set_step(struct mkgui_window *win, uint32_t id, int32_t step);
```

Click the text area to enter edit mode (cursor appears, existing value is pre-filled). Type a new value and press Enter to confirm (clears focus) or Escape to cancel. Use up/down arrow keys or the +/- buttons to step.

`spinbox_set_range` changes min/max at runtime (clamps value). `spinbox_get_range` reads current min/max (any pointer may be NULL). `spinbox_set_step` changes the step size.

### Progress

```c
MKGUI_API void mkgui_progress_setup(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_progress_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API int32_t mkgui_progress_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_progress_set_range(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_progress_get_range(struct mkgui_window *win, uint32_t id, int32_t *max_val);
MKGUI_API void mkgui_progress_set_color(struct mkgui_window *win, uint32_t id, uint32_t color);
```

Renders a filled bar. Set `MKGUI_PROGRESS_SHIMMER` to animate a diagonal sweep while the value is between zero and the maximum. The fill color defaults to `theme.accent`. Use `progress_set_color` to override the bar color per-widget; pass `0` to revert to the theme default. The percentage text is centered on the bar. `progress_set_range` changes max at runtime (clamps value).

### Meter

```c
MKGUI_API void mkgui_meter_setup(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_meter_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API int32_t mkgui_meter_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_meter_set_range(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_meter_get_range(struct mkgui_window *win, uint32_t id, int32_t *max_val);
MKGUI_API void mkgui_meter_set_zones(struct mkgui_window *win, uint32_t id, int32_t t1, int32_t t2, uint32_t c1, uint32_t c2, uint32_t c3);
MKGUI_API uint32_t mkgui_meter_set_segments(struct mkgui_window *win, uint32_t id, const struct mkgui_meter_segment *segments, uint32_t count);
```

Level meter with colored zones showing capacity/usage. The background displays three color zones at fixed thresholds, and a thinner bar on top fills from the start to the current value. The thin bar takes the color of whichever zone the current value falls in. Set `MKGUI_VERTICAL` for a vertical meter (zones bottom-to-top). Set `MKGUI_METER_TEXT` to display a centered percentage.

`meter_setup` initializes zone thresholds at 75% and 90% of max. The default green, amber and red zones follow the theme. `meter_set_zones` overrides thresholds (`t1`, `t2` as percentages from 0 through 100) and colors (`c1`, `c2`, `c3` as ARGB). Explicit zone colors survive theme changes. `meter_set_range` changes max at runtime (clamps value).

`meter_set_segments` switches to stacked mode. Each `struct mkgui_meter_segment` contains an unsigned `value` and an ARGB `color`. Values use the meter's existing range and accumulate from left to right, or bottom to top with `MKGUI_VERTICAL`. Zero-valued segments occupy no space; the cumulative total clips at the range maximum. Unfilled space uses the normal meter background. `MKGUI_METER_TEXT` displays the total percentage. Both software and GPU widget rendering support stacked mode.

The setter copies the supplied array and returns 1 on success. A nonzero count requires a non-NULL array; invalid arguments or allocation failure return 0 without changing the displayed meter. `meter_get` returns the clipped sum. Changing the range recomputes that sum from the retained segments. `meter_set_segments(win, id, NULL, 0)` returns to the original single-value mode using the current value; `meter_setup` and `meter_set` also leave stacked mode. Segment capacity is retained for subsequent updates and released with the widget.

### Spinner

```c
MKGUI_W(MKGUI_SPINNER, ID_SPIN, "", "", ID_PARENT, 24, 24, MKGUI_FIXED, 0, 0),
```

No setup or API functions needed. The spinner is a rotating arc that animates automatically. Size is determined by the widget's `w` and `h` (uses the smaller of the two as diameter). Uses `theme.accent` for the arc color. Place it anywhere a loading indicator is needed.

The spinner only consumes CPU while visible. Widgets on inactive tabs or hidden parents do not trigger redraws.

### Listview

```c
typedef void (*mkgui_row_cb)(uint32_t row, uint32_t col, char *buf, uint32_t buf_size, void *userdata);

MKGUI_API void mkgui_listview_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, uint32_t col_count, const struct mkgui_column *columns, mkgui_row_cb cb, void *userdata);
MKGUI_API void mkgui_listview_set_text_callback(struct mkgui_window *win, uint32_t id, mkgui_cell_text_cb cb, void *userdata);
MKGUI_API void mkgui_listview_set_style_callback(struct mkgui_window *win, uint32_t id, mkgui_cell_style_cb cb, void *userdata);
MKGUI_API void mkgui_listview_set_col_align(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t align);
MKGUI_API uint32_t mkgui_listview_set_multi_sel(struct mkgui_window *win, uint32_t id, const int32_t *rows, uint32_t count, int32_t focused_row);
MKGUI_API void mkgui_listview_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count);
MKGUI_API int32_t mkgui_listview_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_listview_set_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API uint32_t mkgui_listview_get_multi_sel(struct mkgui_window *win, uint32_t id, int32_t **out);
MKGUI_API uint32_t mkgui_listview_is_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API void mkgui_listview_clear_selection(struct mkgui_window *win, uint32_t id);
MKGUI_API const uint32_t *mkgui_listview_get_col_order(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_listview_set_col_order(struct mkgui_window *win, uint32_t id, const uint32_t *order, uint32_t count);
MKGUI_API int32_t mkgui_listview_get_col_width(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API uint32_t mkgui_listview_get_col_count(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_listview_get_col_label(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API void mkgui_listview_set_col_width(struct mkgui_window *win, uint32_t id, uint32_t col, int32_t width);
MKGUI_API void mkgui_listview_set_cell_type(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t cell_type);
MKGUI_API void mkgui_listview_visible_range(struct mkgui_window *win, uint32_t id, int32_t *first, int32_t *last);
MKGUI_API void mkgui_listview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API void mkgui_listview_get_sort(struct mkgui_window *win, uint32_t id, int32_t *col, int32_t *dir);
MKGUI_API void mkgui_listview_set_sort(struct mkgui_window *win, uint32_t id, int32_t col, int32_t dir);
```

The application owns the list data. Rendering requests cells only for rows that need paint. A short vertical scroll can reuse the overlapping pixels and request just the exposed rows. Use `mkgui_listview_visible_range` to check whether a changed row is on screen. Call `mkgui_window_invalidate()` after changing visible data in the application.

#### Live data, long text, and selection restoration

The original `mkgui_row_cb` writes into a `MKGUI_MAX_TEXT` buffer. An optional `mkgui_cell_text_cb` returns borrowed UTF-8 strings directly:

```c
typedef const char *(*mkgui_cell_text_cb)(uint32_t row, uint32_t col, void *userdata);
```

Install it with `mkgui_listview_set_text_callback`. It overrides the bounded callback for rendering, column auto-fit, and the initial text for inline editing. It does not truncate to `MKGUI_MAX_TEXT`; NULL strings render empty. Keep returned storage valid throughout the current render or auto-fit operation. The toolkit does not free that storage. Passing NULL as the callback restores the bounded callback. `setup` accepts a NULL bounded callback for applications using the borrowed-text path; without either callback, cells render empty. Repeating setup clears the optional callbacks, alignment overrides, and selection. Invalidate the window after changing external cell data.

`mkgui_listview_set_multi_sel` replaces the selected rows and focused row in one call. Input may be unsorted and contain duplicates; the toolkit stores unique rows in ascending order. `focused_row` must appear in the selection, or be -1 to focus its first row. An empty selection with focus -1 clears both. Counts above `MKGUI_MAX_MULTI_SEL`, missing arrays with nonzero counts, invalid rows, a focus outside the selection, and multiple distinct rows on a single-select widget fail without changing the selection. The return value is 1 for success, 0 for failure. Selection uses row indices, so applications remap their own stable record identities after sorting or filtering.

#### Cell alignment and colours

`mkgui_listview_set_col_align` accepts `MKGUI_CELL_ALIGN_DEFAULT`, `MKGUI_CELL_ALIGN_LEFT`, `MKGUI_CELL_ALIGN_CENTER`, or `MKGUI_CELL_ALIGN_RIGHT`. Default retains each cell type's original alignment. Overrides apply to text, icon/text groups, size text, and date text. Progress bars and checkboxes retain their own geometry. Alignment is independent of sort behavior and column display order.

```c
struct mkgui_cell_style {
	uint32_t text_color;
	uint32_t background;
};

typedef void (*mkgui_cell_style_cb)(uint32_t row, uint32_t col, struct mkgui_cell_style *style, void *userdata);
```

Install a style callback with `mkgui_listview_set_style_callback`. For each rendered row, the toolkit first calls it with `col == MKGUI_CELL_ROW` and a zeroed style, then calls it for each visible cell with that row style as input. Nonzero ARGB colours override the theme or row colours; zero inherits them. Selected rows always use theme selection colours, and disabled text uses the disabled theme colour. Passing NULL removes the callback. The style callback does not affect text measurement or sorting.

#### Column definition

```c
struct mkgui_column {
	char label[MKGUI_MAX_TEXT];   // header text
	int32_t width;     // column width in pixels
	uint32_t cell_type; // MKGUI_CELL_* (default: MKGUI_CELL_TEXT)
};
```

Cell type can be set in the column struct at setup time, or changed later via `mkgui_listview_set_cell_type`.

#### Cell types

| Type | Description | Callback format |
|------|-------------|-----------------|
| `MKGUI_CELL_TEXT` | Left-aligned text (default) | Any string |
| `MKGUI_CELL_PROGRESS` | Simple filled progress bar with percentage text | `"value/max"` (e.g. `"75/100"`) or just `"75"` (max defaults to 100) |
| `MKGUI_CELL_ICON_TEXT` | Icon followed by text | `"icon-name\tLabel"` (tab-separated; icon name is a catalogue icon name) |
| `MKGUI_CELL_SIZE` | Right-aligned formatted file size | Byte count as string (e.g. `"1048576"` renders as `"1.0 MB"`) |
| `MKGUI_CELL_DATE` | Formatted date/time | Unix timestamp as string (e.g. `"1741900800"` renders as `"2025-03-14 00:00"`) |
| `MKGUI_CELL_CHECKBOX` | Centered checkbox | `"1"` for checked, `"0"` for unchecked |

Cell progress bars are non-animated (no shimmer), using `theme.accent` for the fill. They are purely data-driven via the row callback.

#### Row drag-and-drop reordering

Rows can be reordered by dragging. Click and drag a row 4+ pixels vertically to start a drag. A horizontal accent-colored line shows the drop position. On release, `MKGUI_EVENT_LISTVIEW_REORDER` is emitted with `ev->value = source_row` and `ev->col = target_row`. The application is responsible for reordering its data array.

#### Column interaction

Column headers support drag-and-drop reordering and resize. Drag a header to a new position to rearrange columns. A short click (< 4px movement) sorts by that column instead. Drag the divider between columns to resize (minimum 40px, cursor changes to a resize arrow on hover). Double-click a column divider to auto-fit the column width to its contents (measures the header label and all rows via the row callback). The column order maps display positions to logical column indices -- the row callback always receives the logical column index regardless of display order. Use `mkgui_listview_get_col_order` / `mkgui_listview_set_col_order` and `mkgui_listview_get_col_width` / `mkgui_listview_set_col_width` to save and restore layouts.

Column definitions, width setters, and width getters use logical pixels. Getters return the nearest whole logical pixel after manual resizing or auto-fit. The toolkit retains the fractional logical width internally, so changing the UI scale and returning to the original scale restores the original rendered width without accumulated rounding. This applies to listviews, gridviews, and tree-tables; list/grid width getters no longer return scaled physical pixels.

Sorting is application-side. When a header is clicked, `MKGUI_EVENT_LISTVIEW_SORT` is emitted with `ev->col` set to the column and `ev->value` set to the sort direction (1 ascending, -1 descending). The listview tracks the sort arrow visual internally. The application should sort its data in response -- the row callback will be called again on the next frame.

### Gridview

Multi-column grid with per-cell checkbox support. Ideal for patchbays, routing matrices, and tabular data with toggles.

```c
typedef void (*mkgui_grid_cell_cb)(uint32_t row, uint32_t col, char *buf, uint32_t buf_size, void *userdata);

MKGUI_API void mkgui_gridview_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, uint32_t col_count, const struct mkgui_grid_column *columns, mkgui_grid_cell_cb cb, void *userdata);
MKGUI_API void mkgui_gridview_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count);
MKGUI_API int32_t mkgui_gridview_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_gridview_set_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API uint32_t mkgui_gridview_get_check(struct mkgui_window *win, uint32_t id, uint32_t row, uint32_t col);
MKGUI_API void mkgui_gridview_set_check(struct mkgui_window *win, uint32_t id, uint32_t row, uint32_t col, uint32_t checked);
MKGUI_API int32_t mkgui_gridview_get_col_width(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API uint32_t mkgui_gridview_get_col_count(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_gridview_get_col_label(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API void mkgui_gridview_set_col_width(struct mkgui_window *win, uint32_t id, uint32_t col, int32_t width);
MKGUI_API void mkgui_gridview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row);
```

Column types (set in `struct mkgui_grid_column`):

| Type | Description |
|------|-------------|
| `MKGUI_GRID_TEXT` | Plain text cell (data from callback) |
| `MKGUI_GRID_CHECK` | Checkbox-only cell (state owned by gridview) |
| `MKGUI_GRID_CHECK_TEXT` | Checkbox + text (checkbox state owned by gridview, text from callback) |

The cell callback is called for `MKGUI_GRID_TEXT` and `MKGUI_GRID_CHECK_TEXT` columns only. Checkbox state is managed internally by the widget and accessed via `mkgui_gridview_get_check()` / `mkgui_gridview_set_check()`.

Events:

- `MKGUI_EVENT_GRID_CLICK` -- cell selected by mouse click, or column focus moved with left/right keys. `ev->value` = row, `ev->col` = column.
- `MKGUI_EVENT_GRIDVIEW_SELECT` -- row selection changed via keyboard navigation (up/down/page up/page down/home/end). `ev->value` = row, `ev->col` = column.
- `MKGUI_EVENT_GRID_CHECK` -- checkbox toggled. `ev->value` = row, `ev->col` = column. Read new state with `mkgui_gridview_get_check()`.
- `MKGUI_EVENT_GRIDVIEW_REORDER` -- row drag-and-drop reorder. `ev->value` = source row, `ev->col` = target row. Drag activates after 4px vertical mouse movement. A drop indicator line is drawn at the target position during drag.
- `MKGUI_EVENT_DRAG_START` -- drag started. `ev->value` = source row.
- `MKGUI_EVENT_DRAG_END` -- drag cancelled (no valid drop target).

Grid lines are drawn between cells. Keyboard navigation: arrow keys to move selection, Space to toggle checkbox in the selected cell.

#### Column resize

Column headers support manual resize and auto-fit. Drag the divider between column headers to resize (minimum 40px, cursor changes to a resize arrow on hover). Double-click a column divider to auto-fit the column width to its contents (measures the header label and all rows via the cell callback).

### RichList

A list widget where each row displays a thumbnail, title, subtitle, and right-aligned text. Suitable for media players, email clients, and similar applications with rich row content.

```c
struct mkgui_richlist_row {
	char title[MKGUI_MAX_TEXT];
	char subtitle[MKGUI_MAX_TEXT];
	char right_text[64];
	uint32_t *thumbnail;      // ARGB pixels, NULL for no thumbnail
	int32_t thumb_w, thumb_h; // source thumbnail dimensions
};

typedef void (*mkgui_richlist_cb)(uint32_t row, struct mkgui_richlist_row *out, void *userdata);

MKGUI_API void mkgui_richlist_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, int32_t row_height, mkgui_richlist_cb cb, void *userdata);
MKGUI_API void mkgui_richlist_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count);
MKGUI_API int32_t mkgui_richlist_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_richlist_set_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API void mkgui_richlist_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row);
```

The callback fills a `struct mkgui_richlist_row` for each visible row. The widget renders: thumbnail on the left (scaled to fit row height minus padding), title and subtitle stacked in the center, right-aligned text on the right. Virtual scrolling -- only visible rows are queried.

Row height is configurable (default 56px). Pass 0 for `row_height` to use the default.

Events:

- `MKGUI_EVENT_RICHLIST_SELECT` -- row selected. `ev->value` = row index.
- `MKGUI_EVENT_RICHLIST_DBLCLICK` -- row double-clicked. `ev->value` = row index.

Keyboard navigation: arrow keys, Page Up/Down, Home/End. Right-click emits `MKGUI_EVENT_CONTEXT`.

### Itemview

A multi-mode view widget for displaying items as icons, thumbnails, a compact list, or a detailed list. Similar to the view modes in file managers like pcmanfm-qt.

```c
typedef void (*mkgui_itemview_label_cb)(uint32_t item, char *buf, uint32_t buf_size, void *userdata);
typedef void (*mkgui_itemview_icon_cb)(uint32_t item, char *buf, uint32_t buf_size, void *userdata);
typedef void (*mkgui_thumbnail_cb)(uint32_t item, uint32_t *pixels, int32_t w, int32_t h, void *userdata);

MKGUI_API void mkgui_itemview_setup(struct mkgui_window *win, uint32_t id, uint32_t item_count, uint32_t view_mode, mkgui_itemview_label_cb label_cb, mkgui_itemview_icon_cb icon_cb, void *userdata);
MKGUI_API void mkgui_itemview_set_thumbnail(struct mkgui_window *win, uint32_t id, mkgui_thumbnail_cb cb, int32_t thumb_size);
MKGUI_API void mkgui_itemview_set_view(struct mkgui_window *win, uint32_t id, uint32_t view_mode);
MKGUI_API void mkgui_itemview_set_items(struct mkgui_window *win, uint32_t id, uint32_t count);
MKGUI_API void mkgui_itemview_set_cell_size(struct mkgui_window *win, uint32_t id, int32_t w, int32_t h);
MKGUI_API int32_t mkgui_itemview_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_itemview_set_selected(struct mkgui_window *win, uint32_t id, int32_t item);
MKGUI_API void mkgui_itemview_clear_selection(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_itemview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t item);
MKGUI_API uint32_t mkgui_itemview_get_view(struct mkgui_window *win, uint32_t id);
```

#### View modes

| Mode | Description |
|------|-------------|
| `MKGUI_VIEW_ICON` | Grid of icons with labels below. Vertical scrollbar. |
| `MKGUI_VIEW_THUMBNAIL` | Grid of large thumbnails with labels below. Vertical scrollbar. |
| `MKGUI_VIEW_COMPACT` | Single-row-height items in columns, filling top-to-bottom then left-to-right. Horizontal scrollbar at bottom. |
| `MKGUI_VIEW_DETAIL` | One item per row with icon and label. Vertical scrollbar. |

#### Callbacks

The itemview does not own data. It uses callbacks to request labels, icons, and thumbnails on demand:

- **`label_cb(item, buf, buf_size, userdata)`** -- fill `buf` with the display name for `item`. Required.
- **`icon_cb(item, buf, buf_size, userdata)`** -- fill `buf` with the catalogue icon name for `item` (e.g. `"folder"`, `"document-text"`). Used by icon, compact, and detail modes. Optional (no icon drawn if NULL).
- **`thumbnail_cb(item, pixels, w, h, userdata)`** -- fill the `pixels` buffer (w*h uint32_t ARGB) with a thumbnail image. Used only in thumbnail mode. Optional; set via `mkgui_itemview_set_thumbnail`. The `thumb_size` parameter controls the thumbnail resolution (default 96px).

#### Setup example

```c
void my_label(uint32_t item, char *buf, uint32_t buf_size, void *ud) {
	snprintf(buf, buf_size, "File %u.txt", item + 1);
}

void my_icon(uint32_t item, char *buf, uint32_t buf_size, void *ud) {
	snprintf(buf, buf_size, "document-text");
}

mkgui_itemview_setup(win, ID_ITEMVIEW, 200, MKGUI_VIEW_ICON, my_label, my_icon, NULL);
```

Switch view modes at runtime:

```c
mkgui_itemview_set_view(win, ID_ITEMVIEW, MKGUI_VIEW_COMPACT);
```

### Treeview

```c
MKGUI_API void mkgui_treeview_setup(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_treeview_insert(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, uint32_t before_node, const char *label);
MKGUI_API uint32_t mkgui_treeview_move(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, uint32_t before_node);
MKGUI_API void mkgui_treeview_set_node_style(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t text_color, uint32_t text_style);
MKGUI_API void mkgui_treeview_set_badge(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *text, uint32_t text_color, uint32_t background);
MKGUI_API uint32_t mkgui_treeview_add(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, const char *label);
MKGUI_API void mkgui_treeview_select(struct mkgui_window *win, uint32_t widget_id, int32_t node_id);
MKGUI_API int32_t mkgui_treeview_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treeview_remove(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id);
MKGUI_API void mkgui_treeview_clear(struct mkgui_window *win, uint32_t widget_id);
MKGUI_API void mkgui_treeview_set_label(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *label);
MKGUI_API const char *mkgui_treeview_get_label(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id);
MKGUI_API void mkgui_treeview_expand(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id);
MKGUI_API void mkgui_treeview_collapse(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id);
MKGUI_API uint32_t mkgui_treeview_is_expanded(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id);
MKGUI_API void mkgui_treeview_expand_all(struct mkgui_window *win, uint32_t widget_id);
MKGUI_API void mkgui_treeview_collapse_all(struct mkgui_window *win, uint32_t widget_id);
MKGUI_API uint32_t mkgui_treeview_get_parent(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id);
MKGUI_API uint32_t mkgui_treeview_node_count(struct mkgui_window *win, uint32_t widget_id);
MKGUI_API void mkgui_treeview_scroll_to(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id);
MKGUI_API void mkgui_set_treenode_icon(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *icon_name);
```

`parent_node = 0` for root-level nodes. `treeview_remove` removes a node and all its descendants. `treeview_clear` removes all nodes. `expand` / `collapse` / `expand_all` / `collapse_all` control node visibility. `get_parent` returns the parent node ID (0 for root nodes). `scroll_to` ensures a node is visible in the scrollable area.

Node IDs must be nonzero and unique within the tree. `insert` places a new node before a sibling, or last when `before_node` is 0, returning its ID on success and 0 on failure. `add` inserts last. `move` relocates a complete subtree under `parent_node` and before the specified sibling, returning 1 on success and 0 on failure. Missing parents, invalid sibling IDs, duplicate IDs, and cycles are rejected. Selection and expansion remain attached to node IDs; insertion and movement preserve the top visible node and its pixel offset when that node remains visible.

`set_node_style` sets an ARGB text color and `MKGUI_TREEVIEW_NODE_BOLD`, which uses the font's bold face. Color 0 restores the theme text color. Selected and disabled text use the theme's corresponding colors. `set_badge` supplies separate right-aligned text, with optional text and badge background colors. Text color 0 follows the row text, background 0 draws plain text, and an empty or NULL string hides the badge. The label clips before the badge. Label, styling, and badge updates preserve selection, expansion, and scroll position. The application calculates counts and chooses activity styles.

```c
mkgui_treeview_set_node_style(win, navigation_id, conversation_id, 0xffff8050u, MKGUI_TREEVIEW_NODE_BOLD);
mkgui_treeview_set_badge(win, navigation_id, conversation_id, "23", 0xffffffffu, 0xff804020u);
```

### TreeList

A columned tree (tree-table): a listview whose rows also nest into an expandable hierarchy. The disclosure twisty and indentation live in column 0; every other column renders as a listview cell (same `MKGUI_CELL_*` types). Use it for anything that is "table columns + parent/child" -- file managers, property trees, parent/clone game lists.

```c
MKGUI_API void mkgui_treelist_setup(struct mkgui_window *win, uint32_t id, uint32_t col_count, const struct mkgui_column *columns);
MKGUI_API uint32_t mkgui_treelist_add(struct mkgui_window *win, uint32_t id, uint32_t parent_node, const char *const *cells, void *row_userdata);
MKGUI_API uint32_t mkgui_treelist_set_cell(struct mkgui_window *win, uint32_t id, uint32_t node, uint32_t col, const char *text);
MKGUI_API const char *mkgui_treelist_get_cell(struct mkgui_window *win, uint32_t id, uint32_t node, uint32_t col);
MKGUI_API uint32_t mkgui_treelist_remove(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API uint32_t mkgui_treelist_move(struct mkgui_window *win, uint32_t id, uint32_t node, uint32_t parent_node, uint32_t before_node);
MKGUI_API void mkgui_treelist_begin_update(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treelist_end_update(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treelist_set_compare(struct mkgui_window *win, uint32_t id, mkgui_treelist_compare_cb cb, void *userdata);
MKGUI_API uint32_t mkgui_treelist_set_multi_sel(struct mkgui_window *win, uint32_t id, const int32_t *nodes, uint32_t count, int32_t focused_node);
MKGUI_API void mkgui_treelist_set_col_align(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t align);
MKGUI_API uint32_t mkgui_treelist_set_cell_style(struct mkgui_window *win, uint32_t id, uint32_t node, uint32_t col, struct mkgui_cell_style style);
MKGUI_API void mkgui_treelist_clear(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treelist_expand(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API void mkgui_treelist_collapse(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API void mkgui_treelist_expand_all(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treelist_collapse_all(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_treelist_is_expanded(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API int32_t mkgui_treelist_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treelist_set_selected(struct mkgui_window *win, uint32_t id, int32_t node);
MKGUI_API uint32_t mkgui_treelist_is_selected(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API void mkgui_treelist_clear_selection(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_treelist_get_multi_sel(struct mkgui_window *win, uint32_t id, int32_t **out);
MKGUI_API void *mkgui_treelist_get_userdata(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API uint32_t mkgui_treelist_get_parent(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API uint32_t mkgui_treelist_node_count(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treelist_set_col_width(struct mkgui_window *win, uint32_t id, uint32_t col, int32_t width);
MKGUI_API void mkgui_treelist_set_cell_type(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t cell_type);
MKGUI_API void mkgui_treelist_get_sort(struct mkgui_window *win, uint32_t id, int32_t *col, int32_t *dir);
MKGUI_API void mkgui_treelist_set_sort(struct mkgui_window *win, uint32_t id, int32_t col, int32_t dir);
MKGUI_API void mkgui_treelist_scroll_to(struct mkgui_window *win, uint32_t id, uint32_t node);
```

Unlike the listview (which is fully virtual via a row callback), the treelist is **retained**: it stores the node tree and each row's cell strings, because a callback cannot express hierarchy cheaply. `mkgui_treelist_add` returns a **stable node handle** (a small 1-based integer); pass `MKGUI_TREELIST_ROOT` (0) as `parent_node` for a top-level row, or a parent's handle to nest under it. Arbitrary depth is supported. `cells` is an array of `col_count` strings (NULL entries render empty). `row_userdata` maps a row back to your record without a hidden column; retrieve it with `mkgui_treelist_get_userdata`.

Selection is **handle-based**, not offset-based, so it survives expand/collapse of unrelated subtrees. `get_selected` / `set_selected` use node handles (`-1` = none); with the `MKGUI_TREELIST_MULTI_SELECT` style, Ctrl/Shift extend the selection and `get_multi_sel` returns the selected handles.

Sorting is **per-parent**: clicking a header (or `set_sort`) sorts top-level rows among themselves and each parent's children among their siblings -- a child is never promoted or moved across parents. Unlike the listview, the treelist owns its data and sorts internally (numerically for `MKGUI_CELL_SIZE`/`DATE`/`PROGRESS`/`CHECKBOX` columns, case-insensitively otherwise); flat data (no children anywhere) sorts identically to a listview. Column resize, reorder, and auto-fit-on-divider-double-click work as in the listview.

#### Incremental updates

`add` and `set_cell` copy complete cell strings without the former 255-byte truncation. The initial packed strings for a row must fit in `UINT32_MAX` bytes in total, including terminators. `set_cell` changes only the target cell, reusing its storage when possible and retaining unrelated strings. NULL text stores an empty string. `get_cell` returns borrowed storage, or NULL for an invalid handle or column; its pointer remains valid until that cell is changed, its node is removed, or the tree is cleared, set up again, or destroyed.

`remove` deletes a node and all descendants, pruning their selections. `move` moves a complete subtree to `parent_node`; `before_node` is a sibling under that parent, or 0 to append. Root parent 0 is valid. Moves preserve cell data, styling, handles, selection, and expansion, and update descendant depths and parent disclosure arrows. Invalid handles, missing parents, siblings under another parent, and cycles fail without changing the tree. These edits return 1 on success, 0 on failure; `add` returns a nonzero handle on success. Removed handles become invalid and may be reused by later additions. `node_count` reports live nodes.

Bracket a sample's changes with `begin_update` and `end_update`. Groups nest; sorting and visible-row rebuilding wait for the outermost end. Individual edits also coalesce until the view is next consumed. Do not pump events or render within a group. By default, the surviving visible top node retains its fractional row offset through insertions, removals, moves, and sorting, subject to viewport limits. When it becomes hidden, an available visible ancestor is used. If it is removed, an available ancestor or the existing scroll position is used. Explicit scrolling can then choose a new viewport.

Set `MKGUI_TREELIST_FIXED_SCROLL` in the widget's style for live rankings such as CPU usage. This retains the scroll offset as rows reorder, so a viewport at the top continues to show the highest-ranked rows instead of following the previous top process. It also retains a manually scrolled offset through grouped and individual edits. Selection and expansion still follow node handles. Scrolling APIs, keyboard navigation, wheel scrolling, and scrollbar dragging remain active; the offset is clamped when the content or viewport size changes.

Choose the style when creating the widget. It combines with multiple selection:

```c
struct mkgui_widget processes = { .type = MKGUI_TREELIST, .id = 20, .parent_id = 2, .style = MKGUI_TREELIST_MULTI_SELECT | MKGUI_TREELIST_FIXED_SCROLL };
```

An application can follow a selected process by calling `mkgui_treelist_scroll_to` after applying a sample's updates.

The active sort is reapplied after additions, moves, and changes to the sorted cell. Applications changing external sort keys call `set_sort` again, which also participates in grouping. Sorting uses retained scratch storage across samples. `clear` removes all nodes while preserving the column configuration, comparison callback, and active update-group depth; `setup` resets the column, sorting, and comparison configuration. Both retain the widget's style flags, including `MKGUI_TREELIST_FIXED_SCROLL`.

#### Raw sort keys and presentation

```c
typedef int32_t (*mkgui_treelist_compare_cb)(uint32_t first_node, uint32_t second_node, uint32_t col, void *userdata);
```

`set_compare` installs an ascending comparator over node handles and a logical column index. The application can retrieve each node's record with `get_userdata` and compare signed integers, fractional values, durations, or any raw key independently of displayed text. Return negative, zero, or positive. The toolkit applies sort direction and preserves insertion order for equal keys in either direction. Siblings remain under their existing parents. NULL restores built-in comparison. Comparators must not mutate widgets or initiate another tree-table sort.

`set_multi_sel` follows the listview restoration contract, using valid node handles instead of row indices; collapsed descendants may remain selected. `set_col_align` follows the listview alignment contract. `set_cell_style` copies colours into one cell, or into the row when `col == MKGUI_CELL_ROW`; zero colours inherit row/theme defaults. Selection and disabled text follow the listview colour rules. Styles survive updates, sorting, and moves.

Interaction: click the twisty, double-click a row, or press Left/Right or `+`/`-` to expand/collapse (Right expands or descends into the first child; Left collapses or ascends to the parent). Enter or double-click activates a row.

Events: `MKGUI_EVENT_TREELIST_SELECT`, `MKGUI_EVENT_TREELIST_DBLCLICK`, `MKGUI_EVENT_TREELIST_EXPAND`, `MKGUI_EVENT_TREELIST_COLLAPSE`, `MKGUI_EVENT_TREELIST_SORT`, `MKGUI_EVENT_TREELIST_COL_REORDER`, plus `MKGUI_EVENT_CONTEXT` (right-click row) and `MKGUI_EVENT_CONTEXT_HEADER` (right-click header). SELECT/DBLCLICK carry the node handle in `ev->value` and the clicked column in `ev->col`; SORT carries the logical column in `ev->col` and the direction in `ev->value`.

### Textarea

```c
MKGUI_API void mkgui_textarea_set(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_textarea_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_textarea_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly);
MKGUI_API uint32_t mkgui_textarea_get_readonly(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_textarea_get_cursor(struct mkgui_window *win, uint32_t id, uint32_t *line, uint32_t *col);
MKGUI_API void mkgui_textarea_set_cursor(struct mkgui_window *win, uint32_t id, uint32_t line, uint32_t col);
MKGUI_API uint32_t mkgui_textarea_get_line_count(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_textarea_get_selection(struct mkgui_window *win, uint32_t id, uint32_t *start, uint32_t *end);
MKGUI_API uint32_t mkgui_textarea_get_selection_text(struct mkgui_window *win, uint32_t id, char *out, uint32_t out_size);
MKGUI_API void mkgui_textarea_insert(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_textarea_append(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_textarea_scroll_to_end(struct mkgui_window *win, uint32_t id);
```

Mouse selection and Shift+Arrow select the visible characters crossed. Up and Down retain the horizontal position across rows. Left and Right move visually within a row. At the right edge of a right-to-left row, Right crosses to the end of the preceding row. At its left edge, Left crosses to the beginning of the following row. In mixed-direction text, one highlight can cover several separate ranges of the UTF-8 source. Copy, cut, delete and replacement operate on those ranges. Copy preserves their source order. `mkgui_textarea_get_selection` returns the outer byte offsets. Use `mkgui_textarea_get_selection_text` to read exactly the highlighted text.

Ctrl+C, Ctrl+X and Ctrl+V use the system clipboard. On X11, middle-click pastes the primary selection.

`textarea_set_readonly` / `textarea_get_readonly` toggle the `MKGUI_TEXTAREA_READONLY` flag at runtime. Cursor position is returned as line/col (0-based). Selection start/end are byte offsets. `textarea_insert` inserts text at the cursor (replacing any selection). `textarea_append` appends to the end without moving the cursor. `textarea_scroll_to_end` scrolls to the bottom -- useful for log views. Text is stored as UTF-8. Cursor movement follows shaped visual positions; backspace and delete operate on grapheme clusters. Vertical movement preserves the preferred horizontal pixel position.

### Logview

Scrolling log widget with ANSI color parsing, word wrap, selection, and clickable URLs. Bounded mode suits process output; growing mode retains loaded chat history and supports prepending older messages.

```c
MKGUI_API uint32_t mkgui_logview_setup_growing(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_logview_set_history(struct mkgui_window *win, uint32_t id, uint32_t more_history, uint32_t threshold_lines);
MKGUI_API uint32_t mkgui_logview_prepend(struct mkgui_window *win, uint32_t id, const char *text, uint32_t more_history);
MKGUI_API uint32_t mkgui_logview_prepend_n(struct mkgui_window *win, uint32_t id, const char *text, uint32_t len, uint32_t more_history);
MKGUI_API uint64_t mkgui_logview_get_line_count64(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_logview_get_clicked_link(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_logview_setup(struct mkgui_window *win, uint32_t id, uint32_t max_lines, uint32_t arena_bytes);
MKGUI_API void mkgui_logview_append(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_logview_append_n(struct mkgui_window *win, uint32_t id, const char *text, uint32_t len);
MKGUI_API void mkgui_logview_clear(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_logview_get_line_count(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_logview_scroll_to_end(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_logview_is_at_end(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_logview_get_selection_text(struct mkgui_window *win, uint32_t id, char *out, uint32_t out_size);
```

Call either `mkgui_logview_setup` or `mkgui_logview_setup_growing` before appending. Bounded setup allocates retained-line, text, and style-run rings. The caller picks `max_lines` and `arena_bytes`; old lines also evict when their text or style storage would be overwritten. Growing setup returns 1 on success and 0 on allocation failure. It uses segmented virtual-memory arenas, reserving address space and committing more as messages arrive on Linux and Windows. Loaded messages remain until clear, setup, or destruction; existing message text stays at stable addresses across growth and history insertion. Setup replaces and clears the previous mode on success. `clear` retains the mode and resets selection, parser, links, and history-request state. All calls run on the UI thread.

Growing history uses `set_history(win, id, 1, threshold_lines)` to enable requests within the given number of visual rows from the top, including when the view is empty. `MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST` carries the widget ID and marks a request outstanding. Fetch asynchronously in the application, then deliver complete newline-terminated lines, oldest first, with `prepend` or `prepend_n`. These return 1 on success; invalid batches or allocation failures return 0 without publishing the batch. A failed delivery leaves the request outstanding so the same batch can be retried. Empty batches complete requests too. Set `more_history` to 0 at exhaustion. To retry a failed fetch, call `set_history` again; passing 0 disables requests. Hidden and disabled widgets do not issue requests.

Prepending preserves the visible message, source offset, and pixel offset while reading history. New live appends and prepended batches use separate parser state. Selections retain their original message identities. Wrapping updates incrementally when appending or prepending; width or font changes rebuild the loaded wrapping map. A lazily committed cache retains compact grapheme metrics and recent row widths for wrapped messages, up to 8 MiB per logview. Uncached messages use native layout, so cache exhaustion does not limit retained history. Font changes invalidate cached measurements. Scroll positions and total heights use 64-bit arithmetic. `get_line_count64` returns the complete retained count; the original 32-bit `get_line_count` saturates at `UINT32_MAX`.

```c
if(mkgui_logview_setup_growing(win, chat_id)) {
	mkgui_logview_set_history(win, chat_id, 1, 20);

}

/* On HISTORY_REQUEST, fetch asynchronously. On batch arrival: */
mkgui_logview_prepend(win, chat_id, older_messages, more_history);
mkgui_logview_append(win, chat_id, "New live message\n");
```

`append` / `append_n` stream raw text through an inline ANSI parser:

- `ESC[<n>m` SGR sequences: color reset (0), bold font weight (1) / normal font weight (22), foreground 30-37 / 38;5;N / 38;2;R;G;B / 39, background 40-47 / 48;5;N / 48;2;R;G;B / 49, bright foreground 90-97, bright background 100-107.
- `ESC[...` other CSI sequences (cursor moves, erase) are silently stripped.
- `ESC]...BEL` (OSC, e.g. terminal title) are silently stripped.
- `\r` is dropped; `\n` commits the line. Other control bytes below 0x20 are stripped except `\t`.

The standard "Tango" 16-color palette is used for ANSI named colors. ANSI parser state (current fg/bg, half-parsed escape) persists across appends, so multi-call streaming works as expected.

`scroll_to_end` snaps to the bottom and re-arms the stick-to-end auto-follow. The view auto-follows new appends only when the user was already at the bottom; if they scrolled up to read history, new lines won't yank the view. `is_at_end` reports whether the auto-follow is currently armed.

Selection: click-drag follows visual character order, including across left-to-right and right-to-left runs. The widget retains the selected source spans, so reflow, font changes, and history loading preserve the selection. Copy emits those selected spans in logical UTF-8 source order. Ctrl+A selects all. Ctrl+C copies the selection to the system clipboard. `mkgui_logview_get_selection_text` returns the selected text into a caller-provided buffer (lines are joined with `\n`), returning the number of bytes written (excluding the terminator).

Home/End, Up/Down, and Page Up/Page Down scroll the log. End resumes following live messages. URLs beginning with `http://`, `https://`, `irc://`, or `ircs://` are detected after ANSI parsing when a line commits, cached as source spans, and underlined across wrapped rows. Release over the same link emits `MKGUI_EVENT_LOGVIEW_LINK_CLICKED`; dragging selects text without activation. `get_clicked_link` returns the complete URL, valid until the next activation, clear, setup, or destruction. The widget emits events; the application chooses how to open the URL.

Style flag `MKGUI_LOGVIEW_NOWRAP` disables word wrap; long lines clip at the right edge.

### Statusbar

```c
MKGUI_API void mkgui_statusbar_setup(struct mkgui_window *win, uint32_t id, uint32_t section_count, const int32_t *widths);
MKGUI_API void mkgui_statusbar_set(struct mkgui_window *win, uint32_t id, uint32_t section, const char *text);
MKGUI_API const char *mkgui_statusbar_get(struct mkgui_window *win, uint32_t id, uint32_t section);
MKGUI_API void mkgui_statusbar_clear(struct mkgui_window *win, uint32_t id, uint32_t section);
```

Section widths: positive = fixed pixels, negative = fill remaining space.

```c
int32_t widths[] = { -1, 150, 100 };  // 3 sections: flexible, 150px, 100px
mkgui_statusbar_setup(win, ID_SB, 3, widths);
```

### Canvas

Custom drawing widget. The callback receives the full framebuffer and must clip its direct pixel writes.

```c
typedef void (*mkgui_canvas_cb)(struct mkgui_window *win, uint32_t id, uint32_t *pixels, int32_t x, int32_t y, int32_t w, int32_t h, void *userdata);

MKGUI_API void mkgui_canvas_set_callback(struct mkgui_window *win, uint32_t id, mkgui_canvas_cb callback, void *userdata);
```

```c
MKGUI_W(MKGUI_CANVAS, ID_CANVAS, "", "", ID_PARENT, 0, 0, 0, MKGUI_CANVAS_BORDER, 0),
```

The callback receives the full window pixel buffer and the canvas rectangle. Obtain the framebuffer stride with `mkgui_get_window_size()`. Clip direct pixel writes to both the canvas rectangle and framebuffer bounds. Internal `draw_*` helpers are not exported by the shared library. `MKGUI_CANVAS_BORDER` draws the border before the callback.

Mouse wheel events over a canvas emit `MKGUI_EVENT_SCROLL` with `value` set to the wheel delta in pixels (negative = up/left, positive = down/right) and `col` indicating the wheel axis (0 = vertical, 1 = horizontal). The canvas owner decides what to do with the delta - typical use is to advance an app-managed scroll offset and mark the widget dirty.

```c
// [=]===^=[ my_draw ]==========================================================================[=]
static void my_draw(struct mkgui_window *win, uint32_t id, uint32_t *pixels, int32_t x, int32_t y, int32_t w, int32_t h, void *userdata) {
	int32_t width, height;
	mkgui_get_window_size(win, &width, &height);

	for(int32_t row = y > 0 ? y : 0; row < y + h && row < height; ++row) {
		for(int32_t col = x > 0 ? x : 0; col < x + w && col < width; ++col) {
			pixels[(size_t)row * (size_t)width + (size_t)col] = 0xff2a2a2a;

		}
	}
}

mkgui_canvas_set_callback(win, ID_CANVAS, my_draw, NULL);
```

#### Canvas input events

Canvas widgets emit `MKGUI_EVENT_CANVAS_PRESS`, `MKGUI_EVENT_CANVAS_RELEASE`, and `MKGUI_EVENT_CANVAS_MOTION`. The event fields: `value` = mouse x, `col` = mouse y, `keysym` = button number (1/2/3 for press/release, 0 for motion), `keymod` = modifier mask.

In canvas-only windows (`MKGUI_WINDOW_CANVAS`), these events are always delivered. In regular windows, canvas events fire when the canvas widget is hit-tested.

#### Canvas-only windows

Combine `MKGUI_WINDOW_UNDECORATED` and `MKGUI_WINDOW_CANVAS` to create a window where the entire surface is user-drawn with no WM decorations or mkgui chrome. This is the pattern for skinned applications (e.g. media players, visualizers):

```c
enum { ID_WIN = 1, ID_CANVAS };

struct mkgui_widget widgets[] = {
	MKGUI_W(MKGUI_WINDOW, ID_WIN, "Player", "", 0, 275, 116, 0,
			MKGUI_WINDOW_UNDECORATED | MKGUI_WINDOW_CANVAS, 0),
	MKGUI_W(MKGUI_CANVAS, ID_CANVAS, "", "", ID_WIN, 0, 0, 0, 0, 1),
};

struct mkgui_ctx *ctx = mkgui_ctx_create();
struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, 2, NULL, 0, 0);
mkgui_canvas_set_callback(win, ID_CANVAS, skin_draw, &app);
mkgui_window_move(win, 100, 100);
```

The canvas callback receives `x=0, y=0, w=window_width, h=window_height`, giving full control of every pixel. The window participates in mkgui's event loop normally; mouse/keyboard events arrive as canvas events or `MKGUI_EVENT_KEY`.

Multiple canvas-only windows work via additional `mkgui_window_create` calls with the same flags. Undecorated child windows are not set as transient-for the parent, so they appear independently in the taskbar.

Since undecorated windows have no title bar, use `mkgui_window_begin_drag` from a canvas press handler to let the WM handle single-window dragging, or use `mkgui_window_move` and `mkgui_window_get_position` for app-managed movement (required for docking or moving multiple windows in unison).

#### Non-rectangular windows (XShape)

Canvas-only windows can be given a non-rectangular shape via the X11 Shape extension (Linux) or `SetWindowRgn` (Windows). Two variants:

```c
// Polygon outline
int32_t points[] = { x0,y0, x1,y1, x2,y2, ... };
mkgui_window_set_shape(win, points, point_count);

// Mask from ARGB bitmap (pixels with alpha >= threshold are visible)
mkgui_window_set_shape_mask(win, skin_pixels, skin_w, skin_h, 128);

// Restore rectangular shape
mkgui_window_clear_shape(win);
```

`mkgui_window_set_shape` takes interleaved x,y pairs defining a polygon. `mkgui_window_set_shape_mask` scans an ARGB pixel buffer and builds the shape from spans where the alpha channel meets or exceeds `alpha_threshold`. Both use winding-rule fill. Call `mkgui_window_clear_shape` to remove the shape and return to a normal rectangle.

## Menus

Menus are built from a `MKGUI_MENU` (the bar) containing `MKGUI_MENUITEM` entries. Submenus are menu items whose parent is another menu item:

```c
MKGUI_W(MKGUI_MENU,     ID_MENU,  "",     "",             ID_WINDOW, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_MENUITEM, ID_FILE,  "File", "",             ID_MENU,   0, 0, 0, 0, 0),
MKGUI_W(MKGUI_MENUITEM, ID_OPEN,  "Open", "folder-open",  ID_FILE,   0, 0, 0, 0, 0),
MKGUI_W(MKGUI_MENUITEM, ID_SAVE,  "Save", "save", ID_FILE,   0, 0, 0, 0, 0),
MKGUI_W(MKGUI_MENUITEM, ID_SEP1,  "",     "",             ID_FILE,   0, 0, 0, MKGUI_MENUITEM_SEPARATOR, 0),
MKGUI_W(MKGUI_MENUITEM, ID_EXIT,  "Exit", "",             ID_FILE,   0, 0, 0, 0, 0),
```

`MKGUI_MENUITEM_SEPARATOR` makes the item render as a horizontal separator line. Use a dedicated menu item with an empty label and the `MKGUI_MENUITEM_SEPARATOR` flag to create visual grouping between menu entries.

Check/radio menu items:

```c
MKGUI_W(MKGUI_MENUITEM, ID_SHOW_TB, "Show Toolbar", "", ID_VIEW, 0, 0, 0, MKGUI_MENUITEM_CHECK | MKGUI_MENUITEM_CHECKED, 0),
MKGUI_W(MKGUI_MENUITEM, ID_SORT_NAME, "By Name",    "", ID_SORT, 0, 0, 0, MKGUI_MENUITEM_RADIO | MKGUI_MENUITEM_CHECKED, 0),
MKGUI_W(MKGUI_MENUITEM, ID_SORT_SIZE, "By Size",    "", ID_SORT, 0, 0, 0, MKGUI_MENUITEM_RADIO, 0),
```

Check items toggle on click. Radio items auto-uncheck siblings. Only leaf items (no children) emit `MKGUI_EVENT_MENU`.

## Toolbar

Toolbar children are `MKGUI_BUTTON` widgets:

```c
MKGUI_W(MKGUI_TOOLBAR, ID_TB,      "",     "",             ID_WINDOW, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_BUTTON,  ID_TB_NEW,  "New",  "document-add",    ID_TB,     0, 0, 0, 0, 0),
MKGUI_W(MKGUI_BUTTON,  ID_TB_OPEN, "Open", "folder-open",  ID_TB,     0, 0, 0, 0, 0),
MKGUI_W(MKGUI_BUTTON,  ID_TB_SAVE, "Save", "save", ID_TB,     0, 0, 0, 0, 0),
```

Toolbar buttons have no border when idle and show a framed hover or pressed surface during interaction. They emit `MKGUI_EVENT_CLICK`.

### Display modes

```c
MKGUI_API void mkgui_toolbar_set_mode(struct mkgui_window *win, uint32_t toolbar_id, uint32_t mode);
```

Switch between icons+text, icons only, or text only at runtime. The toolbar height adapts automatically -- text-only toolbars are shorter, icon toolbars size to the loaded icon dimensions.

```c
mkgui_toolbar_set_mode(win, ID_TB, MKGUI_TOOLBAR_ICONS_ONLY);
```

Or set the mode in the widget style at init time:

```c
MKGUI_W(MKGUI_TOOLBAR, ID_TB, "", "", ID_WINDOW, 0, 0, 0, MKGUI_TOOLBAR_ICONS_ONLY, 0),
```

### DatePicker

```c
MKGUI_API void mkgui_datepicker_set(struct mkgui_window *win, uint32_t id, int32_t year, int32_t month, int32_t day);
MKGUI_API void mkgui_datepicker_get(struct mkgui_window *win, uint32_t id, int32_t *year, int32_t *month, int32_t *day);
MKGUI_API const char *mkgui_datepicker_get_text(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_datepicker_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly);
MKGUI_API uint32_t mkgui_datepicker_get_readonly(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_today(int32_t *year, int32_t *month, int32_t *day);
```

Date picker with calendar popup. Click the dropdown arrow to open the calendar. Type directly in the text field to edit the date (YYYY-MM-DD format). Emits `MKGUI_EVENT_DATEPICKER_CHANGED`.

`mkgui_today` is a free-standing helper that fills the current local date. Any out pointer may be NULL. Useful to seed a datepicker at creation time.

### IP Input

```c
MKGUI_API void mkgui_ipinput_set(struct mkgui_window *win, uint32_t id, const char *ip_string);
MKGUI_API const char *mkgui_ipinput_get(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_ipinput_get_u32(struct mkgui_window *win, uint32_t id);
```

Four-field IPv4 address input (like Windows IP input). Each octet is a separate editable field with 0--255 validation. Tab/dot moves to the next field. `ipinput_get` returns a dotted-decimal string. `ipinput_get_u32` packs the first octet into the high eight bits, for example `192.168.1.2` becomes `0xc0a80102`. This describes the numeric value, not its native memory byte order. Emits `MKGUI_EVENT_IPINPUT_CHANGED`.

### Pathbar

```c
MKGUI_API void mkgui_pathbar_set(struct mkgui_window *win, uint32_t id, const char *path);
MKGUI_API const char *mkgui_pathbar_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_pathbar_get_segment_path(struct mkgui_window *win, uint32_t id, uint32_t seg_idx, char *out, uint32_t out_size);
```

Breadcrumb-style path bar. Click a segment to navigate to that directory (emits `MKGUI_EVENT_PATHBAR_NAV` with `ev->value` = segment index). Click the background to enter edit mode (type a path directly, Enter emits `MKGUI_EVENT_PATHBAR_SUBMIT`). `pathbar_get_segment_path` builds the full path up to and including segment `seg_idx`.

### Tabs API

```c
MKGUI_API uint32_t mkgui_tabs_get_current(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_tabs_set_current(struct mkgui_window *win, uint32_t id, uint32_t tab_id);
MKGUI_API uint32_t mkgui_tabs_get_count(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_tabs_set_text(struct mkgui_window *win, uint32_t tabs_id, uint32_t tab_id, const char *text);
MKGUI_API const char *mkgui_tabs_get_text(struct mkgui_window *win, uint32_t tabs_id, uint32_t tab_id);
```

`tabs_get_current` returns the active tab's widget ID. `tabs_set_current` switches to a tab by its widget ID. `tabs_get_count` returns the number of MKGUI_TAB children. `tabs_set_text` / `tabs_get_text` change tab labels at runtime.

## Splitters

```c
MKGUI_W(MKGUI_SPLIT_LR,   ID_SPLIT, "", "", ID_WIN, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_TREEVIEW, ID_TREE,  "", "", ID_SPLIT, 0, 0, MKGUI_REGION_LEFT, 0, 0),
MKGUI_W(MKGUI_LISTVIEW, ID_LIST,  "", "", ID_SPLIT, 0, 0, MKGUI_REGION_RIGHT, 0, 0),
```

The region flag assigns each child to a pane. The draggable divider's position is a fraction of the width for `MKGUI_SPLIT_LR` and of the height for `MKGUI_SPLIT_TB`.

```c
MKGUI_API float mkgui_split_get_ratio(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_split_set_ratio(struct mkgui_window *win, uint32_t id, float ratio);
```

`split_get_ratio` returns the current split position as a 0.0--1.0 ratio. `split_set_ratio` sets it programmatically (clamped to 0.0--1.0).

## Group box

A container that draws a thin border with a title label breaking the top edge. Children are automatically inset inside the frame (top padding accounts for the label height, sides and bottom have a small margin).

```c
MKGUI_W(MKGUI_GROUP,    ID_GRP, "Settings", "", ID_TAB1, 0, 0, MKGUI_FIXED, 0, 0),
MKGUI_W(MKGUI_COLUMN,     ID_BOX, "",         "", ID_GRP,  0, 0, 0, 0, 0),
MKGUI_W(MKGUI_INPUT,    ID_INP, "",         "", ID_BOX,  0, 0, MKGUI_FIXED, 0, 0),
MKGUI_W(MKGUI_CHECKBOX, ID_CHK, "Enable",   "", ID_BOX,  0, 0, 0, 0, 0),
```

The group insets its children inside the border. It does not stack direct children; the Column in this example arranges the controls. The group is not keyboard-focusable. A collapsible group handles header clicks; other clicks can reach its children.

### Collapsible group

Set `MKGUI_GROUP_COLLAPSIBLE` to allow a group to be collapsed/expanded by clicking the header. In a Column, a collapsible group keeps its measured content height instead of receiving vertical flex space. Add `MKGUI_GROUP_COLLAPSED` to start collapsed. When collapsed, children are hidden and the group shrinks to header height. Generates `MKGUI_EVENT_CLICK` with `value=1` when collapsed, `value=0` when expanded. Groups without `MKGUI_GROUP_COLLAPSIBLE` ignore header clicks and have no arrow indicator.

```c
MKGUI_W(MKGUI_GROUP, ID_GRP, "Advanced", "", ID_PARENT, 0, 0, 0, MKGUI_GROUP_COLLAPSIBLE, 1),
MKGUI_W(MKGUI_GROUP, ID_GRP, "Advanced", "", ID_PARENT, 0, 0, 0, MKGUI_GROUP_COLLAPSIBLE | MKGUI_GROUP_COLLAPSED, 1),
```

```c
MKGUI_API void mkgui_group_set_collapsed(struct mkgui_window *win, uint32_t id, uint32_t collapsed);
MKGUI_API uint32_t mkgui_group_get_collapsed(struct mkgui_window *win, uint32_t id);
```

## Panel

A plain container that behaves as a COLUMN. Useful for layout grouping. Children are stacked vertically.

```c
MKGUI_W(MKGUI_PANEL, ID_PANEL, "", "", ID_TAB1, 0, 0, 0, MKGUI_PANEL_BORDER | MKGUI_PANEL_SUNKEN, 0),
MKGUI_W(MKGUI_BUTTON, ID_BTN,  "OK", "", ID_PANEL, 80, 0, MKGUI_FIXED, 0, 0),
```

Flags: `MKGUI_PANEL_BORDER` draws a border, `MKGUI_PANEL_SUNKEN` darkens the background.

## Scrollbar

Standalone scrollbars are horizontal unless `MKGUI_VERTICAL` is set. Select **Vertical** in the editor's properties panel for a vertical scrollbar.

```c
MKGUI_W(MKGUI_SCROLLBAR, ID_SB, "", "", ID_TAB1, MKGUI_SCROLLBAR_W, 200, MKGUI_VERTICAL | MKGUI_FIXED, 0, 0),
```

```c
MKGUI_API void mkgui_scrollbar_setup(struct mkgui_window *win, uint32_t id, int32_t max_value, int32_t page_size);
MKGUI_API void mkgui_scrollbar_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API int32_t mkgui_scrollbar_get(struct mkgui_window *win, uint32_t id);
```

- `max_value`: total content size
- `page_size`: visible area size (determines thumb size)
- `value`: scroll position (0 to `max_value - page_size`)

Use `MKGUI_VERTICAL` flag for a vertical scrollbar. Emits `MKGUI_EVENT_SCROLL` on interaction (thumb drag, click, scroll wheel).

## Divider

A visual separator line for COLUMN/ROW containers. Draws an etched line. Horizontal by default; set `MKGUI_VERTICAL` for vertical.

```c
MKGUI_W(MKGUI_DIVIDER, ID_DIV, "", "", ID_COLUMN, 0, 0, MKGUI_FIXED, 0, 0),
```

## Image

Displays ARGB pixel data. The image is centered in the widget and scaled down to fit (never scaled up) by default.

```c
MKGUI_W(MKGUI_IMAGE, ID_IMG, "", "", ID_TAB1, 200, 200, MKGUI_FIXED, MKGUI_IMAGE_BORDER, 0),
```

```c
MKGUI_API void mkgui_image_set(struct mkgui_window *win, uint32_t id, const uint32_t *pixels, int32_t w, int32_t h);
MKGUI_API void mkgui_image_clear(struct mkgui_window *win, uint32_t id);
```

Pixels are ARGB format (alpha in bits 31-24). The widget copies the pixel data internally. Use `MKGUI_IMAGE_STRETCH` to stretch the image to fill the widget area. Use `MKGUI_IMAGE_BORDER` for a border frame.

## GL View

Embeds an OpenGL viewport. mkgui creates a native child window; the user creates their own GL context and renders to it. A visible OpenGL view keeps the toolkit animation loop active; application code performs the OpenGL drawing.

```c
MKGUI_W(MKGUI_GLVIEW, ID_GL, "", "", ID_TAB1, 0, 0, 0, MKGUI_GLVIEW_BORDER, 0),
```

```c
MKGUI_API uint32_t mkgui_glview_init(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_glview_destroy(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_glview_get_size(struct mkgui_window *win, uint32_t id, int32_t *w, int32_t *h);

// Linux (X11):
MKGUI_API Window mkgui_glview_get_x11_window(struct mkgui_window *win, uint32_t id);
MKGUI_API Display *mkgui_glview_get_x11_display(struct mkgui_window *win);

// Windows:
MKGUI_API HWND mkgui_glview_get_hwnd(struct mkgui_window *win, uint32_t id);
```

### Usage

1. Define the widget in your widget array
2. After `mkgui_window_create`, call `mkgui_glview_init` to create the native child window
3. Get the native handle and create your GL context (GLX, WGL, EGL, etc.)
4. In your render loop, make the context current, draw, and swap buffers

```c
mkgui_glview_init(win, ID_GL);

// Linux example with GLX:
Display *dpy = mkgui_glview_get_x11_display(win);
Window drawable = mkgui_glview_get_x11_window(win, ID_GL);
// ... create GLXContext with glXCreateContext / glXCreateNewContext ...

// In render loop:
glXMakeCurrent(dpy, drawable, glctx);
int32_t w, h;
mkgui_glview_get_size(win, ID_GL, &w, &h);
glViewport(0, 0, w, h);
// ... draw ...
glXSwapBuffers(dpy, drawable);
```

The application creates its own GL context and loads its GL functions for the child window independently of the toolkit renderer. The widget automatically repositions/resizes the child window when the layout changes (e.g. window resize, tab switch). Use `mkgui_now_ns()` for an animation clock. Include the native platform headers before `mkgui_glview.h` to declare the handle accessors.

## Window chrome auto-layout

When a `MKGUI_WINDOW` has menu, toolbar, statusbar, or pathbar children, the layout engine automatically positions them and reserves their space:

- **Menu** -- placed at the very top, full window width
- **Toolbar** -- placed below the menu, full window width
- **Pathbar** -- placed below the toolbar, full window width
- **Statusbar** -- placed at the very bottom, full window width
- **All other children** -- given the remaining content rectangle; use a body container to arrange them

No manual offsets are needed on chrome widgets. Simply parent them to the window with zero size/flags. The content area is computed automatically.

## Auto-layout containers

Column, Row, and Form provide the box/form layouts below; Panel shares Column placement. The container controls child placement.

### Container padding

Place a view, tab strip, or splitter directly in the window to fill the client area left by the menu, toolbar, pathbar, and statusbar. A plain COLUMN, ROW, or FORM directly inside an ordinary window pads its children once. Nested plain boxes add no padding. Groups, panels, bordered boxes, and tab pages have interior padding. Splitters provide clearance beside their dividers.

Use `MKGUI_NO_PAD` on a container to suppress its padding. A canvas window or a window with `MKGUI_NO_PAD` also suppresses the default padding of its immediate plain layout boxes. Group titles and tab frames still occupy space.

### Weight-based layout

Children in ROW/COLUMN use a weight-based distribution system. The `weight` field controls how space is allocated:

- **`MKGUI_FIXED`** flag -- Removed from flex distribution. On the parent box's main axis, use the positive size hint or measured/natural fallback. Weight is ignored. Cross-axis placement follows the Column/Row rules below.
- **`weight = 0`** (default) -- Effective weight 1 for flexible children. In a Column, single-line controls hold their natural height instead; collapsible groups are also content-sized.
- **`weight > 0`** -- Explicit flex weight, unless `MKGUI_FIXED` or a collapsible group keeps the child content-sized. A weight-2 flexible child gets twice the extra space of a weight-1 child.

For flexible children, `w`/`h` is the minimum size in the layout direction. The child gets at least that much, plus its proportional share of remaining space. When `h` is 0, the natural height (derived from font height) is used as the minimum.

Use `mkgui_set_weight(win, id, weight)` to change weight at runtime.

### Column

Stacks children vertically with a scaled 6px gap. Children fill the container width unless a positive width hint and `MKGUI_ALIGN_START/CENTER/END` select a narrower aligned rectangle. Content clips when it exceeds the container bounds. Set `MKGUI_SCROLL` to enable automatic scrollbars instead.

```c
MKGUI_W(MKGUI_COLUMN,   ID_COLUMN,  "", "", ID_TAB1, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_BUTTON, ID_BTN1,  "Fixed (28px)", "", ID_COLUMN, 0, 28, MKGUI_FIXED, 0, 0),
MKGUI_W(MKGUI_INPUT,  ID_INP1,  "",             "", ID_COLUMN, 0, 0, MKGUI_FIXED, 0, 0),
MKGUI_W(MKGUI_BUTTON, ID_BTN2,  "Flex (fills)", "", ID_COLUMN, 0, 0, 0, 0, 1),
```

### Row

Stacks children horizontally with a scaled 6px gap. Children normally fill the container height. A positive height hint can select a smaller height, and `MKGUI_ALIGN_START/CENTER/END` controls its position. Fixed single-line controls with zero height use their natural height; see [layout rules](layout.md#6-row-rules). Content clips when it exceeds the container bounds. Set `MKGUI_SCROLL` to enable automatic scrollbars instead.

```c
MKGUI_W(MKGUI_ROW,   ID_ROW, "", "", ID_TAB1, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_PANEL,  ID_LEFT, "", "", ID_ROW, 200, 0, MKGUI_FIXED, MKGUI_PANEL_BORDER, 0),
MKGUI_W(MKGUI_PANEL,  ID_MID,  "", "", ID_ROW, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_PANEL,  ID_RIGHT,"", "", ID_ROW, 150, 0, MKGUI_FIXED, MKGUI_PANEL_BORDER, 0),
```

### Form

Each pair of children forms a row with a label followed by a control. The widest label sets the label column width. Each row uses the taller font in its label/control pair plus the scaled input padding (`MKGUI_NAT_INPUT_VPAD`, 6 logical pixels). The scaled box gap separates rows.

```c
MKGUI_W(MKGUI_FORM,     ID_FORM,  "", "", ID_TAB1, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_LABEL,    ID_LBL1,  "Name:",    "", ID_FORM, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_INPUT,    ID_INP1,  "",          "", ID_FORM, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_LABEL,    ID_LBL2,  "Email:",   "", ID_FORM, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_INPUT,    ID_INP2,  "",          "", ID_FORM, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_LABEL,    ID_LBL3,  "Category:","", ID_FORM, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_DROPDOWN, ID_DRP1,  "",          "", ID_FORM, 0, 0, 0, 0, 0),
```

The widget editor automatically inserts a label when dropping a non-label widget into a FORM, ensuring the pairing is always correct. Dropping a label by itself places it in the label column.

Containers can be nested. For example, a ROW containing a COLUMN and a FORM side by side, where the COLUMN has a fixed width and the FORM flexes to fill remaining space.

## Tabs

```c
MKGUI_W(MKGUI_TABS, ID_TABS, "",         "", ID_WINDOW, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_TAB,  ID_TAB1, "General",  "", ID_TABS, 0, 0, 0, 0, 0),
MKGUI_W(MKGUI_TAB,  ID_TAB2, "Settings", "", ID_TABS, 0, 0, 0, 0, 0),

// Widgets inside tabs
MKGUI_W(MKGUI_BUTTON, ID_BTN, "OK", "", ID_TAB1, 80, 0, MKGUI_FIXED, 0, 0),
```

Only widgets parented to the active tab are visible. Animated widgets (spinners, progress bars, glviews) on inactive tabs do not consume CPU.

## Key constants

```c
MKGUI_KEY_BACKSPACE  0xFF08    MKGUI_KEY_TAB     0xFF09
MKGUI_KEY_RETURN     0xFF0D    MKGUI_KEY_ESCAPE  0xFF1B
MKGUI_KEY_DELETE     0xFFFF    MKGUI_KEY_HOME    0xFF50
MKGUI_KEY_LEFT       0xFF51    MKGUI_KEY_UP      0xFF52
MKGUI_KEY_RIGHT      0xFF53    MKGUI_KEY_DOWN    0xFF54
MKGUI_KEY_PAGE_UP    0xFF55    MKGUI_KEY_PAGE_DOWN 0xFF56
MKGUI_KEY_END        0xFF57

MKGUI_MOD_SHIFT      (1 << 0)
MKGUI_MOD_CONTROL    (1 << 2)
```

## Size constants

```c
MKGUI_ROW_HEIGHT       20    // default row height (listview, treeview, dropdown)
MKGUI_TAB_HEIGHT       26    // tab bar height
MKGUI_MENU_HEIGHT      22    // menu bar height
MKGUI_TOOLBAR_HEIGHT_DEFAULT 28  // toolbar height (adapts to icon size)
MKGUI_STATUSBAR_HEIGHT 22    // statusbar height
MKGUI_SCROLLBAR_W      14    // scrollbar width
MKGUI_SPLIT_THICK       5    // splitter handle thickness
MKGUI_BOX_GAP           6    // gap between children in layout containers
MKGUI_BOX_PAD           6    // interior padding of an outer layout box
```

## Icons

The shared Fluent catalogue supplies the same icon names on Linux and Windows.
SVGs are rasterized directly into mkgui's atlas at the current pixel size using
PlutoSVG/PlutoVG. Monochrome icons follow the theme text colour.

```c
#include "mkguiicons_names.h"
MKGUI_API void mkgui_set_icon(struct mkgui_window *win, uint32_t widget_id, const char *icon_name);
MKGUI_API void mkgui_set_treenode_icon(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *icon_name);
MKGUI_API int32_t mkgui_icon_load_svg(struct mkgui_window *win, const char *name, const char *path);
MKGUI_API int32_t mkgui_icon_add(const char *name, const uint32_t *pixels, int32_t w, int32_t h);
MKGUI_API int32_t mkgui_icon_at_size(struct mkgui_window *win, const char *name, int32_t size);
MKGUI_API uint32_t mkgui_icon_browser(struct mkgui_window *win, int32_t size, char *out_name, uint32_t name_size);
```

`mkgui_set_icon(win, id, MKICON_SAVE)` selects an icon by name. Custom SVG files
can be registered under an application-defined name with `mkgui_icon_load_svg()`;
their sources are retained for scale and theme changes. `mkgui_icon_add()` copies
custom ARGB pixels. Both registration functions return an icon index or -1 on failure. `mkgui_icon_at_size()` resolves/caches a variant at the requested pixel size and returns its index or -1. These indices are library-owned identities, not pixel-buffer pointers. Unknown widget icons use the magenta placeholder.

`mkgui_icon_browser()` opens the shared catalogue picker. It supports name and
keyword search, name groups, and style selection. It returns 1 and writes the
selected name on confirmation, or 0 on cancel. `size` is the logical preview size.

The standalone `mkguiicons.h` API exposes enumeration, size variants, metadata,
and SVG lookup. See [icons.md](icons.md) for its contract and linking instructions.

### Fonts and Unicode

Text APIs accept UTF-8. Linux uses Fontconfig for family and fallback selection, HarfBuzz for shaping, ICU for grapheme boundaries, line breaks, and bidirectional layout, and FreeType for antialiased glyph masks. Windows uses DirectWrite for layout, fallback, and antialiased glyph masks, with Uniscribe character boundaries. There is no GTK, GObject, or Pango dependency. Invalid UTF-8 is displayed as replacement characters.

Each context owns its fonts until destruction. Load a font by family, logical pixel size, and optional `MKGUI_FONT_BOLD` / `MKGUI_FONT_ITALIC` flags. `NULL` selects the system UI family; `"monospace"` selects the platform monospace family. A successful load returns a nonzero ID; failure returns zero.

```c
uint32_t mono = mkgui_font_load(ctx, "monospace", 14.0f, 0);
uint32_t heading = mkgui_font_load(ctx, NULL, 20.0f, MKGUI_FONT_BOLD);
mkgui_widget_set_font(win, ID_LOG, mono);
mkgui_widget_set_font(win, ID_HEADING, heading);
```

`mkgui_ctx_set_font(ctx, font_id)` changes the inherited UI font. A widget's `font_id` field or `mkgui_widget_set_font()` overrides that default; zero restores inheritance. `mkgui_widget_get_font()` returns the override. Changes trigger layout and redraw while preserving widget content. Sizes follow context scaling.

`mkgui_font_get_metrics(ctx, font_id, &metrics)` returns ascent, height, cell width, and whether the primary face has equal advances. Font ID zero queries the context default. Fixed text cells should use a monospace font.

Measurement, wrapping, selection, hit testing, and drawing share shaped layouts. Public cursor and selection offsets remain UTF-8 byte offsets; input cursor setters clamp to grapheme boundaries. Logview ANSI bold uses a bold face with matching measurements, and colours preserve shaping context. Glyph masks and shaped layouts are cached per font and pixel size. The `font_id` addition changes `struct mkgui_widget`; rebuild applications against the matching header and library.

On Linux, Fontconfig selects the default `sans-serif` family. `MKWIN_FONT_FILE` supplies an explicit file for that default family:

```sh
MKWIN_FONT_FILE=/path/to/font.ttf ./myapp
```

The Windows default is Segoe UI; it does not use `MKWIN_FONT_FILE`.

## Tooltips

```c
MKGUI_API void mkgui_set_tooltip(struct mkgui_window *win, uint32_t id, const char *text);
```

Sets a tooltip on any widget. The tooltip appears after a short hover delay, positioned near the cursor. Pass `NULL` to clear.

```c
mkgui_set_tooltip(win, ID_BTN_SAVE, "Save the current document");
mkgui_set_tooltip(win, ID_CANVAS, "Click to draw, right-click to erase");
```

Toolbar buttons copy their initial label as tooltip text, regardless of toolbar display mode. For other widgets, tooltips must be set explicitly -- no tooltip is shown by default.

Maximum tooltip text length is `MKGUI_MAX_TEXT - 1` bytes (127 in this release).

## Toasts and banners

Transient and persistent in-window notifications. These are purely mkgui-rendered overlays -- they do not interact with the desktop notification system (libnotify, Windows ToastNotification). Nothing appears in the OS notification center, and nothing persists after the application closes.

### Severity levels

Toasts and banners tint `widget_bg` with the severity color. Text, monochrome icons and the banner close button use the theme's `text` color.

| Severity | Icon name | Typical use |
|---|---|---|
| `MKGUI_SEVERITY_INFO` | `info` | Neutral confirmations, informational messages |
| `MKGUI_SEVERITY_SUCCESS` | `checkmark` | Successful operations ("file saved") |
| `MKGUI_SEVERITY_WARNING` | `warning` | Cautions, soft limits, recoverable issues |
| `MKGUI_SEVERITY_ERROR` | `error-circle` | Failures requiring attention |

If a severity icon cannot be resolved, the notification renders without an icon. No magenta placeholder is shown here.

### Toast

Toasts are transient corner-overlay notifications. Multiple toasts stack vertically at the bottom-right of the window. The user can click anywhere on a toast to dismiss it early; otherwise it auto-dismisses after its duration expires.

```c
MKGUI_API void mkgui_toast(struct mkgui_window *win, const char *text);
MKGUI_API void mkgui_toast_ex(struct mkgui_window *win, uint32_t severity, const char *text, uint32_t duration_ms);
MKGUI_API void mkgui_toast_clear(struct mkgui_window *win);
```

- `mkgui_toast()` -- shortcut for an INFO toast with the default 3000 ms duration.
- `mkgui_toast_ex()` -- explicit severity and duration. A `duration_ms` of `0` makes the toast persistent until the user clicks it.
- `mkgui_toast_clear()` -- dismiss all currently-active toasts immediately.

```c
mkgui_toast(win, "Files synced with remote");
mkgui_toast_ex(win, MKGUI_SEVERITY_SUCCESS, "File saved", 3000);
mkgui_toast_ex(win, MKGUI_SEVERITY_WARNING, "Disk is nearly full", 4000);
mkgui_toast_ex(win, MKGUI_SEVERITY_ERROR, "Connection lost", 0);   // persistent
```

Up to `MKGUI_MAX_TOASTS` (8) toasts are visible at once. When a new toast arrives while all slots are full, the oldest toast is evicted to make room. Text is truncated to fit the toast width (single line).

### Banner

A banner is a persistent full-width stripe at the top of the window, intended for ongoing conditions rather than transient messages ("unsaved changes", "offline mode", "trial expires in 3 days"). Only one banner per window -- setting a new one replaces any existing.

```c
MKGUI_API void mkgui_banner_set(struct mkgui_window *win, uint32_t severity, const char *text);
MKGUI_API void mkgui_banner_clear(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_banner_active(struct mkgui_window *win);
```

The banner has a close button on the right; clicking it calls `mkgui_banner_clear()` automatically. Your code can also clear it unconditionally, e.g. when the underlying condition no longer applies.

```c
mkgui_banner_set(win, MKGUI_SEVERITY_WARNING, "You have unsaved changes");
// ...later, after a save succeeds:
mkgui_banner_clear(win);
```

**Important:** the banner is an overlay. It does not participate in the layout engine, so it will occlude widgets placed against the top edge of the window while shown. If you expect to show a banner, leave top padding in your root container (e.g. a `MKGUI_SPACER` of the banner's approximate height, or start with a menubar/toolbar that is less critical if covered briefly).

### OS notifications are out of scope

mkgui does not integrate with libnotify, Windows ToastNotification, or any desktop notification center. These APIs are platform- and desktop-specific and would pull in external dependencies that the rest of mkgui avoids. If you need a tray notification that survives the application closing, use the platform API directly from your own code.

## Context menus

Build and show context menus in response to right-click events. Context menus are compact bordered popups that support icons, separators, checkable and radio items, and keyboard navigation.

### API reference

```c
MKGUI_API void mkgui_context_menu_clear(struct mkgui_window *win);
MKGUI_API void mkgui_context_menu_add(struct mkgui_window *win, uint32_t id, const char *label, const char *icon, uint32_t flags);
MKGUI_API void mkgui_context_menu_add_separator(struct mkgui_window *win);
MKGUI_API void mkgui_context_menu_show(struct mkgui_window *win);
MKGUI_API void mkgui_context_menu_show_at(struct mkgui_window *win, int32_t x, int32_t y);
```

- `mkgui_context_menu_clear()` -- Clear all items from the context menu
- `mkgui_context_menu_add()` -- Add an item. `id` is returned in `MKGUI_EVENT_CONTEXT_MENU`. `icon` is a catalogue icon name (or NULL). `flags` can include `MKGUI_DISABLED`, `MKGUI_MENUITEM_SEPARATOR`, `MKGUI_MENUITEM_CHECK`, `MKGUI_MENUITEM_RADIO`, `MKGUI_MENUITEM_CHECKED`
- `mkgui_context_menu_add_separator()` -- Shorthand for adding a separator line
- `mkgui_context_menu_show()` -- Show the menu at the last right-click position
- `mkgui_context_menu_show_at()` -- Show the menu at a specific window position

Maximum 64 items per context menu.

### Usage pattern

Context menus are built and shown in response to `MKGUI_EVENT_CONTEXT` or `MKGUI_EVENT_CONTEXT_HEADER` events:

```c
case MKGUI_EVENT_CONTEXT: {
	if(ev->id == ID_LISTVIEW1) {
		mkgui_context_menu_clear(win);
		mkgui_context_menu_add(win, 100, "Cut", "cut", 0);
		mkgui_context_menu_add(win, 101, "Copy", "copy", 0);
		mkgui_context_menu_add(win, 102, "Paste", "clipboard-paste", 0);
		mkgui_context_menu_add_separator(win);
		mkgui_context_menu_add(win, 103, "Delete", "delete", (ev->value < 0) ? MKGUI_DISABLED : 0);
		mkgui_context_menu_show(win);
	}
} break;

case MKGUI_EVENT_CONTEXT_HEADER: {
	// Right-click on column header -- ev->col has the column index
	mkgui_context_menu_clear(win);
	mkgui_context_menu_add(win, 200, "Name", NULL, MKGUI_MENUITEM_CHECK | MKGUI_MENUITEM_CHECKED);
	mkgui_context_menu_add(win, 201, "Size", NULL, MKGUI_MENUITEM_CHECK | MKGUI_MENUITEM_CHECKED);
	mkgui_context_menu_show(win);
} break;

case MKGUI_EVENT_CONTEXT_MENU: {
	// ev->id is the item id passed to mkgui_context_menu_add()
	printf("Selected context menu item: %u\n", ev->id);
} break;
```

### Enhanced CONTEXT event for views

For `MKGUI_LISTVIEW`, `MKGUI_GRIDVIEW`, `MKGUI_TREEVIEW`, and `MKGUI_ITEMVIEW`, the `MKGUI_EVENT_CONTEXT` event provides additional information:

| Widget type | `ev->value` | `ev->col` |
|---|---|---|
| `MKGUI_LISTVIEW` | row index (-1 if empty area) | column index |
| `MKGUI_GRIDVIEW` | row index (-1 if empty area) | column index |
| `MKGUI_TREEVIEW` | node id (-1 if empty area) | 0 |
| `MKGUI_ITEMVIEW` | item index (-1 if empty area) | 0 |
| Other widgets | mouse x | mouse y |

For listview and gridview, right-clicking on an unselected item selects it. Right-clicking on an already-selected item preserves the selection.

### Keyboard navigation

When a context menu is open:
- **Up/Down** arrows move between items (skipping separators and disabled items)
- **Enter/Space** activates the highlighted item
- **Escape** closes the menu

## Simple dialogs

Convenience functions for common dialog patterns. All are blocking (modal).

### Message box

```c
MKGUI_API uint32_t mkgui_dialog_message(struct mkgui_window *win, const char *title, const char *message, uint32_t icon_type, uint32_t buttons);
```

Displays a message with a stock icon and a configurable button set. Blocks until dismissed. Returns the selected button's `MKGUI_DLG_RESULT_*` value. Closing the native window returns `MKGUI_DLG_RESULT_NONE`. Escape selects Cancel or No when present; otherwise it returns None.

**Icon constants:**

| Constant | Icon |
|----------|------|
| `MKGUI_DLG_ICON_NONE` | No icon |
| `MKGUI_DLG_ICON_INFO` | `info` |
| `MKGUI_DLG_ICON_WARNING` | `warning` |
| `MKGUI_DLG_ICON_ERROR` | `error-circle` |
| `MKGUI_DLG_ICON_QUESTION` | `question-circle` |

**Button set constants:**

| Constant | Buttons |
|----------|---------|
| `MKGUI_DLG_BUTTONS_OK` | OK |
| `MKGUI_DLG_BUTTONS_OK_CANCEL` | OK, Cancel |
| `MKGUI_DLG_BUTTONS_YES_NO` | Yes, No |
| `MKGUI_DLG_BUTTONS_YES_NO_CANCEL` | Yes, No, Cancel |
| `MKGUI_DLG_BUTTONS_RETRY_CANCEL` | Retry, Cancel |

**Result constants:**

| Constant | Meaning |
|----------|---------|
| `MKGUI_DLG_RESULT_NONE` | Window closed or dismissed without a matching result button |
| `MKGUI_DLG_RESULT_OK` | OK pressed |
| `MKGUI_DLG_RESULT_CANCEL` | Cancel pressed |
| `MKGUI_DLG_RESULT_YES` | Yes pressed |
| `MKGUI_DLG_RESULT_NO` | No pressed |
| `MKGUI_DLG_RESULT_RETRY` | Retry pressed |

```c
uint32_t r = mkgui_dialog_message(win, "Save?", "Save changes before exit?",
							   MKGUI_DLG_ICON_QUESTION, MKGUI_DLG_BUTTONS_YES_NO_CANCEL);
if(r == MKGUI_DLG_RESULT_YES)    { save_and_exit(); }
if(r == MKGUI_DLG_RESULT_NO)     { exit_no_save(); }
if(r == MKGUI_DLG_RESULT_CANCEL) { /* keep editing */ }
```

### Confirm dialog

```c
MKGUI_API uint32_t mkgui_dialog_confirm(struct mkgui_window *win, const char *title, const char *message);
```

Shorthand for `mkgui_dialog_message` with `MKGUI_DLG_ICON_QUESTION` and `MKGUI_DLG_BUTTONS_YES_NO`. Returns 1 for Yes and 0 for No or cancellation.

### Input dialog

```c
MKGUI_API uint32_t mkgui_dialog_input(struct mkgui_window *win, const char *title, const char *prompt, const char *default_text, char *out, uint32_t out_size);
```

Displays a prompt label with a text input field and OK/Cancel buttons. Returns 1 if OK (text written to `out`), 0 if cancelled. `default_text` can be NULL.

```c
char name[256];
if(mkgui_dialog_input(win, "New File", "File name:", "untitled.txt", name, sizeof(name))) {
	printf("Created: %s\n", name);
}
```

### Color picker

```c
MKGUI_API uint32_t mkgui_dialog_color(struct mkgui_window *win, uint32_t initial_color, uint32_t *out_color);
```

Opens a modal color picker dialog with three modes selectable via tabs: SV square with hue bar, color wheel, and RGB sliders. Includes hex input, R/G/B spinboxes, and a preview swatch. Returns 1 if OK (selected color written to `out_color` as 0x00RRGGBB), 0 if cancelled.

```c
uint32_t color = 0;
if(mkgui_dialog_color(win, 0x3366cc, &color)) {
	printf("Selected: #%06x\n", color);
}
```

## File dialogs

mkgui includes built-in open and save file dialogs. Both are blocking (modal) -- they run a nested event loop and return when the user confirms or cancels.

### Options struct

```c
struct mkgui_file_filter {
	const char *label;                              // "Images", "Source Files"
	const char *pattern;                            // "*.png;*.jpg;*.jpeg", "*.c;*.h"
};

struct mkgui_file_dialog_opts {
	const char *start_path;                         // NULL = home directory
	const struct mkgui_file_filter *filters;        // NULL = no filters
	uint32_t filter_count;
	const char *default_name;                       // save mode only, NULL = empty
	uint32_t multi_select;                          // open mode only, 0 or 1
};
```

Zero-init opts and only set the fields you need.

### Open dialog

```c
struct mkgui_file_dialog_opts opts = {0};
opts.multi_select = 1;
uint32_t count = mkgui_dialog_open(win, &opts);
for(uint32_t i = 0; i < count; ++i) {
	printf("Selected: %s\n", mkgui_dialog_get_path(win, i));
}
```

Returns the number of selected files (0 = cancelled). Set `opts.multi_select = 1` to enable Ctrl+Click and Shift+Click selection.

### Save dialog

```c
struct mkgui_file_dialog_opts opts = {0};
opts.default_name = "untitled.txt";
struct mkgui_file_filter filters[] = {
	{ "Text files", "*.txt" },
	{ "All files",  "*" },
};
opts.filters = filters;
opts.filter_count = 2;
if(mkgui_dialog_save(win, &opts)) {
	printf("Save to: %s\n", mkgui_dialog_get_path(win, 0));
}
```

Returns 1 if the user confirmed, 0 if cancelled. If the user types a filename without an extension and a filter is active, the first extension from the active filter is appended automatically. If the target file already exists, an overwrite confirmation dialog is shown.

### Folder dialog

```c
struct mkgui_file_dialog_opts opts = {0};
opts.start_path = "/home/user/roms";
if(mkgui_dialog_folder(win, &opts)) {
	printf("Folder: %s\n", mkgui_dialog_get_path(win, 0));
}
```

Returns 1 if the user confirmed, 0 if cancelled. The list shows directories only; the filename/filter row is hidden and the confirm button reads "Select". Double-click enters a folder; the returned path is the highlighted subfolder, or the folder currently shown if none is highlighted (so "Select" with no selection picks the directory you are browsing). The `filters`, `default_name`, and `multi_select` fields are ignored in this mode. The toolbar's "New Folder" button works, letting the user create and then select a directory.

### Dialog window

Dialogs open as separate native windows with window-manager decorations. They are:
- **Resizable** -- drag the window border to see more sidebar entries or file list rows; the layout enforces its content minimum
- **Movable** -- drag the title bar to reposition, e.g. to see the main window underneath when naming a file
- **Modal** -- set as transient-for the main window; the main window does not accept input while the dialog is open
- **Parent stays alive** -- the parent window continues to repaint and animate (spinners, progress bars, GL views) while the dialog is open

The dialog window is centered on the parent window when opened.

### Dialog layout

The dialogs feature:
- Toolbar with back/forward/up navigation buttons
- Breadcrumb path bar (MKGUI_PATHBAR) showing clickable directory segments; click to navigate, click background to type a path directly
- Left sidebar with Home and existing Desktop/Documents/Downloads folders. Linux also loads GTK bookmarks and mounted volumes under `/media/` and `/mnt/`.
- File list on the right with Name, Size, and Date Modified columns (sortable by clicking headers)
- File type filter dropdown (when filters are provided)
- Show hidden files checkbox
- Scrollable file list with mouse wheel
- Double-click directories to enter them, double-click files to select and confirm
- Type-ahead search: typing while the file list is focused jumps to the first matching file (accumulating prefix, backspace to correct, escape to reset)
- Keyboard: Escape to cancel, Enter to confirm, Ctrl+L to focus path bar, Backspace to go up a directory
- Tab to cycle focus between path bar, filename input (open/save), filter dropdown, and file list

Open and Save include a filename input. Typing a relative name resolves it in the current directory; explicit paths are accepted. Typing a directory navigates into it. Save applies the selected extension to names without one and confirms overwrites. Clicking a file fills the filename input. A New Folder button creates a directory through a text-input dialog.

### API reference

```c
MKGUI_API uint32_t mkgui_dialog_open(struct mkgui_window *win, const struct mkgui_file_dialog_opts *opts);
MKGUI_API uint32_t mkgui_dialog_save(struct mkgui_window *win, const struct mkgui_file_dialog_opts *opts);
MKGUI_API uint32_t mkgui_dialog_folder(struct mkgui_window *win, const struct mkgui_file_dialog_opts *opts);
MKGUI_API const char *mkgui_dialog_get_path(struct mkgui_window *win, uint32_t index);
```

## Multi-window

mkgui supports multiple windows on a single `mkgui_ctx`. All windows share the ctx's platform connection (X11 Display / Win32 message loop), so events are routed correctly without any manual pump logic. Other windows stay visually updated (including animations) while one window is busy.

### Creating an additional window

```c
struct mkgui_window *child = mkgui_window_create(ctx, parent_win, widgets, count, "Title", 640, 480);
```

`mkgui_window_create` with a non-NULL `parent_win` creates a window that is transient-for that parent (window managers typically keep it above the parent). With `parent_win == NULL` the new window is independent. When `MKGUI_WINDOW_UNDECORATED` is set in the window style, the transient-for hint is skipped even if a parent was passed, and the window appears as an independent window in the taskbar.

Destroy every window with `mkgui_window_destroy(win)`. There is no separate "destroy child" function -- the same call handles every window. The ctx must outlive all windows on it.

### Modal windows

Modal dialogs are handled internally by the built-in dialog functions (`mkgui_dialog_message`, `mkgui_dialog_confirm`, `mkgui_dialog_input`, `mkgui_dialog_open`, `mkgui_dialog_save`). They run their own nested event loop, blocking the caller. The parent window does not receive input during a modal dialog, but continues to repaint and animate (spinners, progress bars, GL views).

### How multi-window works

All windows on a ctx share its X11 Display connection (or Win32 message thread). A global window registry maps platform window handles to their owning `mkgui_window`. Events are automatically routed to the correct window:

1. Events for the running window or its popups are processed normally
2. Events for other windows trigger expose/resize handling (keeping them visually fresh during modal dialogs)
3. Events that arrive while another window's modal loop is running are pushed to that window's deferred event queue

### API reference

```c
// Create a window on the ctx. parent==NULL: top-level; parent!=NULL: transient
// of that parent. title/w/h override the MKGUI_WINDOW widget; pass NULL/0 to
// inherit from the widget.
MKGUI_API struct mkgui_window *mkgui_window_create(struct mkgui_ctx *ctx, struct mkgui_window *parent, const struct mkgui_widget *widgets, uint32_t count, const char *title, int32_t w, int32_t h);

// Destroy a window
MKGUI_API void mkgui_window_destroy(struct mkgui_window *win);

// Register a per-window event callback (used by mkgui_ctx_run for non-primary
// windows and by mkgui_ctx_pump_others for host-owned loops).
MKGUI_API void mkgui_window_set_callback(struct mkgui_window *win, mkgui_event_cb cb, void *userdata);

// Get the owning ctx from a window (useful inside event callbacks)
MKGUI_API struct mkgui_ctx *mkgui_window_get_ctx(struct mkgui_window *win);
```

## Rendering

Default builds render widgets on the GPU and present through OpenGL. `MKGUI_RENDER=software` selects CPU drawing with OpenGL texture upload. `MKWIN_PRESENT=software` selects CPU drawing with XShm on Linux or GDI on Windows unless `MKGUI_RENDER=gpu` explicitly requests GPU rendering. A CPU canvas callback selects software drawing for its window. Applications own rendering inside GL views.

### Rendering pipeline

Widget setters invalidate the affected area. The toolkit merges nearby dirty rectangles and repaints overlapping widgets in declaration order. A value change such as `mkgui_progress_set()` reuses the computed geometry and clip bounds. Resizing a window, changing a layout input or scrolling a box updates the geometry. A full repaint requested by `mkgui_window_invalidate()` can still reuse layout.

The GPU renderer keeps the framebuffer in a texture. With persistent mapping on OpenGL 4.4+, it can also reuse commands for unchanged widgets, even during a full repaint. Small damage regions use direct command generation. `MKGUI_GL_RETAIN=0` disables command reuse while leaving damage tracking enabled. See [GPU command retention](architecture.md#gpu-command-retention) and the [benchmark modes](benchmark.md) for details.

With software presentation, Linux main windows retain one XShm image. Buffer acquisition waits for the server to finish reading that image. Windows uses a DIB section and flushes pending GDI work before reuse. Popups have separate buffers. Creation and resize require a full redraw.

### Glyph and icon storage

Glyph and icon bitmaps are stored in linear memory for cache-friendly rendering. Each glyph or icon is a contiguous block of pixels (row-major, no stride padding), and glyph entries store byte offsets into the coverage buffer, while icon entries store pixel offsets into the ARGB buffer. The blending path reads those rows sequentially. Scale changes rebuild glyph coverage and applicable rasterized icons. Theme changes refresh the themed SVG icons.

### Antialiased drawing

Software primitives blend coverage at the edges of rounded rectangles, circles, thick lines, and spinner arcs. SVG icons use PlutoVG rasterization; text uses coverage from the platform font backend. The implementations use different coverage calculations rather than one shared supersampling rule.

### Theming

The [visual design reference](design.md) defines spacing, surfaces, and widget
state conventions shared by the built-in themes.

`mkgui_ctx_create()` auto-detects light vs dark from the environment. Apps can override at runtime with `mkgui_ctx_set_theme`:

```c
// Built-in themes
MKGUI_API struct mkgui_theme default_theme(void);  // dark
MKGUI_API struct mkgui_theme light_theme(void);    // light

// Apply a theme (re-renders icons automatically)
MKGUI_API void mkgui_ctx_set_theme(struct mkgui_ctx *ctx, struct mkgui_theme theme);
```

`mkgui_ctx_create()` detects dark vs light in this order:

1. `MKGUI_THEME=light` or `MKGUI_THEME=dark` environment variable (explicit override)
2. A nonempty `GTK_THEME` selects dark if its value contains `dark` (case-insensitive), otherwise light
3. Windows registry `HKCU\...\Themes\Personalize\AppsUseLightTheme` (Win32 only)
4. Falls back to dark

Custom themes can be created by filling in a `struct mkgui_theme` manually. Both built-in themes use square corners. Group boxes use the window background and a one-pixel border.

Information and question icons use `accent`. The brightness of `bg` selects the dark or light status palette for success, warning and error. The same palette supplies the default meter zones, notification tints and dialog icons. Keyboard focus uses its amber color. Changing the theme refreshes cached dialog icons independently of ordinary widget icons.

Key theme colors (dark defaults shown):

| Field | Default | Description |
|-------|---------|-------------|
| `bg` | `#192331` | Window background |
| `widget_bg` | `#293748` | Widget fill |
| `widget_border` | `#53687e` | Widget border |
| `widget_hover` | `#354e6c` | Hover state |
| `widget_press` | `#3c5a7e` | Pressed state |
| `text` | `#e5edf7` | Primary text |
| `text_disabled` | `#98aabe` | Disabled text |
| `selection` | `#2059a7` | Selection highlight (listview, treeview) |
| `sel_text` | `#ffffff` | Selected item text |
| `input_bg` | `#101925` | Input/textarea/listview background |
| `tab_active` | `#192331` | Active tab background |
| `tab_inactive` | `#222f40` | Inactive tab background |
| `tab_hover` | `#304863` | Tab hover highlight |
| `menu_bg` | `#192331` | Popup background |
| `scrollbar_bg` | `#192331` | Scrollbar track |
| `scrollbar_thumb` | `#546a81` | Scrollbar thumb |
| `scrollbar_thumb_hover` | `#7991ac` | Scrollbar thumb on hover/drag |
| `highlight` | `#83baff` | Focus border, navigation hover, selection accents |
| `header_bg` | `#243245` | Listview column header background |
| `listview_alt` | `#15202e` | Alternating row background |
| `accent` | `#408ae1` | Accent color (spinner arc, progress bar fill, cell progress) |
| `corner_radius` | `0` | Corner radius in device pixels, zero for square corners |

## Keyboard accelerators

Bind keyboard shortcuts to widgets. When a shortcut matches, the bound widget receives an event -- `MKGUI_EVENT_MENU` for menu items, `MKGUI_EVENT_ACCEL` for everything else.

```c
MKGUI_API void mkgui_accel_add(struct mkgui_window *win, uint32_t id, uint32_t keymod, uint32_t keysym);
MKGUI_API void mkgui_accel_remove(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_accel_clear(struct mkgui_window *win);
```

Modifier flags: `MKGUI_MOD_CONTROL`, `MKGUI_MOD_SHIFT`, `MKGUI_MOD_ALT`. Combine with bitwise OR.

```c
mkgui_accel_add(win, ID_SAVE, MKGUI_MOD_CONTROL, 's');
mkgui_accel_add(win, ID_REDO, MKGUI_MOD_CONTROL | MKGUI_MOD_SHIFT, 'z');
mkgui_accel_add(win, ID_HELP, MKGUI_MOD_CONTROL, MKGUI_KEY_F1);
```

Menu items with accelerators automatically show the shortcut text right-aligned in the popup (e.g. "Ctrl+S"). No manual text formatting needed.

Accelerators dispatch after context menu keys but before Tab and Ctrl+A/C/V/X. This means app shortcuts take priority over default clipboard bindings when a text widget is focused. Key matching is case-insensitive.

Maximum 64 accelerators per window.

## Undo/redo

Input and textarea widgets support undo/redo via Ctrl+Z and Ctrl+Y (or Ctrl+Shift+Z). This is built-in and requires no setup.

Each widget maintains its own undo ring buffer (32 snapshots). All text mutations are covered: typing, backspace, delete, cut, paste, Enter (textarea), and text drag-and-drop. Consecutive single-character inserts within 500ms are coalesced into one undo step to avoid excessive snapshots during normal typing.

## Inline cell editing

Listview, treeview, gridview, and itemview support inline cell editing. The widget must opt in with the appropriate style flag:

- `MKGUI_LISTVIEW_EDITABLE` -- first column of listview
- `MKGUI_TREEVIEW_EDITABLE` -- node label in treeview
- `MKGUI_GRIDVIEW_MULTI_SELECT` enables selection, editing uses `MKGUI_EVENT_GRID_CLICK` plus programmatic `mkgui_cell_edit_begin`
- `MKGUI_ITEMVIEW_EDITABLE` -- label of itemview item

Once enabled, cell editing starts in two ways:

1. **F2** on the selected row/node/item begins editing.
2. **Slow double-click**: clicking an already-selected item a second time within a 400ms-1500ms window (longer than a normal double-click) begins editing, matching file manager rename behavior.

Click inside the cell to position the cursor or drag to select text. Enter or a click outside the cell commits the edit. Escape or scrolling cancels it. The inline editor supports Ctrl+A, Ctrl+C, Ctrl+X and Ctrl+V. On X11, middle-click inserts the primary selection at the pointer. The inline editor has no undo or redo history.

On commit, `MKGUI_EVENT_CELL_EDIT_COMMIT` fires with `ev->id` set to the widget, `ev->value` set to the row (or node id), and `ev->col` set to the column. Retrieve the new text with `mkgui_cell_edit_get_text` while the event is being handled. The application is responsible for applying the change to its backing data.

```c
MKGUI_API void mkgui_cell_edit_begin(struct mkgui_window *win, uint32_t widget_id, int32_t row, int32_t col, const char *text);
MKGUI_API void mkgui_cell_edit_cancel(struct mkgui_window *win);
MKGUI_API const char *mkgui_cell_edit_get_text(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_cell_edit_active(struct mkgui_window *win);
```

- `mkgui_cell_edit_begin` programmatically starts editing a specific cell with a pre-filled initial text. Useful for "Rename" context menu actions.
- `mkgui_cell_edit_cancel` dismisses the edit overlay without committing.
- `mkgui_cell_edit_get_text` returns the current edit buffer (valid during `MKGUI_EVENT_CELL_EDIT_COMMIT`).
- `mkgui_cell_edit_active` returns non-zero while an edit is in progress.

Only one cell edit can be active per window at a time (similar to focus).

```c
case MKGUI_EVENT_CELL_EDIT_COMMIT: {
	if(ev->id == ID_FILE_LIST) {
		const char *new_name = mkgui_cell_edit_get_text(win);
		rename_file(ev->value, new_name);
		refresh_listview();
	}
} break;
```

## File drag-and-drop

Accept file drops from the OS file manager. Opt-in per window.

```c
MKGUI_API void mkgui_drop_enable(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_drop_count(struct mkgui_window *win);
MKGUI_API const char *mkgui_drop_file(struct mkgui_window *win, uint32_t index);
```

Call `mkgui_drop_enable(win)` after creation. When files are dropped, `MKGUI_EVENT_FILE_DROP` fires with `ev->value` set to the file count. Retrieve paths with `mkgui_drop_file()`:

```c
mkgui_drop_enable(win);

// in event handler:
case MKGUI_EVENT_FILE_DROP: {
	for(uint32_t i = 0; i < mkgui_drop_count(win); ++i) {
		printf("Dropped: %s\n", mkgui_drop_file(win, i));
	}
} break;
```

Paths are owned by the window and remain valid until the next drop or window destruction. Uses XDnd v5 protocol on Linux and WM_DROPFILES on Windows. Maximum 256 files per drop.

## DPI scaling

mkgui auto-detects the display scale factor on startup:

- **Linux**: reads `Xft.dpi` from X resources, falls back to physical display DPI
- **Windows**: uses `GetDpiForWindow()` or `GetDeviceCaps(LOGPIXELSX)`

Override auto-detection with `mkgui_ctx_set_scale()` or the `MKWIN_SCALE` environment variable:

```c
MKGUI_API void mkgui_ctx_set_scale(struct mkgui_ctx *ctx, float scale);
MKGUI_API float mkgui_ctx_get_scale(struct mkgui_ctx *ctx);
```

The `MKWIN_SCALE` environment variable accepts three formats:

| Format | Example | Result |
|--------|---------|--------|
| Float | `MKWIN_SCALE=0.83` | 0.83x scale |
| Percentage | `MKWIN_SCALE=150%` | 1.5x scale |
| DPI | `MKWIN_SCALE=144dpi` | 1.5x scale (144/96) |

The environment variable takes precedence over auto-detection. Scale range is 0.5 to 4.0.

All widgets, fonts, spacing, icons, and dialog windows scale automatically. User-provided pixel values in widget definitions are scaled by the layout engine. Existing listview, gridview, and tree-table columns also follow runtime scale changes, retaining logical widths assigned by setup, setters, manual resizing, or auto-fit.

## Complete example

See [demo.c](../demo.c) for a full working application demonstrating all widget types.

## License

MIT
