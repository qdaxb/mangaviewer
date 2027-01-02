# MangaViewer executor packages — round 2

Orchestrator output for branch `pipeline/orchestration-r2`.
Product code is unchanged on this branch.
Base: `cursor/fix-qa-cli-cbz-5acc` at `df7f829` (master `ef5d1c5` plus CLI path
and CBZ/CBR/CB7 archive fixes; open as PR #2).
Round 1 context: `docs/PLAN.md`, `docs/PACKAGES.md`, `docs/ASSESSMENT.md`.

Repo: `ALIAQIL/mangaviewer`. Every executor starts from
`pipeline/orchestration-r2`. Build directory is `src/` at the repository root.
Replace `/workspace` in older notes with the actual checkout path.

## Decision

- **Executor count: 3.** Two independent jobs landed this round: chapter
  navigation (feature) and the end-of-scroll page counter (QA bug). Chapter
  navigation splits cleanly into sibling-path listing (`FileManager`) and
  viewer/command/shortcut wiring. Those three slices own disjoint files and
  can run in parallel. One executor would serialize unrelated work. Two
  executors would glue listing and UI into one oversized package. Four or
  more would split `shortcuts.xml`, the default map, `readme.html`, and the
  Shortcuts tab away from the viewer even though those files must stay
  consistent with one command-name contract.
- **Serial package 0: not required.** The tree on this base already builds.
  Packages share API contracts only, not files.

## Why these files

Chapter navigation today:

- `FileManager::nextFolder()` / `previousFolder()` exist and are unused.
  They compare `currentFolderLoader->path()` (absolute) against
  `LocalFolderLoader::folderList()`, which returns **relative**
  `QDir::entryList` names, so `indexOf` is always `-1`. They also `load()`
  as a side effect and can walk into subfolders or parents. Do not call
  them from the viewer. Replace their bodies or add new methods; keep the
  old names only if they become thin wrappers that do **not** load.
- A chapter is a **sibling** directory or comic archive
  (`zip`/`cbz`/`rar`/`cbr`/`7z`/`cb7`) in the current item's parent
  directory. `ZipFileLoader::isZipFile()` already accepts those extensions.
- `QGraphicsManagaView::load()` already opens a folder or archive at page 1
  (index 0) unless the path is an image file inside a folder.
- `lastfolder` is written only in `closeEvent()`. Chapter switch must write
  it immediately.
- Overlay text goes through `showMsg()`.
- Commands are registered as `Viewer<Name>Command`. XML `command="Go"`
  resolves to `ViewerGoCommand`. Shortcut keys are stored **uppercased**.
  `getKeySequence()` uses `QKeySequence(...).toString(NativeText)`, so Left
  and Right become `LEFT` and `RIGHT`.
- `src/resources/shortcuts.xml` currently binds Space/Down/Wdown to `Go`
  and Backspace/Up/Wup to `Back`. **Left and Right are unbound.** Keep
  Space/Backspace/Up/Down as they are.
- Built-in defaults live in `ShortcutManager::installDefaultShortcuts()`.
- Help overlay reads `readme.html` beside the binary (source:
  `src/resources/readme.html`).
- Settings Shortcuts tab is built in `SettingsDialog::populateShortcutsTab()`
  from `shortcuts.xml`, with `friendlyCommandName()` and
  `shortcutsHtmlFallback()`.
- Post-link copy does **not** overwrite an existing `shortcuts.xml` or
  `readme.html` beside the binary. After editing the resource sources,
  copy them onto `src/shortcuts.xml` and `src/readme.html` before testing.

Page counter today:

- `updateProgressBar()` uses `scrollItem->currentRow()`, and
  `currentRow()` returns `mShowingCells.top()`.
- When the last image is shorter than the viewport, `calucatePosition()`
  pulls earlier rows into view so the short last page is fully visible.
  The top visible row is then N-1, so the counter stays at `N-1/N`
  (QA: ep01 credits strip, 4/5).
- `currentRow()` is also used by `nextPage()`, `perviousPage()`,
  `toggleSplitPage()`, and `closeEvent()` `lastfile`. **Do not change
  `currentRow()` semantics.** Add a separate progress-row API.
- `isReachBottom()` is declared on `QGraphicsGridScrollItem` and is **not
  implemented**. Do not call it unless this round implements it.

## Shared API contracts

Copy these signatures exactly. Do not invent alternate names.

### FileManager (`pkg-chapter-files` implements, `pkg-chapter-ui` consumes)

Add these public methods on `FileManager` in `src/filemanager.h`:

```cpp
QStringList chapterPaths() const;
QString nextChapterPath() const;
QString previousChapterPath() const;
```

Behavior contract:

- `chapterPaths()` returns **absolute** paths of sibling chapters of
  `currentFolder()`, sorted with `QCollator` and `setNumericMode(true)` so
  `ch2` sorts before `ch10`. Compare with the collator on the **absolute
  path** (same parent, so this matches name order). Case sensitivity:
  `Qt::CaseInsensitive`.
- A sibling chapter is either a directory or a file whose suffix makes
  `ZipFileLoader::isZipFile(suffix)` true (`zip`, `cbz`, `rar`, `cbr`,
  `7z`, `cb7`). Ignore other files. Ignore `.` and `..`.
- Parent directory: `QFileInfo(currentFolder()).absoluteDir()`. For a
  loaded archive, `currentFolder()` is the archive file path, so the parent
  is the directory that contains the archive.
- Include the current item in `chapterPaths()` when it still exists.
- If nothing is loaded, or the parent cannot be read, return an empty list.
- `nextChapterPath()` returns the sibling after the current item in that
  sorted list, or `QString()` if the current item is last, missing from the
  list, or nothing is loaded.
- `previousChapterPath()` returns the sibling before the current item, or
  `QString()` if the current item is first, missing, or nothing is loaded.
- These methods **must not** call `load()`. They must not change
  `currentFolder()`.
- Match the current item to a sibling by `QFileInfo` canonical/absolute
  file path, not by relative `entryList` names.
- Existing `nextFolder()` / `previousFolder()` may stay declared. If you
  keep them, rewrite them so they no longer `load()`, no longer use
  relative names, and no longer walk into children or parents. Preferred:
  make `nextFolder()` return `nextChapterPath()` and `previousFolder()`
  return `previousChapterPath()`. The viewer package must call the new
  `*ChapterPath()` methods, not the old loaders.

`pkg-chapter-ui` calls:

```cpp
fileManager.nextChapterPath();
fileManager.previousChapterPath();
fileManager.currentFolder();
```

`fileManager` is a private member of `QGraphicsManagaView`. The viewer
package already has access. Do not add a public getter unless you need it
inside this package's owned files.

### Viewer chapter slots (`pkg-chapter-ui` implements and consumes)

Add these public methods on `QGraphicsManagaView`:

```cpp
void nextChapter();
void previousChapter();
```

Commands call them. Behavior is spelled out in the `pkg-chapter-ui` brief.

### QGraphicsGridScrollItem (`pkg-page-counter` implements, `pkg-chapter-ui` consumes)

Add this public method on `QGraphicsGridScrollItem`:

```cpp
int progressRow();
```

Behavior contract:

- Return value is a 0-based row index suitable for the page counter.
- Keep `int currentRow()` exactly as today: `return mShowingCells.top();`
- When `mTotalItemCount <= 0`, return `0`.
- When the view is **not** scrolled to the end, return `currentRow()`.
- When the view **is** scrolled to the end, return the last non-empty
  visible row (skip rows whose `rowHeight(row) <= 0`, which happens for
  split-page companion cells). If every visible row is empty, return
  `currentRow()`.
- "Scrolled to the end" means the last content row is visible and the
  view cannot scroll further down: typically
  `mShowingCells.bottom() >= mTotalItemCount - 1` **and**
  (`isReachBottom()` if you implement it, or the last row's bottom edge is
  at or above the viewport bottom, allowing the short-last-page case where
  earlier rows share the viewport). A short last page that shares the
  viewport with page N-1 **is** the end: `progressRow()` must return the
  last page's row, not the top row.
- Do not change `scrollToCell()`, `nextPage` callers, or layout, except as
  needed to compute this index.

`pkg-chapter-ui` must change `updateProgressBar()` to:

```cpp
ui->progressBar->setMaximum(fileManager.size());
ui->progressBar->setValue(pageManager->fileIndexOfPage(scrollItem->progressRow())+1);
ui->progressBar->setFormat("%v/%m  "+fileManager.currentFolder());
```

If a local build does not yet have `progressRow()`, the UI package may add
a **local-only** stub on the scroll item so it can compile. It must **not**
commit scroll-item files. The stub:

```cpp
int progressRow() { return currentRow(); }
```

is compile-only and will **not** fix the counter. Integration needs both
packages.

## Common rules for every executor

- Create the named branch from `pipeline/orchestration-r2`. Do not work on
  `pipeline/orchestration-r2`, `cursor/fix-qa-cli-cbz-5acc`, or `master`.
- Edit only owned files. Do not edit `docs/PLAN.md`, `docs/PACKAGES.md`,
  `docs/ASSESSMENT.md`, or `docs/PACKAGES-r2.md`.
- Do not add `src/settings.cpp`, `src/mainwindow.cpp`, or `src/mainwindow.h`
  to the build.
- Skip bundled `unrar/`, `zlib/`, `7z_C/`, `fex/`, and `qxtglobalshortcut/`.
- Do not restore real X11 global hotkeys.
- Keep Space / Backspace / Up / Down bound to scroll (`Go` / `Back`).
- Commit with a clear message, `git push -u origin <branch>`, and **do not
  open a PR**.
- Commit only owned files. `git status` before commit must show only those
  paths (plus untracked build products, which you must not add).

## Common build

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

If `qmake` is not on `PATH`, use `/usr/lib/qt5/bin/qmake` or
`qtchooser -run-tool=qmake -qt=5`.

After `make`, refresh runtime copies used by the help overlay and shortcuts
(the post-link step will not overwrite them):

```bash
cp "$ROOT/src/resources/shortcuts.xml" "$ROOT/src/shortcuts.xml"
cp "$ROOT/src/resources/readme.html" "$ROOT/src/readme.html"
test -f "$ROOT/src/settings.ini" || cp "$ROOT/src/resources/settings.ini" "$ROOT/src/settings.ini"
```

## Common sample chapters

Natural-sort check uses `ch1` .. `ch10`. Page-counter check uses a short
last page. One sibling is a `.cbz`.

```bash
ROOT="$(git rev-parse --show-toplevel)"
command -v convert >/dev/null || command -v magick >/dev/null
# ImageMagick `convert` (or `magick convert`) is required.

rm -rf /tmp/mv-chapters
mkdir -p /tmp/mv-chapters

# Tall pages so a 800x600 (or 1000x700) viewport cannot show two full pages.
make_chapter() {
  local dir="$1"
  local pages="$2"
  local last_h="$3"
  mkdir -p "$dir"
  local i
  for i in $(seq 1 "$pages"); do
    local h=900
    if [ "$i" -eq "$pages" ]; then h="$last_h"; fi
    convert -size 600x${h} xc:green -gravity center -pointsize 48 -fill white \
      -annotate 0 "$(basename "$dir") p$i" \
      "$dir/page$(printf '%02d' "$i").png"
  done
}

# ch1: 5 pages, last page SHORT (counter bug repro).
make_chapter /tmp/mv-chapters/ch1 5 40
# ch2 .. ch10: 3 tall pages each, last page tall.
for n in 2 3 4 5 6 7 8 9 10; do
  make_chapter "/tmp/mv-chapters/ch$n" 3 900
done

# Sibling archive. Natural order among folders is ch1, ch2, ... ch10.
# Name the archive so it sorts after ch10: ch11.cbz
make_chapter /tmp/mv-chapters/ch11-src 3 900
( cd /tmp/mv-chapters && zip -j ch11.cbz ch11-src/*.png )
rm -rf /tmp/mv-chapters/ch11-src

# Distractors that must NOT be treated as chapters:
echo 'not a chapter' > /tmp/mv-chapters/notes.txt
mkdir -p /tmp/mv-chapters/empty-not-used
# empty-not-used is a directory, so it IS a sibling folder. Prefer skipping
# directories that contain no acceptable images when listing chapters, so
# Right from the last real chapter does not land on an empty folder.
# If you include empty dirs, loading them must not crash; viewer shows the
# existing "Folder has no images" path and stays on a valid chapter.

ls /tmp/mv-chapters
```

Point last-read at `ch1` and keep a known window size:

```bash
python3 - <<'PY'
from pathlib import Path
import re
p = Path("src/settings.ini")
text = p.read_text() if p.exists() else Path("src/resources/settings.ini").read_text()
if "[lastread]" not in text:
    text += "\n[lastread]\n"
def set_key(text, key, value):
    if re.search(rf"^{key}=", text, re.M):
        return re.sub(rf"^{key}=.*", f"{key}={value}", text, flags=re.M)
    return text.rstrip() + f"\n{key}={value}\n"
text = set_key(text, "lastfolder", "/tmp/mv-chapters/ch1")
text = set_key(text, "lastfile", "0")
text = set_key(text, "width", "800")
text = set_key(text, "height", "600")
# Make the short last page obvious: disable split so one file is one row.
if "[normal]" not in text:
    text = "[normal]\n" + text
text = set_key(text, "splitPage", "false")
p.write_text(text)
print(p.read_text())
PY
```

Launch helper:

```bash
cd "$ROOT/src"
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer /tmp/mv-chapters/ch1
```

The process must stay up until `timeout` kills it, or exit only because of
`timeout`. No segfault, abort, or missing-UI crash.

Interactive xvfb sketch (adjust window title if needed; it is
`Axb's MangaViewer`):

```bash
cd "$ROOT/src"
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer /tmp/mv-chapters/ch1 >/tmp/mv-r2.log 2>&1 &
  pid=$!
  sleep 1.2
  wid=$(xdotool search --name "Axb" | head -1)
  test -n "$wid"
  xdotool key --window "$wid" p
  sleep 0.2
  import -window "$wid" /tmp/mv-before.png
  xdotool key --window "$wid" Right
  sleep 0.6
  import -window "$wid" /tmp/mv-after-right.png
  kill $pid
'
```

Press `P` so the progress bar shows `%v/%m` text. Overlay text is painted
on the view; screenshots plus `src/settings.ini` `lastfolder` are the
runtime evidence.

---

## Package 1

- **id:** `pkg-chapter-files`
- **title:** Sibling chapter listing with natural sort
- **branch:** `exec2/chapter-files` based on `pipeline/orchestration-r2`
- **owns (edit only these):**
  - `src/filemanager.h`
  - `src/filemanager.cpp`
- **does not own:** viewer, commands, shortcuts, scroll item, loaders.

### Shared APIs this package implements

```cpp
QStringList chapterPaths() const;
QString nextChapterPath() const;
QString previousChapterPath() const;
```

Full contract: see **Shared API contracts / FileManager** above.

This package does **not** call viewer methods and does **not** implement
`progressRow()`.

### Steps

1. Add the three methods to `src/filemanager.h` with the exact signatures.
2. Implement listing in `src/filemanager.cpp`:
   - `#include <QCollator>`, `<QFileInfo>`, `<QDir>`, `<QFileInfoList>` as
     needed. `zipfileloader.h` is already included.
   - Resolve parent from `QFileInfo(currentFolder()).absoluteDir()`.
   - Collect `QDir::Dirs | QDir::NoDotAndDotDot` as absolute paths.
   - Collect files whose suffix satisfies `ZipFileLoader::isZipFile`.
   - Skip other files (`notes.txt`, images sitting in the parent, etc.).
   - Prefer skipping directories that contain no file whose suffix
     `FileManager::isSuffixAcceptable` accepts, so empty folders are not
     chapters. Archives are chapters even before opening.
   - Sort with `QCollator`: `setNumericMode(true)`,
     `setCaseSensitivity(Qt::CaseInsensitive)`, compare absolute paths.
   - Identify the current item by absolute/canonical path.
3. `nextChapterPath()` / `previousChapterPath()` index that list. Return
   `QString()` at the ends. Do not wrap. Do not `load()`.
4. Rewrite `nextFolder()` / `previousFolder()` so they no longer use
   relative `folderList()` names and no longer `load()`. Returning
   `nextChapterPath()` / `previousChapterPath()` is enough. Nothing in the
   tree currently calls them.
5. Do not change `load()`, `loadFromFolder()`, or `loadFromZipFile()`
   except if a compile fix in this file is required. Keep CBZ/CBR/CB7
   loading as it is on this base.
6. Do not edit `localfolderloader.cpp`. Convert `entryList` names to
   absolute paths inside `FileManager`.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
```

Build the common sample chapters. This package has no UI of its own. Verify
listing with a **local-only** throwaway program or by temporarily logging
from a local-only viewer patch that you **do not commit**. Required order
of `/tmp/mv-chapters` siblings (empty-dir policy as implemented):

```
/tmp/mv-chapters/ch1
/tmp/mv-chapters/ch2
...
/tmp/mv-chapters/ch9
/tmp/mv-chapters/ch10
/tmp/mv-chapters/ch11.cbz
```

`ch2` must come before `ch10`. From `ch1`, next is `ch2`, previous is empty.
From `ch10`, next is `ch11.cbz` (if the archive is listed). From `ch11.cbz`,
next is empty, previous is `ch10`. `notes.txt` is absent from the list.

You may also launch the existing UI; Left/Right will still do nothing until
`pkg-chapter-ui` lands. That is expected.

```bash
cd "$ROOT/src"
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer /tmp/mv-chapters/ch1
```

Commit only `src/filemanager.h` and `src/filemanager.cpp`.
Push `exec2/chapter-files`. Do not open a PR.

---

## Package 2

- **id:** `pkg-chapter-ui`
- **title:** Arrow-key chapter commands, overlay, lastfolder, shortcut surfaces, progress-bar consumer
- **branch:** `exec2/chapter-ui` based on `pipeline/orchestration-r2`
- **owns (edit only these):**
  - `src/qgraphicsmanagaview.h`
  - `src/qgraphicsmanagaview.cpp`
  - `src/viewercommand.cpp`
  - `src/resources/shortcuts.xml`
  - `src/shortcutmanager.cpp`
  - `src/resources/readme.html`
  - `src/settingsdialog.cpp`
- **does not own:** `filemanager.*`, `qgraphicsgridscrollitem.*`,
  `shortcutmanager.h`, `settingsdialog.h`, `viewercommand.h`,
  `src/settingsdialog.ui`.

### Shared APIs this package consumes

From `FileManager` (implemented by `pkg-chapter-files`):

```cpp
QStringList chapterPaths() const;
QString nextChapterPath() const;
QString previousChapterPath() const;
```

From `QGraphicsGridScrollItem` (implemented by `pkg-page-counter`):

```cpp
int progressRow();
```

### Shared APIs this package implements

```cpp
void nextChapter();
void previousChapter();
```

Register commands with the existing macros in `src/viewercommand.cpp`:

```cpp
REGISTER_COMMAND(ViewerNextChapterCommand)
REGISTER_COMMAND(ViewerPreviousChapterCommand)
```

XML / default-map command names (no `Viewer` prefix, no `Command` suffix):

- `NextChapter` → Right arrow
- `PreviousChapter` → Left arrow

### Steps

1. Confirm Left and Right are unbound in `src/resources/shortcuts.xml` and
   in `installDefaultShortcuts()`. Do not rebind Space, Backspace, Up, Down,
   Wup, Wdown, N, Enter, or M.
2. In `src/qgraphicsmanagaview.h`, declare `void nextChapter();` and
   `void previousChapter();` in the public section.
3. Implement them in `src/qgraphicsmanagaview.cpp`:
   - If `fileManager.currentFolder()` is empty, `showMsg` a short overlay
     and return. Do not crash.
   - Next: `path = fileManager.nextChapterPath()`. If `path` is empty,
     `showMsg("Last chapter")` and return. Do not wrap to the first chapter.
   - Previous: `path = fileManager.previousChapterPath()`. If empty,
     `showMsg("First chapter")` and return. Do not wrap.
   - Otherwise `load(path)`. `load()` already starts at page 1 for a folder
     or archive. After a successful load, force page 1 with
     `scrollItem->scrollToCell(0,0,0,0)` / `init(0)` if needed so a leftover
     `lastfile` cannot stick.
   - Overlay: after a successful chapter change, `showMsg` the chapter name
     (`QFileInfo(path).fileName()`), for example `ch2` or `ch11.cbz`. The
     existing `Loaded Folder:...` message from `load()` may remain; the
     chapter name must still appear.
   - If `load(path)` fails, show the existing load-failure overlay, stay on
     the previous chapter if possible, and do not crash. Prefer skipping a
     failed sibling only inside FileManager listing; if a listed path fails
     at load time, do not walk off into unrelated directories.
   - Write `lastfolder` immediately to
     `QApplication::applicationDirPath()+"/settings.ini"` with a **fresh**
     `QSettings` (same pattern as `closeEvent()`): set
     `lastread/lastfolder` to `fileManager.currentFolder()` and
     `lastread/lastfile` to `0`, then `sync()`. Do not `sync()` the
     long-lived startup `setting` object if that would drop `[Display]` /
     `[MangaFolders]`.
4. In `src/viewercommand.cpp`, register the two commands. Each `execute`
   calls `viewer->nextChapter()` or `viewer->previousChapter()`.
5. In `src/resources/shortcuts.xml`, add:

   ```xml
   <shortcut command="NextChapter">
       <key>Right</key>
   </shortcut>
   <shortcut command="PreviousChapter">
       <key>Left</key>
   </shortcut>
   ```

6. In `src/shortcutmanager.cpp` `installDefaultShortcuts()`, add
   `{"NextChapter", "Right"}` and `{"PreviousChapter", "Left"}`. Keys are
   uppercased when stored, matching XML load.
7. In `src/resources/readme.html`, document Left / Right in the reading
   section. Keep the existing Space/Down and Backspace/Up lines. Suggested
   Chinese labels consistent with the rest of the file:
   `→：下一章` and `←：上一章`. Also mention that the first/last chapter
   shows `First chapter` / `Last chapter`.
8. In `src/settingsdialog.cpp`:
   - Add `NextChapter` → `Next chapter` and `PreviousChapter` →
     `Previous chapter` to `friendlyCommandName()`.
   - Teach `formatKeyLabel()` to show `Left` and `Right`.
   - Add Left/Right lines to `shortcutsHtmlFallback()`.
   - After populating from XML, `ensureLine` so Left/Right still appear if
     an older XML is loaded.
9. Change `updateProgressBar()` to use `scrollItem->progressRow()` as in
   the scroll-item contract. If `progressRow()` is not in the local tree
   yet, use the local-only stub and do not commit scroll-item files.
10. After editing resources, copy `shortcuts.xml` and `readme.html` beside
    the binary before xvfb checks.
11. Do not edit `filemanager.*` or `qgraphicsgridscrollitem.*`. For local
    testing before those packages land, you may apply local-only stubs:
    - FileManager methods that scan the parent with `QCollator` (local
      only), or
    - skip runtime chapter checks until `pkg-chapter-files` is merged
      locally for testing, still committing only owned files.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
cp "$ROOT/src/resources/shortcuts.xml" ./shortcuts.xml
cp "$ROOT/src/resources/readme.html" ./readme.html
grep -n 'NextChapter\|PreviousChapter\|Right\|Left' shortcuts.xml
```

Build the common sample chapters and point settings at `ch1`. Then under
xvfb:

1. Launch `./mangaviewer /tmp/mv-chapters/ch1`. Overlay or load succeeds.
2. Press `P`. Space still scrolls down; Backspace still scrolls up; Down
   and Up still scroll. N/Enter still move by page.
3. Press Right. The viewer opens `ch2` at page 1. Overlay includes `ch2`.
   `grep lastfolder src/settings.ini` shows `.../ch2`.
4. Press Right until `ch10`, then Right again to `ch11.cbz` if that archive
   is listed. Pages come from the archive.
5. On the last chapter, Right shows overlay `Last chapter`, stays on that
   chapter, does not wrap, does not crash.
6. Press Left back through `ch2` to `ch1`. On `ch1`, Left shows
   `First chapter`, stays, does not wrap, does not crash.
7. Natural order: from `ch2`, Right opens `ch3`, not `ch10`. From `ch9`,
   Right opens `ch10`.
8. Ctrl+Comma, Shortcuts tab lists Right: Next chapter and Left: Previous
   chapter. Help (`H`) mentions Left/Right.
9. Hide `shortcuts.xml` and confirm the built-in map still binds Left/Right
   (and Space still scrolls). Restore the file afterwards.
10. Page counter: with `splitPage=false`, open `ch1` (5 pages, last page
    40px tall). Page to the end with Space or N. After `P`, the counter
    must read `5/5` once `pkg-page-counter` is present. Until then, this
    package only has to **call** `progressRow()`; the stub returning
    `currentRow()` will still show `4/5`.

Also:

```bash
cd "$ROOT/src"
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer /tmp/mv-chapters/ch1
# Left/Right with nothing loaded: empty lastfolder, no CLI path, must not crash.
```

Commit only the seven owned files. Push `exec2/chapter-ui`. Do not open a PR.

---

## Package 3

- **id:** `pkg-page-counter`
- **title:** Page counter uses the last page when scrolled to the end
- **branch:** `exec2/page-counter` based on `pipeline/orchestration-r2`
- **owns (edit only these):**
  - `src/qgraphicsgridscrollitem.h`
  - `src/qgraphicsgridscrollitem.cpp`
- **does not own:** viewer, FileManager, shortcuts, settings.

### Shared APIs this package implements

```cpp
int progressRow();
```

Full contract: see **Shared API contracts / QGraphicsGridScrollItem**.

Keep:

```cpp
int currentRow(){return mShowingCells.top();}
```

unchanged.

This package does **not** implement FileManager chapter methods and does
**not** change `updateProgressBar()`. The viewer package calls
`progressRow()`. Until that lands, you can still verify by reading
`mShowingCells` in a local-only debug print, or by applying a local-only
viewer one-liner that you do not commit:

```cpp
// LOCAL ONLY in qgraphicsmanagaview.cpp updateProgressBar:
ui->progressBar->setValue(pageManager->fileIndexOfPage(scrollItem->progressRow())+1);
```

### Steps

1. Declare `int progressRow();` in `src/qgraphicsgridscrollitem.h`.
2. Implement it in `src/qgraphicsgridscrollitem.cpp` per the contract.
3. Detect end-of-scroll even when the last image is shorter than the
   viewport. That is the QA case: top visible row is N-1 while the last
   page is fully on screen.
4. Skip empty split companion rows (`rowHeight(row) <= 0`) when choosing
   the last visible row.
5. You may implement `isReachBottom()` if `progressRow()` needs it. If you
   implement it, keep the declaration already in the header. Do not leave
   a declared method unimplemented if you start calling it.
6. Do not change `currentRow()`. Do not change smooth-scroll timing.
7. Do not edit viewer files.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
```

Build the common sample chapters. Use `ch1` (5 pages, last page 40px).
Set `splitPage=false`, window about 800x600, `fitWidth` default.

```bash
cd "$ROOT/src"
# local-only viewer patch to call progressRow() if pkg-chapter-ui is not merged
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer /tmp/mv-chapters/ch1 >/tmp/mv-counter.log 2>&1 &
  pid=$!
  sleep 1.2
  wid=$(xdotool search --name "Axb" | head -1)
  xdotool key --window "$wid" p
  sleep 0.2
  import -window "$wid" /tmp/mv-counter-first.png
  # Advance to the end. ch1 has 5 pages; several N or Space presses.
  for i in 1 2 3 4 5 6 7 8; do
    xdotool key --window "$wid" n
    sleep 0.15
  done
  sleep 0.3
  import -window "$wid" /tmp/mv-counter-last.png
  kill $pid
'
```

Required:

- First screenshot counter `1/5`.
- Last screenshot shows the short last page **and** counter `5/5`.
- Before the fix, the same last screenshot shows `4/5` because the top
  visible row is page 4.
- Space / Backspace / Up / Down still scroll. N still advances a page.
- `currentRow()`-based lastfile restore still uses the top row (unchanged).

Also open `ch2` (tall last page) and confirm the counter still reaches
`3/3` at the end.

Revert any local-only viewer patch before commit:

```bash
git checkout -- src/qgraphicsmanagaview.cpp src/qgraphicsmanagaview.h
git status   # only qgraphicsgridscrollitem.h and .cpp
```

Commit only the two owned files. Push `exec2/page-counter`. Do not open a PR.

---

## Out of scope for all packages

- Restoring real X11 global shortcuts
- Changing N/Enter/`NextPage` into chapter navigation
- Wrapping from last chapter to first
- README.md / ROADMAP.md (help overlay uses `src/resources/readme.html`)
- Python tools
- Reopening round 1 settings-dialog work except Shortcuts-tab labels
- Pixel-perfect overlay layout, as long as the required strings appear

## Integration notes for the assessor

Merge `exec2/chapter-files`, `exec2/chapter-ui`, and `exec2/page-counter`
onto `pipeline/orchestration-r2`. No file should be edited by more than one
package.

```bash
cd src && qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
cp resources/shortcuts.xml shortcuts.xml
cp resources/readme.html readme.html
```

Then rebuild the common sample chapters and check:

1. Clean build, xvfb launch of `/tmp/mv-chapters/ch1`.
2. Right/Left walk `ch1` → `ch2` → … → `ch10` → `ch11.cbz` with natural
   order (`ch2` before `ch10`), page 1 each time, overlay chapter name,
   `lastfolder` updated immediately.
3. Left on `ch1` → `First chapter`. Right on the last chapter →
   `Last chapter`. No wrap, no crash.
4. Space / Backspace / Up / Down still scroll. Left/Right are not bound to
   anything else.
5. Shortcuts tab and `H` help list Left/Right. Built-in defaults work
   without `shortcuts.xml`.
6. `ch1` short last page: counter `5/5` at the end after `P`.
7. Round 1 still holds: settings dialog, CLI path, CBZ open.

```bash
python3 -m py_compile tools/scraper.py tools/merge_photos.py
```
