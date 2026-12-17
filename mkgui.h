// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#ifndef MKGUI_H
#define MKGUI_H

#include <stddef.h>
#include <stdint.h>

#ifndef MKGUI_API
#if defined(MKGUI_STATIC)
#define MKGUI_API
#elif defined(_WIN32)
#ifdef MKGUI_LIBRARY
#define MKGUI_API __declspec(dllexport)
#else
#define MKGUI_API __declspec(dllimport)
#endif
#else
#define MKGUI_API __attribute__((visibility("default")))
#endif
#endif

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

#define MKGUI_MAX_COLS             32
#define MKGUI_MAX_TEXT             256
#define MKGUI_MAX_DROPDOWN         64
#define MKGUI_MAX_POPUPS           8
#define MKGUI_ROW_HEIGHT           20
#define MKGUI_TAB_HEIGHT           26
#define MKGUI_MENU_HEIGHT          22
#define MKGUI_SCROLLBAR_W          14
#define MKGUI_SPLIT_THICK          5
#define MKGUI_SPLIT_MIN_PX        50
#define MKGUI_BOX_GAP              6
#define MKGUI_BOX_PAD              6
#define MKGUI_ICON_SIZE            18
#define MKGUI_ICON_NAME_LEN        64
// Amount that non-text widget colors (frame, fill, border, accent) are
// blended toward the surrounding background when MKGUI_DISABLED is set.
// 0.0 = no fade (looks identical to enabled), 1.0 = invisible.
// Define this before #include "mkgui.h" to override.
#ifndef MKGUI_DISABLED_BLEND
#define MKGUI_DISABLED_BLEND       0.45f
#endif
#define MKGUI_MAX_MULTI_SEL        4096
#define MKGUI_MAX_STATUSBAR_SECTIONS 8
#define MKGUI_MAX_CTXMENU          64
#define MKGUI_PATHBAR_MAX_SEGS     64
#define MKGUI_PATHBAR_HEIGHT       24
#define MKGUI_TOOLBAR_HEIGHT_DEFAULT 28
#define MKGUI_TOOLBAR_BTN_W        28
#define MKGUI_TOOLBAR_SEP_W        8
#define MKGUI_STATUSBAR_HEIGHT     22
#define MKGUI_TAB_INSET            0
#define MKGUI_WIN_MIN_W          200
#define MKGUI_WIN_MIN_H          100

// Natural (default) widget sizes used when a leaf widget declares w or h == 0.
// All values are unscaled (100 %) pixels; sc() is applied at the use site.
#define MKGUI_NAT_INPUT_VPAD       6
#define MKGUI_NAT_BUTTON_VPAD      MKGUI_NAT_INPUT_VPAD
#define MKGUI_NAT_CHECKBOX_VPAD    MKGUI_NAT_INPUT_VPAD
#define MKGUI_NAT_LABEL_VPAD       MKGUI_NAT_INPUT_VPAD
#define MKGUI_NAT_SLIDER_H         24
#define MKGUI_NAT_PROGRESS_H       20
#define MKGUI_NAT_DIVIDER_H        6
#define MKGUI_NAT_CANVAS_H         24
#define MKGUI_NAT_BUTTON_HPAD      16
#define MKGUI_NAT_BUTTON_ICON_GAP  4
#define MKGUI_NAT_LABEL_HPAD       4
#define MKGUI_NAT_CHECKBOX_BOX_W   22
#define MKGUI_NAT_TOGGLE_BOX_W     44
#define MKGUI_NAT_DIVIDER_W        4
#define MKGUI_NAT_DEFAULT_W        40

#define MKGUI_MAX_TIMERS           8
#define MKGUI_MAX_ACCELS           64
#define MKGUI_DROP_MAX             256
#define MKGUI_PATH_MAX             4096
#define MKGUI_MAX_TOASTS           8

// Severity levels shared by toasts and banners.
#define MKGUI_SEVERITY_INFO        0
#define MKGUI_SEVERITY_SUCCESS     1
#define MKGUI_SEVERITY_WARNING     2
#define MKGUI_SEVERITY_ERROR       3

// ---------------------------------------------------------------------------
// Key constants
// ---------------------------------------------------------------------------

#define MKGUI_KEY_BACKSPACE        0xff08
#define MKGUI_KEY_TAB              0xff09
#define MKGUI_KEY_ISO_LEFT_TAB     0xfe20
#define MKGUI_KEY_RETURN           0xff0d
#define MKGUI_KEY_ESCAPE           0xff1b
#define MKGUI_KEY_SPACE            0x0020
#define MKGUI_KEY_DELETE           0xffff
#define MKGUI_KEY_HOME             0xff50
#define MKGUI_KEY_LEFT             0xff51
#define MKGUI_KEY_UP               0xff52
#define MKGUI_KEY_RIGHT            0xff53
#define MKGUI_KEY_DOWN             0xff54
#define MKGUI_KEY_PAGE_UP          0xff55
#define MKGUI_KEY_PAGE_DOWN        0xff56
#define MKGUI_KEY_END              0xff57
#define MKGUI_KEY_F1               0xffbe
#define MKGUI_KEY_F2               0xffbf

#define MKGUI_MOD_SHIFT            (1 << 0)
#define MKGUI_MOD_CONTROL          (1 << 2)
#define MKGUI_MOD_ALT              (1 << 3)

// ---------------------------------------------------------------------------
// Widget types
// ---------------------------------------------------------------------------

enum {
	MKGUI_WINDOW,
	MKGUI_BUTTON,
	MKGUI_LABEL,
	MKGUI_INPUT,
	MKGUI_CHECKBOX,
	MKGUI_DROPDOWN,
	MKGUI_SLIDER,
	MKGUI_LISTVIEW,
	MKGUI_MENU,
	MKGUI_MENUITEM,
	MKGUI_TABS,
	MKGUI_TAB,
	MKGUI_SPLIT_TB,
	MKGUI_SPLIT_LR,
	MKGUI_TREEVIEW,
	MKGUI_STATUSBAR,
	MKGUI_TOOLBAR,
	MKGUI_SPINBOX,
	MKGUI_RADIO,
	MKGUI_PROGRESS,
	MKGUI_TEXTAREA,
	MKGUI_GROUP,
	MKGUI_SPINNER,
	MKGUI_ITEMVIEW,
	MKGUI_PANEL,
	MKGUI_SCROLLBAR,
	MKGUI_IMAGE,
	MKGUI_GLVIEW,
	MKGUI_CANVAS,
	MKGUI_COLUMN,
	MKGUI_ROW,
	MKGUI_FORM,
	MKGUI_SPACER,
	MKGUI_PATHBAR,
	MKGUI_IPINPUT,
	MKGUI_TOGGLE,
	MKGUI_COMBOBOX,
	MKGUI_DATEPICKER,
	MKGUI_GRIDVIEW,
	MKGUI_RICHLIST,
	MKGUI_METER,
	MKGUI_DIVIDER,
	MKGUI_LOGVIEW,
	MKGUI_TREELIST,
	MKGUI_WIDGET_COUNT,
};

// ---------------------------------------------------------------------------
// Universal flags (stored in 'flags' field, apply to any widget)
// ---------------------------------------------------------------------------

#define MKGUI_REGION_TOP           (1u << 4)
#define MKGUI_REGION_BOTTOM        (1u << 5)
#define MKGUI_REGION_LEFT          (1u << 6)
#define MKGUI_REGION_RIGHT         (1u << 7)
#define MKGUI_HIDDEN               (1u << 8)
#define MKGUI_DISABLED             (1u << 9)
#define MKGUI_SCROLL               (1u << 10)
#define MKGUI_NO_PAD               (1u << 11) // Disable container padding or split-divider clearance.
#define MKGUI_ALIGN_START          (1u << 12)
#define MKGUI_ALIGN_CENTER         (2u << 12)
#define MKGUI_ALIGN_END            (3u << 12)
#define MKGUI_ALIGN_MASK           (3u << 12)
#define MKGUI_FIXED                (1u << 14)
#define MKGUI_VERTICAL             (1u << 15)

// ---------------------------------------------------------------------------
// Widget style flags (stored in 'style' field, per-widget-type)
// Each widget type has its own flag namespace starting at bit 0.
// ---------------------------------------------------------------------------

// Treeview node text style (mkgui_treeview_set_node_style).
#define MKGUI_TREEVIEW_NODE_BOLD       (1u << 0)

// -- Checkbox --
#define MKGUI_CHECKBOX_CHECKED         (1u << 0)

// -- Radio --
#define MKGUI_RADIO_CHECKED            (1u << 0)

// -- Toggle --
#define MKGUI_TOGGLE_CHECKED           (1u << 0)

// -- Button --
#define MKGUI_BUTTON_CHECKED           (1u << 0)
#define MKGUI_BUTTON_SEPARATOR         (1u << 1)

// -- Input --
#define MKGUI_INPUT_PASSWORD           (1u << 0)
#define MKGUI_INPUT_READONLY           (1u << 1)
#define MKGUI_INPUT_NUMERIC            (1u << 2)

// -- Textarea --
#define MKGUI_TEXTAREA_READONLY        (1u << 0)

// -- Logview --
#define MKGUI_LOGVIEW_NOWRAP           (1u << 0)

// -- Datepicker --
#define MKGUI_DATEPICKER_READONLY      (1u << 0)

// -- Menu item / context menu --
#define MKGUI_MENUITEM_SEPARATOR       (1u << 0)
#define MKGUI_MENUITEM_CHECK           (1u << 1)
#define MKGUI_MENUITEM_RADIO           (1u << 2)
#define MKGUI_MENUITEM_CHECKED         (1u << 3)

// -- Panel --
#define MKGUI_PANEL_BORDER             (1u << 0)
#define MKGUI_PANEL_SUNKEN             (1u << 1)

// Column / Row / Form
#define MKGUI_COLUMN_BORDER            (1u << 0)
#define MKGUI_ROW_BORDER               (1u << 0)
#define MKGUI_FORM_BORDER              (1u << 0)

// -- Canvas --
#define MKGUI_CANVAS_BORDER            (1u << 0)
#define MKGUI_CANVAS_SUNKEN            (1u << 1)

// -- GLView --
#define MKGUI_GLVIEW_BORDER            (1u << 0)

// -- Image --
#define MKGUI_IMAGE_BORDER             (1u << 0)
#define MKGUI_IMAGE_STRETCH            (1u << 1)

// -- Slider --
#define MKGUI_SLIDER_MIXER             (1u << 0)

// -- Meter --
#define MKGUI_METER_TEXT               (1u << 0)

// -- Tab --
#define MKGUI_TAB_CLOSABLE             (1u << 0)

// -- Listview / Gridview / Treeview --
#define MKGUI_LISTVIEW_MULTI_SELECT    (1u << 0)
#define MKGUI_LISTVIEW_EDITABLE        (1u << 1)
#define MKGUI_GRIDVIEW_MULTI_SELECT    (1u << 0)
#define MKGUI_TREEVIEW_MULTI_SELECT    (1u << 0)
#define MKGUI_TREEVIEW_EDITABLE        (1u << 1)
#define MKGUI_TREELIST_MULTI_SELECT    (1u << 0)
/* Retain the scroll offset through updates and sorting instead of following
 * the visible top node. Explicit scrolling and viewport clamping still apply.
 */
#define MKGUI_TREELIST_FIXED_SCROLL    (1u << 1)
#define MKGUI_ITEMVIEW_EDITABLE        (1u << 0)

// -- Label --
#define MKGUI_LABEL_TRUNCATE           (1u << 0)
#define MKGUI_LABEL_LINK               (1u << 1)
#define MKGUI_LABEL_WRAP               (1u << 2)

// -- Toolbar --
#define MKGUI_TOOLBAR_ICONS_TEXT       0
#define MKGUI_TOOLBAR_ICONS_ONLY       (1u << 0)
#define MKGUI_TOOLBAR_TEXT_ONLY        (2u << 0)
#define MKGUI_TOOLBAR_MODE_MASK        (3u << 0)

// -- Group --
#define MKGUI_GROUP_COLLAPSIBLE        (1u << 0)
#define MKGUI_GROUP_COLLAPSED          (1u << 1)

// -- Progress --
#define MKGUI_PROGRESS_SHIMMER         (1u << 0)

// -- Window --
#define MKGUI_WINDOW_HIDDEN            (1u << 0)
#define MKGUI_WINDOW_HIDE_ON_CLOSE     (1u << 1)
#define MKGUI_WINDOW_UNDECORATED       (1u << 2)
#define MKGUI_WINDOW_CANVAS            (1u << 3)

// ---------------------------------------------------------------------------
// Event types
// ---------------------------------------------------------------------------

enum {
	MKGUI_EVENT_NONE,
	MKGUI_EVENT_CLICK,
	MKGUI_EVENT_MENU,
	MKGUI_EVENT_TAB_CHANGED,
	MKGUI_EVENT_LISTVIEW_SORT,
	MKGUI_EVENT_LISTVIEW_COL_REORDER,
	MKGUI_EVENT_LISTVIEW_SELECT,
	MKGUI_EVENT_LISTVIEW_DBLCLICK,
	MKGUI_EVENT_LISTVIEW_REORDER,
	MKGUI_EVENT_INPUT_CHANGED,
	MKGUI_EVENT_CHECKBOX_CHANGED,
	MKGUI_EVENT_DROPDOWN_CHANGED,
	MKGUI_EVENT_SLIDER_CHANGED,
	MKGUI_EVENT_SPLIT_MOVED,
	MKGUI_EVENT_TREEVIEW_SELECT,
	MKGUI_EVENT_TREEVIEW_EXPAND,
	MKGUI_EVENT_TREEVIEW_COLLAPSE,
	MKGUI_EVENT_TREEVIEW_MOVE,
	MKGUI_EVENT_SPINBOX_CHANGED,
	MKGUI_EVENT_RADIO_CHANGED,
	MKGUI_EVENT_TEXTAREA_CHANGED,
	MKGUI_EVENT_KEY,
	MKGUI_EVENT_CLOSE,
	MKGUI_EVENT_RESIZE,
	MKGUI_EVENT_ITEMVIEW_SELECT,
	MKGUI_EVENT_ITEMVIEW_DBLCLICK,
	MKGUI_EVENT_SCROLL,
	MKGUI_EVENT_CONTEXT,
	MKGUI_EVENT_INPUT_SUBMIT,
	MKGUI_EVENT_FOCUS,
	MKGUI_EVENT_UNFOCUS,
	MKGUI_EVENT_HOVER_ENTER,
	MKGUI_EVENT_HOVER_LEAVE,
	MKGUI_EVENT_SLIDER_START,
	MKGUI_EVENT_SLIDER_END,
	MKGUI_EVENT_TREEVIEW_DBLCLICK,
	MKGUI_EVENT_TEXTAREA_CURSOR,
	MKGUI_EVENT_DRAG_START,
	MKGUI_EVENT_DRAG_END,
	MKGUI_EVENT_TAB_CLOSE,
	MKGUI_EVENT_PATHBAR_NAV,
	MKGUI_EVENT_PATHBAR_SUBMIT,
	MKGUI_EVENT_IPINPUT_CHANGED,
	MKGUI_EVENT_TOGGLE_CHANGED,
	MKGUI_EVENT_COMBOBOX_CHANGED,
	MKGUI_EVENT_COMBOBOX_SUBMIT,
	MKGUI_EVENT_DATEPICKER_CHANGED,
	MKGUI_EVENT_GRID_CLICK,
	MKGUI_EVENT_GRID_CHECK,
	MKGUI_EVENT_GRIDVIEW_SELECT,
	MKGUI_EVENT_GRIDVIEW_REORDER,
	MKGUI_EVENT_RICHLIST_SELECT,
	MKGUI_EVENT_RICHLIST_DBLCLICK,
	MKGUI_EVENT_CONTEXT_HEADER,
	MKGUI_EVENT_CONTEXT_MENU,
	MKGUI_EVENT_TIMER,
	MKGUI_EVENT_ACCEL,
	MKGUI_EVENT_FILE_DROP,
	MKGUI_EVENT_CELL_EDIT_COMMIT,
	MKGUI_EVENT_CANVAS_PRESS,
	MKGUI_EVENT_CANVAS_RELEASE,
	MKGUI_EVENT_CANVAS_MOTION,
	MKGUI_EVENT_LOGVIEW_LINE_CLICKED,
	MKGUI_EVENT_TREELIST_SELECT,
	MKGUI_EVENT_TREELIST_DBLCLICK,
	MKGUI_EVENT_TREELIST_EXPAND,
	MKGUI_EVENT_TREELIST_COLLAPSE,
	MKGUI_EVENT_TREELIST_SORT,
	MKGUI_EVENT_TREELIST_COL_REORDER,
	MKGUI_EVENT_LOGVIEW_HISTORY_REQUEST,
	MKGUI_EVENT_LOGVIEW_LINK_CLICKED,
};

// ---------------------------------------------------------------------------
// Cell / view mode enums
// ---------------------------------------------------------------------------

enum {
	MKGUI_CELL_TEXT,
	MKGUI_CELL_PROGRESS,
	MKGUI_CELL_ICON_TEXT,
	MKGUI_CELL_SIZE,
	MKGUI_CELL_DATE,
	MKGUI_CELL_CHECKBOX,
};

enum {
	MKGUI_GRID_TEXT,
	MKGUI_GRID_CHECK,
	MKGUI_GRID_CHECK_TEXT,
};

enum {
	MKGUI_VIEW_ICON,
	MKGUI_VIEW_THUMBNAIL,
	MKGUI_VIEW_COMPACT,
	MKGUI_VIEW_DETAIL,
};

// ---------------------------------------------------------------------------
// Dialog constants
// ---------------------------------------------------------------------------

#define MKGUI_DLG_ICON_NONE              0
#define MKGUI_DLG_ICON_INFO              1
#define MKGUI_DLG_ICON_WARNING           2
#define MKGUI_DLG_ICON_ERROR             3
#define MKGUI_DLG_ICON_QUESTION          4

#define MKGUI_DLG_BUTTONS_OK             0
#define MKGUI_DLG_BUTTONS_OK_CANCEL      1
#define MKGUI_DLG_BUTTONS_YES_NO         2
#define MKGUI_DLG_BUTTONS_YES_NO_CANCEL  3
#define MKGUI_DLG_BUTTONS_RETRY_CANCEL   4

#define MKGUI_DLG_RESULT_NONE            0
#define MKGUI_DLG_RESULT_OK              1
#define MKGUI_DLG_RESULT_CANCEL          2
#define MKGUI_DLG_RESULT_YES             3
#define MKGUI_DLG_RESULT_NO              4
#define MKGUI_DLG_RESULT_RETRY           5

// ---------------------------------------------------------------------------
// Public types
// ---------------------------------------------------------------------------

struct mkgui_widget {
	uint32_t type;
	uint32_t id;
	uint32_t parent_id;
	int32_t w, h;
	uint32_t flags;
	uint32_t style;
	uint32_t weight;
	int32_t margin_l, margin_r, margin_t, margin_b;
	int32_t label_tw;
	char label[MKGUI_MAX_TEXT];
	char icon[MKGUI_ICON_NAME_LEN];
	uint32_t font_id;
};

// Positional initializer: type, id, label, icon, parent_id, w, h, flags, style, weight
#define MKGUI_W(t, i, lbl, ico, pid, ww, hh, fl, st, wt) \
	{ .type = (t), .id = (i), .parent_id = (pid), .w = (ww), .h = (hh), .flags = (fl), .style = (st), .weight = (wt), .label = lbl, .icon = ico }

struct mkgui_event {
	uint32_t type;
	uint32_t id;
	int32_t value;
	int32_t col;
	uint32_t keysym;
	uint32_t keymod;
};

struct mkgui_column {
	char label[MKGUI_MAX_TEXT];
	int32_t width;
	uint32_t cell_type;
};

#define MKGUI_CELL_ALIGN_DEFAULT 0
#define MKGUI_CELL_ALIGN_LEFT    1
#define MKGUI_CELL_ALIGN_CENTER  2
#define MKGUI_CELL_ALIGN_RIGHT   3
#define MKGUI_CELL_ROW           UINT32_MAX

struct mkgui_cell_style {
	uint32_t text_color;
	uint32_t background;
};

struct mkgui_meter_segment {
	uint32_t value;
	uint32_t color;
};

struct mkgui_grid_column {
	char label[MKGUI_MAX_TEXT];
	int32_t width;
	uint32_t col_type;
};

struct mkgui_theme {
	uint32_t bg;
	uint32_t widget_bg;
	uint32_t widget_border;
	uint32_t widget_hover;
	uint32_t widget_press;
	uint32_t text;
	uint32_t text_disabled;
	uint32_t selection;
	uint32_t sel_text;
	uint32_t input_bg;
	uint32_t tab_active;
	uint32_t tab_inactive;
	uint32_t tab_hover;
	uint32_t menu_bg;
	uint32_t scrollbar_bg;
	uint32_t scrollbar_thumb;
	uint32_t scrollbar_thumb_hover;
	uint32_t highlight;
	uint32_t header_bg;
	uint32_t listview_alt;
	uint32_t accent;
	int32_t corner_radius;
};

struct mkgui_file_filter {
	const char *label;
	const char *pattern;
};

struct mkgui_file_dialog_opts {
	const char *start_path;
	const struct mkgui_file_filter *filters;
	uint32_t filter_count;
	const char *default_name;
	uint32_t multi_select;
};

struct mkgui_richlist_row {
	char title[MKGUI_MAX_TEXT];
	char subtitle[MKGUI_MAX_TEXT];
	char right_text[64];
	uint32_t *thumbnail;
	int32_t thumb_w, thumb_h;
};

struct mkgui_icon_size {
	uint32_t *pixels;
	int32_t w, h;
};

// Opaque types
struct mkgui_ctx;
struct mkgui_window;

// ---------------------------------------------------------------------------
// Callback typedefs
// ---------------------------------------------------------------------------

typedef void (*mkgui_render_cb)(struct mkgui_window *win, void *userdata);
typedef void (*mkgui_row_cb)(uint32_t row, uint32_t col, char *buf, uint32_t buf_size, void *userdata);
typedef const char *(*mkgui_cell_text_cb)(uint32_t row, uint32_t col, void *userdata);
typedef void (*mkgui_cell_style_cb)(uint32_t row, uint32_t col, struct mkgui_cell_style *style, void *userdata);
typedef int32_t (*mkgui_treelist_compare_cb)(uint32_t first_node, uint32_t second_node, uint32_t col, void *userdata);
typedef void (*mkgui_grid_cell_cb)(uint32_t row, uint32_t col, char *buf, uint32_t buf_size, void *userdata);
typedef void (*mkgui_richlist_cb)(uint32_t row, struct mkgui_richlist_row *out, void *userdata);
typedef void (*mkgui_itemview_label_cb)(uint32_t item, char *buf, uint32_t buf_size, void *userdata);
typedef void (*mkgui_itemview_icon_cb)(uint32_t item, char *buf, uint32_t buf_size, void *userdata);
typedef void (*mkgui_thumbnail_cb)(uint32_t item, uint32_t *pixels, int32_t w, int32_t h, void *userdata);
typedef void (*mkgui_canvas_cb)(struct mkgui_window *win, uint32_t id, uint32_t *pixels, int32_t x, int32_t y, int32_t w, int32_t h, void *userdata);
typedef void (*mkgui_timer_cb)(struct mkgui_window *win, uint32_t timer_id, void *userdata);
typedef void (*mkgui_event_cb)(struct mkgui_window *win, struct mkgui_event *ev, void *userdata);

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

// Application context: one per process, owns app-wide state (theme, scale,
// app class, window registry, quit flag). Created before any window.
MKGUI_API struct mkgui_ctx *mkgui_ctx_create(void);
MKGUI_API void mkgui_ctx_destroy(struct mkgui_ctx *ctx);
MKGUI_API void mkgui_ctx_set_app_class(struct mkgui_ctx *ctx, const char *app_class);

#define MKGUI_FONT_BOLD       (1u << 0)
#define MKGUI_FONT_ITALIC     (1u << 1)

struct mkgui_font_metrics {
	int32_t ascent;
	int32_t height;
	int32_t cell_width;
	uint32_t monospaced;
};

/* Fonts are owned by ctx until its destruction. family is a UTF-8 family name,
 * or NULL for the system UI font; "monospace" selects the platform monospace
 * family. size is in logical pixels and follows context scaling. Zero denotes
 * the context default when assigning a widget font. Returns zero on failure.
 */
MKGUI_API uint32_t mkgui_font_load(struct mkgui_ctx *ctx, const char *family, float size, uint32_t flags);
MKGUI_API uint32_t mkgui_font_get_metrics(struct mkgui_ctx *ctx, uint32_t font_id, struct mkgui_font_metrics *metrics);
MKGUI_API uint32_t mkgui_ctx_set_font(struct mkgui_ctx *ctx, uint32_t font_id);
MKGUI_API uint32_t mkgui_widget_set_font(struct mkgui_window *win, uint32_t id, uint32_t font_id);
MKGUI_API uint32_t mkgui_widget_get_font(struct mkgui_window *win, uint32_t id);

// Window lifecycle. parent==NULL creates a top-level window; parent!=NULL
// creates a transient/dialog window of that parent (shares display, sets
// X11 transient_for / WS_POPUP). title/w/h override the MKGUI_WINDOW widget
// in the array; pass NULL/0 to inherit from the widget.
MKGUI_API struct mkgui_window *mkgui_window_create(struct mkgui_ctx *ctx, struct mkgui_window *parent, const struct mkgui_widget *widgets, uint32_t count, const char *title, int32_t w, int32_t h);
MKGUI_API void mkgui_window_destroy(struct mkgui_window *win);
MKGUI_API void mkgui_window_set_instance(struct mkgui_window *win, const char *instance);
MKGUI_API void mkgui_window_set_icon(struct mkgui_window *win, const struct mkgui_icon_size *sizes, uint32_t count);
MKGUI_API void mkgui_window_set_title(struct mkgui_window *win, const char *title);
MKGUI_API void mkgui_window_set_callback(struct mkgui_window *win, mkgui_event_cb cb, void *userdata);
MKGUI_API struct mkgui_ctx *mkgui_window_get_ctx(struct mkgui_window *win);

// Ctx-level loop control. mkgui_ctx_run loops until mkgui_ctx_quit is
// called OR the primary window closes OR no window is visible.
MKGUI_API void mkgui_ctx_run(struct mkgui_ctx *ctx, mkgui_event_cb cb, void *userdata);
MKGUI_API void mkgui_ctx_quit(struct mkgui_ctx *ctx);
MKGUI_API void mkgui_ctx_set_quit(struct mkgui_ctx *ctx, uint32_t value);
MKGUI_API void mkgui_ctx_pump_others(struct mkgui_ctx *ctx);

// Destroy every non-primary window flagged by mkgui_window_close, at a point
// where nothing is polling a window. mkgui_ctx_run calls this at the top of its
// loop; host-owned loops call it once per iteration outside their polls.
MKGUI_API void mkgui_ctx_reap_closed(struct mkgui_ctx *ctx);

// Per-window close flag. Default behavior on X close button auto-sets to 1.
// App can cancel by calling mkgui_window_set_close(win, 0) from the
// MKGUI_EVENT_CLOSE handler.
MKGUI_API void mkgui_window_set_close(struct mkgui_window *win, uint32_t value);
MKGUI_API uint32_t mkgui_window_should_close(struct mkgui_window *win);

// Request deferred destruction of a window. Safe to call from inside the
// window's own event or timer callback (unlike mkgui_window_destroy, which
// frees immediately). The window is destroyed later by mkgui_ctx_reap_closed.
// Flagging the primary window ends mkgui_ctx_run.
MKGUI_API void mkgui_window_close(struct mkgui_window *win);

// Write len bytes of UTF-8 text without an embedded NUL. Returns one on success.
MKGUI_API uint32_t mkgui_clipboard_set(struct mkgui_window *win, const char *text, uint32_t len);
// Read UTF-8 text, or NULL if unavailable. The window owns the NUL-terminated
// result until its next clipboard read or destruction. An optional out_len
// receives the byte length excluding the terminator, or zero on failure.
MKGUI_API const char *mkgui_clipboard_get(struct mkgui_window *win, uint32_t *out_len);

// Host-owned main loop. The host calls mkgui_window_poll() to drain queued
// events from a specific window (non-blocking) and mkgui_ctx_wait_until()
// to block until the next wake (event on any window, animation step,
// tooltip/toast deadline, or the caller's deadline). This is what
// mkgui_ctx_run uses internally; expose it for hosts that need their own
// pacing (game loops, custom timers, integration with another event
// source). Multi-window apps poll each window they own:
//
//   uint64_t next_tick = mkgui_now_ns() + interval_ns;
//   while(!mkgui_ctx_should_quit(ctx)) {
//      struct mkgui_event ev;
//      while(mkgui_window_poll(primary, &ev)) { ... }
//      // poll secondary windows too, if any
//      uint64_t now = mkgui_now_ns();
//      if(now >= next_tick) {
//         // host work
//         next_tick += interval_ns;
//         if(next_tick <= now) { next_tick = now + interval_ns; }
//      }
//      mkgui_ctx_wait_until(ctx, next_tick);
//   }
MKGUI_API uint32_t mkgui_window_poll(struct mkgui_window *win, struct mkgui_event *ev);
MKGUI_API void     mkgui_ctx_wait_until(struct mkgui_ctx *ctx, uint64_t deadline_ns);
MKGUI_API void     mkgui_ctx_wait(struct mkgui_ctx *ctx);
MKGUI_API uint32_t mkgui_ctx_should_quit(struct mkgui_ctx *ctx);
MKGUI_API uint64_t mkgui_now_ns(void);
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
// interval_ns must be nonzero. A NULL callback emits MKGUI_EVENT_TIMER with
// the timer ID; a non-NULL callback runs during event processing. Returns
// zero if the timer cannot be created.
MKGUI_API uint32_t mkgui_window_add_timer(struct mkgui_window *win, uint64_t interval_ns, mkgui_timer_cb cb, void *userdata);
MKGUI_API void mkgui_window_remove_timer(struct mkgui_window *win, uint32_t timer_id);

// ---------------------------------------------------------------------------
// Widget management
// ---------------------------------------------------------------------------

MKGUI_API uint32_t mkgui_widget_add(struct mkgui_window *win, struct mkgui_widget w, uint32_t after_id);
MKGUI_API uint32_t mkgui_widget_remove(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Base widget properties
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_set_enabled(struct mkgui_window *win, uint32_t id, uint32_t enabled);
MKGUI_API uint32_t mkgui_get_enabled(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_set_visible(struct mkgui_window *win, uint32_t id, uint32_t visible);
MKGUI_API uint32_t mkgui_get_visible(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_is_shown(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_set_focus(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_has_focus(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_get_geometry(struct mkgui_window *win, uint32_t id, int32_t *x, int32_t *y, int32_t *w, int32_t *h);
MKGUI_API void mkgui_get_min_size(struct mkgui_window *win, int32_t *out_w, int32_t *out_h);
MKGUI_API void mkgui_get_window_size(struct mkgui_window *win, int32_t *out_w, int32_t *out_h);
MKGUI_API double mkgui_get_anim_time(struct mkgui_window *win);
MKGUI_API void mkgui_set_flags(struct mkgui_window *win, uint32_t id, uint32_t flags);
MKGUI_API uint32_t mkgui_get_flags(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Theme
// ---------------------------------------------------------------------------

MKGUI_API struct mkgui_theme default_theme(void);
MKGUI_API struct mkgui_theme light_theme(void);
MKGUI_API void mkgui_ctx_set_theme(struct mkgui_ctx *ctx, struct mkgui_theme theme);
MKGUI_API void mkgui_ctx_set_scale(struct mkgui_ctx *ctx, float scale);
MKGUI_API float mkgui_ctx_get_scale(struct mkgui_ctx *ctx);
MKGUI_API void mkgui_set_weight(struct mkgui_window *win, uint32_t id, uint32_t weight);
MKGUI_API void mkgui_toolbar_set_mode(struct mkgui_window *win, uint32_t toolbar_id, uint32_t mode);

// ---------------------------------------------------------------------------
// Tooltip
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_set_tooltip(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_get_tooltip(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Toast and banner
// ---------------------------------------------------------------------------

// Toast: transient corner overlay. Multiple toasts stack at the bottom-right
// of the window. Click anywhere on a toast to dismiss it early. Toasts auto-
// dismiss after duration_ms; a duration of 0 means persistent until clicked.
// The severity controls the background colour and the icon name resolved
// against the shared icon catalogue (info, checkmark,
// warning, error-circle). If a severity icon cannot be resolved, the
// text is drawn without an icon. mkgui_toast is equivalent to mkgui_toast_ex
// with severity INFO and a default duration.
MKGUI_API void mkgui_toast(struct mkgui_window *win, const char *text);
MKGUI_API void mkgui_toast_ex(struct mkgui_window *win, uint32_t severity, const char *text, uint32_t duration_ms);
MKGUI_API void mkgui_toast_clear(struct mkgui_window *win);

// Banner: persistent full-width overlay stripe at the top of the window.
// Only one banner per context; setting a new one replaces any existing.
// The user can dismiss the banner by clicking the close button on the right,
// or your code can call mkgui_banner_clear. The banner overlays the top of
// the window; widgets placed against the top edge will be occluded while a
// banner is shown -- add top padding to your root container if needed.
MKGUI_API void mkgui_banner_set(struct mkgui_window *win, uint32_t severity, const char *text);
MKGUI_API void mkgui_banner_clear(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_banner_active(struct mkgui_window *win);

// ---------------------------------------------------------------------------
// Icon
// ---------------------------------------------------------------------------

// Icon storage grows on demand. Names must fit MKGUI_ICON_NAME_LEN including
// the terminator. Both loaders return -1 on failure and preserve an existing
// entry when replacement allocation or rasterization fails.
MKGUI_API int32_t mkgui_icon_add(const char *name, const uint32_t *pixels, int32_t w, int32_t h);
MKGUI_API int32_t mkgui_icon_load_svg(struct mkgui_window *win, const char *name, const char *path);
// Return an icon index for (name, size), rasterising from the cached SVG
// source or the shared mkguiicons catalogue if needed. Use
// this when drawing at a size other than the default widget icon size, e.g. the
// itemview in icon mode, file dialog thumbnails, or a custom gallery
// widget. Returns -1 if no variant can be produced.
MKGUI_API int32_t mkgui_icon_at_size(struct mkgui_window *win, const char *name, int32_t size);
MKGUI_API void mkgui_set_icon(struct mkgui_window *win, uint32_t widget_id, const char *icon_name);
MKGUI_API void mkgui_set_treenode_icon(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, const char *icon_name);
MKGUI_API uint32_t mkgui_icon_browser(struct mkgui_window *win, int32_t size, char *out_name, uint32_t name_size);

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_button_set_text(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_button_get_text(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Label
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_label_set(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_label_get(struct mkgui_window *win, uint32_t id);

MKGUI_API void mkgui_group_set_collapsed(struct mkgui_window *win, uint32_t id, uint32_t collapsed);
MKGUI_API uint32_t mkgui_group_get_collapsed(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Checkbox
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_checkbox_set(struct mkgui_window *win, uint32_t id, uint32_t checked);
MKGUI_API uint32_t mkgui_checkbox_get(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Radio
// ---------------------------------------------------------------------------

MKGUI_API uint32_t mkgui_radio_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_radio_set(struct mkgui_window *win, uint32_t id, uint32_t checked);

// ---------------------------------------------------------------------------
// Dropdown
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_dropdown_setup(struct mkgui_window *win, uint32_t id, const char *const *items, uint32_t count);
MKGUI_API int32_t mkgui_dropdown_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_dropdown_set(struct mkgui_window *win, uint32_t id, int32_t index);
MKGUI_API const char *mkgui_dropdown_get_text(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_dropdown_get_count(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_dropdown_get_item_text(struct mkgui_window *win, uint32_t id, uint32_t index);
MKGUI_API void mkgui_dropdown_add(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_dropdown_remove(struct mkgui_window *win, uint32_t id, uint32_t index);
MKGUI_API void mkgui_dropdown_clear(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// ComboBox
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Slider
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_slider_setup(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val, int32_t value);
MKGUI_API int32_t mkgui_slider_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_slider_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API void mkgui_slider_get_range(struct mkgui_window *win, uint32_t id, int32_t *min_val, int32_t *max_val);
MKGUI_API void mkgui_slider_set_range(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val);
MKGUI_API void mkgui_slider_set_meter(struct mkgui_window *win, uint32_t id, float pre, float post, uint32_t pre_color, uint32_t post_color);

// ---------------------------------------------------------------------------
// Spinbox
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_spinbox_setup(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val, int32_t value, int32_t step);
MKGUI_API void mkgui_spinbox_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API int32_t mkgui_spinbox_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_spinbox_set_range(struct mkgui_window *win, uint32_t id, int32_t min_val, int32_t max_val);
MKGUI_API void mkgui_spinbox_get_range(struct mkgui_window *win, uint32_t id, int32_t *min_val, int32_t *max_val);
MKGUI_API void mkgui_spinbox_set_step(struct mkgui_window *win, uint32_t id, int32_t step);

// ---------------------------------------------------------------------------
// Scrollbar
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_scrollbar_setup(struct mkgui_window *win, uint32_t id, int32_t max_value, int32_t page_size);
MKGUI_API void mkgui_scrollbar_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API int32_t mkgui_scrollbar_get(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Progress
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_progress_setup(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_progress_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API int32_t mkgui_progress_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_progress_set_range(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_progress_get_range(struct mkgui_window *win, uint32_t id, int32_t *max_val);
MKGUI_API void mkgui_progress_set_color(struct mkgui_window *win, uint32_t id, uint32_t color);

// ---------------------------------------------------------------------------
// Meter
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_meter_setup(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_meter_set(struct mkgui_window *win, uint32_t id, int32_t value);
MKGUI_API int32_t mkgui_meter_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_meter_set_range(struct mkgui_window *win, uint32_t id, int32_t max_val);
MKGUI_API void mkgui_meter_get_range(struct mkgui_window *win, uint32_t id, int32_t *max_val);
MKGUI_API void mkgui_meter_set_zones(struct mkgui_window *win, uint32_t id, int32_t t1, int32_t t2, uint32_t c1, uint32_t c2, uint32_t c3);
/* Copies segments. Values accumulate against the existing range, clipping at
 * its maximum. Zero segments restores single-value mode. Returns 0 on failure
 * without changing the meter. setup/set also restore single-value mode.
 */
MKGUI_API uint32_t mkgui_meter_set_segments(struct mkgui_window *win, uint32_t id, const struct mkgui_meter_segment *segments, uint32_t count);

// ---------------------------------------------------------------------------
// Toggle
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_toggle_set(struct mkgui_window *win, uint32_t id, uint32_t state);
MKGUI_API uint32_t mkgui_toggle_get(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Textarea
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_textarea_set(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API const char *mkgui_textarea_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_textarea_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly);
MKGUI_API uint32_t mkgui_textarea_get_readonly(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_textarea_get_cursor(struct mkgui_window *win, uint32_t id, uint32_t *line, uint32_t *col);
MKGUI_API void mkgui_textarea_set_cursor(struct mkgui_window *win, uint32_t id, uint32_t line, uint32_t col);
MKGUI_API uint32_t mkgui_textarea_get_line_count(struct mkgui_window *win, uint32_t id);
// Returns the outer UTF-8 byte offsets of the selection. Mouse and Shift+Arrow selections
// can cover multiple source ranges within these bounds.
MKGUI_API void mkgui_textarea_get_selection(struct mkgui_window *win, uint32_t id, uint32_t *start, uint32_t *end);
// Copies the selected text in source order. Returns the bytes written,
// excluding the NUL terminator. Truncation preserves UTF-8 character boundaries.
MKGUI_API uint32_t mkgui_textarea_get_selection_text(struct mkgui_window *win, uint32_t id, char *out, uint32_t out_size);
MKGUI_API void mkgui_textarea_insert(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_textarea_append(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_textarea_scroll_to_end(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Logview
// ---------------------------------------------------------------------------

/* Growing mode retains loaded history until clear, setup, or destruction. Returns
 * 1 on success, 0 on allocation failure. All logview calls run on the UI thread.
 */
MKGUI_API uint32_t mkgui_logview_setup_growing(struct mkgui_window *win, uint32_t id);
/* Enable history requests within threshold_lines visual rows of the top. A
 * request sets loading until prepend completes or this function is called again.
 * Set more_history to 0 when exhausted or disabled, 1 to enable or retry.
 */
MKGUI_API void mkgui_logview_set_history(struct mkgui_window *win, uint32_t id, uint32_t more_history, uint32_t threshold_lines);
/* Prepend complete newline-terminated lines, oldest first, in growing mode.
 * An empty batch completes a request too. Returns 1 on success, 0 on failure;
 * failure preserves the transcript and leaves the request pending for retry.
 * Parser state is separate from live appends. more_history reports exhaustion.
 */
MKGUI_API uint32_t mkgui_logview_prepend_n(struct mkgui_window *win, uint32_t id, const char *text, uint32_t len, uint32_t more_history);
MKGUI_API uint32_t mkgui_logview_prepend(struct mkgui_window *win, uint32_t id, const char *text, uint32_t more_history);
MKGUI_API uint64_t mkgui_logview_get_line_count64(struct mkgui_window *win, uint32_t id);
/* Valid until the next link activation, clear, setup, or destruction. Recognizes
 * http://, https://, irc:// and ircs://. Selection drags do not activate links.
 * LINK_CLICKED carries the widget id; this accessor supplies the complete URL.
 */
MKGUI_API const char *mkgui_logview_get_clicked_link(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_logview_setup(struct mkgui_window *win, uint32_t id, uint32_t max_lines, uint32_t arena_bytes);
MKGUI_API void mkgui_logview_append(struct mkgui_window *win, uint32_t id, const char *text);
MKGUI_API void mkgui_logview_append_n(struct mkgui_window *win, uint32_t id, const char *text, uint32_t len);
MKGUI_API void mkgui_logview_clear(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_logview_get_line_count(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_logview_scroll_to_end(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_logview_is_at_end(struct mkgui_window *win, uint32_t id);
// Mouse selection follows visual order. Copy retains logical UTF-8 order and
// joins source lines with newlines, omitting unselected spans within a line.
MKGUI_API uint32_t mkgui_logview_get_selection_text(struct mkgui_window *win, uint32_t id, char *out, uint32_t out_size);

// ---------------------------------------------------------------------------
// DatePicker
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_datepicker_set(struct mkgui_window *win, uint32_t id, int32_t year, int32_t month, int32_t day);
MKGUI_API void mkgui_today(int32_t *year, int32_t *month, int32_t *day);
MKGUI_API void mkgui_datepicker_get(struct mkgui_window *win, uint32_t id, int32_t *year, int32_t *month, int32_t *day);
MKGUI_API const char *mkgui_datepicker_get_text(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_datepicker_set_readonly(struct mkgui_window *win, uint32_t id, uint32_t readonly);
MKGUI_API uint32_t mkgui_datepicker_get_readonly(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// IP Input
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_ipinput_set(struct mkgui_window *win, uint32_t id, const char *ip_string);
MKGUI_API const char *mkgui_ipinput_get(struct mkgui_window *win, uint32_t id);
MKGUI_API uint32_t mkgui_ipinput_get_u32(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// Tabs
// ---------------------------------------------------------------------------

MKGUI_API uint32_t mkgui_tabs_get_current(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_tabs_set_current(struct mkgui_window *win, uint32_t id, uint32_t tab_id);
MKGUI_API uint32_t mkgui_tabs_get_count(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_tabs_set_text(struct mkgui_window *win, uint32_t tabs_id, uint32_t tab_id, const char *text);
MKGUI_API const char *mkgui_tabs_get_text(struct mkgui_window *win, uint32_t tabs_id, uint32_t tab_id);

// ---------------------------------------------------------------------------
// Split
// ---------------------------------------------------------------------------

MKGUI_API float mkgui_split_get_ratio(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_split_set_ratio(struct mkgui_window *win, uint32_t id, float ratio);

// ---------------------------------------------------------------------------
// ListView
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_listview_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, uint32_t col_count, const struct mkgui_column *columns, mkgui_row_cb cb, void *userdata);
/* Optional borrowed UTF-8 text, overriding the bounded row callback. NULL text
 * means empty. Text must remain valid throughout the current render or auto-fit
 * operation; the toolkit does not free it. A NULL callback restores row_cb.
 */
MKGUI_API void mkgui_listview_set_text_callback(struct mkgui_window *win, uint32_t id, mkgui_cell_text_cb cb, void *userdata);
/* Called first with col=MKGUI_CELL_ROW for row colours, then per visible cell
 * with that row style as input. Zero colours inherit row/theme defaults.
 * Selection colours override custom colours; disabled text uses the theme.
 */
MKGUI_API void mkgui_listview_set_style_callback(struct mkgui_window *win, uint32_t id, mkgui_cell_style_cb cb, void *userdata);
MKGUI_API void mkgui_listview_set_col_align(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t align);
/* Replaces selection with unique valid rows, sorted internally. focused_row
 * must be selected, or -1 to focus the first valid row. Invalid input, excessive
 * counts, or multiple rows on a single-select widget fail without changes.
 */
MKGUI_API uint32_t mkgui_listview_set_multi_sel(struct mkgui_window *win, uint32_t id, const int32_t *rows, uint32_t count, int32_t focused_row);
/* Shrinking preserves selection on surviving rows and clears focus if its row was removed. */
MKGUI_API void mkgui_listview_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count);
MKGUI_API int32_t mkgui_listview_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_listview_set_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API uint32_t mkgui_listview_get_multi_sel(struct mkgui_window *win, uint32_t id, int32_t **out);
MKGUI_API uint32_t mkgui_listview_is_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API void mkgui_listview_clear_selection(struct mkgui_window *win, uint32_t id);
MKGUI_API const uint32_t *mkgui_listview_get_col_order(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_listview_set_col_order(struct mkgui_window *win, uint32_t id, const uint32_t *order, uint32_t count);
/* Column widths use logical pixels in setup, setters, and getters. Getters
 * round drag-resized and auto-fit widths to the nearest whole logical pixel.
 */
MKGUI_API int32_t mkgui_listview_get_col_width(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API uint32_t mkgui_listview_get_col_count(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_listview_get_col_label(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API void mkgui_listview_set_col_width(struct mkgui_window *win, uint32_t id, uint32_t col, int32_t width);
MKGUI_API void mkgui_listview_set_cell_type(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t cell_type);
MKGUI_API void mkgui_listview_visible_range(struct mkgui_window *win, uint32_t id, int32_t *first, int32_t *last);
MKGUI_API void mkgui_listview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API void mkgui_listview_get_sort(struct mkgui_window *win, uint32_t id, int32_t *col, int32_t *dir);
MKGUI_API void mkgui_listview_set_sort(struct mkgui_window *win, uint32_t id, int32_t col, int32_t dir);

// ---------------------------------------------------------------------------
// GridView
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_gridview_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, uint32_t col_count, const struct mkgui_grid_column *columns, mkgui_grid_cell_cb cb, void *userdata);
MKGUI_API void mkgui_gridview_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count);
MKGUI_API int32_t mkgui_gridview_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_gridview_set_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API uint32_t mkgui_gridview_get_check(struct mkgui_window *win, uint32_t id, uint32_t row, uint32_t col);
MKGUI_API void mkgui_gridview_set_check(struct mkgui_window *win, uint32_t id, uint32_t row, uint32_t col, uint32_t checked);
/* Uses logical pixels, rounded to the nearest whole pixel after drag-resize or
 * auto-fit, matching the units accepted by setup and set_col_width.
 */
MKGUI_API int32_t mkgui_gridview_get_col_width(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API uint32_t mkgui_gridview_get_col_count(struct mkgui_window *win, uint32_t id);
MKGUI_API const char *mkgui_gridview_get_col_label(struct mkgui_window *win, uint32_t id, uint32_t col);
MKGUI_API void mkgui_gridview_set_col_width(struct mkgui_window *win, uint32_t id, uint32_t col, int32_t width);
MKGUI_API void mkgui_gridview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row);

// ---------------------------------------------------------------------------
// RichList
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_richlist_setup(struct mkgui_window *win, uint32_t id, uint32_t row_count, int32_t row_height, mkgui_richlist_cb cb, void *userdata);
MKGUI_API void mkgui_richlist_set_rows(struct mkgui_window *win, uint32_t id, uint32_t row_count);
MKGUI_API int32_t mkgui_richlist_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_richlist_set_selected(struct mkgui_window *win, uint32_t id, int32_t row);
MKGUI_API void mkgui_richlist_scroll_to(struct mkgui_window *win, uint32_t id, int32_t row);

// ---------------------------------------------------------------------------
// TreeView
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_treeview_setup(struct mkgui_window *win, uint32_t id);
/* Node IDs are nonzero and unique within the widget. before_node is a sibling
 * ID, or 0 to insert/move last. Moving a node moves its whole subtree. Invalid
 * parents, sibling IDs, duplicate IDs, and cycles fail without changing the tree.
 * Insertion/move retain selection, expansion, and the visible top-node anchor.
 */
MKGUI_API uint32_t mkgui_treeview_insert(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, uint32_t before_node, const char *label);
MKGUI_API uint32_t mkgui_treeview_move(struct mkgui_window *win, uint32_t widget_id, uint32_t node_id, uint32_t parent_node, uint32_t before_node);
/* Zero colors use theme defaults. Selected/disabled text follows the theme.
 * BOLD uses a one-pixel synthetic emboldening. These updates preserve view state.
 * An empty or NULL badge hides it; background 0 draws plain right-aligned text.
 */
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

// ---------------------------------------------------------------------------
// TreeList (columned tree / tree-table)
// ---------------------------------------------------------------------------

#define MKGUI_TREELIST_ROOT 0

MKGUI_API void mkgui_treelist_setup(struct mkgui_window *win, uint32_t id, uint32_t col_count, const struct mkgui_column *columns);
MKGUI_API uint32_t mkgui_treelist_add(struct mkgui_window *win, uint32_t id, uint32_t parent_node, const char *const *cells, void *row_userdata);
/* Cell strings are copied without MKGUI_MAX_TEXT truncation. Updates preserve
 * handles, selection and expansion. Removed handles become invalid and may be
 * reused by later adds. remove deletes a complete subtree; move retains it.
 * before_node is a sibling handle, or 0 to append. Invalid edits fail unchanged.
 */
MKGUI_API uint32_t mkgui_treelist_set_cell(struct mkgui_window *win, uint32_t id, uint32_t node, uint32_t col, const char *text);
/* Borrowed text, valid until this cell changes or its node is removed, cleared,
 * set up again, or destroyed. Invalid node/column returns NULL.
 */
MKGUI_API const char *mkgui_treelist_get_cell(struct mkgui_window *win, uint32_t id, uint32_t node, uint32_t col);
MKGUI_API uint32_t mkgui_treelist_remove(struct mkgui_window *win, uint32_t id, uint32_t node);
MKGUI_API uint32_t mkgui_treelist_move(struct mkgui_window *win, uint32_t id, uint32_t node, uint32_t parent_node, uint32_t before_node);
/* Nestable update groups defer sorting and visible-row rebuilding to the outer
 * end. Do not pump events or render within a group. Surviving visible top nodes
 * retain their pixel offset unless MKGUI_TREELIST_FIXED_SCROLL is set.
 * Individual edits are also coalesced until display.
 */
MKGUI_API void mkgui_treelist_begin_update(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_treelist_end_update(struct mkgui_window *win, uint32_t id);
/* Comparator returns negative/zero/positive for ascending order, using raw
 * application data. Ties retain insertion order in either direction. NULL
 * restores built-in comparison. Call set_sort to re-sort changed external keys.
 * Comparators must not mutate widgets or initiate another tree-table sort.
 */
MKGUI_API void mkgui_treelist_set_compare(struct mkgui_window *win, uint32_t id, mkgui_treelist_compare_cb cb, void *userdata);
/* Same restoration contract as listview_set_multi_sel, using live node handles.
 * Selected descendants may remain selected while collapsed.
 */
MKGUI_API uint32_t mkgui_treelist_set_multi_sel(struct mkgui_window *win, uint32_t id, const int32_t *nodes, uint32_t count, int32_t focused_node);
MKGUI_API void mkgui_treelist_set_col_align(struct mkgui_window *win, uint32_t id, uint32_t col, uint32_t align);
/* col=MKGUI_CELL_ROW sets row colours. Zero colours inherit row/theme colours.
 * Selection and disabled text follow the same rules as listview styling.
 */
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

// ---------------------------------------------------------------------------
// ItemView
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_itemview_setup(struct mkgui_window *win, uint32_t id, uint32_t item_count, uint32_t view_mode, mkgui_itemview_label_cb label_cb, mkgui_itemview_icon_cb icon_cb, void *userdata);
MKGUI_API void mkgui_itemview_set_items(struct mkgui_window *win, uint32_t id, uint32_t count);
MKGUI_API void mkgui_itemview_set_view(struct mkgui_window *win, uint32_t id, uint32_t view_mode);
MKGUI_API uint32_t mkgui_itemview_get_view(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_itemview_set_cell_size(struct mkgui_window *win, uint32_t id, int32_t w, int32_t h);
MKGUI_API int32_t mkgui_itemview_get_selected(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_itemview_set_selected(struct mkgui_window *win, uint32_t id, int32_t item);
MKGUI_API void mkgui_itemview_clear_selection(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_itemview_scroll_to(struct mkgui_window *win, uint32_t id, int32_t item);
MKGUI_API void mkgui_itemview_set_thumbnail(struct mkgui_window *win, uint32_t id, mkgui_thumbnail_cb cb, int32_t thumb_size);

// ---------------------------------------------------------------------------
// Pathbar
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_pathbar_set(struct mkgui_window *win, uint32_t id, const char *path);
MKGUI_API const char *mkgui_pathbar_get(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_pathbar_get_segment_path(struct mkgui_window *win, uint32_t id, uint32_t seg_idx, char *out, uint32_t out_size);

// ---------------------------------------------------------------------------
// Statusbar
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_statusbar_setup(struct mkgui_window *win, uint32_t id, uint32_t section_count, const int32_t *widths);
MKGUI_API void mkgui_statusbar_set(struct mkgui_window *win, uint32_t id, uint32_t section, const char *text);
MKGUI_API const char *mkgui_statusbar_get(struct mkgui_window *win, uint32_t id, uint32_t section);
MKGUI_API void mkgui_statusbar_clear(struct mkgui_window *win, uint32_t id, uint32_t section);

// ---------------------------------------------------------------------------
// Canvas
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_canvas_set_callback(struct mkgui_window *win, uint32_t id, mkgui_canvas_cb callback, void *userdata);

// ---------------------------------------------------------------------------
// Image
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_image_set(struct mkgui_window *win, uint32_t id, const uint32_t *pixels, int32_t w, int32_t h);
MKGUI_API void mkgui_image_clear(struct mkgui_window *win, uint32_t id);

// ---------------------------------------------------------------------------
// GLView
// ---------------------------------------------------------------------------

MKGUI_API uint32_t mkgui_glview_init(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_glview_destroy(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_glview_get_size(struct mkgui_window *win, uint32_t id, int32_t *w, int32_t *h);

// ---------------------------------------------------------------------------
// Context menu
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_context_menu_clear(struct mkgui_window *win);
MKGUI_API void mkgui_context_menu_add(struct mkgui_window *win, uint32_t id, const char *label, const char *icon, uint32_t flags);
MKGUI_API void mkgui_context_menu_add_separator(struct mkgui_window *win);
MKGUI_API void mkgui_context_menu_show(struct mkgui_window *win);
MKGUI_API void mkgui_context_menu_show_at(struct mkgui_window *win, int32_t x, int32_t y);

// ---------------------------------------------------------------------------
// Dialogs
// ---------------------------------------------------------------------------

MKGUI_API uint32_t mkgui_dialog_color(struct mkgui_window *win, uint32_t initial_color, uint32_t *out_color);
MKGUI_API uint32_t mkgui_dialog_message(struct mkgui_window *win, const char *title, const char *message, uint32_t icon_type, uint32_t buttons);
MKGUI_API uint32_t mkgui_dialog_confirm(struct mkgui_window *win, const char *title, const char *message);
MKGUI_API uint32_t mkgui_dialog_input(struct mkgui_window *win, const char *title, const char *prompt, const char *default_text, char *out, uint32_t out_size);
MKGUI_API uint32_t mkgui_dialog_open(struct mkgui_window *win, const struct mkgui_file_dialog_opts *opts);
MKGUI_API uint32_t mkgui_dialog_save(struct mkgui_window *win, const struct mkgui_file_dialog_opts *opts);
MKGUI_API uint32_t mkgui_dialog_folder(struct mkgui_window *win, const struct mkgui_file_dialog_opts *opts);
MKGUI_API const char *mkgui_dialog_get_path(struct mkgui_window *win, uint32_t index);

// ---------------------------------------------------------------------------
// Accelerators
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_accel_add(struct mkgui_window *win, uint32_t id, uint32_t keymod, uint32_t keysym);
MKGUI_API void mkgui_accel_remove(struct mkgui_window *win, uint32_t id);
MKGUI_API void mkgui_accel_clear(struct mkgui_window *win);

// ---------------------------------------------------------------------------
// File drag-and-drop
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_drop_enable(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_drop_count(struct mkgui_window *win);
MKGUI_API const char *mkgui_drop_file(struct mkgui_window *win, uint32_t index);

// ---------------------------------------------------------------------------
// Cell editing (inline rename in treeview/listview/gridview)
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_cell_edit_begin(struct mkgui_window *win, uint32_t widget_id, int32_t row, int32_t col, const char *text);
MKGUI_API void mkgui_cell_edit_cancel(struct mkgui_window *win);
MKGUI_API const char *mkgui_cell_edit_get_text(struct mkgui_window *win);
MKGUI_API uint32_t mkgui_cell_edit_active(struct mkgui_window *win);

// ---------------------------------------------------------------------------
// Utilities
// ---------------------------------------------------------------------------

MKGUI_API void mkgui_sleep_ns(uint64_t ns);

#endif // MKGUI_H
