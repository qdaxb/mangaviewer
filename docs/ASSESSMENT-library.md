# Integration assessment — pipeline/integration-library

Assessor merged the six executor branches onto `pipeline/orchestration-library` (`6aeb06e`, product base `master` `2cf5066`) as `pipeline/integration-library`. **No merge conflicts.** Owned files were disjoint. No committed stubs.

| Package | Branch | SHA | Owned files |
|---|---|---|---|
| pkg-library-build | `exec3/library-build` | `1edca49` | `src/mangaviewer.pro` |
| pkg-series-resolve | `exec3/series-resolve` | `b91c90a` | `seriesresolver.{h,cpp}`, `filemanager.{h,cpp}` |
| pkg-progress | `exec3/progress` | `df02e0b` | `readingprogress.{h,cpp}` |
| pkg-library-data | `exec3/library-data` | `a91a4b7` | `librarytypes.h`, `libraryscanner.{h,cpp}`, `thumbnailcache.{h,cpp}` |
| pkg-library-ui | `exec3/library-ui` | `d724955` | `librarytheme.h`, `librarycarddelegate.{h,cpp}`, `librarywindow.{h,cpp}` |
| pkg-library-integrate | `exec3/library-integrate` | `9e2ac25` | `qgraphicsmanagaview.{h,cpp}`, `main.cpp`, `viewercommand.cpp`, `resources/shortcuts.xml`, `shortcutmanager.cpp`, `resources/readme.html`, `settingsdialog.cpp` |

Environment: Ubuntu, g++ 13.3.0, Qt 5.15.13, `qmake` 3.1. Generated library: `/tmp/mv-library` (Alpha 8 mixed + `ch7.cbz`, Nested 6, unicode 5, Empty Series, plus assessor **WebP Series** folder + `.cbz`). Runtime: `xvfb-run -a -s "-screen 0 1280x800x24"`.

**Overall verdict: PASS**

No remaining problems need redistribution.

---

## Executor review

- `src/librarytypes.h` matches the canonical header.
- `src/mangaviewer.pro` has `QT += concurrent` and every new source/header. The link line includes `-lQt5Concurrent`; GNU ld `--as-needed` drops `DT_NEEDED` because `QtConcurrent::run` is header-only. Compile defines `QT_CONCURRENT_LIB`.
- Scanner skips Empty Series. Alpha lists 8 chapters (`ch1`…`ch6`, `ch7.cbz`, `ch10`; `ch2` before `ch10`). Nested flattened `Vol1/ch1`…`Vol2/ch3`. Unicode title `漫画シリーズ` preserved.
- Library window is top-level, opaque Fusion, tokens from `librarytheme.h`. Reader stays translucent.
- Progress JSON lives under `~/.local/share/mangaviewer/progress.json`. `settings.ini` has no `lastPage` / `[progress]` maps.

---

## Assessor fixes (small)

1. **`ZipFileLoader::close` uninitialized `fex`** (`src/zipfileloader.cpp`). Constructor now sets `fex=NULL`. `close()` only calls `fex_close` when `isOpend && fex!=NULL`, then nulls the pointer. Reachable from `FileManager::loadFromZipFile` on a failed archive open (destructor / next `load()`). Scanner/resolver already used fex directly to avoid this.
2. **Right/Left no longer force page 0** (`src/qgraphicsmanagaview.cpp`). `nextChapter()` / `previousChapter()` no longer `init(0)` after `load()`, so in-progress destinations restore the stored file index.
3. **CLI overrides last-read** (`src/qgraphicsmanagaview.cpp`). Constructor skips `lastfolder` when `argv` names an existing path, so `./mangaviewer /tmp/mv-library` opens the library instead of also showing the previous chapter.
4. **Empty series overlay** (`src/qgraphicsmanagaview.cpp`). `PathKind::Empty` uses `No chapters found: <path>` (same as an empty Series).
5. **Series-page progress meta** (`src/librarywindow.cpp`). `onProgressChanged` refreshes the “N chapters · completed · in progress” line, not only the chapter rows.
6. **WebP** (`src/filemanager.cpp`, `src/viewercommand.cpp`, `README.md`). See WebP row below.

---

## PASS/FAIL table

| # | Check | Result | Evidence |
|---|---|---|---|
| 1 | Clean `cd src && qmake && make -j$(nproc)`; no errors; no new warnings in new files; QtConcurrent | **PASS** | Rebuild exit 0. `src/mangaviewer` executable. New units compiled with `-Wall -Wextra` and no warnings. Link command includes `libQt5Concurrent.so`. |
| 2a | Startup, empty `lastfolder`, Manga Folders `/tmp/mv-library`: Library window, dark opaque grid, series + thumbnails, no Empty Series card. Alpha 8 chapters including `ch7.cbz` | **PASS** | Window `MangaViewer Library` 1100×740. Cards: Alpha (8, cover `A1 p1`), Nested (6, `N11 p1`), `漫画シリーズ` (5, `U1 p1`). No Empty Series. Artifact: `/opt/cursor/artifacts/library-home.png`. |
| 2b | Search filters the grid. Opening a series lists chapters in natural order; nested as `Vol1/ch1`…`Vol2/ch3` | **PASS** | Search `Alpha` hides Nested and unicode. Nested series page: six rows `Vol1/ch1`…`Vol2/ch3`. Artifacts: `/opt/cursor/artifacts/library-search.png`, `/opt/cursor/artifacts/library-series-page.png`. |
| 2c | Opening a chapter opens the reader. Right next / Left previous, including across `.cbz`. No wrap | **PASS** | Nested `Vol1/ch2` → Right `Vol1/ch3`. Alpha CLI: `ch1` → Right `ch2` → … → `ch7.cbz` (`A7 p1`) → `ch10` → Right overlay `Last chapter`; Left to `ch1` overlay `First chapter`. Artifacts: `/opt/cursor/artifacts/reader-next-chapter.png`, `/opt/cursor/artifacts/cli-alpha-cbz.png`, `/opt/cursor/artifacts/cli-alpha-last.png`, `/opt/cursor/artifacts/cli-alpha-first.png`. |
| 2d | CLI series opens `ch1` or last-read chapter. Library root opens library, not one giant series. Image-only folder still opens | **PASS** | `./mangaviewer "Alpha Series"` → `ch1` / `A1 p1`. Nested CLI with progress → `Vol1/ch2`. `./mangaviewer /tmp/mv-library` → Library only (no mapped reader). `/tmp/mv-images-win` → `WIN p1`, not `ch1`. Artifacts: `/opt/cursor/artifacts/cli-alpha.png`, `/opt/cursor/artifacts/cli-library-root.png`, `/opt/cursor/artifacts/cli-images-win.png`. |
| 2e | Reading progress: read to page N, quit, relaunch resumes; library card shows progress. `progress.json` under AppData; `settings.ini` has no progress maps | **PASS** | After reading Alpha `ch1` to file index 2: `~/.local/share/mangaviewer/progress.json` `lastPage=2`, `completed=true`, series `lastChapter=…/ch1`. No `src/progress.json`. INI has `lastfolder`/`lastfile` only (`lastPage` not in file). Relaunch no CLI: reader `A1 p3`, counter `3/3 …/ch1`. Library badges `1/8`, `0/6`, `0/5`. Artifacts: `/opt/cursor/artifacts/resume-reader.png`, `/opt/cursor/artifacts/resume-counter.png`, `/opt/cursor/artifacts/library-progress-badge.png`. |
| 2f | Ctrl+L toggles library/reader. Settings (Ctrl+Comma) still work. M-on-page-1 crash guard; round-1/round-2: chapter counter, smooth scroll, live settings | **PASS** | Ctrl+L from reader shows Library. Ctrl+Comma: readable `MangaViewer Settings`, Smooth scrolling checked. `M` on first page: process alive. Counter `3/3` after `P`. Artifacts: `/opt/cursor/artifacts/library-ctrl-l.png`, `/opt/cursor/artifacts/settings-dialog.png`, `/opt/cursor/artifacts/cli-alpha-m.png`. |
| 2g | No crash on archive page counting. Guard `ZipFileLoader::close` if reachable | **PASS** | Resolver/scanner count archive images via fex (empty.cbz omitted, pageCount 0). `empty.cbz` and a corrupt `.cbz` CLI: process stayed up. Assessor guarded `ZipFileLoader` as in fix 1. |
| 3 | Unicode series CLI | **PASS** | Overlay `Loaded Folder:…/漫画シリーズ/第1話`, page `U1 p1`. Artifact: `/opt/cursor/artifacts/cli-unicode.png`. |
| 4 | Thumbnails on disk | **PASS** | JPEGs under `~/.cache/mangaviewer/thumbnails/`. |
| 5 | Python tools | **PASS** | `python3 -m py_compile tools/scraper.py tools/merge_photos.py`. |
| 6 | **WebP** folder chapter + `.cbz` of `.webp` pages: count, thumbnail, open, navigate. `QImageReader` includes `webp`. Case-insensitive `.WEBP` | **PASS** | Plugin `qt5-image-formats-plugins` installed; `QImageReader::supportedImageFormats()` includes `webp`. `FileManager::isSuffixAcceptable("WEBP")` true. WebP Series: folder `ch1` **4** pages (3 `.webp` + `page04.WEBP`), `ch2.cbz` **3** pages. Library card cover `W1 p1`, **2 chapters**. CLI series → `ch1` `W1 p1`; Right → `ch2.cbz` `W2 p1`; Left back to `ch1`. README notes the Debian/Ubuntu plugin package. Artifacts: `/opt/cursor/artifacts/library-webp-home.png`, `/opt/cursor/artifacts/webp-ch1.png`, `/opt/cursor/artifacts/webp-ch2-cbz.png`, `/opt/cursor/artifacts/webp-back-ch1.png`. |

---

## Notes (not failures)

- X11 global hotkeys (`Ctrl+Alt+O`, `Alt+\``) still fail on the stub. Expected.
- Bundled `unrar/` / `zlib/` / `qxtglobalshortcut` warnings are pre-existing.
- `empty.cbz` (no images) is omitted from Alpha’s chapter list (plan allows omit or list with `pageCount==0`).
- Recently read compact row appears after any series has `lastReadMs>0`.
- Qt 5 WebP decode needs `qt5-image-formats-plugins` at **runtime**, not at compile time.

---

## Screenshots

Library home (opaque dark grid, three original series, no Empty Series):

![Library home](/opt/cursor/artifacts/library-home.png)

Search `Alpha`:

![Library search](/opt/cursor/artifacts/library-search.png)

Nested series page (`Vol1/ch1`…`Vol2/ch3`):

![Series page](/opt/cursor/artifacts/library-series-page.png)

Reader after Right into the next chapter:

![Next chapter](/opt/cursor/artifacts/reader-next-chapter.png)

Progress badges (`1/8`, `0/6`, `0/5`) plus Recently read:

![Progress badge](/opt/cursor/artifacts/library-progress-badge.png)

WebP series card, folder chapter, and Right into the WebP `.cbz`:

![WebP library](/opt/cursor/artifacts/library-webp-home.png)
![WebP ch1](/opt/cursor/artifacts/webp-ch1.png)
![WebP cbz](/opt/cursor/artifacts/webp-ch2-cbz.png)
