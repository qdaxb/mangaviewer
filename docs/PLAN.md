# MangaViewer repair and finish plan

Branch investigated: `wip/settings-ui` at `479f4d1` (`WIP: settings dialog (uncompiled, in progress)`).
Planner role: investigate only. No product code was changed on this branch.

This plan is the source of truth for the orchestrator and executors. Packages are split so they do not edit the same files and can run in parallel after the compile-prerequisite package lands, except where a package notes a required API contract.

## Investigation summary

The owner report that the app "didn't work" matches the tree: **the current branch does not compile**, so the binary cannot be launched from a clean `qmake && make`.

Build environment used for this investigation:

- Ubuntu, `g++` 13.3.0, Qt 5.15.13, `qmake` 3.1
- Packages installed: `qtbase5-dev`, `qt5-qmake`, `qttools5-dev-tools`, `build-essential`, `xvfb`, plus `xdotool` / ImageMagick for runtime probes
- Commands: `cd src && qmake mangaviewer.pro && make -j$(nproc)`

`qmake` succeeded. `make` failed. After a scratch-only compile probe (FORMS + UI tab attributes + public apply methods), the app **did** link and launch under `xvfb-run`. That probe was not committed. Runtime findings below come from that scratch binary plus source review of the real tree.

Python tools:

- `python3 -m py_compile tools/scraper.py tools/merge_photos.py` succeeded
- `python3 tools/scraper.py --help` succeeded
- `python3 tools/merge_photos.py --help` succeeded
- `merge_photos.py` successfully wrote `/tmp/merged.png` (1220x900) and `/tmp/merged-stack.jpg` (600x1810)

## Build errors (must fix)

These are the errors from the real tree. `make -k` produced the same set.

1. **`src/mangaviewer.pro` lines 149-151: `settingsdialog.ui` is not in `FORMS`.**
   The file currently reads:

   ```
   FORMS    +=  qgraphicsmanagaview.ui \
       gotodialog.ui
       settingsdialog.ui
   ```

   The backslash continuation ends at `gotodialog.ui`. Generated `src/Makefile` only runs `uic` for `qgraphicsmanagaview.ui` and `gotodialog.ui`. `settingsdialog.ui` is absent from the Makefile. Result:

   ```
   settingsdialog.cpp:2:10: fatal error: ui_settingsdialog.h: No such file or directory
   ```

2. **`src/settingsdialog.ui` lines 19-22, 107-110, 142-145: tab titles use `<property name="title">` on `QWidget` pages.**
   Qt Designer stores tab titles as `<attribute name="title">`. With the current markup, `uic` emits `tabDisplay->setTitle(...)`, `tabMangaFolders->setTitle(...)`, and `tabShortcuts->setTitle(...)`. `QWidget` has no `setTitle`. Probe compile of the generated header:

   ```
   ui_settingsdialog.h: error: 'class QWidget' has no member named 'setTitle'
   ```

   After converting those three titles to attributes, `uic` correctly emits `tabWidget->setTabText(..., "Display"|"Manga Folders"|"Shortcuts")`.

3. **`src/qgraphicsmanagaview.cpp` lines 707 and 710 call private methods.**
   `SettingsDialog::applyToUi()` and `applyFromUi()` are declared private at `src/settingsdialog.h` lines 61-62. Errors:

   ```
   qgraphicsmanagaview.cpp:707:30: error: 'void SettingsDialog::applyToUi()' is private within this context
   qgraphicsmanagaview.cpp:710:36: error: 'void SettingsDialog::applyFromUi()' is private within this context
   ```

No other compile errors were found in app, fex, unrar, 7z, zlib, or the X11 stub. After the three compile fixes above, a scratch `qmake && make` produced `src/mangaviewer` and linked cleanly.

## Warnings that matter

Acceptance requires **zero errors**. These app-owned warnings are worth fixing when the owning package already touches the file. Bundled `unrar/`, `zlib/`, `7z_C/`, and `fex/` warnings can stay unless a package already edits those files.

App-owned warnings observed with `-Wall -Wextra`:

- `src/filemanager.cpp:153` and `:168`: `qSort` deprecated
- `src/filemanager.cpp:182`: cast of `QStringList*` to `QList<QString>&` without dereference; strict-aliasing warning. `list()` is currently unused, but the implementation is wrong
- `src/msgpainter.cpp:56`: `isShowMessage()` does not return a value on all paths
- `src/msgpainter.cpp:234`: `QFontMetrics::width` deprecated
- `src/viewercommand.cpp:48`: `qSort` deprecated
- `src/localfolderloader.cpp:17`, `:23`, `:28`: `open()` / `close()` return `int` with no return statement
- `src/qgraphicsmanagaview.cpp:508`: `gotoPage()` returns `int` with no return statement
- `src/pagemanager.cpp:139`: `calucatePageCount()` does not return a value on all paths
- `src/qxtglobalshortcut/qxtglobalshortcut.cpp:79` and `:102`: deprecated `QFlags(0)`

Unused-parameter and reorder warnings exist in `qgraphicsmanagaview.cpp`, `qgraphicsgridscrollitem.cpp`, and `pagemanager.cpp`. They are not launch blockers.

## Runtime and logic problems

Runtime probes used generated 600x900 pages in `/tmp/mv-sample`, copied `src/resources/{settings.ini,shortcuts.xml,readme.html}` next to the scratch binary, and ran under `xvfb-run -a -s "-screen 0 1280x800x24"`.

### Confirmed at runtime

1. **App launches and can load a folder** when `settings.ini` `lastread/lastfolder` points at a directory of images. Overlay text showed `Loaded Folder:/tmp/mv-sample`.
2. **Ctrl+Comma opens the settings dialog** after the compile probe. The dialog window title is `MangaViewer Settings`. This shortcut is handled in `src/qgraphicsmanagaview.cpp` lines 681-686 and does **not** depend on `shortcuts.xml`.
3. **The settings dialog is unreadable.** Screenshots of the dialog are almost entirely black. Tab labels, checkboxes, spin boxes, folder list, and shortcut text are not visible. Only faint dialog-button icons show. Cause: `QGraphicsManagaView` sets `setStyleSheet("background-color:transparent;")` and `Qt::WA_TranslucentBackground` at `src/qgraphicsmanagaview.cpp` lines 40-41. The child `SettingsDialog` inherits that stylesheet. Apply/OK message boxes inherit the same black-on-black look (`Settings applied successfully.`).
4. **Smooth scrolling works for Space when enabled.** With default `smoothScrolling=true`, screenshots at t=0, t=50ms, and t=350ms after Space show the page easing upward. Several Space presses advanced from PAGE 1 to PAGE 2. Backspace moved back.
5. **Instant scroll works when `Display/smoothScrolling=false`.** After Space, t=0 / t=50 / t=350 screenshots were identical and already advanced, which is the expected non-animated jump.
6. **`startFullscreen=true` is ignored.** Window geometry stayed `800x600` at `0,0`. `src/qgraphicsmanagaview.cpp` never reads `Display/startFullscreen`.
7. **Missing `shortcuts.xml` next to the binary disables reading keys.** Log: `error load shortcut file "/.../shortcuts.xml"`. Space becomes `execute an empty command!`. Ctrl+Comma still opens settings. The repo `.gitignore` ignores `settings.ini`, `shortcuts.xml`, and `readme.html` at lines 24-27. The real copies live in `src/resources/`. A plain `make` does not copy them beside `src/mangaviewer`. Help (`H`) also loads `applicationDirPath()/readme.html` at `src/qgraphicsmanagaview.cpp` lines 354-355, so help silently fails if that file is not copied.
8. **X11 global shortcuts fail** with the stub in `src/qxtglobalshortcut/qxtglobalshortcut_x11_stub.cpp`. Startup overlay shows `Failed to Register hotkey :Ctrl+Alt+O` and `Alt+\``. Local keys still work if `shortcuts.xml` is present. This is acceptable for this job unless a package restores real X11 support.
9. **Space with no folder loaded did not crash** in the xvfb probe. `go()` still calls `currentItemSize()` with `mTotalItemCount==0` (`src/qgraphicsgridscrollitem.cpp` lines 110-113), which can create a dummy item. Guard this anyway.
10. **Empty manga-folder list saves as `folders=@Invalid()`.** Observed in `/tmp/mv-run/settings.ini` after Apply. Reload happened to treat that as empty, but the INI value is wrong and should be a stable empty list.

### Confirmed in source, not fully exercised in the UI because the dialog is unreadable

11. **OK applies only smooth scrolling.** `openSettings()` at `src/qgraphicsmanagaview.cpp` lines 704-717 saves and calls `setSmoothScrollEnabled()`, but never applies `fitWidth`, `startFullscreen`, `maxWidth`, `hPageSpacing`, `vPageSpacing`, or manga folders.
12. **Apply saves but does not apply anything to the running viewer.** `SettingsDialog::onButtonClicked()` at `src/settingsdialog.cpp` lines 103-111 writes `settings.ini` and shows a message box. The viewer is not notified, so toggling smooth scrolling with Apply has no live effect.
13. **Display settings other than smooth scrolling are never consumed by the viewer.** Grep of the tree shows `fitWidth`, `maxWidth`, `hPageSpacing`, `vPageSpacing`, `startFullscreen`, and `mangaFolders` only inside the settings dialog. Images are already scaled to the view width in `createShowingItems()` (`src/qgraphicsgridscrollitem.cpp` lines 139-141). `maxWidth` and page spacing therefore currently do nothing. `fitWidth=false` also does nothing.
14. **Two `QSettings` objects share `settings.ini`.** Viewer: `src/qgraphicsmanagaview.cpp` line 30. Dialog: `src/settingsdialog.cpp` line 10. `saveSettings()` does not call `sync()`. `closeEvent()` at lines 720-735 writes `[normal]` and `[lastread]` from the viewer instance. If the viewer instance loaded the file before `[Display]` existed, a later `sync()` can rewrite the INI from a stale cache and drop keys the dialog wrote. One probe that killed the process was inconclusive; the packages must still `sync()` and reload before close, or use a single settings object.
15. **Cancel can leave dialog members dirty.** Live slots (`onFitWidthChanged` and friends, lines 148-175) mutate members while the dialog is open. Re-open currently calls `loadSettings()` first, which recovers, but Apply/OK/`applyFromUi` must stay the only persistence path.
16. **Manga Folders has Move Up only** (`src/settingsdialog.ui` lines 131-135, `onMoveUp()` at `src/settingsdialog.cpp` lines 134-146). There is no Move Down. `onRemoveFolder()` at lines 124-132 calls `m_mangaFolders.removeAt(row)` without checking that the list and `m_mangaFolders` are the same length.
17. **Shortcuts tab is hardcoded HTML** (`src/settingsdialog.ui` lines 154-174). It does not read `shortcuts.xml`, and it omits Ctrl+Comma, N/Enter, G, P, and other real bindings from `src/resources/shortcuts.xml`.
18. **`settingsdialog.cpp` uses `QApplication::applicationDirPath()` without including `<QApplication>`.** It compiled in the probe only because the generated UI header happened to include `QApplication`. Add the include.

### Smooth-scroll logic bugs

19. **`scrollBy()` does not update `m_currentScrollTop`.** `src/qgraphicsgridscrollitem.cpp` lines 354-359 change `mScrollArea`, but `smoothScrollBy()` at lines 374-377 starts from `m_currentScrollTop`. Drag-scroll uses `scrollBy()` (`src/qgraphicsmanagaview.cpp` lines 167-170). After a drag, the next Space/wheel smooth step animates from a stale origin and jumps.
20. **`scrollBy()` also assigns `mScrollArea.setLeft(offsetx)` instead of adding**, which is pre-existing but interacts badly with animation state.
21. **`clear()` at lines 315-329 does not stop `m_smoothScrollTimer`.** Loading another folder during an animation can tick against cleared items.
22. **`smoothScrollTo()` does not clamp** to content bounds and does not update the progress bar while animating. `go()` / `back()` update the progress bar immediately at the start of the animation (`src/qgraphicsmanagaview.cpp` lines 266-267 and 482-483).
23. **`go()` / `back()` call `currentItemSize()` before checking that a manga is loaded.**

### Other runtime issues that affect "the app didn't work"

24. **`main()` ignores `argv`.** There is no command-line folder argument. Users must rely on last-read, drag-drop, or `O` / double-click. If `shortcuts.xml` is missing, `O` does nothing, so a freshly built binary looks dead.
25. **`ShortcutManager::loadFromXmlFile()` connects `activated(QxtGlobalShortcut*)`**, but `QxtGlobalShortcut` only emits `activated()` (`src/qxtglobalshortcut/qxtglobalshortcut.h` line 61, connect at `src/shortcutmanager.cpp` line 57). Global shortcuts would still fail even with real X11 support.
26. **`src/qxtglobalshortcut.pri` is unused and syntactically broken** (`HEADERS` lines end with `/` instead of `\`). The project includes `qxtglobalshortcut/qxtglobalshortcut.pri`, which is the stub version. Leave the unused file unless a package is already touching shortcut build files.
27. **Dead / unbuilt leftovers:** `src/settings.cpp` includes missing `settings.h` / `ui_settings.h` and is not in the `.pro`. `src/mainwindow.cpp` is not in the `.pro` and includes missing headers. Do not add them to the build.
28. **`PageManager::size()` always returns `fileCount * 2`** (`src/pagemanager.cpp` lines 33-36), even in `SPLIT_NONE`. Empty companion rows currently have height 0, so reading still works, but page counts are doubled.

## Acceptance criteria for the whole job

The job is done only when all of the following are true:

1. **Clean build with zero errors**

   ```bash
   cd /workspace/src
   qmake mangaviewer.pro
   make -j$(nproc)
   ```

   `make` exit code must be 0. `src/ui_settingsdialog.h` must exist. The link must produce `src/mangaviewer`.

2. **App launches under xvfb without crashing**

   ```bash
   mkdir -p /tmp/mv-sample
   for i in 1 2 3 4 5 6 7 8; do
     convert -size 600x900 xc:green -gravity center -pointsize 72 -fill white \
       -annotate 0 "PAGE $i" /tmp/mv-sample/page$(printf '%02d' $i).png
   done
   cp /workspace/src/resources/settings.ini /workspace/src/resources/shortcuts.xml \
      /workspace/src/resources/readme.html /workspace/src/
   # point lastfolder at /tmp/mv-sample and set width/height if needed
   cd /workspace/src
   xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer
   ```

   The process must stay up for the timeout or exit only because `timeout` killed it. No segfault, abort, or missing-UI crash.

3. **Settings dialog opens and round-trips `settings.ini`**

   - Ctrl+Comma opens a **readable** dialog: Display / Manga Folders / Shortcuts tabs, labels, checkboxes, and buttons are visible.
   - Changing smooth scrolling, fit width, start fullscreen, max width, spacings, and manga folders, then OK, writes those values to `settings.ini` beside the binary.
   - Restarting the app reloads the same values into the dialog.
   - Cancel does not persist edits.
   - Apply writes `settings.ini` **and** applies live viewer behavior, especially smooth scrolling.

4. **Smooth scrolling works**

   - With smooth scrolling enabled, Space/Down and Backspace/Up animate over about 250ms rather than jumping in one frame.
   - With smooth scrolling disabled in settings, the same keys jump immediately.
   - After a drag scroll, the next smooth step continues from the current position, with no jump back to a stale origin.
   - Disabling smooth scrolling in the dialog and confirming OK takes effect without restart.

5. **Settings that the dialog exposes actually affect the viewer**

   - `startFullscreen=true` starts fullscreen.
   - `fitWidth` / `maxWidth` change how pages are scaled.
   - Page spacing values are stored and used, or the UI must not pretend they work. Prefer wiring them.
   - Manga folders persist across restart.

6. **Python tools still sanity-check**

   ```bash
   python3 -m py_compile tools/scraper.py tools/merge_photos.py
   python3 tools/scraper.py --help
   python3 tools/merge_photos.py --help
   ```

## Independent work packages

Packages do not share files. `pkg-build` is the compile prerequisite. Other packages can be implemented in parallel once their files are assigned. Integration verification happens after all packages land.

API contract between `pkg-settings-dialog` and `pkg-viewer`:

- `SettingsDialog::applyToUi()` and `applyFromUi()` become public, **or** the dialog exposes equivalent public methods with those names.
- `SettingsDialog` emits `void settingsApplied()` after a successful Apply or OK save.
- Getters already on the dialog (`smoothScrolling()`, `fitWidth()`, `startFullscreen()`, `maxWidth()`, `hPageSpacing()`, `vPageSpacing()`, `mangaFolders()`) stay public.

### pkg-build

**Goal:** make `qmake && make` generate the settings UI and put runtime data files next to the binary.

**Files this package may edit:**

- `src/mangaviewer.pro`
- `src/settingsdialog.ui`

**Fixes:**

1. Put `settingsdialog.ui` on the `FORMS` continuation (`src/mangaviewer.pro` lines 149-151).
2. Change the three tab `<property name="title">` blocks to `<attribute name="title">` (`src/settingsdialog.ui` lines 19-22, 107-110, 142-145).
3. Add a Move Down button next to Move Up on the Manga Folders tab so the dialog can finish the promised move controls. Name it `btnMoveDown`.
4. Add a post-link copy so a normal build places `resources/settings.ini`, `resources/shortcuts.xml`, and `resources/readme.html` beside `mangaviewer` when those files are missing. Do not overwrite an existing user `settings.ini`.
5. Optional: `CONFIG += c++11` if any package needs it. Qt 5.15 already compiled the range-for in `settingsdialog.cpp`.

**Do not edit:** `settingsdialog.cpp`, `settingsdialog.h`, viewer sources, scroll sources.

**Verify:**

```bash
cd /workspace/src
qmake mangaviewer.pro
grep settingsdialog.ui Makefile
/usr/lib/qt5/bin/uic settingsdialog.ui -o /tmp/ui_settingsdialog.h
grep -n 'setTabText\|setTitle' /tmp/ui_settingsdialog.h
```

`uic` must not emit `setTitle` for the tab pages. After the other compile packages land:

```bash
cd /workspace/src && qmake mangaviewer.pro && make -j$(nproc)
test -x ./mangaviewer
test -f ./shortcuts.xml
test -f ./readme.html
```

### pkg-settings-dialog

**Goal:** finish the settings dialog so it loads, shows, edits, saves, and reports changes.

**Files this package may edit:**

- `src/settingsdialog.h`
- `src/settingsdialog.cpp`

**Fixes:**

1. Make `applyToUi()` and `applyFromUi()` public (`settingsdialog.h` lines 61-62).
2. `#include <QApplication>` in `settingsdialog.cpp`.
3. Give the dialog its own opaque stylesheet and disable translucent background so it stays readable even though the parent viewer is translucent (`qgraphicsmanagaview.cpp` lines 40-41). Style labels, tabs, lists, edits, and buttons with contrasting colors.
4. Call `m_setting.sync()` at the end of `saveSettings()`.
5. Persist manga folders in a stable INI form. Do not write `@Invalid()` for an empty list. Prefer a numbered list or a `QStringList` that round-trips paths containing commas.
6. Implement Move Down if `btnMoveDown` exists; if the button is not in the UI yet, keep the slot ready but do not reference a missing widget. Prefer connecting by name only after `pkg-build` adds the button, or connect in the constructor only if `findChild` succeeds.
7. Guard `onRemoveFolder()` against out-of-range rows.
8. On Apply, save and emit `settingsApplied()`. On OK, `applyFromUi()`, `saveSettings()`, emit `settingsApplied()`, then `accept()`. Keep Cancel as reject with no save.
9. Populate the Shortcuts tab from `shortcuts.xml` when the file exists; keep the current HTML as fallback. Include Ctrl+Comma in that text.
10. Reload from disk in `loadSettings()` and refresh the UI.

**Verify:**

```bash
cd /workspace/src
# after pkg-build has made uic generate ui_settingsdialog.h
qmake mangaviewer.pro && make -j$(nproc) settingsdialog.o
```

After the full app builds, open the dialog with Ctrl+Comma under xvfb and confirm the tabs and controls are readable. Save, inspect `src/settings.ini`, restart, and confirm the dialog shows the saved values.

### pkg-viewer

**Goal:** wire the dialog into the reader and apply every persisted display setting.

**Files this package may edit:**

- `src/qgraphicsmanagaview.h`
- `src/qgraphicsmanagaview.cpp`

**Fixes:**

1. Keep Ctrl+Comma opening settings (`keyPressEvent` lines 681-686). After the dialog is readable, this path must still work.
2. Connect `SettingsDialog::settingsApplied()` to a slot that applies live settings.
3. On startup and after settings change, apply:
   - `smoothScrolling` via `scrollItem->setSmoothScrollEnabled`
   - `startFullscreen` via `showFullScreen()` when true
   - `fitWidth` and `maxWidth` to page scaling
   - `hPageSpacing` / `vPageSpacing` if the scroll item gains setters from `pkg-smooth-scroll`. If those setters are not present yet, store the values and apply them when the setters exist. Do not edit scroll-item files from this package.
4. Before `closeEvent()` writes `[normal]` / `[lastread]`, `setting.sync()` or reconstruct/reload the viewer `QSettings` so `[Display]` and `[MangaFolders]` are not dropped.
5. Guard `go()` and `back()` when `pageManager->size()==0` or `scrollItem` has no items.
6. Return a value from `gotoPage()` (`qgraphicsmanagaview.cpp` lines 503-508).
7. Optionally accept a folder path from `argv` in a later package; this package must not edit `main.cpp`. If command-line open is required, add a public `load()` call from the constructor using `lastfolder` as today, which already works when resources are copied.
8. Make the settings dialog a usable child: after construction, the dialog must not inherit an unreadable transparent palette. The dialog package owns the dialog stylesheet; this package should still avoid making child dialogs translucent if a one-line parent fix is needed. Prefer leaving parent chrome as-is and relying on the dialog stylesheet, unless the dialog remains unreadable.

**Verify:**

```bash
cd /workspace/src
# copy resources if pkg-build has not added the post-link copy yet
cp -n resources/settings.ini resources/shortcuts.xml resources/readme.html .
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

Also set `startFullscreen=true` in `settings.ini`, launch, and check `xdotool getwindowgeometry` is the xvfb screen size, not 800x600.

### pkg-smooth-scroll

**Goal:** keep animation state consistent and make spacing settings usable.

**Files this package may edit:**

- `src/qgraphicsgridscrollitem.h`
- `src/qgraphicsgridscrollitem.cpp`

**Fixes:**

1. In `scrollBy()` (lines 354-359), stop any running animation, apply the delta, and set `m_currentScrollTop = mScrollArea.top()`.
2. In `scrollToCell()` keep `m_currentScrollTop` in sync, and stop the timer.
3. In `clear()` (lines 315-329), stop `m_smoothScrollTimer` and reset animation fields.
4. Clamp `smoothScrollTo()` targets to valid content bounds.
5. Add setters/getters for horizontal and vertical page spacing if the viewer package will apply those settings. Vertical spacing can add pixels in `rowHeight()` / `layout()`. Horizontal spacing matters only when `mColumnCount>1`.
6. Guard `currentItemSize()` when `mTotalItemCount==0` or the current item has zero width, so `itemWidthTo()` cannot divide by zero (`qgraphicsgridscrollitem.cpp` lines 110-113 and 196-198).
7. Keep the existing ease-out quad, ~250ms, ~16ms timer behavior.

**Verify:**

```bash
# After the app builds and a sample folder is loaded:
# 1. Enable smooth scrolling, press Space, capture frames at 0ms / 50ms / 350ms.
#    The 50ms frame must differ from both 0ms and 350ms.
# 2. Disable smooth scrolling, press Space.
#    The 0ms and 350ms frames must already match the jumped position.
# 3. Drag-scroll, then press Space.
#    The view must continue from the dragged position.
```

Use the same xvfb + `import` screenshot method as the investigation, or an equivalent visual check.

### pkg-shortcuts

**Goal:** keep local shortcuts working and stop hard failures when optional files or global hotkeys are unavailable.

**Files this package may edit:**

- `src/shortcutmanager.h`
- `src/shortcutmanager.cpp`

**Fixes:**

1. If `shortcuts.xml` is missing beside the binary, load `resources/shortcuts.xml` relative to the application dir, or install a built-in default map for Space/Down/Backspace/Up/O/Q/Esc/H. The app must remain usable after a plain `make` even before the post-link copy exists.
2. Fix the global-shortcut connect signature: `QxtGlobalShortcut::activated()` has no arguments. Update `globalShortcutActived` accordingly if this package touches that slot.
3. Do not treat stubbed global-hotkey registration failure as a fatal error. A debug log is enough; the current startup overlay is noisy but not fatal.

**Do not edit** `qxtglobalshortcut/*` unless a later optional package restores X11. This job does not require working global hotkeys.

**Verify:**

```bash
cd /workspace/src
mv shortcuts.xml shortcuts.xml.bak
xvfb-run -a ./mangaviewer &
# Space must still scroll a loaded folder, or at least not log only "execute an empty command"
mv shortcuts.xml.bak shortcuts.xml
```

### pkg-docs

**Goal:** document how to build, copy/run, and open settings.

**Files this package may edit:**

- `README.md`
- `ROADMAP.md`

**Fixes:**

1. Add Linux build and run steps: install Qt 5, `qmake && make` in `src/`, run `./mangaviewer`, open a folder, Ctrl+Comma for settings.
2. State that `settings.ini`, `shortcuts.xml`, and `readme.html` must sit beside the binary, or that the build copies them from `src/resources/`.
3. Mark the settings dialog roadmap item complete only after the other packages land. This docs package can prepare the text and the assessor can confirm.

**Verify:** the documented commands match the acceptance commands above.

### pkg-python

**Goal:** keep the helper tools healthy. They already pass syntax and `--help`.

**Files this package may edit:**

- `tools/scraper.py`
- `tools/merge_photos.py`

**Fixes (optional, only if a tool is actually broken):**

- Keep `--help` working.
- `merge_photos.py` already merges side-by-side and stacked images.
- `scraper.py` currently keeps only URLs with image extensions and sleeps after every completed download even with `--workers`. Those are limitations, not launch blockers.

**Verify:**

```bash
python3 -m py_compile tools/scraper.py tools/merge_photos.py
python3 tools/scraper.py --help
python3 tools/merge_photos.py --help
python3 tools/merge_photos.py /tmp/mv-sample/page01.png /tmp/mv-sample/page02.png --output /tmp/merged.png --gap 20
```

### Optional leftover warnings package

Only if the assessor requires a quieter app-owned build. Each file below is currently unowned by the packages above, so this can be split further by file:

- `src/filemanager.cpp` / `src/filemanager.h`
- `src/msgpainter.cpp`
- `src/localfolderloader.cpp`
- `src/pagemanager.cpp` / `src/pagemanager.h`
- `src/viewercommand.cpp`

Do not expand this into a rewrite of bundled unrar/zlib.

## Suggested execution order

1. Land `pkg-build` first so `uic` generates `ui_settingsdialog.h`.
2. Land `pkg-settings-dialog`, `pkg-viewer`, `pkg-smooth-scroll`, and `pkg-shortcuts` in parallel. They touch disjoint files. `pkg-viewer` depends on the public dialog API contract, not on a particular dialog implementation detail beyond that contract.
3. Land `pkg-docs` and `pkg-python` any time.
4. Rebuild from scratch and run the acceptance commands.
5. Assessor checks: zero compile errors, xvfb launch, readable settings dialog, `settings.ini` round-trip, smooth vs instant scrolling, start-fullscreen, and Python `--help`.

## Out of scope unless a package has spare capacity

- Restoring real X11 global shortcuts (`qt5-x11extras`, `qxtglobalshortcut_x11.cpp`)
- Library manager, bookmarks, dark mode, CBZ import, chapter downloader from `ROADMAP.md`
- Compiling unused `mainwindow.*` / `settings.cpp`
- Pixel-perfect help overlay work, except ensuring `readme.html` is found beside the binary

## Exact reproduction of the current failure

```bash
sudo apt-get install -y qtbase5-dev qt5-qmake qttools5-dev-tools build-essential xvfb
cd /workspace/src
qmake mangaviewer.pro
make -j$(nproc)
```

Expected current result: non-zero exit, missing `ui_settingsdialog.h`, private `applyToUi` / `applyFromUi` errors. After `pkg-build` only, `uic` still fails until the tab titles are attributes. After all compile fixes, `make` must succeed with zero errors.
