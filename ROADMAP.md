# MangaViewer — Feature Roadmap

## Completed

### 1. Smooth scrolling (1st degree of smoothness)
- **Files:** `src/qgraphicsgridscrollitem.h/.cpp`, `src/qgraphicsmanagaview.cpp`
- Added `smoothScrollTo()` / `smoothScrollBy()` with an ease-out quad animation over ~250ms (~60fps via QTimer).
- Page turns (`go`/`back`, bound to Space/Down and Backspace/Up) now glide smoothly instead of jumping.
- Drag scrolling remains instant (direct manipulation), while discrete scroll actions animate.
- Toggle-able via `setSmoothScrollEnabled()`; falls back to instant scroll when disabled.

### 2. Image scraper
- **File:** `tools/scraper.py`
- Takes a website URL, extracts `<img src>`, `data-src`, `srcset`, `<link>`, `<source>` image URLs.
- Downloads images into a local folder (numbered in scrape order) ready to open in MangaViewer.
- Options: `--output`, `--delay`, `--limit`, `--workers`.
- Requires: `requests`, `beautifulsoup4`.

### 3. Photo merger
- **File:** `tools/merge_photos.py`
- Merges two images side-by-side or stacked with a user-controlled gap (`--gap` px).
- Scales images to a common height/width, honors EXIF orientation, supports `--bg` color.
- Output: PNG/JPEG. Requires: `Pillow`.

---

## Planned (next)

| # | Feature | Description |
|---|---------|-------------|
| 4 | **Library manager** | Browse a folder of manga/comics, track last-read position per series, auto-resume. |
| 5 | **Bookmarks & history** | Save named bookmarks per page; view recently-read history. |
| 6 | **Reading progress** | Per-chapter % progress shown in the progress bar; sync across sessions. |
| 7 | **Dark mode / themes** | Configurable background & foreground opacity, theme presets. |
| 8 | **CBZ/CBR import** | First-class import/export of CBZ/CBR archives (already reads zip/rar internally). |
| 9 | **Auto chapter downloader** | Scraper integration: give it a series URL, it downloads all chapters into the library. |
| 10| **Settings dialog** | GUI settings window (currently settings are only in settings.ini / shortcuts.xml). |

---

## How to build (C++/Qt app)

```bash
cd src
qmake mangaviewer.pro
make -j$(nproc)
```

> **Note:** The `qxtglobalshortcut` third-party library has a pre-existing link issue on this system (its X11 sources require the `qt5-x11extras` module which isn't installed). The core app and my smooth-scrolling changes compile cleanly; global hotkeys are the only affected feature.

## How to run the Python tools

```bash
# Scrape images from a site
python3 tools/scraper.py https://example.com/manga-chapter --output ./my_manga --delay 0.5

# Merge two photos side-by-side with a 30px gap
python3 tools/merge_photos.py photo1.jpg photo2.jpg --output merged.jpg --mode side-by-side --gap 30 --bg white

# Stack vertically with a 15px gap
python3 tools/merge_photos.py photo1.jpg photo2.jpg --output merged.png --mode stacked --gap 15 --bg black
```
