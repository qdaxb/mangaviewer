# MangaViewer executor packages

Orchestrator output for branch `pipeline/plan`. Product code is unchanged here.
Source of truth for bugs: `docs/PLAN.md`.

Repo: `ALIAQIL/mangaviewer`. Every executor starts from `pipeline/plan`.
Build directory is `src/` at the repository root. Replace `/workspace` in older
notes with the actual checkout path.

## Decision

- **Executor count: 5.** The compile/settings files must stay together, and the
  remaining PLAN.md bugs split cleanly across viewer, scroll/layout, shortcuts,
  and leftover app-owned runtime/warning files. Docs and Python already work, so
  they are not given executors.
- **Serial package 0: not required.** All three compile blockers are owned and
  committed by `pkg-settings-build` only. The other four packages run in parallel
  with it. They may apply the three compile fixes **locally** so they can
  `qmake && make` and test, and they **must not commit** those unowned files.

## Compile blockers (owned only by pkg-settings-build)

1. `src/mangaviewer.pro` lines 149-151: `settingsdialog.ui` is not on the `FORMS`
   continuation, so `ui_settingsdialog.h` is never generated.
2. `src/settingsdialog.ui` lines 19-22, 107-110, 142-145: tab titles use
   `<property name="title">` on `QWidget` pages. `uic` then emits
   `QWidget::setTitle`, which does not exist. They must be
   `<attribute name="title">`.
3. `src/settingsdialog.h` lines 61-62: `applyToUi()` and `applyFromUi()` are
   private, but `src/qgraphicsmanagaview.cpp` lines 707 and 710 call them.

Local-only compile recipe for packages that do **not** own those files:

```bash
# LOCAL ONLY. Do not git add these files unless this brief lists them as owned.
# 1) src/mangaviewer.pro — put settingsdialog.ui on the FORMS continuation:
#      FORMS    +=  qgraphicsmanagaview.ui \
#          gotodialog.ui \
#          settingsdialog.ui
# 2) src/settingsdialog.ui — change the three tab titles from
#      <property name="title">  to  <attribute name="title">
#    including the matching closing tags.
# 3) src/settingsdialog.h — move applyToUi() and applyFromUi() into the public
#    section, and add:
#      signals:
#          void settingsApplied();
# Then: cd src && qmake mangaviewer.pro && make -j$(nproc)
# Before commit:
#   git checkout -- src/mangaviewer.pro src/settingsdialog.ui src/settingsdialog.h
#   git status   # must show only owned files
```

If `pkg-settings-build` has already landed on a branch you can merge for local
testing, you may merge it locally. Still commit only owned files.

## Shared API contracts

Copy these signatures exactly. Do not invent alternate names.

### SettingsDialog (`pkg-settings-build` implements, `pkg-viewer` consumes)

`src/settingsdialog.h` public API after the change:

```cpp
void loadSettings();
void saveSettings();
void applyToUi();
void applyFromUi();

bool fitWidth() const;
bool smoothScrolling() const;
bool startFullscreen() const;
int maxWidth() const;
int hPageSpacing() const;
int vPageSpacing() const;
QStringList mangaFolders() const;

signals:
    void settingsApplied();
```

Behavior contract:

- Apply: `applyFromUi(); saveSettings(); emit settingsApplied();` Dialog stays open.
- OK: `applyFromUi(); saveSettings(); emit settingsApplied();` then accept/close.
- Cancel: reject, no save. Next `loadSettings()` reloads from disk.
- Existing getters stay public and keep the signatures above.
- `saveSettings()` ends with `m_setting.sync()`.

`pkg-viewer` connects:

```cpp
connect(settingsDialog, SIGNAL(settingsApplied()), this, SLOT(applyDisplaySettings()));
```

or the equivalent Qt5 function-pointer connect. Slot signature:

```cpp
void applyDisplaySettings();
```

### QGraphicsGridScrollItem (`pkg-smooth-scroll` implements, `pkg-viewer` consumes)

Add these public methods on `QGraphicsGridScrollItem`:

```cpp
void setFitWidth(bool enabled);
bool isFitWidth() const;
void setMaxWidth(int maxWidth);
int maxWidth() const;
void setHorizontalPageSpacing(int pixels);
int horizontalPageSpacing() const;
void setVerticalPageSpacing(int pixels);
int verticalPageSpacing() const;
```

Defaults if never called: `fitWidth=true` matching current scale-to-view-width
behavior, `maxWidth=0` meaning no extra cap, spacings `0` until the viewer
applies settings. After the viewer calls the setters, layout must use them.

Scaling rules the scroll package must implement:

- `fitWidth==true`: scale each page to `viewWidth`, then cap at `maxWidth` when
  `maxWidth > 0`.
- `fitWidth==false`: use native image width, still cap at `maxWidth` when
  `maxWidth > 0`.
- Vertical spacing: add `verticalPageSpacing()` pixels in `rowHeight()` /
  `layout()`.
- Horizontal spacing: when `mColumnCount > 1`, add `horizontalPageSpacing()`
  pixels between columns in `layout()`.

`pkg-viewer` must call these setters from `applyDisplaySettings()` and at
startup. If a local build does not yet have the setters, the viewer package may
guard with a local-only stub; it must **not** edit scroll-item files.

## Common rules for every executor

- Create the named branch from `pipeline/plan`. Do not work on `pipeline/plan`
  or `pipeline/orchestration`.
- Edit only owned files. Do not edit `docs/PLAN.md` or `docs/PACKAGES.md`.
- Do not add `src/settings.cpp`, `src/mainwindow.cpp`, or `src/mainwindow.h` to
  the build.
- Skip bundled `unrar/`, `zlib/`, `7z_C/`, `fex/`, and `qxtglobalshortcut/`
  warnings. Do not restore real X11 global hotkeys.
- Commit with a clear message, `git push -u origin <branch>`, and **do not open
  a PR**.
- Acceptance is zero compile **errors**. App-owned warnings listed in a brief
  should be fixed when that brief owns the file.

## Common sample data and launch helper

```bash
ROOT="$(git rev-parse --show-toplevel)"
mkdir -p /tmp/mv-sample
for i in 1 2 3 4 5 6 7 8; do
  convert -size 600x900 xc:green -gravity center -pointsize 72 -fill white \
    -annotate 0 "PAGE $i" /tmp/mv-sample/page$(printf '%02d' $i).png
done
# If the post-link copy is not on this branch yet:
cp -n "$ROOT/src/resources/settings.ini" "$ROOT/src/resources/shortcuts.xml" \
      "$ROOT/src/resources/readme.html" "$ROOT/src/"
# Point lastfolder at the sample and keep a known window size:
python3 - <<'PY'
from pathlib import Path
p = Path("src/settings.ini")
text = p.read_text() if p.exists() else Path("src/resources/settings.ini").read_text()
# rewrite lastfolder; keep the rest
import re
if "[lastread]" not in text:
    text += "\n[lastread]\n"
if "lastfolder=" in text:
    text = re.sub(r"lastfolder=.*", "lastfolder=/tmp/mv-sample", text)
else:
    text += "lastfolder=/tmp/mv-sample\n"
p.write_text(text)
PY
```

Launch:

```bash
cd "$ROOT/src"
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer
```

The process must stay up until `timeout` kills it, or exit only because of
`timeout`. No segfault, abort, or missing-UI crash.

---

## Package 1

- **id:** `pkg-settings-build`
- **title:** Compile fixes, settings UI, dialog persistence, resource copy
- **branch:** `exec/settings-build` based on `pipeline/plan`
- **owns (edit only these):**
  - `src/mangaviewer.pro`
  - `src/settingsdialog.ui`
  - `src/settingsdialog.h`
  - `src/settingsdialog.cpp`
- **PLAN.md items:** compile blockers 1-3; warnings none in these files;
  runtime 3 (unreadable dialog), 10 (`@Invalid()` folders), 12 (Apply does not
  notify — dialog emit side), 15 (Cancel dirty members), 16 (Move Down / remove
  guard), 17 (Shortcuts tab), 18 (`QApplication` include); resource copy from
  runtime 7; API contract for `applyToUi` / `applyFromUi` / `settingsApplied`.

This is the **only** package that commits the three compile blockers.

### Steps

1. In `src/mangaviewer.pro`, put `settingsdialog.ui` on the `FORMS` continuation
   so `qmake` generates `ui_settingsdialog.h`.
2. In the same `.pro`, add a post-link copy for Linux/unix that places
   `resources/settings.ini`, `resources/shortcuts.xml`, and
   `resources/readme.html` beside the `mangaviewer` binary **only when the
   destination file is missing**. Never overwrite an existing user
   `settings.ini`. Keep the existing Mac `QMAKE_BUNDLE_DATA` block.
3. Optional: `CONFIG += c++11`. Qt 5.15 already compiled the range-for in
   `settingsdialog.cpp`.
4. In `src/settingsdialog.ui`, convert the three tab
   `<property name="title">...</property>` blocks to
   `<attribute name="title">...</attribute>`. After `uic`, generated code must
   call `tabWidget->setTabText(...)`, not `setTitle`.
5. In the same `.ui`, add a `QPushButton` named `btnMoveDown` next to
   `btnMoveUp` on the Manga Folders tab, label `Move Down`.
6. In `src/settingsdialog.h`:
   - Move `void applyToUi();` and `void applyFromUi();` to `public`.
   - Add `signals: void settingsApplied();`
   - Add `private slots: void onMoveDown();`
   - Keep the existing public getters unchanged.
7. In `src/settingsdialog.cpp`:
   - `#include <QApplication>`.
   - Give the dialog an opaque stylesheet and
     `setAttribute(Qt::WA_TranslucentBackground, false)` so it stays readable
     even though the parent viewer is translucent. Style the dialog, tabs,
     labels, checkboxes, spin boxes, lists, text edits, and buttons with
     contrasting foreground/background colors. Message boxes spawned from the
     dialog must also be readable.
   - Connect `btnMoveDown`. Implement `onMoveDown()` as the inverse of
     `onMoveUp()`, including `m_mangaFolders`.
   - Guard `onRemoveFolder()` so a row is removed only when
     `row >= 0 && row < m_mangaFolders.size() && row < ui->listMangaFolders->count()`.
   - `loadSettings()` must re-read from disk (`m_setting.sync()` or equivalent
     reload) before filling members, then the caller refreshes the UI.
   - Persist manga folders in a stable INI form. An empty list must **not**
     write `folders=@Invalid()`. Prefer a numbered list
     (`MangaFolders/size` + `MangaFolders/1..N`) or another form that
     round-trips paths containing commas. `loadSettings()` must read the new
     form and still accept a legacy `QStringList` value.
   - End `saveSettings()` with `m_setting.sync()`.
   - Apply button: `applyFromUi(); saveSettings(); emit settingsApplied();`
     then show the existing success message if you keep it.
   - OK: `applyFromUi(); saveSettings(); emit settingsApplied();` then accept.
     The `.ui` currently connects `accepted()` to `accept()`. Handle OK in
     `onButtonClicked` and/or override `accept()` so OK cannot close without
     saving. Do not leave persistence only in the viewer.
   - Cancel: reject, no save. Live slots may still mutate members while the
     dialog is open; that is fine because the next open calls `loadSettings()`.
   - Populate `textShortcuts` from `shortcuts.xml` beside the binary, or from
     `resources/shortcuts.xml` under the application dir, when the file exists.
     Keep the current HTML as fallback. Include `Ctrl+Comma: Settings` in the
     displayed text. Also list real bindings from `src/resources/shortcuts.xml`
     that the hardcoded HTML omits: N/Enter, G, P, M, Tab, F, Shift+F.
8. Do not edit viewer, scroll, shortcut-manager, or `main.cpp` files.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
grep settingsdialog.ui Makefile
/usr/lib/qt5/bin/uic settingsdialog.ui -o /tmp/ui_settingsdialog.h
grep -n 'setTabText\|setTitle' /tmp/ui_settingsdialog.h
# setTitle must not appear for the tab pages
qmake mangaviewer.pro && make -j$(nproc)
test -f ui_settingsdialog.h
test -x ./mangaviewer
test -f ./shortcuts.xml
test -f ./readme.html
test -f ./settings.ini
# existing settings.ini must survive a rebuild:
echo keep-me >> ./settings.ini
make -j$(nproc)
grep keep-me ./settings.ini
```

Then run the common sample-data helper, launch under xvfb, and:

```bash
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer &
  pid=$!
  sleep 1
  wid=$(xdotool search --name "Axb" | head -1)
  xdotool key --window "$wid" ctrl+comma
  sleep 0.5
  swid=$(xdotool search --name "MangaViewer Settings" | head -1)
  test -n "$swid"
  import -window "$swid" /tmp/settings-dialog.png
  kill $pid
'
# Dialog screenshot must not be almost entirely black; tab labels and controls
# must be visible. identify /tmp/settings-dialog.png
```

Round-trip: change Display values and manga folders, OK, inspect
`src/settings.ini`, restart, open the dialog, confirm the same values. Cancel
after edits and confirm `settings.ini` is unchanged. Empty folder list must not
write `@Invalid()`.

Commit only the four owned files. Push `exec/settings-build`. Do not open a PR.

---

## Package 2

- **id:** `pkg-viewer`
- **title:** Apply every display setting in the reader
- **branch:** `exec/viewer` based on `pipeline/plan`
- **owns (edit only these):**
  - `src/qgraphicsmanagaview.h`
  - `src/qgraphicsmanagaview.cpp`
- **PLAN.md items:** runtime 2 (keep Ctrl+Comma), 6 (`startFullscreen`), 11 (OK
  applies only smooth scrolling), 12 (Apply live), 13 (fitWidth / maxWidth /
  spacings / folders consumed), 14 (stale viewer `QSettings` on close), 23
  (`go()` / `back()` before a manga is loaded); warning
  `qgraphicsmanagaview.cpp:508` `gotoPage()` missing return. Parent stylesheet
  may stay; dialog package owns dialog readability. Do not edit `main.cpp`.

### Steps

1. Apply the local-only compile recipe above so the tree builds. Do not commit
   those files.
2. Keep Ctrl+Comma in `keyPressEvent` (lines 681-686) opening settings.
3. Add private slot `void applyDisplaySettings();` to
   `src/qgraphicsmanagaview.h`. Connect
   `SettingsDialog::settingsApplied()` to that slot after constructing
   `settingsDialog`.
4. `applyDisplaySettings()` and startup must apply:
   - `smoothScrolling` via `scrollItem->setSmoothScrollEnabled(...)`
   - `startFullscreen` via `showFullScreen()` when true; if a later Apply/OK
     turns it off, leave fullscreen with `showNormal()`
   - `fitWidth` / `maxWidth` via
     `scrollItem->setFitWidth(...)` and `scrollItem->setMaxWidth(...)`
   - `hPageSpacing` / `vPageSpacing` via
     `scrollItem->setHorizontalPageSpacing(...)` and
     `scrollItem->setVerticalPageSpacing(...)`
   - After applying scale/spacing, call `scrollItem->updateView()` when a
     folder is loaded.
   Read values from `settingsDialog` getters after `loadSettings()`, or from a
   freshly opened `QSettings` on `settings.ini`. Do not trust a long-lived
   viewer `QSettings` cache for `[Display]`.
5. Rewrite `openSettings()` so OK/Apply persistence is the dialog's job per the
   contract. After `exec()`, if the result is Accepted, call
   `applyDisplaySettings()` as a safety net. Apply must update the live viewer
   through `settingsApplied()` without requiring a restart.
6. `closeEvent()`: do **not** `sync()` the startup `setting` object if that
   would rewrite `settings.ini` from a stale cache and drop `[Display]` /
   `[MangaFolders]`. Open a fresh
   `QSettings(QApplication::applicationDirPath()+"/settings.ini", QSettings::IniFormat)`
   and write only `[normal]` and `[lastread]`, then `sync()`.
7. Guard `go()` and `back()` when no manga is loaded:
   `pageManager->size()==0` or `scrollItem` has no items. Return immediately.
8. `gotoPage()` must `return` a value. Return `0` on success.
9. Manga folders: persistence is owned by the dialog. If `mangaFolders()` is
   non-empty and `lastfolder` is empty, you may load the first existing folder.
   Do not invent a library UI.
10. Do not edit `settingsdialog.*`, `mangaviewer.pro`, or scroll-item files.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
# local compile recipe first if pkg-settings-build is not merged
qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
```

Copy resources if needed, point `lastfolder` at `/tmp/mv-sample`, then:

```bash
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer &
  pid=$!
  sleep 1
  wid=$(xdotool search --name "Axb" | head -1)
  xdotool key --window "$wid" ctrl+comma
  sleep 0.5
  xdotool search --name "MangaViewer Settings"
  kill $pid
'
```

Set `Display/startFullscreen=true` in `src/settings.ini`, launch, and check
`xdotool getwindowgeometry` is the xvfb screen size (`1280x800`), not `800x600`.

Toggle smooth scrolling with Apply and confirm the next Space uses the new mode
without restart. Change `maxWidth` / spacings, OK, and confirm `settings.ini`
still contains `[Display]` after quit.

Space with no folder loaded must not crash.

Commit only the two owned files. Push `exec/viewer`. Do not open a PR.

---

## Package 3

- **id:** `pkg-smooth-scroll`
- **title:** Smooth-scroll state, spacing, and page scaling
- **branch:** `exec/smooth-scroll` based on `pipeline/plan`
- **owns (edit only these):**
  - `src/qgraphicsgridscrollitem.h`
  - `src/qgraphicsgridscrollitem.cpp`
- **PLAN.md items:** runtime 9 (`currentItemSize()` with no items), 13
  (fitWidth / maxWidth / spacings actually used — implementation side), 19
  (`scrollBy()` stale `m_currentScrollTop`), 20 (`scrollBy()` assigns left
  instead of adding), 21 (`clear()` leaves the timer running), 22
  (`smoothScrollTo()` clamp). Keep ease-out quad, ~250ms, ~16ms timer.

### Steps

1. Apply the local-only compile recipe so the app can link. Do not commit those
   files.
2. Add the public setters/getters from the scroll API contract. Initialize
   members in the constructor.
3. `scrollBy()` (lines 354-359): stop any running animation; **add** `offsetx`
   to `mScrollArea.left()` instead of assigning it; add `offsety` to top; set
   `m_currentScrollTop = mScrollArea.top()`.
4. `scrollToCell()`: keep `m_currentScrollTop` in sync and stop the timer.
5. `clear()` (lines 315-329): stop `m_smoothScrollTimer` and reset animation
   fields (`m_currentScrollTop`, start, target).
6. `smoothScrollTo()`: clamp the target to valid content bounds
   (`0` .. max(0, contentHeight - visibleHeight)). Keep updating
   `m_currentScrollTop` during ticks as today.
7. Guard `currentItemSize()` when `mTotalItemCount==0` or the current item has
   zero width. Return a safe non-zero size such as `mVisibleSize` so callers
   cannot divide by zero. Guard `itemWidthTo()` when
   `item->boundingRect().width()==0`.
8. Implement fitWidth / maxWidth scaling in `createShowingItems()`,
   `rowHeight()`, and `layout()` per the contract. Current code always
   `scaledToWidth(mVisibleSize.width())`.
9. Add vertical spacing in `rowHeight()` / `layout()`. Add horizontal spacing
   between columns when `mColumnCount>1`.
10. Do not edit viewer or settings files.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
```

After sample data is loaded under xvfb:

1. Enable smooth scrolling, press Space, capture frames at 0ms / 50ms / 350ms
   with `import -window`. The 50ms frame must differ from both 0ms and 350ms.
2. Disable smooth scrolling, press Space. The 0ms and 350ms frames must already
   match the jumped position.
3. Drag-scroll (right-click + left-click move), then press Space. The view must
   continue from the dragged position, with no jump back to a stale origin.
4. Load another folder during an animation; the process must not crash.

If the viewer package is not merged yet, you can still unit-check by calling
the new setters from a local-only viewer patch that you do not commit.

Commit only the two owned files. Push `exec/smooth-scroll`. Do not open a PR.

---

## Package 4

- **id:** `pkg-shortcuts`
- **title:** Local shortcut fallback and non-fatal global hotkeys
- **branch:** `exec/shortcuts` based on `pipeline/plan`
- **owns (edit only these):**
  - `src/shortcutmanager.h`
  - `src/shortcutmanager.cpp`
- **PLAN.md items:** runtime 7 fallback when `shortcuts.xml` is missing beside
  the binary; runtime 8 / 25 global-shortcut connect signature; runtime 8
  registration failure must not be treated as fatal. Do not edit
  `qxtglobalshortcut/*`. Do not edit `src/qxtglobalshortcut.pri`.

### Steps

1. Apply the local-only compile recipe so the app can link. Do not commit those
   files.
2. In `loadFromXmlFile()`, if the given path cannot be opened, try
   `QCoreApplication::applicationDirPath() + "/resources/shortcuts.xml"` and
   then a path relative to the application dir. If every file is missing,
   install a built-in default map for at least:
   - Go: `Space`, `Down`
   - Back: `Backspace`, `Up`
   - OpenFile: `O`
   - Close: `Q`, `Esc`
   - ToggleHelpMessage: `H`
   - NextPage: `N`, `Enter`
   - PreviousPage: `M`
   - GotoPage: `G`
   - ToggleProgressBar: `P`
   - ToggleSplitPage: `Tab`
   - FitImage: `F`
   The app must remain usable after a plain `make` even before the post-link
   copy exists. Space must not become `execute an empty command!`.
3. `QxtGlobalShortcut` emits `activated()` with no arguments
   (`src/qxtglobalshortcut/qxtglobalshortcut.h` line 61). The current connect
   uses `activated(QxtGlobalShortcut*)`. Change the slot to
   `void globalShortcutActived();` and, in the connect, identify which shortcut
   fired with `sender()`, or use a Qt5 lambda. Update the header declaration.
4. When `setShortcut()` fails, keep a `qDebug()` log. You may still
   `emit registerGlobalShortcutFailed(seq)` because the viewer currently shows
   an overlay; do not abort startup. Prefer not emitting if you can do that
   without editing viewer files — emitting is acceptable.
5. `#include <QCoreApplication>` if you use `applicationDirPath()`.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro && make -j$(nproc)
# copy resources, load sample folder, then hide shortcuts.xml:
mv shortcuts.xml shortcuts.xml.bak
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer >/tmp/mv-noshortcut.log 2>&1 &
  pid=$!
  sleep 1
  wid=$(xdotool search --name "Axb" | head -1)
  import -window root /tmp/before-space.png
  xdotool key --window "$wid" space
  sleep 0.4
  import -window root /tmp/after-space.png
  kill $pid
'
mv shortcuts.xml.bak shortcuts.xml
# Space must still move the loaded page, or at least the log must not show
# only "execute an empty command!"
```

With `shortcuts.xml` present, Space / Backspace / O must still work. Startup
must not crash when global hotkey registration fails on the X11 stub.

Commit only the two owned files. Push `exec/shortcuts`. Do not open a PR.

---

## Package 5

- **id:** `pkg-runtime-hygiene`
- **title:** CLI folder open, page-count, and app-owned warnings
- **branch:** `exec/runtime-hygiene` based on `pipeline/plan`
- **owns (edit only these):**
  - `src/main.cpp`
  - `src/pagemanager.h`
  - `src/pagemanager.cpp`
  - `src/filemanager.cpp`
  - `src/msgpainter.cpp`
  - `src/localfolderloader.cpp`
  - `src/viewercommand.cpp`
- **PLAN.md items:** runtime 24 (`main()` ignores `argv`); runtime 28
  (`PageManager::size()` always `fileCount * 2`); app-owned warnings:
  `filemanager.cpp` `qSort` and `list()` cast, `msgpainter.cpp` missing return
  and `QFontMetrics::width`, `viewercommand.cpp` `qSort`,
  `localfolderloader.cpp` missing returns, `pagemanager.cpp`
  `calucatePageCount()` missing return. Skip unused `ifilemanager.h`. Do not
  touch bundled libraries.

### Steps

1. Apply the local-only compile recipe so the app can link. Do not commit those
   files.
2. `src/main.cpp`: if `argc >= 2`, after constructing the viewer call
   `w.load(QString::fromLocal8Bit(argv[1]))` when the path exists. Keep
   `w.show()`. Do not add a settings-only UI.
3. `PageManager::size()`: when `mSplitMode==SPLIT_NONE`, return
   `mFileManager->size()`. When split is `SPLIT_AUTO` or `SPLIT_ALL`, keep
   `fileCount * mColumnCount` because `pageIndexOfFile` / `fileIndexOfPage`
   still use `* mColumnCount`. If you change indexing, change `size()`,
   `pageIndexOfFile()`, `fileIndexOfPage()`, and `loadFromFile()` together and
   keep Tab split-page working.
4. `calucatePageCount()`: after `Q_ASSERT(0);` return `0`.
5. `src/filemanager.cpp`: replace `qSort` with `std::sort` and
   `#include <algorithm>`. Fix `list()` to `return *fileListInCurrentFolder;`
   so it does not cast `QStringList*` to `QList<QString>&`.
6. `src/msgpainter.cpp`: `isShowMessage()` must return a value on all paths
   (`return false;` at the end). Replace `fm.width(...)` with
   `fm.horizontalAdvance(...)` on Qt 5.11+, or keep `width` only behind a
   version guard.
7. `src/localfolderloader.cpp`: `open()`, `open(QString)`, and `close()` must
   `return 0;`.
8. `src/viewercommand.cpp`: replace `qSort` with `std::sort`. `<algorithm>` is
   already included.
9. Do not add unused leftover sources to `mangaviewer.pro`.

### Verification

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
# CLI open:
cp -n resources/settings.ini resources/shortcuts.xml resources/readme.html .
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer /tmp/mv-sample
# Must launch, load the folder, and stay up until timeout.
```

Also launch with no args and confirm last-read / double-click still work.
Rebuild with `-Wall -Wextra` if available and confirm the owned files no longer
emit the warnings listed above. Bundled-library warnings may remain.

Commit only the owned files. Push `exec/runtime-hygiene`. Do not open a PR.

---

## Out of scope for all packages

- Restoring real X11 global shortcuts
- ROADMAP items other than finishing the settings dialog
- Compiling unused `mainwindow.*` / `settings.cpp`
- README / ROADMAP edits
- Python tool changes (`tools/scraper.py` and `tools/merge_photos.py` already
  pass `py_compile` and `--help`)
- Pixel-perfect help overlay work, except `readme.html` being found beside the
  binary after `pkg-settings-build`

## Integration notes for the assessor

After all five branches land:

```bash
cd src && qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer && test -f ./shortcuts.xml && test -f ./readme.html
```

Then run the PLAN.md acceptance checks: xvfb launch, readable Ctrl+Comma
dialog, `settings.ini` round-trip, Cancel does not persist, Apply/OK apply live
smooth scrolling, startFullscreen, fitWidth/maxWidth/spacings, manga folders
persist, smooth vs instant Space, drag-then-Space continues from the dragged
position, and:

```bash
python3 -m py_compile tools/scraper.py tools/merge_photos.py
python3 tools/scraper.py --help
python3 tools/merge_photos.py --help
```
