# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Flameshot is a cross-platform screenshot and annotation tool written in C++20 with Qt 6 (Widgets/Gui). One codebase targets Linux (X11, Wayland/portal), Windows, and macOS. The version lives in `CMakeLists.txt` (`FLAMESHOT_VERSION`) and is compiled in as `APP_VERSION`; release steps are in `docs/Releasing.md`.

## Build and run

Requirements: CMake >= 3.22, a C++20 compiler, and Qt >= 6.2.4 (Core, Gui, Widgets, Network, Svg, LinguistTools; plus DBus on Unix). CMake fetches Qt-Color-Widgets, KDSingleApplication, and (Windows/macOS) QHotkey via `FetchContent`, so the first configure needs network access.

```shell
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
```

The binary is `build/src/flameshot` (`flameshot.exe` under a multi-config MSVC generator). Run it directly from the build tree.

Install (there is no uninstaller):

```shell
cmake --install build
```

If installing to a custom prefix, set `CMAKE_INSTALL_PREFIX` at configure time (CMake >= 3.29). Translation lookup compiles `APP_PREFIX` into the binary, so changing the prefix only at install time breaks translations.

Nix: `nix develop` (or `nix-shell`), then `nix build` / `nix run`.

### Build options

Options are declared in `CMakeLists.txt`; packaging configs and CI flip several of them.

| Option | Default | Notes |
|---|---|---|
| `ENABLE_IMGUR` | OFF | Compiles the Imgur upload tool and history window |
| `DISABLE_UPDATE_CHECKER` | OFF | Removes update-check network code/UI (snap, Nix) |
| `USE_WAYLAND_CLIPBOARD` | OFF | Links KF6GuiAddons for Wayland clipboard (snap, Flatpak, RPM) |
| `USE_PORTABLE_CONFIG` | ON on Windows | Stores `flameshot.ini` beside the executable instead of the user config dir |
| `USE_KDSINGLEAPPLICATION` | ON | Single-instance daemon behavior |
| `GENERATE_TS` | OFF | Regenerates `data/translations/*.ts` from sources |
| `FLAMESHOT_DEBUG_CAPTURE` | OFF | Easier debugging of the capture overlay |
| `ENABLE_OCR` | OFF | Tesseract-backed "Copy text" tool for eight languages (`ocrLanguage=auto`); requires Tesseract/Leptonica. See `docs/OCR.md` |

## Formatting and static analysis

CI (`clang-format.yml`) checks only `src/**/*.{h,cpp}` with clang-format 11 using the repo `.clang-format` (Mozilla base, 4-space indent, braces on their own line for class/struct/enum/function). Format before committing:

```shell
clang-format -i $(git ls-files "src/*.cpp" "src/*.h")
```

`.clang-tidy` exists but is not enforced in CI.

## Tests

There is no automated unit-test suite: no `enable_testing()`/`add_test()` is registered, so the CI `ctest` step effectively does nothing. `tests/*.sh` are **manual, interactive** scripts that run against a built binary and take real screenshots:

- `tests/action_options.sh <path-to-flameshot>` exercises export options (`--path`, `--clipboard`, `--raw`, `--pin`, `--accept-on-select`, `gui`/`full`/`screen`). Requires ImageMagick's `display` and `notify-send` (or macOS `osascript`).
- `tests/path_option.sh <path-to-flameshot>` exercises save-path handling; requires a running Flameshot daemon of the same build.

Do not run these unattended — they open capture UIs, pin fullscreen windows, and write to `/tmp`. Verify changes manually or describe the manual test performed.

## Architecture

### Entry point and dispatch

`src/main.cpp` branches on argument count:

- **No arguments** → background/daemon mode: creates `QApplication`, enforces single-instance with KDSingleApplication, starts `FlameshotDaemon` (tray icon), and on Unix registers `FlameshotDBusAdapter` as `org.flameshot.Flameshot`.
- **With arguments** → CLI mode: parses with `src/cli/`, then recreates the app as `QApplication` (`reinitializeAsQApplication`) so GUI capture works, builds a `CaptureRequest`, and calls `requestCaptureAndWait` (which runs the event loop and exits with `E_OK`/`E_ABORTED`).

`Flameshot` (`src/core/flameshot.*`) is the application singleton and orchestrator. `requestCapture()` schedules one of three modes: `full()`, `screen(number)`, or `gui()`. `gui()` constructs the overlay `CaptureWidget`; the non-GUI modes grab via `ScreenGrabber` and call `exportCapture()` directly.

### CaptureRequest — the data that drives everything

`src/core/capturerequest.h` is a value object holding capture mode (`FULLSCREEN`, `SCREEN`, `GRAPHICAL`), delay, save path, initial selection/monitor, and a **bitmask of `ExportTask`s** (`COPY`, `SAVE`, `PRINT_RAW`, `PRINT_GEOMETRY`, `PIN`, `UPLOAD`, `ACCEPT_ON_SELECT`). CLI flags add tasks, and `Flameshot::exportCapture()` switches on the bits to write raw PNG to stdout, print geometry, save, copy, pin, or upload. When adding a CLI flag that affects output, extend both `CaptureRequest` and this switch.

### Capture overlay and tools

`CaptureWidget` (`src/widgets/capture/capturewidget.*`) is a fullscreen frameless overlay holding a `CaptureContext` (`src/tools/capturecontext.h`): modified screenshot, original screenshot, selection rect, color, mouse position, widget offset, tool size. It handles selection dragging, the tool panel, shortcuts, magnifier, color picker, and undo/redo.

Every annotation/action tool lives in `src/tools/<name>/` and subclasses `CaptureTool`, usually through `AbstractActionTool` (instant action), `AbstractTwoPointTool` (drag a shape), or `AbstractPathTool` (freehand). Tools paint through `process(QPainter&, pixmap)` / `paintMousePreview()` and signal the editor with `requestAction(CaptureTool::Request)` instead of calling the widget directly. `ToolFactory::CreateTool()` maps `CaptureTool::Type` to a concrete class. On accept, the widget composes tool output and calls `Flameshot::exportCapture()`.

Undo/redo is snapshot-based: `QUndoStack` commands (`ModificationCommand`) store `CaptureToolObjects` object state, not individual strokes.

When built with `ENABLE_OCR`, `OcrTool` emits `REQ_OCR_SELECTION`; `CaptureWidget::startOcrRecognition()` runs `OcrService`/`TesseractEngine` on a `QtConcurrent` worker and hands the text to `FlameshotDaemon::copyToClipboard`. All OCR sources and UI are `#ifdef ENABLE_OCR`, and the button type is registered through `ToolFactory` and `CaptureToolButton` like any other tool.

### Daemon, pins, clipboard, DBus

`FlameshotDaemon` (`src/core/flameshotdaemon.*`) owns the tray icon, clipboard ownership, pinned screenshot windows, and the update checker. Because CLI processes are short-lived, pin/clipboard work is delegated to the persistent background instance: DBus calls on Unix, KDSingleApplication messages on Windows/macOS. On Unix, `FlameshotDBusAdapter` exposes `captureScreen`, `attachScreenshotToClipboard`, `attachTextToClipboard`, and `attachPin`.

Screen capture backends are in `src/utils/screengrabber.cpp` and `waylandutils.cpp`. Wayland uses the desktop portal; minimal X11 WMs may need legacy capture (see `docs/UsageX11MinimalWM.md`, `docs/UsageHyprlandSwayWlroots.md`).

### Configuration

`ConfigHandler` (`src/utils/confighandler.*`) is a singleton over `QSettings` INI. Default is user-scope; `USE_PORTABLE_CONFIG` switches to `flameshot.ini` next to the executable (default on Windows). It watches the file, validates it, and surfaces errors through `ConfigResolver`. Tools, shortcuts, colors, filename patterns, and sizes are all config keys; when adding a setting, update `recognizedGeneralOptions()`/`recognizedShortcutNames()` and defaults. `flameshot.example.ini` documents the schema.

### Platform specifics

- **Windows**: the GUI executable has no console; `src/windows-cli.cpp` builds `flameshot-cli.exe`, a console-subsystem wrapper for CLI output.
- **macOS**: built as an app bundle; translations ship in `Contents/Resources/translations`; `useNativeFullscreen` config changes overlay presentation.
- **Translations**: `data/translations/Internationalization_*.ts` are compiled to `.qm` at build time; search paths are in `PathInfo::translationsPaths()`. Translations come through Weblate — do not hand-edit `.ts` files unless explicitly asked.

## Conventions and gotchas

- New source files start with the SPDX header used throughout (`// SPDX-License-Identifier: GPL-3.0-or-later` plus copyright line).
- `CaptureTool::Type` numeric values are persisted in user configs. **Append new tools at the bottom; never renumber.** Adding a tool also requires updating `CaptureToolButton::iterableButtonTypes` and `CaptureToolButton::buttonTypeOrder` (called out in `capturetool.h`), `ToolFactory::CreateTool()`, and `src/tools/CMakeLists.txt`.
- Tool source files are registered manually in `src/tools/CMakeLists.txt` and every `src/*/CMakeLists.txt`; the build does not glob.
- Commit messages: imperative subject under 80 characters, blank line, then description.
- Substantial changes (new tools, UI overhauls, breaking CLI/config changes) require an RFC in `docs/RFC/` using `docs/0000-template.md` before a PR. Small fixes go through normal PRs.
- `data/` holds icons, translations, DBus XML/service files, desktop entries, man pages, and shell completions that are installed alongside the binary.
