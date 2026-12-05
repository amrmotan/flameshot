# OCR text selection from captures

### To be Reviewed By

* borgmanJeremy
* mmahmoudian
* Flameshot developers

<br>

### Authors

* Flameshot contributors

<br>

### Status: Draft ~~| Discussion | Active | Dropped | Superseded~~

<br>

### Superseded by

N/A

<br>

### Related

* Issue #702 — OCR to clipboard hook for selections
* PR #1239 — earlier Tesseract implementation (closed)

<br>

## Problem

Flameshot can capture, annotate, save, copy, and upload an image, but it cannot
give the user the text contained in that image. Copying anything from a
screenshot currently means retyping it or piping `flameshot gui --raw` into an
external OCR tool and a clipboard utility.

Issue #702 asks for OCR to the clipboard. PR #1239 implemented it with
Tesseract, but was closed because the implementation blocked the UI, hardcoded
`eng`, and did not solve packaging of Tesseract and its language data across
platforms. This RFC addresses those blockers.

## Anti-Goals

* Replacing dedicated OCR/document-scanning software.
* Cloud or network OCR. Recognition must work offline.
* Interactive word/line text-layer selection in the first version. The MVP is
  "recognize the current selection and copy the text". Word bounding boxes are
  recorded so a text layer can be added later.
* OCR of arbitrary image files opened outside the capture editor.
* Bundling every Tesseract language with the application by default.

## Solution

### User experience

A new action tool, **Copy text**, is added to the capture toolbar:

1. The user makes a selection (the whole screenshot if no selection is made).
2. The user activates **Copy text** from the toolbar or its shortcut.
3. A notifier shows "Recognizing text…" while a worker thread runs OCR.
4. On success the text is copied through `FlameshotDaemon::copyToClipboard`,
   the same daemon-delegated clipboard path used by the existing copy tool. A
   small read-only result dialog shows the text and offers **Copy** and
   **Close**.
5. Empty results show "No text recognized" and do not overwrite the clipboard.
6. Failures (missing language data, initialization failure) show a localized
   error and leave the capture editor usable.

### Build integration

OCR is optional and disabled by default:

```cmake
option(ENABLE_OCR "Enable OCR text recognition with Tesseract" OFF)
```

`ENABLE_OCR=ON` requires Tesseract (and, transitively, Leptonica). Dependency
discovery tries, in order:

1. A CMake config package (e.g. vcpkg).
2. `pkg-config` (`tesseract`, optional `lept`).
3. `find_path`/`find_library` fallbacks.

If `ENABLE_OCR` is ON and the dependency is missing, configuration fails with a
clear error. If the option is OFF, no OCR code is compiled and the toolbar is
unchanged, so existing builds and packagers are unaffected.

### Components

* `OcrTool` — an `AbstractActionTool` that emits
  `CaptureTool::Request::REQ_OCR_SELECTION`.
* `CaptureWidget::startOcrRecognition()` — crops
  `CaptureContext::selectedScreenshotArea()`, dispatches the job, copies the
  result, and owns the dialog.
* `OcrService` — static, `QtConcurrent`-based facade. One `TessBaseAPI` per job
  (Tesseract is not thread-safe; initialization is not shared).
* `TesseractEngine` — converts the image to grayscale and passes the raw buffer
  to `TessBaseAPI::SetImage`, avoiding an additional Leptonica dependency in
  Flameshot code. Handles language-data discovery and returns a structured
  `OcrResult`.
* `OcrResult` — text, success/error, confidence, and word bounding boxes (the
  last for a future interactive text layer).
* `OcrResultDialog` — read-only preview with word/character count.

### Language selection and data

A new general config option `ocrLanguage` defaults to `auto`, and a picker in
**Configuration → Interface** lists the installed languages. Supported set:
English (`eng`), Arabic (`ara`), Hebrew (`heb`), Spanish (`spa`), Russian
(`rus`), Mandarin Simplified (`chi_sim`), French (`fra`), and Hindi (`hin`).

* `auto` recognizes with every installed language from that set, in the order
  listed.
* An explicit value is a Tesseract code (`deu` also works when installed) or a
  `+` separated list (`eng+ara`). Components that are not installed are
  dropped; if none remain, fall back to `eng` when it is installed.
* Multi-language recognition is slower and slightly less accurate than a single
  pack, so the picker is the recommended path when the language is known.

Language data (`*.traineddata`) is discovered from:

1. `TESSDATA_PREFIX` (directly, or its `tessdata` child).
2. `applicationDir/flameshot/tessdata` and `applicationDir/tessdata`.
3. macOS: `../Resources/tessdata` inside the app bundle.
4. Linux install layout: `../share/flameshot/tessdata`.
5. Tesseract's compiled-in default when no explicit path is found.

### Packaging and distribution

This is the part that blocked PR #1239 and must be solved before the feature is
enabled in official binaries.

Packagers ship all eight supported packs (`eng ara heb spa rus chi_sim fra hin`):

| Target | Build dependency | Runtime |
|---|---|---|
| Debian/Ubuntu | `libtesseract-dev`, `libleptonica-dev` | `tesseract-ocr` + `tesseract-ocr-*` language packs |
| RPM | `tesseract-devel`, `leptonica-devel` | `tesseract` + `tesseract-langpack-*` |
| Flatpak | Tesseract module in the manifest | eight `traineddata` files in the app |
| Snap | `libtesseract-dev` | stage-packages `tesseract-ocr` + language packs |
| Nix | `tesseract` in `buildInputs` | same package; wrap with `TESSDATA_PREFIX` |
| Windows | vcpkg Tesseract, CI-cached | `tesseract.dll`, `leptonica.dll`, `tessdata/` |
| macOS | Homebrew `tesseract` + `tesseract-lang` | dylibs in `Frameworks`, `tessdata` in `Contents/Resources` |

The eight `tessdata_fast` packs total roughly 15–25 MB (`eng` alone is about
4 MB); `tessdata_best` is more accurate but several times larger. Tesseract is
Apache-2.0 and Leptonica is BSD-2-Clause; both are compatible with Flameshot's
GPL-3.0-or-later license. Third-party notices must be added to packaging.
`windeployqt` and `macdeployqt` do not deploy Tesseract, so install rules must
copy the libraries and data explicitly, and macOS must re-sign after copying.

## Performance Impact

OCR runs off the UI thread. A single-language selection completes in well under
a second with `tessdata_fast`; `auto` with all eight packs is noticeably slower
(multiple language models are loaded and consulted) but still does not freeze
the editor. Very large selections take longer in either mode. Each request
initializes its own Tesseract instance, trading a small constant cost for thread
safety and simplicity. The feature adds ~15–25 MB to binaries that bundle
Tesseract and the eight language packs.

## Backwards Compatibility and Upgrade Path

* `CaptureTool::Type::TYPE_OCR` is appended after all existing values; tool IDs
  are persisted in `buttons`, so existing values must never be renumbered.
* `REQ_OCR_SELECTION` is appended to the request enum.
* `ocrLanguage` is a new, optional config key with a default; old configs remain
  valid and are not rewritten.
* OCR is compiled out by default, so existing packagers see no dependency
  change.
* Existing users' saved `buttons` lists do not include the new tool. The
  shortcut works immediately because all iterable tools get shortcuts; the
  button can be enabled under **Configuration → Interface → Button Selection**
  and is enabled by default for new configurations. A future migration could
  append new default tools automatically.

## Testing

The repository has no automated unit-test harness; testing is manual and is
documented in `docs/OCR.md`. Cases:

* single/multi-line text, punctuation, mixed case;
* HiDPI and multi-monitor selections;
* light and dark backgrounds;
* each supported script: Latin, Arabic (RTL), Hebrew (RTL), Cyrillic,
  Devanagari, Han;
* `auto` with all, some, and none of the packs installed;
* explicit single and `+` lists, including a missing component;
* empty selection / image with no text;
* clipboard with and without the daemon;
* closing the editor while recognition is running;
* missing Tesseract runtime data;
* upgrading an existing configuration.

The Linux CI job builds with `-DENABLE_OCR=ON`. Windows and macOS enable it
after packaging is verified, so they stay green.

## Prior Art

* PR #1239 — synchronous Tesseract call, hardcoded `eng`, no packaging path.
* `dpscreenocr` — standalone Linux OCR tool with Tesseract.
* Windows Snipping Tool "Text Actions" — interactive text layer; inspiration for
  the follow-up phase rather than the MVP.

## FAQ

**Why Tesseract instead of a platform API?**
It works offline on all three platforms with one code path and is already
available in every major Linux distribution. Platform OCR can be added behind
`OcrEngine` later.

**Why not bundle OCR in the default build?**
It adds a hard dependency and tens of megabytes. `ENABLE_OCR` keeps source
builds and minimal packages working, matching the `ENABLE_IMGUR` precedent.

**Will the selection rectangle be exported with the image?**
No. The tool is an action; it draws nothing into the exported capture.

**Can the user correct misrecognized text?**
The result dialog is read-only in the MVP. The text is copied to the clipboard
so it can be pasted and edited anywhere.

## Errata

N/A
