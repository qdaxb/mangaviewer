# Integration assessment — pipeline/integration-r2 (round 2)

Assessor merged `exec2/chapter-files` (`ae04dc8`), `exec2/chapter-ui` (`7347f71`), and `exec2/page-counter` (`c209828`) onto `pipeline/orchestration-r2` (`299c2ce` = master `ef5d1c5` + PR #2 CLI/CBZ `df7f829` + `docs/PACKAGES-r2.md`) as `pipeline/integration-r2`. **No merge conflicts.** Owned files were disjoint.

Environment: Ubuntu, g++ 13.3.0, Qt 5.15.13, `qmake` 3.1. Sample chapters: `/tmp/mv-chapters/ch1`…`ch10` plus sibling `/tmp/mv-chapters/ch11.cbz`, with `ch1` last page 40px tall. Runtime: `xvfb-run -a -s "-screen 0 1280x800x24"` + `xcompmgr`. Window 800×600, `splitPage=false`.

**Overall verdict: PASS**

This PR supersedes PR #2 (CLI path + CBZ/CBR/CB7) and PR #3 (round 2 orchestration docs only).

---

## Executor review

All three packages stayed inside their owned files and implemented the shared API contracts from `docs/PACKAGES-r2.md`.

| Package | Branch | SHA | Owned files | Notes |
|---|---|---|---|---|
| pkg-chapter-files | exec2/chapter-files | `ae04dc8` | `src/filemanager.h`, `src/filemanager.cpp` | `chapterPaths()` / `nextChapterPath()` / `previousChapterPath()` with `QCollator` numeric + case-insensitive sort on absolute paths. Empty dirs and `notes.txt` skipped. `nextFolder()` / `previousFolder()` are thin wrappers and no longer `load()`. |
| pkg-chapter-ui | exec2/chapter-ui | `7347f71` | `qgraphicsmanagaview.{h,cpp}`, `viewercommand.cpp`, `resources/shortcuts.xml`, `shortcutmanager.cpp`, `resources/readme.html`, `settingsdialog.cpp` | `nextChapter()` / `previousChapter()`, `ViewerNextChapterCommand` / `ViewerPreviousChapterCommand`, Right/Left bindings in XML and built-in defaults, overlay, immediate `lastfolder` via a fresh `QSettings`, Shortcuts tab + help, `updateProgressBar()` uses `progressRow()`. |
| pkg-page-counter | exec2/page-counter | `c209828` | `qgraphicsgridscrollitem.{h,cpp}` | `progressRow()`; `currentRow()` unchanged. Implements previously-declared `isReachBottom()`. Skips `rowHeight(row) <= 0` companion rows. |

No package committed unowned files. Unused `mainwindow.*` / `settings.cpp` were not added to the `.pro`. Space / Backspace / Up / Down remain bound to `Go` / `Back`.

### API contract checks

**FileManager**

- Signatures match: `QStringList chapterPaths() const`, `QString nextChapterPath() const`, `QString previousChapterPath() const`.
- Parent from `QFileInfo(currentFolder()).absoluteDir()`. Directories without acceptable images skipped; archives listed even before opening.
- Sort: `QCollator` `setNumericMode(true)`, `setCaseSensitivity(Qt::CaseInsensitive)`, compare absolute paths. Observed order: `ch1`…`ch10`, `ch11.cbz` (`ch2` before `ch10`).
- Match current item by canonical/absolute path. No wrap. Methods do not call `load()` or mutate `currentFolder()`.
- Viewer calls `nextChapterPath()` / `previousChapterPath()`, not the old loaders.

**Viewer**

- `void nextChapter();` / `void previousChapter();` public on `QGraphicsManagaView`.
- Empty current folder → overlay `No chapter loaded`. Last → `Last chapter`. First → `First chapter`.
- Successful switch: `load(path)`, `init(0)`, overlay `QFileInfo(path).fileName()`, write `lastread/lastfolder` + `lastfile=0` with a fresh `QSettings` and `sync()`.
- XML / defaults: `NextChapter` → Right, `PreviousChapter` → Left. Keys stored uppercased.

**QGraphicsGridScrollItem**

- `int progressRow();` added. `int currentRow(){return mShowingCells.top();}` unchanged.
- End-of-scroll: last row visible **and** `isReachBottom()` (`mScrollArea.bottom() <= mVisibleSize.height()`), then last non-empty visible row.
- `updateProgressBar()` uses `pageManager->fileIndexOfPage(scrollItem->progressRow())+1`.

---

## Assessor fixes

1. **`M` on page 1 no longer crashes** (`src/qgraphicsmanagaview.cpp`, `src/filemanager.cpp`). `perviousPage()` is a no-op when `currentRow()<=0`, so it never calls `emptyRow(-1)`. `FileManager::loadData` returns an empty `QByteArray` for a null loader or a negative / out-of-range index instead of `QStringList::at(negative)`. xvfb: several `M` presses on page 1 leave the process alive; `N` then `M` still walks back a page.

Test-harness only: leftover `Control` from `Ctrl+Comma` made later `xdotool` keypresses into `Ctrl+N` / `Ctrl+Right` until `--clearmodifiers` was used. That is an xvfb driver issue, not an app bug.

---

## PASS/FAIL table

| # | Criterion | Result | Evidence |
|---|---|---|---|
| 1 | Clean `qmake && make -j$(nproc)` with zero errors | **PASS** | `make distclean && qmake mangaviewer.pro && make -j$(nproc)` exit 0. `grep error:` on the log empty (warnings only: bundled unrar/zlib, qxt deprecated `QFlags(0)`, moc `Q_INTERFACES`). `test -x ./mangaviewer` succeeded. |
| 2 | xvfb launch of `/tmp/mv-chapters/ch1` stays up | **PASS** | `timeout 8 ./mangaviewer /tmp/mv-chapters/ch1` exit **124**. No segfault/abort. |
| 3 | Right walks `ch1→ch2→…→ch10→ch11.cbz`, natural order, page 1, overlay, `lastfolder` | **PASS** | `lastfolder` sequence `ch2`…`ch10`,`ch11.cbz`. Overlay after first Right: `Loaded Folder:…/ch2` + `ch2`. New chapter counter `1/3`. Artifact: `/opt/cursor/artifacts/ch2_overlay_after_right.png`. |
| 4 | Right on last chapter → `Last chapter`, no wrap | **PASS** | On `ch11.cbz`, Right keeps `lastfolder=…/ch11.cbz`. Overlay includes `Last chapter`. Artifact: `/opt/cursor/artifacts/last_chapter.png`. |
| 5 | Left walks back; on `ch1` → `First chapter`, no wrap | **PASS** | Reverse sequence `ch11.cbz`…`ch1`. Overlay `First chapter`. Artifact: `/opt/cursor/artifacts/first_chapter.png`. |
| 6 | Natural order (`ch2` before `ch10`) | **PASS** | From `ch2`, Right → `ch3` not `ch10`. From `ch9`, Right → `ch10`. `empty-not-used` and `notes.txt` were not chapters. |
| 7 | Space / Backspace / Up / Down still scroll | **PASS** | Frame hashes differ for Space (smooth: t0 / t120 / t470 all different), Backspace, Down, Up. |
| 8 | Left/Right work without `shortcuts.xml` beside the binary | **PASS** | Hiding `src/shortcuts.xml` loads `src/resources/shortcuts.xml`; Right still opened `ch2`. Hiding **both** copies: log `installed built-in default shortcuts`; Right opened `ch2`; Space still scrolled. |
| 9 | Shortcuts tab and `H` help list Left/Right | **PASS** | Help overlay: `→：下一章`, `←：上一章`, `First chapter` / `Last chapter`. Shortcuts tab: `Right: Next chapter`, `Left: Previous chapter`. Artifacts: `/opt/cursor/artifacts/help_overlay_arrows.png`, `/opt/cursor/artifacts/shortcuts_tab.png`. |
| 10 | Left/Right with nothing loaded do not crash | **PASS** | Empty `lastfolder`, no CLI path. Log `"Left"` / `"Right"`. Process stayed alive. Overlay path `No chapter loaded` is implemented. |
| 11 | `ch1` short last page counter `5/5` after `P` | **PASS** | First page `1/5`. After N to the end, short strip `ch1 p5` visible and bar **`5/5`** (not `4/5`). Tall `ch2` last page **`3/3`**. Artifact: `/opt/cursor/artifacts/short_last_page_nn.png`. |
| 12 | Ctrl+Comma readable settings dialog (round 1) | **PASS** | Window `MangaViewer Settings`. Mean gray **0.93**. Fit Width / Smooth scrolling / OK Cancel Apply visible. Artifact: `/opt/cursor/artifacts/settings_dialog_r2.png`. |
| 13 | Apply/OK persist Display settings (round 1) | **PASS** | After Apply, `settings.ini` still has `[Display]` (`fitWidth`, `smoothScrolling`, spacings) and `[MangaFolders] size=0`. Close path still uses a fresh `QSettings`. |
| 14 | Smooth scroll still animates (round 1) | **PASS** | Space with `smoothScrolling=true`: hashes `c8af3cea0145` → `9f401153fd10` → `913004b8ab0d`. |
| 15 | CLI folder arg (round 1 / PR #2) | **PASS** | `timeout 6 ./mangaviewer /tmp/mv-chapters/ch3` exit 124. Overlay load, no `Can not load`. |
| 16 | `.cbz` and `.zip` open (PR #2) | **PASS** | CLI `/tmp/mv-chapters/ch11.cbz` and `/tmp/mv-chapters-extra.zip` both launched; chapter walk also opened `ch11.cbz` via Right. |
| 17 | Python tools sanity | **PASS** | `python3 -m py_compile tools/scraper.py tools/merge_photos.py` OK. |
| 18 | `M` on page 1 does not crash; `M` mid-chapter still goes back | **PASS** | Assessor guard. On `ch1` page 1, five `M` presses: process alive, still `1/5`. `N` then `M`: page image / counter returns to `1/5`. Right/Left and `5/5` short-last-page counter still pass. |

---

## Notes (not failures)

- X11 global hotkeys (`Ctrl+Alt+O`, `Alt+\``) still fail on the stub. Expected; overlay is non-fatal.
- Bundled `unrar/` / `zlib/` / `qxtglobalshortcut` warnings remain by design.
- **`M` / Previous page on page 1** was a pre-existing crash; it is now guarded (row 18).
- If `load(path)` fails after `scrollItem->clear()`, the viewer does not reload the previous chapter. Listed sample siblings all loaded. Restoring the old path on failure would be a small follow-up in `nextChapter()` / `previousChapter()`.
- `isReachTop()` / `isReachLeft()` / `isReachRight()` remain declared and unimplemented (pre-existing). Only `isReachBottom()` is now defined, as allowed for `progressRow()`.
- Post-link copy still does not overwrite an existing `shortcuts.xml` / `readme.html` beside the binary. Tests copied `resources/` onto those names before xvfb runs.

---

## Screenshots

Right from `ch1` opens `ch2` at page 1; overlay includes `ch2`:

![ch2 overlay after Right](/opt/cursor/artifacts/ch2_overlay_after_right.png)

Right on `ch11.cbz` shows `Last chapter` and does not wrap:

![Last chapter](/opt/cursor/artifacts/last_chapter.png)

Short last page of `ch1` with counter `5/5`:

![short last page 5/5](/opt/cursor/artifacts/short_last_page_nn.png)
