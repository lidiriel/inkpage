# inkpage

**inkpage** is a simple PDF editor for Linux, built with Qt 6: write, draw
and highlight on PDF documents, manage their pages, organize the notes in
layers and make scanned documents searchable with OCR. It is a fork of
[PDF4QT](https://github.com/JakubMelka/PDF4QT) by Jakub Melka.

Copyright (C) 2026 Ludovic Mercier. Based on PDF4QT, copyright (c) 2018-2026
Jakub Melka and Contributors.

inkpage is free software, released under the GNU General Public License
version 3 or later. It is provided without any warranty of any kind.

Source code: https://github.com/lidiriel/inkpage

## Contents

1. [Features](#1-features)
2. [Keyboard shortcuts](#2-keyboard-shortcuts)
3. [Installation](#3-installation)
4. [Building](#4-building)
5. [Debian package and releases](#5-debian-package-and-releases)
6. [Contributing](#6-contributing)
7. [Roadmap](#7-roadmap)
8. [History of the fork](#8-history-of-the-fork)
9. [Credits and licences](#9-credits-and-licences)

## 1. Features

### Writing and drawing (Insert menu and toolbar)

Everything drawn or written is stored as PDF annotations: separate objects
above the page, which stay editable and are shown by the other PDF readers.

- **Inline text**: drag a box and type in it directly; font, alignment,
  text colour, white, transparent or coloured background (Fill button,
  Ctrl+Shift+B). Double click to edit the text again. **Vertical text**
  (alignment button > Vertical Text): the letters are stacked one below the
  other, as in a crossword; other PDF readers show it vertical too.
- **Freehand pen** (mouse or graphics tablet, every pen sample, smooth
  curve) and **highlighter**; with a fill colour, the pen draws closed,
  filled shapes.
- **Shapes**: straight line, arrow, double arrow, rectangle, ellipse,
  polygon, polyline, filled or not; line styles solid, dashed, dash-dotted,
  dotted.
- **Style toolbar**: predefined colours and pen widths, any other colour,
  font. A click on a colour sets the line colour, Ctrl+click (or
  Shift+click) the fill colour. The style applies to the active tool or to
  the selected annotations.
- **Erasers**, like Xournal++: the eraser cuts the strokes under the circle,
  the stroke and object eraser deletes each whole stroke, text, note or
  image it touches, Delete Annotations removes the annotations clicked or
  enclosed in a rectangle.
- **Insert Vertical Space**: drag to move everything below the mouse (Ctrl:
  above) and make room on the page.
- Sticky notes (comment, help, note), images, hyperlinks, text markup
  (highlight, underline, strikeout, squiggly) of the selected text, page
  numbers; paste of text and images from the clipboard.
- **Annotation window** (Edit..., F2 or double click): text, font, colours,
  opacity, line width and style, line endings of the lines and polylines.
  Each change is one undo step.

### Pages (Pages menu and toolbar)

- Add a blank page after the current page, insert one before it,
  duplicate, delete, move up or down.
- Page backgrounds for the current page or all pages: plain, ruled, lines
  (with a margin on the left or on the right), graph (with a border, every
  5th line bold), dotted, isometric dotted, isometric graph and staves
  (the backgrounds of Xournal++). They are drawn under the page content, in
  a "Background" layer.

### Layers (sidebar, Layers page)

Layers are the optional content groups of the PDF: show or hide a layer,
print it or not, create, rename, delete and order the layers. New drawings
and texts go to the active layer, so the answers of a worksheet or the
handwritten notes can be hidden in one click.

### Reading and navigating

- **Hand Tool** (H): drag the pages without selecting or changing anything.
  Without a tool, a click selects an annotation and a drag from an empty
  area selects the annotations inside a rectangle (Ctrl or Shift adds them
  to the selection); the pages are moved by the Hand Tool, the wheel and the
  scroll bars.
- Documents open in the continuous layout (the wheel scrolls smoothly from
  one page to the next); the last page read of a document is remembered.
- Sidebar: outline (table of contents, editable: Add to the Outline from
  the Pages menu or a thumbnail), thumbnails, layers, attachments,
  signatures, list of the notes by page and author. It can be collapsed to
  a column of buttons.
- Page navigation (first page, page number, number of pages, last page) at
  the bottom left of the window, zoom at the bottom right.
- Search field in the menu bar (Ctrl+F) with two arrow buttons (previous and
  next result), advanced search (Ctrl+Shift+F),
  Help > Find Action to run any command by its name.

### OCR (Edit menu)

- **Recognize Text** (Ctrl+Alt+R): one click recognizes the scanned pages of
  the open document with the Tesseract engine and the language models of
  the system (`tesseract-ocr-*` packages). The text is written as an
  invisible, searchable and selectable layer named "text (OCR)"; the
  options are in Tools > Options > OCR.
- Recognize Text (Advanced): regions, review and correction of the words,
  exports, projects. Batch recognition of several files, preparation of
  the scanned pages (straighten, split, crop), Put OCR Text in a Layer for
  files recognized by another program (OCRmyPDF).

### Predictive text (Tools menu)

Word completion while an inline text is typed, off by default: Tools >
Predictive Text > Enable Predictive Text.

- After 3 letters, a list under the word shows the most frequent words
  starting with them (6 visible, 30 by scrolling). **Enter** puts the
  highlighted word in the text (Undo removes it), **Up/Down** and **Page
  Up/Down** move the highlight, **Alt+1...Alt+9** pick a visible word, a
  click picks it too, **Esc** closes the list (a second Esc validates the
  text). With no list shown, the keys do what they always do.
- French and English word lists; French completes elided words (`l'arb`:
  `l'arbre`) and moves the verb forms agreeing with the subject first
  (`nous mang`: `mangeons`, `j'ai mang`: `mangé`, `il faut mang`: `manger`).
- Tools > Predictive Text > Settings...: language (the language of the
  interface by default), letters typed before the suggestions, number of
  words, key putting the word in the text (Enter, Tab or both).
- Ported from Predictive Writer (https://github.com/lidiriel/predictwriter),
  a LibreOffice extension by the same author; not available for vertical
  text yet.

### Interface

- Toolbars at the top or on the right side of the window (View > Toolbar
  Position), customizable in Tools > Options > UI - Toolbars.
- Translations: French, Spanish and German are complete; the other
  languages of PDF4QT (Czech, Korean, Russian, Turkish, Chinese) translate
  the PDF4QT parts only.

### Plugins

Some functions are plugins, loaded from `lib/inkpage/plugins`. Each one can be
turned off in Tools > Options > Plugins (the change applies at the next
start).

| Plugin | Menu | What it does | Origin |
| ------ | ---- | ------------ | ------ |
| Editor | Edit > Editor (Ctrl+Shift+E) | Edits the page content itself: texts, images, shapes and freehand drawings of the page | PDF4QT |
| Object Inspector | Tools > Object Inspector | Explores the internal structure of the document: objects, decompressed streams, images, statistics; objects can be modified directly | PDF4QT |
| Predictive Text | Tools > Predictive Text | Word completion while an inline text is typed, off by default (see [Predictive text](#predictive-text-tools-menu)) | inkpage |
| Redact | Tools > Redact | Marks rectangles, texts or pages, then creates a redacted document: the content under the marks is removed from the file | PDF4QT |
| Scanner | Tools > Scanner | Scans pages with a SANE scanner (USB or network) and appends them to the document or creates a new one; network scanners are searched in the background | PDF4QT, extended by inkpage |
| Signature | Tools > Signature | Signs the document electronically (a drawn signature) or digitally with a certificate; certificates manager | PDF4QT |

The Scanner plugin is built only when SANE (`libsane-dev`) is found; the
Debian package always contains it.

### From PDF4QT

Form filling, digital signatures (sign, validate, certificates), encryption
(password or public key), document optimization, redaction (Tools >
Redact: the content under a mark is removed from the file), scanning (SANE
scanners), page content editor (Edit > Editor), object inspector, render to
images, colour management, static XFA forms (read only), multithreaded
rendering.

## 2. Keyboard shortcuts

The shortcuts can be changed in Tools > Options > Shortcuts.

| Action | Shortcut |
| ------ | -------- |
| Open, Save, Save As, Print, Close, Quit | Ctrl+O, Ctrl+S, Ctrl+Shift+S, Ctrl+P, Ctrl+W, Ctrl+Q |
| Undo, Redo | Ctrl+Z, Ctrl+Shift+Z |
| Find (search field), Advanced Find | Ctrl+F, Ctrl+Shift+F |
| Find Next, Find Previous | F3, Shift+F3 |
| Hand Tool | H |
| Fit Width, Fit Height | W, Shift+H |
| Zoom In, Zoom Out | Ctrl++, Ctrl+- |
| Single page, Continuous, Two pages, Two columns, First page on right side | Ctrl+1 ... Ctrl+5 |
| Fullscreen | Ctrl+L |
| Rotate Right, Rotate Left | Ctrl+Shift++, Ctrl+Shift+- |
| Edit the selected annotation, Delete it | F2, Delete |
| Fill (background of the inline text, fill of the shapes) | Ctrl+Shift+B |
| New outline item (Outline page of the sidebar) | Ctrl+B |
| Recognize Text (OCR) | Ctrl+Alt+R |
| Page Geometry | Ctrl+Shift+R |
| Options | Ctrl+K |
| Edit page content (Editor) | Ctrl+Shift+E |

While the word list of Predictive Text is shown, Enter (or the key chosen in
its settings) puts the highlighted word in the text, Up/Down and Page
Up/Down move the highlight, Alt+1...Alt+9 pick a word and Esc closes the
list.

While the page content is edited, the Editor tools have one-letter
shortcuts (T text, F freehand, R rectangle, L line...), shown in the Edit >
Editor menu.

## 3. Installation

Install the Debian package of a release (Debian 13 "trixie", amd64):

    sudo apt install ./inkpage_<version>_amd64.deb

The package depends on the Qt 6 libraries of the distribution. It
recommends the OCR language models `tesseract-ocr-eng`, `tesseract-ocr-osd`
(page orientation) and `tesseract-ocr-fra`; install the models of your
languages with `sudo apt install tesseract-ocr-<language>`
(`tesseract-ocr-all` for all of them). Other models can be downloaded or
imported in Edit > Manage OCR Languages.

The settings are stored in `~/.config/inkpage/inkpage.ini`; the man page
(`man inkpage`) describes the command line options.

## 4. Building

inkpage is built on Linux with CMake, a C++20 compiler and the packages of
the distribution. It is developed on Debian 13 (GCC 14, Qt 6.8.2).

### Dependencies

Install the development packages (Debian names):

    sudo apt install build-essential cmake ninja-build git \
        qt6-base-dev qt6-svg-dev qt6-tools-dev qt6-l10n-tools \
        liblcms2-dev libopenjp2-7-dev libtbb-dev libssl-dev \
        libfreetype-dev libjpeg-dev libpng-dev zlib1g-dev \
        libtesseract-dev libleptonica-dev libsane-dev pkg-config

Tesseract and Leptonica (OCR) are found with pkg-config, Debian does not
install their CMake configuration files. Without them, the OCR feature is
disabled with a warning (or set `PDF4QT_ENABLE_OCR=OFF`). Without SANE
(`libsane-dev`), the Scanner plugin is not built.

Blend2D and Clipper2 are not packaged by Debian. Their sources are on
GitHub; inkpage is tested with these versions (the ones used by PDF4QT
1.7.0.0):

| Library                    | Repository                                | Commit    |
| -------------------------- | ----------------------------------------- | --------- |
| AsmJit (needed by Blend2D) | https://github.com/asmjit/asmjit          | `c878602` |
| Blend2D                    | https://github.com/blend2d/blend2d        | `6dbc2ce` |
| Clipper2                   | https://github.com/AngusJohnson/Clipper2  | `21ebba0` |

The script `scripts/build-deps.sh` clones them at these commits, builds
them and installs them into `<DEPS_DIR>/install` (`DEPS_DIR` defaults to
`../deps`, next to the inkpage repository). It needs `git`, `cmake` and
`ninja`:

    DEPS=$HOME/inkpage-deps
    scripts/build-deps.sh $DEPS

To build them by hand instead:

    DEPS=$HOME/inkpage-deps
    git clone https://github.com/asmjit/asmjit
    git -C asmjit checkout c87860217e43e2a06060fcaae5b468f6a55b9963
    git clone https://github.com/blend2d/blend2d
    git -C blend2d checkout 6dbc2cefbc996379e07104e34519a440b49b15d7
    git clone https://github.com/AngusJohnson/Clipper2
    git -C Clipper2 checkout 21ebba05db8894f0c7217ad35ea518080f324946

    cmake -S blend2d -B build-blend2d -G Ninja -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX=$DEPS/install -DBLEND2D_STATIC=OFF \
          -DASMJIT_DIR=$PWD/asmjit
    cmake --build build-blend2d && cmake --install build-blend2d

    cmake -S Clipper2/CPP -B build-clipper2 -G Ninja -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX=$DEPS/install -DBUILD_SHARED_LIBS=ON \
          -DCLIPPER2_EXAMPLES=OFF -DCLIPPER2_TESTS=OFF -DCLIPPER2_UTILS=ON
    cmake --build build-clipper2 && cmake --install build-clipper2

The sources (`src/`) and build trees (`build/`) are only needed to build the
libraries and can be deleted. inkpage needs `$DEPS/install` to build, and at
run time, since the libraries are loaded from `$DEPS/install/lib`.

### Building inkpage

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_PREFIX_PATH=$DEPS/install \
          -DCMAKE_BUILD_RPATH=$DEPS/install/lib
    cmake --build build

The application is `build/bin/inkpage`, its private libraries are in
`build/lib/inkpage` and the plugins in `build/lib/inkpage/plugins`. Every
`*.so` file of the plugin directory is loaded: delete the stale files there
when a plugin is removed.

### Tests

The unit tests are QtTest programs in `build/bin`, run by ctest (the GUI
tests use the offscreen platform):

    ctest --test-dir build -j4

The OCR tests use the model archives of `ocr/tesseract/fast` and, when it is
installed, the French model of the system.

### CMake options

|                  Option      |     Description                                          |
| ---------------------------- | -------------------------------------------------------- |
| `CMAKE_BUILD_TYPE`           | Release or Debug                                         |
| `CMAKE_PREFIX_PATH`          | Prefix where Blend2D and Clipper2 are installed          |
| `PDF4QT_BUILD_TESTS`         | Build the unit tests, ON by default                      |
| `PDF4QT_ENABLE_OCR`          | Build the OCR feature (Tesseract), ON by default         |
| `PDF4QT_OCR_REQUIRED`        | Fail when Tesseract or a declared OCR model is missing instead of disabling OCR, OFF by default (ON for the Debian package) |
| `INKPAGE_SCANNER_REQUIRED`   | Fail when SANE is not found instead of skipping the Scanner plugin, OFF by default (ON for the Debian package) |
| `INKPAGE_BUNDLE_DEPS`        | Install Blend2D and Clipper2 with the private libraries (Debian package), OFF by default |
| `INKPAGE_INSTALL_OCR_MODELS` | Install the built-in OCR language models of `ocr/tesseract`, ON by default (OFF for the Debian package) |
| `PDF4QT_ENABLE_COVERAGE`     | Source based code coverage of clang (llvm-cov), OFF by default |

## 5. Debian package and releases

### Debian package

    scripts/build-deb.sh [DEPS_DIR] [BUILD_DIR]

The script makes a Release build in `build-deb` (without the tests) and
creates `build-deb/inkpage_<version>_amd64.deb` with `cpack`. The package
installs inkpage in `/usr`; its private libraries, and Blend2D and Clipper2
(not packaged by Debian), go to `/usr/lib/<triplet>/inkpage`. The other
dependencies are Debian packages, computed by `dpkg-shlibdeps` (package
`dpkg-dev`). The OCR and the Scanner plugin are built in: the configuration
fails without Tesseract or without `libsane-dev`. The package ships no OCR
language model. It is checked with `lintian`.

### Version and releases

The version of inkpage (shown by `inkpage --version` and the About dialog,
and the version of the Debian package) is taken from the git tag of the
release, `vX.Y.Z`:

| Source tree                         | Version               |
| ----------------------------------- | --------------------- |
| at the tag `v0.3.0`                 | `0.3.0`               |
| 5 commits after the tag             | `0.3.0+git5.g1a2b3c4` |
| with uncommitted changes            | `0.3.0+dirty`, `0.3.0+git5.g1a2b3c4.dirty` |
| no tag, or no git checkout          | `INKPAGE_BASE_VERSION` of `CMakeLists.txt` (with `+gitN.gHASH` in a checkout) |

A development snapshot is sorted by Debian after the release and before the
next one; its package gets a changelog entry of its own. To make a release:

1. add the entry of the release at the top of `packaging/changelog`
   (`inkpage (X.Y.Z) unstable; urgency=medium`) and
   `<release version="X.Y.Z" date="..."/>` to
   `Desktop/io.github.inkpage.metainfo.xml`, and commit them;
2. run `scripts/release.sh X.Y.Z`: it checks the entries and creates the
   annotated tag `vX.Y.Z` (it does not push it);
3. run `scripts/build-deb.sh` and `git push origin vX.Y.Z`.

The configuration fails at a release tag whose version is missing in the
changelog or in the metainfo.

## 6. Contributing

### Source layout

| Folder | Content |
| ------ | ------- |
| `Pdf4QtLibCore/` | PDF engine: parser, document model, rendering, writer, OCR core |
| `Pdf4QtLibWidgets/` | Page widget, annotation tools, page content editor |
| `Pdf4QtLibGui/` | Application shell: main window, program controller, sidebar, dialogs, toolbars |
| `Pdf4QtOcrTesseract/` | Adapter of the Tesseract engine |
| `Pdf4QtEditorPlugins/` | Plugins: Editor, ObjectInspector, Signature, Redact, Scanner, PredictiveText (with its word lists in `data/`) |
| `InkPage/` | The application (`main.cpp`) |
| `UnitTests/` | QtTest programs, one per area |
| `translations/` | `PDF4QT_<language>.ts` files |
| `Desktop/`, `packaging/`, `cmake/`, `scripts/` | Desktop file, icon and metainfo; Debian files and man page; CMake modules; build, package and release scripts |
| `ocr/` | Built-in Tesseract models used by the tests |
| `3rdparty_licenses/` | Licences of the libraries and icon sets |

The folders keep their upstream names (`Pdf4QtLibCore`, ...) so that the
fixes of PDF4QT can be merged more easily.

### Conventions

- C++20, Qt 6; the build must stay warning-free with `-Wall -Wextra`.
- Follow the PDF4QT style: CRLF line endings for the sources, CMake and qrc
  files, `Q_EMIT` (not `emit`, `QT_NO_EMIT` is defined), every
  user-visible string in `tr()`, no anonymous namespaces.
- A licence header on every source file: the files from PDF4QT keep their
  MIT header, the files written for inkpage get the GPL-3.0-or-later header
  (see `Pdf4QtLibCore/sources/pdfpageorganizer.h`).
- A test for every new feature or fix; all the tests pass before a commit.

### Icons

The toolbar, menu and sidebar icons are SVG files in
`Pdf4QtLibGui/resources/` (about 120) and in the folder of each plugin.
They are listed in a resource file (`pdf4qtlibgui.qrc`, `icons.qrc` of the
plugins) and compiled into the program, so a rebuild is needed after
changing them. The application icon is `InkPage/app-icon.svg` (same file as
`Desktop/io.github.inkpage.svg`).

An icon taken from an icon set is recorded with its origin and licence in
`3rdparty_licenses/icons_origin.txt`; the licence text of the set must be in
`3rdparty_licenses/`. The icons drawn for inkpage follow the colours of the
sets in use (blue `#3689e6`, orange `#ffb300`, grey `#555761`).

### Translations

The strings are extracted with the `inkpage_lupdate` target
(`cmake --build build --target inkpage_lupdate`), translated with Qt
Linguist in `translations/PDF4QT_<language>.ts` and compiled at the build.
French, Spanish and German are complete; Czech comes next.

### Upstream documents

`PDF4QT_README.md`, `PDF4QT_RELEASES.txt` and `PDF4QT_NOTES.txt` (PDF 2.0
conformance notes) are the documents of PDF4QT 1.7.0.0, kept for reference.

## 7. Roadmap

- Translations: Czech, then the other languages.
- Predictive text: prediction from the previous words (n-gram model, as in
  Predictive Writer), next word after a space, German and Spanish word
  lists, word frequencies for English.
- Remove the functions of the PDF4QT libraries that inkpage does not use.

## 8. History of the fork

PDF4QT is a complete PDF suite: a rendering library and several applications
(viewer, editor, page manipulator, document comparison, command line tool),
for Windows and Linux.

inkpage started in November 2026 from the PDF4QT 1.7.0.0 release, with the
goal of a lighter editor for Linux only:

- Only the editor application is kept. The viewer, PageMaster, Diff,
  LaunchPad, PdfTool, the JBIG2 viewer, the example generator, the code
  generator and the Windows packaging (Wix installer) were removed, with
  the Windows, macOS, vcpkg and Flatpak code.
- The text-to-speech player, the stamps and the Dimensions, Output
  Preview, Audio Book and Soft Proofing plugins were removed.
- The build uses the distribution packages instead of vcpkg.
- New features: see [Features](#1-features) and `packaging/changelog`.

## 9. Credits and licences

### Acknowledgements

This software is based in part on the work of the Independent JPEG Group.

Portions of this software are copyright © 2019 The FreeType
Project (www.freetype.org). All rights reserved.

The inkpage icon is "Widget Layout Page Paper Office" by efeaco, from the
Duotone Interface Icons collection on SVG Repo
(https://www.svgrepo.com/svg/381941/widget-layout-page-paper-office),
licensed under the Creative Commons Attribution License
(https://creativecommons.org/licenses/by/4.0/; SVG Repo does not state the
version).

Most toolbar, menu and sidebar icons come from PDF4QT. About sixty of them were
replaced by icons of free icon sets: FreeCAD (LGPL-2.1+, some CC-BY-SA-4.0),
the Xournal++ colour icons (GPL-3+, Nararyans R.I.), Numix (GPL-3+), Papirus
(GPL-3) and the Tango icon theme (CC0, public domain); the sidebar, Find,
page and Options icons are drawn for inkpage (GPL-3+). The origin and
licence of each replaced file are listed in
`3rdparty_licenses/icons_origin.txt`.

The page backgrounds Lines, Graph, Dotted, Isometric and Staves (Pages >
Background) are the page backgrounds of Xournal++
(https://github.com/xournalpp/xournalpp, GPL-2.0-or-later), drawn with the
same sizes, colors and algorithms (`src/core/view/background`). The erasers
and the Insert Vertical Space tool follow the behaviour of Xournal++.

The word lists of Predictive Text come from Predictive Writer: the French
word forms and grammar tags are generated from the Hunspell dictionary
"Dictionnaires Français Dicollecte" (Grammalecte, MPL-2.0), the English
ones from the Hunspell en_US dictionary (SCOWL licence); the French word
frequencies come from FrequencyWords by Hermit Dave (OpenSubtitles 2018)
and the scores of the elided pairs from French Wikipedia, both CC BY-SA
4.0. Details in `3rdparty_licenses/wordlists_notice.txt`.

### Licence

inkpage is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version. See the `LICENSE` file.

Copyright (C) 2026 Ludovic Mercier.

inkpage is derived from PDF4QT 1.7.0.0, copyright (c) 2018-2026 Jakub Melka
and Contributors. PDF4QT was originally licensed under the GNU Lesser General
Public License version 3 (LGPLv3) and has been relicensed under the MIT
License by its original author since April 27, 2025. The MIT License allows
the PDF4QT code to be used in a GPL program, on condition that its copyright
and permission notice are kept: they are in the `PDF4QT_LICENSE` file, and in
the header of the source files that come from PDF4QT. These files remain
available under the MIT License as well; the files written for inkpage carry
a GPL header.

This software also uses several third-party libraries, and users must comply
with the licenses of those third-party components. Their license texts are in
the `3rdparty_licenses` folder; they are installed with inkpage in
`share/inkpage/licenses` and can be opened from the About dialog. All of
them can be used in a GPLv3 program. FreeType is dual-licensed under the
FreeType License (FTL) or the GNU GPL version 2 or later; inkpage uses it
under the terms of the GPL.

The icons taken from other icon sets are listed in
`3rdparty_licenses/icons_origin.txt`, with their license texts in the same
folder. The Papirus icons are licensed under the GPL version 3 only: while they
are included, inkpage as a whole is distributed under the GPL version 3.

### Third-party libraries

| Library | Licence |
| ------- | ------- |
| Qt 6, https://www.qt.io/ | LGPL-3.0 |
| libjpeg, https://www.ijg.org/ | IJG licence |
| libpng, http://www.libpng.org/ | PNG Reference Library License |
| FreeType, https://www.freetype.org/ | GPL-2.0+ option of its FTL/GPL dual licence |
| OpenJPEG (JPEG 2000), https://www.openjpeg.org/ | BSD-2-Clause |
| OpenSSL, https://www.openssl.org/ | Apache-2.0 |
| LittleCMS, http://www.littlecms.com/ | MIT |
| zlib, https://zlib.net/ | zlib licence |
| oneTBB, https://github.com/uxlfoundation/oneTBB | Apache-2.0 |
| Blend2D, https://blend2d.com/ (with AsmJit, https://asmjit.com/) | zlib licence |
| Clipper2, https://github.com/AngusJohnson/Clipper2 | BSL-1.0 |
| Tesseract OCR, https://github.com/tesseract-ocr/tesseract (OCR) | Apache-2.0 |
| Leptonica, http://www.leptonica.org/ (OCR) | BSD-2-Clause |
| Tesseract language models, https://github.com/tesseract-ocr/tessdata_fast (OCR) | Apache-2.0 |
| SANE, http://www.sane-project.org/ (Scanner plugin) | GPL-2.0+ with an exception for the backends |
| Word lists of Predictive Text (data files, see above) | MPL-2.0, SCOWL licence, CC BY-SA 4.0 |

### Disclaimer

inkpage is a personal project built on the work of Jakub Melka, who wrote
PDF4QT in his free time. *Bugs in inkpage should be reported to inkpage, not
to the PDF4QT project*.
