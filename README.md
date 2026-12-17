# mkgui

mkgui is a C99 GUI toolkit for Linux (X11) and Windows (Win32), with GPU rendering, a retained software renderer, and a visual editor.

Applications include `mkgui.h` and link the toolkit shared library. The demo, editor, and editor-generated applications use this interface. A separate shared library supplies the same Fluent SVG icon catalogue on both platforms.

| Runtime library | Linux | Windows |
|---|---|---|
| Toolkit | `libmkgui.so.2` | `mkgui.dll` |
| Icon catalogue | `libmkguiicons.so.1` | `mkguiicons.dll` |

The toolkit contains its platform backend and SVG rasterizer. Applications do not link a separate mkwin or PlutoSVG library. Linux uses Xlib, Xext, FreeType, Fontconfig, HarfBuzz, ICU, and OpenGL; Windows uses system Win32, DirectWrite, Uniscribe, and OpenGL APIs.

Default builds use GPU widget rendering and OpenGL presentation. `MKGUI_RENDER=software` selects CPU rendering with OpenGL texture upload; `MKWIN_PRESENT=software` selects CPU rendering with XShm/GDI. `./build.sh software` builds without the GPU renderer or OpenGL presenter. OpenGL presentation uses explicit OpenGL 3.3 core contexts through GLX on Linux and WGL on Windows. Its default swap interval is zero to avoid a refresh wait during resize; `MKWIN_SWAP_INTERVAL=1` enables synchronized swaps on native platforms. Wine retains interval zero because its synchronized path displays stale frames.

The toolkit caches layout and ancestor clips per window. A progress update can repaint one control without laying out the tree again. Both renderers traverse the visible widgets in declaration order. Event polling tracks active animations and uses a separate index for pointer hits.

GPU rendering batches instanced primitives and keeps glyphs, images and the framebuffer on the GPU. OpenGL 4.4+ supports persistently mapped storage and reuse of unchanged widget commands. Adjacent ranges merge into instanced draws. Fragmented ranges use indirect multi-draw submission. Animated and callback-driven content can regenerate commands, and small partial repaints use direct generation.

`MKGUI_GL_RETAIN=0` disables command reuse while preserving damage tracking. `MKGUI_GL_STREAM=orphan` selects the OpenGL 3.3 stream. Windows with CPU canvas callbacks or an internal pixel rendering callback use software rendering with OpenGL presentation. `MKGUI_RENDER=gpu` explicitly selects GPU rendering and OpenGL presentation, overriding `MKWIN_PRESENT=software`.

![Demo application](screenshots/demo.png)

## Build and run

From a source checkout:

```sh
git clone https://github.com/vtlmks/mkgui.git
cd mkgui
git checkout v2.1.0
git submodule update --init --recursive
./build.sh
out/linux/demo
out/linux/editor
```

The source build needs GCC, binutils, Bash, pkg-config, Python 3, OpenGL development files, and the Linux development packages listed in [getting started](documentation/getting_started.md#prerequisites). If the MinGW cross-compiler is installed, `build.sh` builds the Windows libraries and applications too.

Build outputs find their shared libraries in the output directory. No system installation is needed to try the demo or editor. `./build.sh library` builds the libraries; `./build.sh editor` builds the libraries and editor. Other targets and build modes are described in [getting started](documentation/getting_started.md#building-mkgui).

`build.sh` uses the sibling checkout at `../mkwin` when present. Standalone clones use the pinned `mkwin/` submodule. Run `git submodule update --init --recursive` after switching revisions to update the submodule. The Fluent icon sources are vendored as ordinary files.

Place a single view, tab strip, or splitter directly in the window to fill the area between the window bars. To arrange several controls, use a Column, Row, or Form. The outer layout provides one margin around the controls. Nested plain boxes add no further padding. The editor and generated applications use the same [layout rules](documentation/layout.md#13-padding-ownership).

## Use in an application

```c
#include "mkgui.h"
#include "mkguiicons_names.h"

enum { ID_WIN = 1, ID_BOX, ID_BTN, ID_LBL };

// [=]===^=[ on_event ]========================================================================[=]
static void on_event(struct mkgui_window *win, struct mkgui_event *ev, void *userdata) {
	(void)userdata;

	if(ev->type == MKGUI_EVENT_CLOSE) {
		mkgui_ctx_quit(mkgui_window_get_ctx(win));

	} else if(ev->type == MKGUI_EVENT_CLICK && ev->id == ID_BTN) {
		mkgui_label_set(win, ID_LBL, "Clicked!");

	}
}

// [=]===^=[ main ]============================================================================[=]
int main(void) {
	struct mkgui_widget widgets[] = {
		MKGUI_W(MKGUI_WINDOW, ID_WIN, "Hello", "", 0, 400, 300, 0, 0, 0),
		MKGUI_W(MKGUI_COLUMN, ID_BOX, "", "", ID_WIN, 0, 0, 0, 0, 0),
		MKGUI_W(MKGUI_BUTTON, ID_BTN, "Click", MKICON_CHECKMARK, ID_BOX, 120, 0, MKGUI_FIXED, 0, 0),
		MKGUI_W(MKGUI_LABEL, ID_LBL, "Ready", "", ID_BOX, 0, 0, 0, 0, 0),
	};
	struct mkgui_ctx *ctx = mkgui_ctx_create();

	if(ctx) {
		struct mkgui_window *win = mkgui_window_create(ctx, NULL, widgets, sizeof(widgets) / sizeof(widgets[0]), NULL, 0, 0);

		if(win) {
			mkgui_ctx_run(ctx, on_event, NULL);
			mkgui_window_destroy(win);
			mkgui_ctx_destroy(ctx);
			return 0;

		}

		mkgui_ctx_destroy(ctx);

	}

	return 1;

}
```


Compile against the libraries in this checkout:

```sh
# Linux: executable and shared libraries in out/linux
gcc -std=c99 -O2 -Wall -Wextra myapp.c -I. -Lout/linux -lmkgui '-Wl,-rpath,$ORIGIN' -o out/linux/myapp

# Windows: executable and DLLs in out/windows
x86_64-w64-mingw32-gcc -std=c99 -O2 -Wall -Wextra myapp.c -I. -Lout/windows -lmkgui -mwindows -o out/windows/myapp.exe
```

For systemwide Linux installation, run `./install_icons.sh`, `./install.sh`, and `ldconfig` with the required filesystem permissions. Both installers default to `/usr` and support `PREFIX` and `DESTDIR`. Installed applications compile with `gcc myapp.c $(pkg-config --cflags --libs mkgui2) -o myapp`.

Windows applications ship `mkgui.dll` and `mkguiicons.dll` beside the executable. See [getting started](documentation/getting_started.md) for installation, native Windows builds, and optional static or source-inclusion builds.

## Widgets and editor

The toolkit provides buttons, text inputs, checkboxes, lists and trees, tables, tabs, menus, toolbars, sliders, spinboxes, images, custom canvases, and OpenGL child windows. Containers arrange widgets by parent ID, size hints, and weight. Built-in dialogs cover files, messages, text input, colours, and icon selection.

Other features include runtime scaling, themes, keyboard accelerators, text undo/redo, file drag-and-drop, and multiple windows. The [API guide](documentation/doc.md) describes widget setup and events.

![Widget editor](screenshots/editor.png)

The editor designs layouts using the same layout engine as the toolkit. It saves `.mkgui` projects and generates C source that links the shared library, plus a sibling feature-configuration header. It can also export widget-array snippets. See the [editor guide](documentation/editor.md).

## Text and fonts

Text APIs use UTF-8, replacing the original Latin-1 text path. Text rendering supports shaping, bidirectional layout, font fallback, combining marks, and supplementary characters. Applications can use multiple fonts in one context and assign fonts per widget, including a monospace font for a logview.

Logview mouse selection follows visual character order across left-to-right and right-to-left text. Copying preserves the selected characters in logical UTF-8 source order, and selections survive wrapping, font changes, and history loading. A lazily committed wrapping cache retains compact measurements and recent row widths, capped at 8 MiB per logview; uncached messages use native layout without limiting history. See [fonts and Unicode](documentation/doc.md#fonts-and-unicode) and [logview](documentation/doc.md#logview) for details.

## Icons

Both platforms use the Fluent SVG catalogue in `mkguiicons`. Widget definitions store names such as `MKICON_SAVE` from `mkguiicons_names.h`. The editor browses the same catalogue. Applications need no desktop icon theme, exported icon list, or per-application SVG directory.

SVGs are rasterized at the requested pixel dimensions, including fractional scales. Monochrome icons follow the theme text colour; colour icons retain their colours. Custom SVG files and pixel icons can also be registered. The independent [icon API](documentation/icons.md) provides name enumeration, search metadata, size variants, and SVG lookup.

## Versions

**The major version identifies the public ABI.** Bump it only when a change breaks binary compatibility. All 2.x releases use `libmkgui.so.2` on Linux. Installing a compatible update replaces the runtime, headers and static archive for that ABI. `pkg-config --modversion mkgui2` reports the full installed version.

The `font_id` field changed the size of `struct mkgui_widget` after v1.0.0. Rebuild applications against `mkgui2` to use the new layout. Existing v1.0.0 binaries can keep using `libmkgui.so.1.0.0` alongside ABI 2.

`master` is the development branch. Use a published release tag for a fixed source snapshot, and initialize its pinned mkwin submodule. The icon catalogue has its own version and ABI; compatible catalogue updates serve multiple toolkit versions. See [the changelog](CHANGELOG.md) and [migration from beta releases](documentation/migration_v1.0.0.md).

## Documentation

- [Build, install, and link](documentation/getting_started.md)
- [API and widget guide](documentation/doc.md)
- [Visual editor](documentation/editor.md)
- [Icons and enumeration](documentation/icons.md)
- [Visual design and widget conventions](documentation/design.md)
- [Layout rules](documentation/layout.md)
- [Benchmark commands and timing fields](documentation/benchmark.md)
- [Internal architecture](documentation/architecture.md)
- [Adding widgets](documentation/adding_widgets.md)

## Stability warning

This is a solo project. I develop it according to my own interests and priorities, and reserve the right to change, rewrite, remove or replace functionality whenever I see fit. Backward compatibility is not guaranteed. New releases may contain breaking changes, and sometimes there be dragons.

If you depend on mkgui, pin a known-working tag or commit rather than blindly following development.

## Limitations and contributions

There is no accessibility API integration.

Bug reports with a reproducer are welcome through issues. I handle fixes directly and do not accept pull requests. See [SECURITY.md](SECURITY.md) for security reports.

## License

MIT. See [LICENSE](LICENSE).
