# OCR text recognition

Flameshot can copy text from a capture through an optional Tesseract-backed
**Copy text** tool. OCR is compiled out by default.

## Building

Install Tesseract and Leptonica development files, then configure with
`ENABLE_OCR=ON`.

Debian/Ubuntu:

```shell
sudo apt install libtesseract-dev libleptonica-dev \
  tesseract-ocr-eng tesseract-ocr-ara tesseract-ocr-heb tesseract-ocr-spa \
  tesseract-ocr-rus tesseract-ocr-chi-sim tesseract-ocr-fra tesseract-ocr-hin
cmake -S . -B build -DENABLE_OCR=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
```

Fedora:

```shell
sudo dnf install tesseract-devel leptonica-devel \
  tesseract-langpack-eng tesseract-langpack-ara tesseract-langpack-heb \
  tesseract-langpack-spa tesseract-langpack-rus tesseract-langpack-chi_sim \
  tesseract-langpack-fra tesseract-langpack-hin
cmake -S . -B build -DENABLE_OCR=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
```

macOS:

```shell
brew install tesseract tesseract-lang
cmake -S . -B build -DENABLE_OCR=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DQt6_DIR="$(brew --prefix qt6)/lib/cmake/Qt6"
cmake --build build -j
```

Windows (vcpkg):

```powershell
vcpkg install tesseract:x64-windows
cmake -S . -B build -DENABLE_OCR=ON `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config RelWithDebInfo
```

vcpkg does not install language data. Download the `tessdata_fast` files for the
supported languages and place them in `tessdata/` next to `flameshot.exe`.

## Language data

Tesseract needs `*.traineddata` files at runtime. Flameshot searches, in order:

1. `TESSDATA_PREFIX` (pointing either at the tessdata directory or its parent)
2. `<application dir>/tessdata`
3. `<application dir>/flameshot/tessdata`
4. macOS: `<app bundle>/Contents/Resources/tessdata`
5. Linux: `<prefix>/share/flameshot/tessdata`, then the common distro locations
   `/usr/share/tesseract-ocr/5/tessdata`, `/usr/share/tesseract-ocr/4.00/tessdata`,
   `/usr/share/tessdata`, and `/usr/local/share/tessdata`
6. Tesseract's compiled-in default location

For local development, copy or symlink the system `tessdata` directory next to
the built executable, or set `TESSDATA_PREFIX`:

```shell
export TESSDATA_PREFIX=/usr/share/tesseract-ocr/5/tessdata
./build/src/flameshot
```

Text is placed on the clipboard through the Flameshot daemon, like the existing
copy tool. When testing a build tree, start the daemon first by running the
binary without arguments (`./build/src/flameshot`), or install Flameshot so
DBus can start it on demand.

The default, `ocrLanguage=auto`, recognizes with every installed language from
the supported set:

| Language | Pack |
|---|---|
| English | `eng` |
| Arabic | `ara` |
| Hebrew | `heb` |
| Spanish | `spa` |
| Russian | `rus` |
| Mandarin Chinese (Simplified) | `chi_sim` |
| French | `fra` |
| Hindi | `hin` |

Set a single pack (`ocrLanguage=eng`) or a `+` separated list
(`ocrLanguage=eng+ara`) in the config file, or choose one in
**Configuration → Interface → OCR language**. Uninstalled components are
dropped; if none are left, Flameshot falls back to `eng` when it is installed.
The shortcut can be rebound as `TYPE_OCR` in the Shortcuts tab. Recognition with
several languages is slower and slightly less accurate than a single pack, so
the picker is the better choice when the language is known.

Chinese is recognized, but the current result is segmented one character per
line; proper Chinese word segmentation is a follow-up.

## Usage

1. Start a capture (`flameshot gui`).
2. Select the region containing text.
3. Click the **Copy text** button or press `O`. Existing configurations do not
   show the new button by default; enable it under
   **Configuration → Interface → Button Selection**, or use the shortcut.
4. Wait for "Recognizing text..." to finish.

The recognized text is copied to the clipboard. A read-only preview dialog
shows the result and provides a **Copy** button.

## Distribution notes

Official packages that enable OCR must ship both the Tesseract libraries and
language data:

Package every supported language so `auto` works out of the box:
`eng ara heb spa rus chi_sim fra hin`.

- Debian/Ubuntu: depend on `tesseract-ocr` and the
  `tesseract-ocr-{eng,ara,heb,spa,rus,chi-sim,fra,hin}` packages.
- RPM: depend on `tesseract` and the matching `tesseract-langpack-*` packages.
- Snap: add `tesseract-ocr` and the language packages to `stage-packages`.
- Flatpak: add a Tesseract module and place the eight `traineddata` files in the
  app.
- Windows: ship `tesseract.dll`, `leptonica.dll`, and `tessdata/` containing the
  eight files.
- macOS: copy the dylibs into `Frameworks`, place `tessdata` in
  `Contents/Resources`, and re-sign the bundle.

With `tessdata_fast` the eight packs total roughly 15–25 MB
(`eng.traineddata` alone is about 4 MB). The larger `tessdata_best` models are
more accurate but several times bigger. Tesseract is Apache-2.0 and Leptonica is
BSD-2-Clause; both are compatible with Flameshot's GPL-3.0-or-later license. Add
the corresponding notices to packaged builds.

## Manual test checklist

There is no automated OCR test suite. Before submitting changes, verify:

- [ ] Single-line, multi-line, punctuation, and mixed-case text.
- [ ] A selection on a HiDPI screen and on a secondary monitor.
- [ ] Light and dark backgrounds.
- [ ] Each supported script: Latin (`eng`/`spa`/`fra`), Arabic (`ara`, RTL),
      Hebrew (`heb`, RTL), Cyrillic (`rus`), Devanagari (`hin`), Han
      (`chi_sim`).
- [ ] `ocrLanguage=auto` with all packs installed, and with only some installed.
- [ ] `ocrLanguage=eng+ara` and a pack that is not installed.
- [ ] A selection containing no text shows "No text was recognized" and does
      not clear the clipboard.
- [ ] Clipboard content when the daemon is running and when it is not.
- [ ] Closing the capture editor while recognition is in progress.
- [ ] A build/runtime without `tessdata` reports a clear error instead of
      crashing.
- [ ] An existing configuration from a build without OCR still opens and the
      tool is reachable through its shortcut.
