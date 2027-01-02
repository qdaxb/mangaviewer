# Integration assessment — pipeline/integration

Assessor merged `exec/settings-build` (`45c7122`), `exec/viewer` (`a7c3c58`), `exec/smooth-scroll` (`6dc03f4`), `exec/shortcuts` (`a796f82`), and `exec/runtime-hygiene` (`aff5728`) onto `pipeline/orchestration` as `pipeline/integration`. No merge conflicts.

Environment: Ubuntu, g++ 13, Qt 5.15.13, `qmake` 3.1. Sample pages: eight 600×900 PNGs in `/tmp/mv-sample`. Runtime checks used `xvfb-run -a -s "-screen 0 1280x800x24"`.

**Overall verdict: PASS**

---

## Executor review

All five packages stayed inside their owned files. Shared API contract is implemented: public `applyToUi` / `applyFromUi`, `settingsApplied()`, getters, viewer `applyDisplaySettings()`, scroll `setFitWidth` / `setMaxWidth` / spacing setters.

| Package | Branch | Owned files | Notes |
|---|---|---|---|
| pkg-settings-build | exec/settings-build | `mangaviewer.pro`, `settingsdialog.{ui,h,cpp}` | Compile blockers, post-link copy, readable dialog, Move Down, `sync()`, numbered `MangaFolders`, Shortcuts tab. |
| pkg-viewer | exec/viewer | `qgraphicsmanagaview.{h,cpp}` | Connects `settingsApplied`, applies display settings, fresh `QSettings` on close, `go`/`back` guards, `gotoPage` returns 0. |
| pkg-smooth-scroll | exec/smooth-scroll | `qgraphicsgridscrollitem.{h,cpp}` | `scrollBy` adds + syncs `m_currentScrollTop`, timer stop in `clear`/`scrollToCell`, clamp, scaling/spacing API. |
| pkg-shortcuts | exec/shortcuts | `shortcutmanager.{h,cpp}` | Fallback path + built-in map; `activated()` connect via `sender()`. |
| pkg-runtime-hygiene | exec/runtime-hygiene | `main.cpp`, `pagemanager.cpp`, `filemanager.cpp`, `msgpainter.cpp`, `localfolderloader.cpp`, `viewercommand.cpp` | CLI `argv[1]`, warning fixes. `PageManager::size()` for `SPLIT_NONE` was incomplete (see assessor fixes). |

No package committed unowned files. Unused `mainwindow.*` / `settings.cpp` were not added to the `.pro`.

---

## Assessor fixes (on pipeline/integration)

1. **`PageManager` `SPLIT_NONE` indexing** (`src/pagemanager.cpp`). `size()` returned `fileCount`, but `pageIndexOfFile` / `fileIndexOfPage` / `loadFromFile` still used `* mColumnCount`, so only the first half of a folder was reachable (N stopped at PAGE 4 of 8). Indexing and load now match `size()`. After the fix, N walks all 8 sample pages.
2. **Ctrl+Comma logged `execute an empty command!`** (`src/qgraphicsmanagaview.cpp`). The Control keydown is its own event; `getKeySequence` returns empty and `ShortcutManager` ran the empty command. Harmless (settings still opened) but noisy. Empty sequences are ignored. After the fix, the log is gone.
3. **Dialog / Apply message-box chrome** (`src/settingsdialog.cpp`). GTK theme painted OK/Cancel/Apply as black icon bars and the Apply `QMessageBox` as dark-on-dark. Fusion style, palette, and per-button stylesheets make labels and the success box readable.
4. **`fitWidth` default true** when `[Display]` is missing, matching the original scale-to-view-width behavior and the scroll API contract.
5. **`spinMaxWidth` minimum 0** so the UI can represent “no cap”.
6. **`go()` / `back()`** also return if `currentImageIndex()` is invalid.

---

## PASS/FAIL table

| # | Criterion | Result | Evidence |
|---|---|---|---|
| 1 | Clean `qmake && make -j$(nproc)` with zero errors; `ui_settingsdialog.h` and `src/mangaviewer` exist | **PASS** | Final clean rebuild exit 0. `grep error:` on the log is empty (warnings only, including bundled unrar/zlib and unused-parameter). `test -x ./mangaviewer` and `test -f ui_settingsdialog.h` succeeded. `uic` emits `setTabText` for Display / Manga Folders / Shortcuts, not `QWidget::setTitle`. |
| 2 | App launches under xvfb and stays up | **PASS** | `timeout 8 ./mangaviewer` with `lastfolder=/tmp/mv-sample` exited 124 (killed by timeout), no segfault/abort. Overlay: `Loaded Folder:/tmp/mv-sample`. |
| 3 | Load folder via CLI arg | **PASS** | `timeout 8 ./mangaviewer /tmp/mv-sample` with empty `lastfolder` exited 124. Same overlay load. |
| 4 | Ctrl+Comma opens a **readable** settings dialog | **PASS** | Window title `MangaViewer Settings`. Screenshot mean gray **237** (not black). Tabs, checkboxes, spin values, and OK / Cancel / Apply text are visible. Artifact: `/opt/cursor/artifacts/settings-dialog.png`. |
| 5 | OK persists Display + folders to `settings.ini` | **PASS** | Toggling Fit Width then OK wrote `fitWidth=true` plus `[Display]` and `[MangaFolders]`. Restart log: `Settings loaded: true false 640 11 33` matched a seeded INI; dialog screenshot showed those values; Manga Folders tab showed `/tmp/mv-sample`. |
| 6 | Apply writes INI **and** applies live (especially smooth scrolling) | **PASS** | Apply unchecked Smooth scrolling, wrote `smoothScrolling=false`, showed “Settings applied successfully.” Next Space: t0 hash **equals** t350 and **differs** from before (instant jump, no 250ms ease). |
| 7 | Cancel does not save | **PASS** | Display keys identical before/after toggle + Escape. |
| 8 | Settings survive restart; close does not drop `[Display]` / `[MangaFolders]` | **PASS** | After OK, `xdotool windowclose` rewrote `[lastread]`/`[normal]` from a fresh `QSettings` and kept `[Display]` and `[MangaFolders] size=0`. |
| 9 | Empty folder list does not write `@Invalid()` | **PASS** | Empty list saved as `[MangaFolders]\nsize=0`. No `@Invalid()`. |
| 10 | Smooth scrolling animates on Space | **PASS** | Enabled: frame hashes before / t100 / t350 all differ (`0ecd255ed68b`, `758401a07c1c`, `eb9e392903b3`). Ease-out ~250ms. |
| 11 | Smooth scrolling off is instant | **PASS** | `smoothScrolling=false` in INI: t0 already matched t350 and differed from before. Also confirmed after live Apply. |
| 12 | Drag then Space does not jump to a stale origin | **PASS** | Right+left drag changed the view (`0ecd255ed68b` → `188dfbe76a83`). Space continued from that position (`8ddce1230e6f` then `6470576a55c3`), PAGE 1 moved up rather than snapping back to the pre-drag frame. |
| 13 | `startFullscreen=true` starts fullscreen | **PASS** | `xdotool getwindowgeometry` → **1280×800** at 0,0 (xvfb screen), not 800×600 / 1000×700. |
| 14 | `fitWidth` / `maxWidth` change scaling | **PASS** | `fitWidth=true`, `maxWidth=0`: page fills the 1000px window (full green). `maxWidth=400`: page is a ~400px column. Default with no `[Display]`: fit-to-width (hash matched the no-cap fit shot). |
| 15 | Page spacings stored and used | **PASS** | INI round-trip of `hPageSpacing=11`, `vPageSpacing=33` into the dialog. Vertical spacing is added in `rowHeight()` / `layout()`. Horizontal spacing applies when `mColumnCount>1` (contract); the default viewer is single-column so h-spacing is not visible in the sample. |
| 16 | Shortcuts work with and without `shortcuts.xml` beside the binary | **PASS** | With file: Space / N work. After `mv shortcuts.xml` aside: loaded `applicationDirPath()/resources/shortcuts.xml`, Space still moved the page. Built-in defaults remain if both copies are missing. |
| 17 | Post-link copy; do not overwrite existing `settings.ini` | **PASS** | After `make`, `shortcuts.xml` and `readme.html` sit beside the binary. `echo keep-me-marker >> settings.ini && make` left the marker in place. |
| 18 | Space with nothing loaded does not crash | **PASS** | Empty `lastfolder`, two Space presses, process still alive. |
| 19 | Python tools sanity | **PASS** | `python3 -m py_compile tools/scraper.py tools/merge_photos.py` OK. `--help` for both OK after installing `python3-requests`, `python3-bs4`, `python3-pil` (imports are at module top; not a logic regression). `merge_photos.py` wrote `/tmp/merged.png` 1220×900. |
| 20 | Ctrl+Comma `execute an empty command!` | **PASS** (fixed) | Cause: Control keydown → empty shortcut. Did not block the dialog. Assessor skip of empty sequences; log count is now 0. |

---

## Notes (not failures)

- X11 global hotkeys (`Ctrl+Alt+O`, `Alt+\``) still fail on the stub. Expected; overlay message is non-fatal.
- Spin box stepper arrows remain dark under the GTK platform theme; the numeric values are readable.
- Bundled `unrar/` / `zlib/` / `qxtglobalshortcut` warnings remain by design.
- `PageManager::size()` with default `splitPage=true` (`SPLIT_AUTO`) is still `fileCount * 2`; empty companion rows have height 0. Tab split-page still works. `SPLIT_NONE` now returns `fileCount` and shows every file.

---

## Screenshot

Readable settings dialog (Ctrl+Comma), mean gray 237:

![MangaViewer Settings dialog](/opt/cursor/artifacts/settings-dialog.png)
