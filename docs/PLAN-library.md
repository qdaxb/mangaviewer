# MangaViewer library, multi-chapter folders, and reading progress

Planner output for branch `pipeline/plan-library`.
Product code is unchanged on this branch.
Base: `master` at `2cf5066` (`Document Linux 1.0.0 download, keys, and build steps (#7)`), which already includes `36b4dc2` plus the AppImage / settings-path work (`fef1d10`, `2cf1cf9`) and the README update.

Repo: `ALIAQIL/mangaviewer`. Build directory is `src/` at the repository root.
This plan is the source of truth for the orchestrator and executors.

Settings access stays behind the existing helper `runtimeConfigFile(QStringLiteral("settings.ini"))` (`src/common.h` lines 30-34, `src/common.cpp` lines 45-68). Do not add a second settings location. Reading progress is a **separate** file under `QStandardPaths::AppDataLocation`. Thumbnail cache is under `QStandardPaths::CacheLocation`.

## Investigation summary

Environment used for this investigation:

- Ubuntu, `g++` 13.3.0, Qt 5.15.13, `qmake` 3.1
- Packages: `qtbase5-dev`, `qt5-qmake`, `qttools5-dev-tools`, `build-essential`, `xvfb`, `xdotool`, ImageMagick, `zip`
- `QtConcurrent` headers and `libQt5Concurrent.so.5.15.13` are present. `mangaviewer.pro` does **not** currently list `QT += concurrent`.
- Commands: `cd src && qmake mangaviewer.pro && make -j$(nproc)` — exit 0, `src/mangaviewer` produced.

Runtime probes used generated 400x600 PNGs under `/tmp/mv-plan` and `xvfb-run -a -s "-screen 0 1280x800x24"`. Window title is `Axb's MangaViewer`. Default size 800x600. Reader chrome is frameless, translucent (`src/qgraphicsmanagaview.cpp` lines 42-43).

### Current load path

1. `main()` constructs `QGraphicsManagaView`, then if a CLI path exists calls `w.load(arg)` (`src/main.cpp` lines 20-29). CLI runs **after** the constructor.
2. Constructor reads `lastread/lastfolder` and `lastfile` from `runtimeConfigFile("settings.ini")` (`src/qgraphicsmanagaview.cpp` lines 86-105). If that fails and `lastfolder` is empty, it tries each `SettingsDialog::mangaFolders()` root with `load()` (lines 107-122). If nothing loads, overlay: `Axb's MangaViewer - double click to load file.` (lines 123-126).
3. `QGraphicsManagaView::load()` (`src/qgraphicsmanagaview.cpp` lines 140-175) calls `pageManager->setPath()`, which calls `FileManager::load()`. Empty image list shows `Folder has no images: <path>` and returns -1 (lines 152-157).
4. `FileManager::loadFromFolder()` lists **files in that directory only** (`src/filemanager.cpp` lines 197-211, `src/localfolderloader.cpp` lines 9-12). Subfolders and sibling archives are ignored. A series folder therefore loads as size 0.
5. `O` / double-click run `ViewerOpenFileCommand` (`src/viewercommand.cpp` lines 29-84). The dialog uses `QFileDialog::ExistingFile` (line 73), so a directory cannot be chosen. Double-click is detected in `mousePressEvent` (lines 224-228) and mapped to `MD1`, which `shortcuts.xml` binds to `OpenFile`.
6. Drag-and-drop of a directory calls `load(path)` (`src/qgraphicsmanagaview.cpp` lines 539-549).
7. Right / Left call `nextChapter()` / `previousChapter()` (lines 621-671), which use `FileManager::nextChapterPath()` / `previousChapterPath()`. Those list **siblings of the current chapter** whose parent is `QFileInfo(currentFolder()).absoluteDir()` (`src/filemanager.cpp` lines 33-70). Sibling walk works today when the user opened a chapter folder. It does not run if the series folder never loaded.
8. Chapter switch writes `lastfolder` immediately with a fresh `QSettings` on `runtimeConfigFile("settings.ini")` (lines 638-644 and 664-670). Close writes `lastfolder` / `lastfile` (lines 850-855). There is no per-series or per-chapter progress store.
9. Settings dialog is a readable opaque child (`SettingsDialog::setupReadableStyle()`, `src/settingsdialog.cpp` lines 109-129). Manga Folders persist as a numbered `MangaFolders` array (lines 217-271). Ctrl+Comma is handled in `keyPressEvent` (lines 762-767), not via `shortcuts.xml`.

### Confirmed at runtime (current master)

| Probe | Result |
| --- | --- |
| Empty `lastfolder`, no CLI | Black reader, overlay `double click to load file`. No library. |
| CLI `/tmp/mv-plan/plain-chapter` (images) | Loads. Overlay `Loaded Folder:/tmp/mv-plan/plain-chapter`. |
| CLI `/tmp/mv-plan/SeriesFolders` (`ch1`,`ch2`,`ch10`) | Overlay `Folder has no images: /tmp/mv-plan/SeriesFolders`. Nothing shown. |
| CLI `/tmp/mv-plan/NestedSeries` (`Vol1/ch1`, `Vol1/ch2`) | `Folder has no images`. |
| CLI `/tmp/mv-plan/MixedSeries` (`ch1`, `ch2.cbz`, `ch3`) | `Folder has no images`. |
| CLI `/tmp/mv-plan/漫画シリーズ` | `Folder has no images` (unicode path rendered in overlay). |
| CLI empty dir | `Folder has no images`. |
| `lastfolder=/tmp/mv-plan/SeriesFolders` | Same failure; startup does not resume. |
| `MangaFolders` = `/tmp/mv-plan` (library root of series) | Constructor `load(/tmp/mv-plan)` → `Folder has no images: /tmp/mv-plan`. |
| Folder with images **and** `ch1/` (`ImagesWin`) | Loads the root images (`WIN p1`). Images already win for load. |
| CLI sibling `Siblings/ch1`, then Right | Opens `ch2`, overlay `ch2`, `lastfolder=.../Siblings/ch2`. |
| Ctrl+Comma | Readable `MangaViewer Settings` dialog. |

The owner request matches this tree: a folder of chapters is a dead end, Manga Folders roots that contain series fail at startup, and there is no library UI or progress store.

## Goals

1. **Multi-chapter folders.** Opening a folder via CLI, open dialog, double-click, drag-drop, last-read, or the library that contains chapter subfolders and/or comic archives, rather than images directly, must not fail or show nothing. Resolve to the last-read chapter for that series if known, otherwise the first chapter in natural order. Right/Left then move within that series. Handle nested one level (`Series/Chapter/images`) and mixed folders and archives. A folder that has both images and chapter subfolders is a chapter (images win).
2. **Library frontend.** Qt Widgets library window, Ctrl+L, shown at startup when nothing was last read. Scans Manga Folders roots. Grid of series cards (cover, title, chapter count, progress badge). Series page with chapters in natural order, read/unread/in-progress, Continue reading. Search/filter, Recently read row, add root folder. Modern dark opaque theme. `QListView` IconMode + custom delegate. No QML, no new heavy dependencies. Thumbnails off the UI thread, cached on disk.
3. **Reading progress.** Per-chapter last page and completed flag, per-series last chapter, in a separate JSON file under `QStandardPaths::AppDataLocation`. Update while reading and when switching chapters. `settings.ini` stays small; keep writing existing `lastread/lastfolder` and `lastfile` for resume compatibility.

## Architecture

### New files and responsibilities

| File | Owner package | Responsibility |
| --- | --- | --- |
| `src/librarytypes.h` | `pkg-library-data` | Shared enums and structs for chapters, series, progress, read state. Header-only. |
| `src/seriesresolver.h` | `pkg-series-resolve` | Classify a path as chapter / series / library container; list chapters; resolve an open path. |
| `src/seriesresolver.cpp` | `pkg-series-resolve` | Implementation. Natural sort, images-win, mixed folders+archives, one nested volume level. |
| `src/filemanager.h` | `pkg-series-resolve` | Add `seriesRoot()` / `setSeriesRoot()`. Keep existing chapter method signatures. |
| `src/filemanager.cpp` | `pkg-series-resolve` | `chapterPaths()` uses the remembered series when set; otherwise infers series from the current chapter. |
| `src/readingprogress.h` | `pkg-progress` | Progress store API and `progressChanged` signal. |
| `src/readingprogress.cpp` | `pkg-progress` | JSON load/save under AppDataLocation, path canonicalization, debounce-friendly `sync()`. |
| `src/libraryscanner.h` | `pkg-library-data` | Scan Manga Folders roots into `SeriesInfo` lists off the UI thread. |
| `src/libraryscanner.cpp` | `pkg-library-data` | Directory walk, skip unreadable entries, emit incremental results. |
| `src/thumbnailcache.h` | `pkg-library-data` | Request/cached cover pixmaps; disk cache under CacheLocation. |
| `src/thumbnailcache.cpp` | `pkg-library-data` | `QThreadPool` workers, SHA-1 keys, JPEG cache files, UI-thread delivery via queued signal. |
| `src/librarytheme.h` | `pkg-library-ui` | Design tokens and the opaque dark stylesheet string. Header-only. |
| `src/librarycarddelegate.h` | `pkg-library-ui` | Paint series cards and chapter rows. |
| `src/librarycarddelegate.cpp` | `pkg-library-ui` | Cover, title, chapter count, progress badge, hover, rounded rects. |
| `src/librarywindow.h` | `pkg-library-ui` | Top-level library window API and signals. |
| `src/librarywindow.cpp` | `pkg-library-ui` | Home grid, series page, search, recently read, add folder, scan wiring. |
| `src/mangaviewer.pro` | `pkg-library-build` | **Single owner.** Add `QT += concurrent`, new SOURCES/HEADERS. |
| `src/qgraphicsmanagaview.h` | `pkg-library-integrate` | `openLibrary()`, `openChapter()`, `toggleLibrary()`. |
| `src/qgraphicsmanagaview.cpp` | `pkg-library-integrate` | Resolve series on `load()`, progress updates, Ctrl+L, startup library, lastfolder resume. |
| `src/main.cpp` | `pkg-library-integrate` | After CLI/last-read, show library when nothing was last read and no CLI path loaded. |
| `src/viewercommand.cpp` | `pkg-library-integrate` | Open dialog can pick a folder; `ViewerToggleLibraryCommand`. |
| `src/resources/shortcuts.xml` | `pkg-library-integrate` | Bind Ctrl+L to `ToggleLibrary`. |
| `src/shortcutmanager.cpp` | `pkg-library-integrate` | Built-in default `ToggleLibrary` → `Ctrl+L`. |
| `src/resources/readme.html` | `pkg-library-integrate` | Document Ctrl+L. |
| `src/settingsdialog.cpp` | `pkg-library-integrate` | Shortcuts tab label for `ToggleLibrary` / Ctrl+L. |

Do **not** add `src/settings.cpp`, `src/mainwindow.cpp`, or `src/mainwindow.h` to the build.
Do **not** edit `src/common.h` / `src/common.cpp` unless a later assessor finds `runtimeConfigFile` broken. Progress and cache must **not** go through `runtimeConfigFile`.
Do **not** put progress keys into `settings.ini`.

### Existing files that stay unchanged unless listed above

`pagemanager.*`, `qgraphicsgridscrollitem.*`, `localfolderloader.*`, `zipfileloader.*`, `settingsdialog.h`, `settingsdialog.ui`, `shortcutmanager.h`, `viewercommand.h`, `commandregistry.*`, bundled `unrar/`, `zlib/`, `7z_C/`, `fex/`, `qxtglobalshortcut/`.

### Data model (`src/librarytypes.h`)

Copy these types exactly.

```cpp
#ifndef LIBRARYTYPES_H
#define LIBRARYTYPES_H

#include <QString>
#include <QList>
#include <QMetaType>
#include <QtGlobal>

enum class ChapterKind {
    Folder = 0,
    Archive = 1
};

enum class ReadState {
    Unread = 0,
    InProgress = 1,
    Completed = 2
};

enum class PathKind {
    Missing = 0,
    Chapter = 1,          // image folder or comic archive
    Series = 2,           // folder of chapters / volumes
    LibraryContainer = 3, // folder of series (typical Manga Folders root)
    Empty = 4
};

struct ChapterInfo {
    QString path;     // absolute path of chapter folder or archive
    QString title;    // QFileInfo(path).fileName()
    ChapterKind kind;
    int pageCount;    // acceptable image count; -1 if unknown
};

struct ChapterProgress {
    QString chapterPath;
    int lastPage;     // 0-based file index, not split-page row
    int pageCount;    // last known file count; 0 if unknown
    bool completed;
    qint64 lastReadMs; // QDateTime::currentMSecsSinceEpoch()
};

struct SeriesProgress {
    QString seriesPath;
    QString lastChapterPath;
    qint64 lastReadMs;
};

struct SeriesInfo {
    QString path;            // absolute series root
    QString title;           // folder name
    QString libraryRoot;     // Manga Folders root that contained it
    QList<ChapterInfo> chapters;
    QString coverChapterPath;
    QString lastChapterPath; // from progress store; empty if never read
    int completedCount;
    int inProgressCount;
};

Q_DECLARE_METATYPE(ChapterInfo)
Q_DECLARE_METATYPE(SeriesInfo)
Q_DECLARE_METATYPE(ChapterProgress)

#endif // LIBRARYTYPES_H
```

Identity rules:

- Store and compare paths as `QFileInfo::canonicalFilePath()` when the path exists, otherwise `absoluteFilePath()`.
- Series title is the series folder name, including unicode.
- Chapter title is the chapter folder or archive file name (`ch2.cbz` keeps the suffix).
- `pageCount` counts files whose suffix `FileManager::isSuffixAcceptable` accepts (`jpg`/`jpeg`/`png`/`bmp`). Archives may report `-1` until opened; the scanner should try to count archive images and use `0` if the archive has none or cannot be read.

### Path classification (`SeriesResolver`)

```
classify(path):
  missing / unreadable -> Missing
  archive (zip/cbz/rar/cbr/7z/cb7) -> Chapter
  image file -> Chapter (caller loads parent folder, existing FileManager behavior)
  directory with >=1 acceptable image -> Chapter     # images win
  directory with 0 images:
    chapters = listChapters(path)
    seriesChildren = child dirs that classify as Series
    if chapters nonempty AND seriesChildren empty -> Series
    if chapters nonempty AND seriesChildren nonempty -> Series
        # mixed: listChapters returns chapter children/archives;
        # nested series-like children are ignored for chapter listing
    if chapters empty AND seriesChildren nonempty -> LibraryContainer
    else -> Empty
```

`listChapters(seriesRoot)`:

1. If `seriesRoot` has images, return a single chapter `{seriesRoot}` (images win). The series page for such a path is optional; opening it reads those images.
2. Otherwise collect, from **direct children** of `seriesRoot`:
   - archives (`ZipFileLoader::isZipFile`)
   - child directories that contain acceptable images
3. For each child directory with **no** images and **no** archives of its own, collect **that child's** chapter directories and archives (nested one extra level: `Series/Volume/Chapter/images`). Do not recurse further.
4. Skip `.` / `..`, unreadable entries, empty dirs, `notes.txt`, and other files.
5. Sort with `QCollator`, `setNumericMode(true)`, `setCaseSensitivity(Qt::CaseInsensitive)`, comparing the path **relative to the series root** so `ch2` < `ch10` and `Vol1/ch2` < `Vol1/ch10` < `Vol2/ch1`.
6. `coverChapterPath` is the first chapter in that sorted list.

Natural order must put `ch2` before `ch10`.

`resolveOpenPath(path, lastChapterHint)`:

- Chapter or archive: return that chapter path (if `path` is an image file, return the parent folder).
- Series: if `lastChapterHint` canonical path is in `listChapters(path)` and still exists, return it; else return the first chapter path; if the list is empty, return empty.
- LibraryContainer / Empty / Missing: return empty. The caller shows the library or the existing failure overlay. Do **not** flatten a library root into one mega-series.

`seriesRootForChapter(chapterPath)`:

- Parent of the chapter (archive parent dir, or parent of chapter folder).
- If parent classifies as Series, return parent.
- If parent classifies as LibraryContainer or Chapter, return empty (no series).
- If parent has no images and the chapter is nested (`Series/Volume/ch1`), and `classify(grandparent)==Series`, return grandparent.
- Do not walk into a Manga Folders root.

`isMangaFolderRoot(path, roots)` is true when canonical `path` equals any configured Manga Folders root. `load()` of a manga folder root must not auto-open a chapter; show the library instead.

### Series resolve on every open entry point

All of these currently call `QGraphicsManagaView::load()` or will:

- CLI (`src/main.cpp` lines 20-29)
- last-read (`src/qgraphicsmanagaview.cpp` lines 96-105)
- Manga Folders fallback (lines 107-122) — **replace** auto-load of the first root with showing the library when `lastfolder` is empty
- Open dialog / double-click (`src/viewercommand.cpp` lines 68-82)
- Drag-drop (lines 539-549)
- Library chapter click / Continue reading

`load()` algorithm after this job:

1. Empty path → -1.
2. If path is a configured Manga Folders root, or `classify(path)==LibraryContainer`, do not load pages; emit/show library; return -1 without the `Folder has no images` overlay if the library is shown.
3. `resolved = SeriesResolver::resolveOpenPath(path, ReadingProgress::instance()->lastChapterForSeries(seriesPathIfSeries))`.
4. If `resolved` is empty, keep today's failure overlays (`Can not load path` / `Folder has no images` / new `No chapters found: <path>`). Do not crash.
5. `pageManager->setPath(resolved)` as today. On success, `fileManager.setSeriesRoot(seriesRootForChapter(resolved))`.
6. Restore page: if progress exists for this chapter, `init(lastPage mapped to row)`; else page 0. `lastfile` from settings.ini remains the fallback when progress has no record.
7. Write `lastread/lastfolder` to the **resolved chapter path** (not the series folder) via `runtimeConfigFile("settings.ini")`.
8. Update progress: series last chapter, chapter last page.

Right/Left keep calling `nextChapter()` / `previousChapter()`. After this job those methods still use `fileManager.nextChapterPath()`, which now walks the series chapter list (including mixed archives and nested volumes) rather than only image-bearing siblings of a chapter whose parent happens to be the series.

If the user opened `NestedSeries/Vol1/ch1` directly, `seriesRootForChapter` returns `NestedSeries` when that grandparent classifies as Series, so Right/Left still move within the series.

### FileManager series memory

```cpp
QString seriesRoot() const;
void setSeriesRoot(const QString &seriesPath);
```

- `chapterPaths()`: if `seriesRoot()` is non-empty, return `SeriesResolver::listChapters(seriesRoot())` paths. Else infer `seriesRootForChapter(currentFolder())`; if that is non-empty, use it; else keep today's sibling listing so a lone chapter folder whose parent is not a series still behaves as in round 2.
- `nextChapterPath()` / `previousChapterPath()` keep signatures and no-wrap behavior.
- `load()` of FileManager stays a chapter/archive/image-file loader. Series resolution happens in the **viewer** `load()`, not inside `FileManager::load()`, so a mistaken series path that reaches FileManager still yields size 0 rather than silently picking a child. The viewer must resolve first.

### Reading progress store

File: `QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("progress.json")`.

`main()` already sets `applicationName` to `mangaviewer` (`src/main.cpp` line 16), so on Linux this is typically `~/.local/share/mangaviewer/progress.json`. Create the directory if missing. If AppDataLocation is empty, fall back to `QDir::home().filePath(".local/share/mangaviewer/progress.json")`.

JSON shape (UTF-8):

```json
{
  "version": 1,
  "series": {
    "/abs/Series": {
      "lastChapter": "/abs/Series/ch2",
      "lastReadMs": 0
    }
  },
  "chapters": {
    "/abs/Series/ch2": {
      "lastPage": 3,
      "pageCount": 20,
      "completed": false,
      "lastReadMs": 0
    }
  }
}
```

Rules:

- `lastPage` is a **0-based file index**. Convert from the viewer with `pageManager->fileIndexOfPage(scrollItem->progressRow())`. Do not store split-page row indices (`PageManager::size()` is `fileCount*2` when split is on).
- `completed` is true when `pageCount>0` and the user has reached the last file (`lastPage >= pageCount-1`) **and** the view is at the end (`progressRow()` on the last file). Re-opening a completed chapter still restores `lastPage`.
- Update in memory as the user reads; persist with a 1000 ms debounce timer **and** immediately on chapter switch, library open, and `closeEvent`.
- Corrupt or missing JSON: start empty, do not crash, rewrite on next save.
- Never write these records into `settings.ini`. Continue writing `lastread/lastfolder` and `lastfile` so a downgrade still resumes the last chapter.

Read state for UI:

- Unread: no chapter record, or `lastPage<=0` and not completed.
- InProgress: record exists, not completed, and (`lastPage>0` or the chapter is the series last chapter).
- Completed: `completed==true`.

Series progress badge: `completedCount/chapterCount`, or `New` when `completedCount==0 && inProgressCount==0`.

### Library scan

`LibraryScanner` runs on a worker `QThread` or `QtConcurrent::run`. It must not touch widgets.

Input: `QStringList roots` from Manga Folders in settings (`runtimeConfigFile("settings.ini")`, same numbered `MangaFolders` array `SettingsDialog` already uses).

For each root:

- If missing or unreadable, emit `rootFailed(root, reason)` and continue.
- Each **direct child** directory or archive:
  - Chapter at the root (image folder or archive sitting in the Manga Folders root): treat as a one-chapter series whose path is that chapter, title is the chapter name. This keeps loose chapters visible.
  - Series folder: `SeriesResolver::listChapters`. Skip series with zero chapters.
  - LibraryContainer child: do not recurse as a second library level in this job; skip or treat as empty. Document skip.
- Archives with no images: include the series/chapter with `pageCount==0`; card uses placeholder cover.

Emit `seriesFound(SeriesInfo)` as each series is ready, then `scanFinished()`. UI stays responsive. A second `scan()` cancels the previous generation id so stale results are ignored.

Huge libraries: do not decode covers on the scan thread beyond recording `coverChapterPath`. Thumbnails are a separate queue.

### Thumbnails

- Worker: `QThreadPool::globalInstance()` with `setMaxThreadCount(qMin(4, QThread::idealThreadCount()))` inside `ThumbnailCache`, or `QtConcurrent::run`.
- Cover source: first acceptable image of `coverChapterPath` (natural file order). For a folder, first image file. For an archive, first acceptable name from `ZipFileLoader` after `open()`.
- Decode with `QImage::load` / `loadFromData`, scale to 160x220 `KeepAspectRatioByExpanding` then crop center. Write JPEG quality 85.
- Disk cache: `QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbnails/"`. File name: `sha1(canonicalCoverChapterPath + "|" + mtime + "|" + size).jpg`. Create the directory if missing.
- Memory cache: `QCache<QString, QPixmap>` keyed by series path, cost-limited (e.g. 32 MB).
- `request(seriesPath, coverChapterPath)` returns immediately. If disk/memory hit, emit `ready` queued to the UI thread. If miss, enqueue work. UI shows a placeholder until `thumbnailReady(seriesPath, pixmap)`.
- Failures (unreadable archive, no images): emit `ready` with a generated placeholder pixmap; do not retry in a tight loop.
- CacheLocation is independent of `runtimeConfigFile`. Do not write thumbnails next to the binary.

### Library window

`LibraryWindow` is a **top-level** `QWidget` with parent `nullptr`. It must **not** be a child of `QGraphicsManagaView`. The reader sets `background-color:transparent` and `Qt::WA_TranslucentBackground` (`src/qgraphicsmanagaview.cpp` lines 42-43); a child would inherit that and become unreadable, as the settings dialog did before it got its own opaque style.

Required window flags/attributes:

- `setAttribute(Qt::WA_TranslucentBackground, false)`
- `setAutoFillBackground(true)`
- Fusion style on the window and children
- Stylesheet from `librarytheme.h` only; do not inherit the reader stylesheet
- Window title: `MangaViewer Library`
- Default size 1100x740, minimum 800x560
- Not frameless; normal window frame so it is usable as a browser

Signals:

```cpp
void chapterActivated(const QString &chapterPath, int page);
void addRootFolderRequested(); // optional; window may also add the folder itself
void libraryClosed();
```

The window may persist a newly added root itself (see Add folder). Prefer the window writing Manga Folders through `QSettings(runtimeConfigFile("settings.ini"))` using the same numbered array format as `SettingsDialog::saveSettings()` (`src/settingsdialog.cpp` lines 264-271), then rescanning. After writing, the integrate package reloads `settingsDialog->loadSettings()` so the settings UI stays in sync.

Home page widgets:

- Toolbar: title `Library`, `Add folder` button, `Rescan` button
- `QLineEdit` search, placeholder `Search series`
- Recently read: horizontal `QListView` IconMode, max 12 series with `lastReadMs>0`, newest first
- Series grid: `QListView` IconMode, `QListView::Adjust`, wrapping, custom `LibraryCardDelegate`
- Empty state label when there are no roots or no series

Series page (same window, `QStackedWidget`):

- Back button
- Series title, chapter count, progress text
- `Continue reading` button: last chapter if known, else first chapter; page from progress
- Chapter `QListView` (ListMode) with delegate showing title, state (`Unread` / `In progress` / `Completed`), and `page X/Y` when in progress
- Click chapter → `chapterActivated(chapterPath, lastPage or 0)`

Search filters series titles case-insensitively; empty query shows all. Filter applies to the grid, not to Recently read.

Keyboard: Escape on series page goes Back; Escape on home closes the library window. Enter activates the current item.

### Startup and window lifetime

- CLI path present and exists: current behavior, plus series resolve. Do not force the library open.
- No CLI path, `lastfolder` non-empty and load succeeds (after resolve): show reader, hide library.
- No CLI path, nothing last read (`lastfolder` empty or last load failed): show `LibraryWindow`, **hide** the reader until a chapter is opened. If the user closes the library and no chapter was loaded, quit the application.
- Ctrl+L toggles the library. If a chapter is loaded, reader stays available behind/beside the library.
- Opening a chapter from the library: `load(chapter)`, restore progress page, show and raise the reader, hide the library.
- Reader `closeEvent` still quits the app (existing). Persist progress first.

### Progress updates in the reader

Call `ReadingProgress` from:

- successful `load()`
- `nextChapter()` / `previousChapter()` **before** leaving the current chapter (save last page) and after the new chapter loads
- `go` / `back` / `nextPage` / `perviousPage` / wheel / `gotoPage` / progress-bar click: update in-memory last page, debounce save
- `closeEvent`

`lastPage` uses file index as specified above.

### Open dialog

Change `ViewerOpenFileCommand` so a folder can be chosen:

- Keep `DontUseNativeDialog`.
- Set `QFileDialog::Directory` and `ShowDirsOnly` **false** so files and folders are visible and a folder can be selected.
- Keep the archive/image name filter **or** drop the filter when the mode is Directory; folders must remain selectable.
- `viewer->load(selected)` then relies on series resolve.

Double-click still triggers OpenFile.

### Settings / Manga Folders

Read roots with:

```cpp
QSettings s(runtimeConfigFile(QStringLiteral("settings.ini")), QSettings::IniFormat);
```

and the existing `MangaFolders` numbered array, with the legacy `folders` list as fallback (`src/settingsdialog.cpp` lines 217-248). Do not cache roots only from a long-lived viewer `QSettings`.

Add folder from the library appends a path if it is not already present, writes the numbered array, `sync()`, rescans.

Ctrl+Comma settings remain. After settings Apply/OK, if Manga Folders changed, the library rescans when next shown.

## UI layout spec

### Design tokens (`src/librarytheme.h`)

| Token | Value | Use |
| --- | --- | --- |
| `bg` | `#12141a` | Window background |
| `surface` | `#1c1f2a` | Toolbar, search field, series header |
| `card` | `#242836` | Series card fill |
| `cardHover` | `#2e3344` | Card hover / selected |
| `border` | `#343a4a` | Hairline borders |
| `text` | `#f2f4f8` | Primary text |
| `muted` | `#9aa3b5` | Secondary text, chapter counts |
| `accent` | `#6ea8fe` | Buttons, focus ring, Continue reading |
| `accentText` | `#0b1220` | Text on accent buttons |
| `badgeUnread` | `#3d4454` | Unread / New |
| `badgeProgress` | `#c9842a` | In progress |
| `badgeDone` | `#2f9e6b` | Completed |
| `danger` | `#d06767` | Scan error text |
| `radiusCard` | `12px` | Cards and cover clip |
| `radiusControl` | `8px` | Buttons, search |
| `spaceXs` | `4px` | Tight gaps |
| `spaceSm` | `8px` | Inner card padding |
| `spaceMd` | `16px` | Grid spacing, page margins |
| `spaceLg` | `24px` | Section gaps |
| `coverW` | `160` | Cover width |
| `coverH` | `220` | Cover height |
| `cardW` | `176` | Card width including padding |
| `cardH` | `292` | Card height including title and badge |
| `recentH` | `168` | Recently read row height |
| `fontBody` | `13px` | Body |
| `fontTitle` | `16px` | Series titles |
| `fontWindow` | `20px` | Window heading |
| `toolbarH` | `56` | Top bar |

Contrast: body text `#f2f4f8` on `#12141a` / `#242836`. Do not use translucent fills.

### Home wireframe

```
+------------------------------------------------------------------------------+
| Library                                              [Add folder]  [Rescan]  |
| [ Search series                                                          ]   |
|                                                                              |
| Recently read                                                                |
| +--------+  +--------+  +--------+                                           |
| | cover  |  | cover  |  | cover  |                                           |
| | Title  |  | Title  |  | Title  |                                           |
| +--------+  +--------+  +--------+                                           |
|                                                                              |
| Series                                                                       |
| +----------+  +----------+  +----------+  +----------+                       |
| |  cover   |  |  cover   |  |  cover   |  |  cover   |                       |
| |          |  |          |  |          |  |          |                       |
| | Title    |  | Title    |  | Title    |  | Title    |                       |
| | 8 chapters| | 5 chapters| | 12 chapters| | 6 chapters|                      |
| | [3/8]    |  | [New]    |  | [12/12]  |  | [1/6]    |                       |
| +----------+  +----------+  +----------+  +----------+                       |
+------------------------------------------------------------------------------+
```

Card internals (176x292):

- 8px padding
- cover 160x220, rounded 12px, placeholder `#343a4a` with muted title initial if no thumb
- title, 16px, elide right, max 2 lines
- `N chapters` in muted 13px
- badge pill at bottom: `New` / `3/8` / `Done`

Hover: fill `cardHover`, 1px `accent` border. Selected: same as hover.

### Series page wireframe

```
+------------------------------------------------------------------------------+
| [< Back]   Nested Series                          [Continue reading]         |
| 6 chapters  ·  1 completed  ·  1 in progress                                 |
|                                                                              |
|  Vol1/ch1     Completed                                                      |
|  Vol1/ch2     In progress · page 2/3                                         |
|  Vol2/ch1     Unread                                                         |
|  ...                                                                         |
+------------------------------------------------------------------------------+
```

Chapter row height 44px. State colors use the badge tokens. Continue reading uses accent fill.

### Empty / error

- No Manga Folders: `Add a manga folder to build your library.` plus Add folder.
- Roots present but scan finds nothing: `No series found in the configured folders.`
- Unreadable root: muted error line under the toolbar; other roots still show.

## Integration points (current line refs on `2cf5066`)

| Location | What to change |
| --- | --- |
| `src/main.cpp` 14-32 | After optional CLI `load`, if no chapter is loaded and `lastfolder` is empty, show library and keep reader hidden. Set nothing new on applicationName. |
| `src/qgraphicsmanagaview.cpp` 32 | Keep `runtimeConfigFile("settings.ini")`. |
| `src/qgraphicsmanagaview.cpp` 42-43 | Reader stays translucent. Library must not inherit this. |
| `src/qgraphicsmanagaview.cpp` 86-126 | last-read load must resolve series folders. Replace Manga Folders auto-`load(root)` with library when lastfolder is empty. |
| `src/qgraphicsmanagaview.cpp` 140-175 | `load()` resolves series/library containers before `pageManager->setPath`. Restore progress page. |
| `src/qgraphicsmanagaview.cpp` 224-228 | Double-click still opens the file dialog; dialog must allow folders. |
| `src/qgraphicsmanagaview.cpp` 539-572 | Drag-drop of a series folder goes through resolving `load()`. |
| `src/qgraphicsmanagaview.cpp` 621-671 | After chapter switch, save progress for the previous chapter; restore page of the destination if in progress; keep writing `lastfolder` via `runtimeConfigFile`. |
| `src/qgraphicsmanagaview.cpp` 673-680 | Progress bar can stay; also feed file index into `ReadingProgress`. |
| `src/qgraphicsmanagaview.cpp` 760-767 | Add Ctrl+L next to Ctrl+Comma, same early-return pattern. |
| `src/qgraphicsmanagaview.cpp` 834-863 | `closeEvent` saves progress, then existing settings writes. |
| `src/filemanager.cpp` 21-30 | Reuse the same image-suffix test; SeriesResolver should call `FileManager::isSuffixAcceptable`. |
| `src/filemanager.cpp` 33-126 | `chapterPaths()` becomes series-aware as specified. |
| `src/filemanager.cpp` 138-211 | Leave FileManager load as chapter/archive load. |
| `src/viewercommand.cpp` 68-82 | Allow selecting a directory. |
| `src/settingsdialog.cpp` 217-271 | Unchanged format; library reads/writes the same keys through `runtimeConfigFile`. |
| `src/settingsdialog.cpp` 18-42 and 438-456 | Add `ToggleLibrary` friendly name and fallback line. |
| `src/resources/shortcuts.xml` | Add `ToggleLibrary` / `Ctrl+L`. |
| `src/shortcutmanager.cpp` 29-47 | Default `{"ToggleLibrary","Ctrl+L"}`. Keys stored uppercased. |
| `src/mangaviewer.pro` 8-9, 17-81, 83-149 | `QT += concurrent`; new sources/headers. |

`getKeySequence()` (`src/qgraphicsmanagaview.cpp` lines 682-713) turns Ctrl+L into a sequence; handling Ctrl+L in `keyPressEvent` before shortcut lookup avoids depending on XML, matching Ctrl+Comma.

## Edge cases

| Case | Required behavior |
| --- | --- |
| Empty Manga Folders | Library opens, empty state, Add folder works. Reader does not try to load a root. |
| Root path missing | Skip, show error line, scan others. |
| Unreadable directory (`chmod 000`) | Skip, no crash, continue scan. |
| Empty series folder | Open shows `No chapters found` or `Folder has no images`; no crash. |
| Series with only empty child dirs | Same as empty series. |
| Archive with no images | Listed as a chapter; open shows existing no-images overlay; thumbnail placeholder. |
| Corrupt archive | Skip cover; chapter click shows `Can not load path` or no-images; no crash. |
| Folder with images and chapter subfolders | Treat as chapter; load those images; do not jump into `ch1/`. |
| Mixed `ch1/`, `ch2.cbz`, `ch10/` | All three are chapters; natural order `ch1`, `ch2.cbz`, `ch10`. |
| Nested `Series/Vol1/ch1` | Opening Series resolves to first nested chapter; Right walks flattened series order. |
| Unicode names (`漫画シリーズ`, `第1話`) | Scan, display, open, progress keys, thumbnails all preserve unicode. |
| Huge library (hundreds of series) | UI shows within ~1s with placeholders; scan and thumbs off UI thread; scrolling stays interactive. |
| Search with no hits | Empty grid, no crash. |
| Last-read chapter deleted | Fall back to first chapter of the series. |
| Progress JSON missing/corrupt | Treat as empty history. |
| `settings.ini` lastfolder is a series path from an older session | Resolve on startup. |
| Images-win folder opened, then Right | Sibling listing uses parent; parent has images so it is not a series. Stay on current sibling rules. |
| Open dialog cancel | No load. |
| Library closed at startup with nothing loaded | Application quits. |
| Reader translucent style | Library, file dialogs, and message boxes from the library stay opaque and readable. |
| AppImage / read-only binary dir | Settings still via `runtimeConfigFile`. Progress and cache still AppData/Cache locations. |
| Split page on | Stored `lastPage` is file index; restore maps through `pageIndexOfFile`. |
| Two roots containing the same series path | Show once (canonical path). |
| `ch2` vs `ch10` | Natural order everywhere: resolve, Right/Left, series page, scanner. |

## Shared API signatures

Copy these signatures exactly. Do not invent alternate names.

### `SeriesResolver` (`pkg-series-resolve`)

```cpp
class SeriesResolver
{
public:
    static PathKind classify(const QString &path);
    static bool folderHasImages(const QString &dirPath);
    static QList<ChapterInfo> listChapters(const QString &seriesRoot);
    static QString resolveOpenPath(const QString &path,
                                   const QString &lastChapterHint = QString());
    static QString seriesRootForChapter(const QString &chapterPath);
    static QString firstImagePath(const QString &chapterPath);
};
```

`firstImagePath` returns the absolute path of the first acceptable image for a folder chapter, or empty for an archive (thumbnail code opens the archive itself) or when none exist.

### `FileManager` (`pkg-series-resolve`)

Keep:

```cpp
QStringList chapterPaths() const;
QString nextChapterPath() const;
QString previousChapterPath() const;
```

Add:

```cpp
QString seriesRoot() const;
void setSeriesRoot(const QString &seriesPath);
```

### `ReadingProgress` (`pkg-progress`)

```cpp
class ReadingProgress : public QObject
{
    Q_OBJECT
public:
    static ReadingProgress *instance();
    QString storePath() const;

    ChapterProgress chapterProgress(const QString &chapterPath) const;
    void setChapterProgress(const QString &chapterPath,
                            int lastPage,
                            int pageCount,
                            bool completed);

    QString lastChapterForSeries(const QString &seriesPath) const;
    void setLastChapterForSeries(const QString &seriesPath,
                                 const QString &chapterPath);

    ReadState readState(const QString &chapterPath) const;
    QList<SeriesProgress> recentlyReadSeries(int limit = 12) const;

    void sync();

signals:
    void progressChanged(const QString &seriesPath, const QString &chapterPath);
};
```

`instance()` is a process singleton. `setChapterProgress` updates memory immediately and schedules `sync()`. `sync()` writes JSON.

### `LibraryScanner` (`pkg-library-data`)

```cpp
class LibraryScanner : public QObject
{
    Q_OBJECT
public:
    explicit LibraryScanner(QObject *parent = 0);
    void setRoots(const QStringList &roots);
    void scan();
    void cancel();
    bool isScanning() const;

signals:
    void seriesFound(const SeriesInfo &series);
    void rootFailed(const QString &root, const QString &reason);
    void scanFinished();
};
```

### `ThumbnailCache` (`pkg-library-data`)

```cpp
class ThumbnailCache : public QObject
{
    Q_OBJECT
public:
    static ThumbnailCache *instance();
    QPixmap placeholder(const QSize &size) const;
    void request(const QString &seriesPath, const QString &coverChapterPath);
    QPixmap cached(const QString &seriesPath) const;

signals:
    void thumbnailReady(const QString &seriesPath, const QPixmap &pixmap);
};
```

### `LibraryWindow` (`pkg-library-ui`)

```cpp
class LibraryWindow : public QWidget
{
    Q_OBJECT
public:
    explicit LibraryWindow(QWidget *parent = 0);
    void setRoots(const QStringList &roots);
    void refresh();
    void showSeries(const QString &seriesPath);

signals:
    void chapterActivated(const QString &chapterPath, int page);
    void rootsChanged(const QStringList &roots);
    void libraryClosed();
};
```

Constructor parent must be `0` when the viewer creates it.

### Viewer (`pkg-library-integrate`)

```cpp
void openLibrary();
void toggleLibrary();
int openChapter(const QString &chapterPath, int page = 0);
```

`openChapter` calls resolving `load()`, then `init` to the requested file page.

`LibraryWindow::chapterActivated` connects to a viewer slot that calls `openChapter`.

## Independent work packages

Packages do not share writable files. `pkg-library-build` is the compile prerequisite because it owns `mangaviewer.pro`. Other packages may apply **local-only** `.pro` edits so they can compile, and must not commit `mangaviewer.pro`.

Local-only `.pro` recipe (do not commit unless you own the file):

```bash
# LOCAL ONLY
# src/mangaviewer.pro:
#   QT += concurrent
#   add the new .cpp files to SOURCES and new .h files to HEADERS
# Then: cd src && qmake mangaviewer.pro && make -j$(nproc)
# Before commit: git checkout -- src/mangaviewer.pro
```

If `pkg-library-build` has landed, merge it locally for testing and still commit only owned files.

Common rules:

- Edit only owned files. Do not edit `docs/PLAN-library.md`.
- Do not add unused `mainwindow.*` / `settings.cpp`.
- Keep settings I/O on `runtimeConfigFile(QStringLiteral("settings.ini"))`.
- Commit owned files, push the named branch, **do not open a PR**.

Suggested executor branches (orchestrator may rename):

| Package | Branch | Owns |
| --- | --- | --- |
| `pkg-library-build` | `exec3/library-build` | `src/mangaviewer.pro` |
| `pkg-series-resolve` | `exec3/series-resolve` | `src/seriesresolver.h`, `src/seriesresolver.cpp`, `src/filemanager.h`, `src/filemanager.cpp` |
| `pkg-progress` | `exec3/progress` | `src/readingprogress.h`, `src/readingprogress.cpp` |
| `pkg-library-data` | `exec3/library-data` | `src/librarytypes.h`, `src/libraryscanner.h`, `src/libraryscanner.cpp`, `src/thumbnailcache.h`, `src/thumbnailcache.cpp` |
| `pkg-library-ui` | `exec3/library-ui` | `src/librarytheme.h`, `src/librarycarddelegate.h`, `src/librarycarddelegate.cpp`, `src/librarywindow.h`, `src/librarywindow.cpp` |
| `pkg-library-integrate` | `exec3/library-integrate` | `src/qgraphicsmanagaview.h`, `src/qgraphicsmanagaview.cpp`, `src/main.cpp`, `src/viewercommand.cpp`, `src/resources/shortcuts.xml`, `src/shortcutmanager.cpp`, `src/resources/readme.html`, `src/settingsdialog.cpp` |

`pkg-library-data` includes `librarytypes.h` because the scanner and thumbnail cache are the first producers of `SeriesInfo`. UI and resolver include that header; they do not edit it.

`pkg-series-resolve` may include `librarytypes.h` for `ChapterInfo` / `PathKind`. If that header is not in the tree yet, the resolve package may add a **local-only** copy of `librarytypes.h` that matches this plan and must not commit it.

### pkg-library-build

**Goal:** make `qmake && make` compile the new units and link QtConcurrent.

**Files:** `src/mangaviewer.pro` only.

**Steps:**

1. Add `QT += concurrent` next to the existing `QT += widgets` (line 9).
2. Append to `SOURCES`: `seriesresolver.cpp`, `readingprogress.cpp`, `libraryscanner.cpp`, `thumbnailcache.cpp`, `librarycarddelegate.cpp`, `librarywindow.cpp`.
3. Append to `HEADERS`: `librarytypes.h`, `seriesresolver.h`, `readingprogress.h`, `libraryscanner.h`, `thumbnailcache.h`, `librarytheme.h`, `librarycarddelegate.h`, `librarywindow.h`.
4. Do not add `.ui` files. Library UI is code-built widgets.
5. Do not change the post-link copy rules (lines 167-174).

Until other packages land, `qmake` may warn about missing files; once those files exist, `make` must succeed. This package may land first with the `.pro` entries; other packages add the sources. If make is run before sources exist, that is expected. After all packages land, a clean build must succeed.

**Verify:**

```bash
cd src
grep -n concurrent mangaviewer.pro
grep -n seriesresolver mangaviewer.pro
grep -n librarywindow mangaviewer.pro
```

### pkg-series-resolve

**Goal:** classify and resolve series folders; make Right/Left walk the series.

**Implements:** `SeriesResolver` and FileManager series APIs.

**Steps:** follow Path classification, `listChapters`, `resolveOpenPath`, `seriesRootForChapter`, and FileManager series memory above. Keep `directoryHasAcceptableImages` behavior for image detection. Use `QCollator` numeric sort. Do not call viewer code. Do not read progress files; `resolveOpenPath` takes `lastChapterHint` from the caller.

**Verify:** a local-only throwaway `main` or unit snippet (not committed) prints `listChapters` for the generated library. Order checks: `ch2` before `ch10`; mixed archive included; nested volumes flattened; images-win folder returns itself as the only chapter.

### pkg-progress

**Goal:** persist per-chapter and per-series progress outside `settings.ini`.

**Implements:** `ReadingProgress`.

**Steps:** JSON at AppDataLocation/`progress.json`; canonical keys; `sync()` atomic write (write temp file then rename); corrupt file ignored. Do not open `settings.ini`.

**Verify:** local-only snippet writes a chapter record, `sync()`, reloads, reads the same `lastPage`. Confirm `settings.ini` mtime/content unchanged.

### pkg-library-data

**Goal:** scan roots and produce cached covers without blocking the UI.

**Implements:** `librarytypes.h`, `LibraryScanner`, `ThumbnailCache`.

**Depends on contracts:** `SeriesResolver::listChapters` / `classify` / `firstImagePath`, `ReadingProgress::lastChapterForSeries` / `readState`. If those are missing locally, stub them locally and do not commit unowned files.

**Verify:** with the generated library roots, scanner emits 3 series; unicode title preserved; nested series chapter count matches flattened list; thumbnail JPEG appears under CacheLocation after `request`.

### pkg-library-ui

**Goal:** designed dark library window.

**Implements:** `LibraryWindow`, delegates, theme tokens.

**Depends on:** scanner, thumbnail, progress, types. Local stubs allowed, not committed.

**Steps:** top-level opaque window; home + series page; search; recently read; add folder writing Manga Folders via `runtimeConfigFile("settings.ini")`; no QML.

**Verify:** under xvfb, window title `MangaViewer Library`, screenshot mean is not near-black-on-black, cards visible, search filters, series page lists chapters.

### pkg-library-integrate

**Goal:** wire resolve, progress, library, shortcuts, and open-folder into the running app.

**Steps:** follow Integration points. Ctrl+L and Ctrl+Comma both work. Startup with empty last-read shows library. CLI series path opens a chapter. Progress restored on reopen.

**Verify:** acceptance commands below.

## Execution order

1. Land `pkg-library-build` so the `.pro` lists new files and `QT += concurrent`.
2. Land `pkg-series-resolve`, `pkg-progress`, `pkg-library-data`, `pkg-library-ui`, and `pkg-library-integrate` in parallel. They share API contracts, not files.
3. `pkg-library-data` needs `librarytypes.h` from itself; resolve/UI include it.
4. Rebuild from scratch and run acceptance.
5. Assessor checks series open, library UI, progress persistence, and round-1/round-2 regressions (settings dialog, CLI chapter, Right/Left, CBZ, page counter).

## Verification commands

Replace the repo root if needed. ImageMagick `convert` and `zip` are required.

### Build

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

`make` exit code must be 0.

### Generated library

Three series, 5-12 chapters each, mixed folders/cbz, one nested, one unicode name.

```bash
ROOT="$(git rev-parse --show-toplevel)"
LIB=/tmp/mv-library
rm -rf "$LIB"
mkdir -p "$LIB"

make_pages() {
  local dir="$1" n="$2" label="$3"
  mkdir -p "$dir"
  local i
  for i in $(seq 1 "$n"); do
    convert -size 400x600 xc:"#1b4332" -gravity center -pointsize 28 -fill white \
      -annotate 0 "$label p$i" "$dir/page$(printf '%02d' "$i").png"
  done
}

# Series 1: Alpha Series — 8 chapters, mixed folders + cbz, natural sort ch2 before ch10
for n in 1 2 3 4 5 6 7 10; do
  make_pages "$LIB/Alpha Series/ch$n" 3 "A$n"
done
# replace ch7 folder with archive ch7.cbz so the series is mixed; keep 8 chapters:
rm -rf "$LIB/Alpha Series/ch7"
make_pages /tmp/mv-alpha-ch7 3 "A7"
( cd "$LIB/Alpha Series" && zip -j ch7.cbz /tmp/mv-alpha-ch7/*.png >/dev/null )
rm -rf /tmp/mv-alpha-ch7
# chapters: ch1 ch2 ch3 ch4 ch5 ch6 ch7.cbz ch10  (8)

# Series 2: Nested Series — 6 chapters under volumes (nested one extra level)
make_pages "$LIB/Nested Series/Vol1/ch1" 3 "N11"
make_pages "$LIB/Nested Series/Vol1/ch2" 3 "N12"
make_pages "$LIB/Nested Series/Vol1/ch3" 3 "N13"
make_pages "$LIB/Nested Series/Vol2/ch1" 3 "N21"
make_pages "$LIB/Nested Series/Vol2/ch2" 3 "N22"
make_pages "$LIB/Nested Series/Vol2/ch3" 3 "N23"

# Series 3: unicode name — 5 chapters
make_pages "$LIB/漫画シリーズ/第1話" 3 "U1"
make_pages "$LIB/漫画シリーズ/第2話" 3 "U2"
make_pages "$LIB/漫画シリーズ/第3話" 3 "U3"
make_pages "$LIB/漫画シリーズ/第4話" 3 "U4"
make_pages "$LIB/漫画シリーズ/第5話" 3 "U5"

# Distractors
mkdir -p "$LIB/Empty Series"
echo 'not a chapter' > "$LIB/Alpha Series/notes.txt"
mkdir -p /tmp/mv-empty-archive-src
( cd /tmp/mv-empty-archive-src && echo hi > readme.txt && zip "$LIB/Alpha Series/empty.cbz" readme.txt >/dev/null )
# empty.cbz has no images: must not crash; may be omitted or listed with pageCount 0

# Images-win folder (not a library series card requirement, used for open checks)
make_pages /tmp/mv-images-win 3 "WIN"
make_pages /tmp/mv-images-win/ch1 3 "WINCH"

find "$LIB" -maxdepth 3 | sort
```

Point settings at the library and clear last-read:

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
cp resources/settings.ini settings.ini
cp resources/shortcuts.xml shortcuts.xml
cp resources/readme.html readme.html
python3 - <<'PY'
from pathlib import Path
p = Path("settings.ini")
text = p.read_text()
text += "\n[MangaFolders]\nsize=1\n1\\path=/tmp/mv-library\n"
p.write_text(text)
print(p.read_text())
PY
# If runtimeConfigFile falls back to AppDataLocation, write the same keys to
# ~/.local/share/mangaviewer/settings.ini as well.
```

### xvfb checks

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"

# 1. Startup with nothing last read shows the library, not a blank reader.
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer >/tmp/mv-lib-start.log 2>&1 &
  pid=$!
  sleep 1.5
  lwid=$(xdotool search --name "MangaViewer Library" | head -1)
  test -n "$lwid"
  import -window "$lwid" /tmp/mv-lib-home.png
  kill $pid
'

# 2. CLI series folder opens the first chapter, not "Folder has no images".
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer "/tmp/mv-library/Alpha Series" >/tmp/mv-lib-cli.log 2>&1 &
  pid=$!
  sleep 1.5
  wid=$(xdotool search --name "Axb" | head -1)
  test -n "$wid"
  import -window "$wid" /tmp/mv-lib-cli-alpha.png
  # Right moves within the series: ch1 -> ch2
  xdotool key --window "$wid" --clearmodifiers Right
  sleep 0.6
  kill $pid
'
# lastfolder should be ".../Alpha Series/ch2" (fresh QSettings write on chapter switch)

# 3. Nested series CLI
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer "/tmp/mv-library/Nested Series"
# must stay up until timeout; overlay must not be "Folder has no images"

# 4. Unicode series CLI
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer "/tmp/mv-library/漫画シリーズ"

# 5. Images win
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer /tmp/mv-images-win
# loads /tmp/mv-images-win images, not ch1

# 6. Ctrl+L from the reader
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer "/tmp/mv-library/Alpha Series/ch1" >/tmp/mv-lib-ctrl-l.log 2>&1 &
  pid=$!
  sleep 1.3
  wid=$(xdotool search --name "Axb" | head -1)
  xdotool key --window "$wid" --clearmodifiers ctrl+l
  sleep 0.6
  xdotool search --name "MangaViewer Library"
  kill $pid
'

# 7. Progress file exists after reading, settings.ini has no chapter maps
ls -l ~/.local/share/mangaviewer/progress.json src/progress.json 2>/dev/null || true
# progress.json must live under AppDataLocation, not beside a growing settings.ini
python3 - <<'PY'
from pathlib import Path
ini = Path("settings.ini").read_text()
assert "lastPage" not in ini
assert "[progress]" not in ini.lower()
print("settings.ini has no progress maps")
PY

# 8. Round-2 sibling chapter walk still works
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer "/tmp/mv-library/Alpha Series/ch1" >/tmp/mv-lib-sib.log 2>&1 &
  pid=$!
  sleep 1.2
  wid=$(xdotool search --name "Axb" | head -1)
  xdotool key --window "$wid" --clearmodifiers Right
  sleep 0.5
  kill $pid
'

# 9. Settings dialog still readable
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./mangaviewer "/tmp/mv-library/Alpha Series/ch1" >/tmp/mv-lib-settings.log 2>&1 &
  pid=$!
  sleep 1.2
  wid=$(xdotool search --name "Axb" | head -1)
  xdotool key --window "$wid" --clearmodifiers ctrl+comma
  sleep 0.5
  xdotool search --name "MangaViewer Settings"
  kill $pid
'
```

Interactive library checks (xvfb + xdotool or screenshots):

1. Home grid shows **Alpha Series**, **Nested Series**, and **漫画シリーズ**.
2. Each card shows a cover (or placeholder then cover), title, chapter count (8 / 6 / 5), and a progress badge.
3. Search `Alpha` hides the other series; clearing search restores them.
4. Click Nested Series → series page lists 6 chapters in order `Vol1/ch1` … `Vol2/ch3`.
5. Continue reading opens a chapter in the reader.
6. After reading, Recently read contains that series.
7. Add folder can append another root; Manga Folders in settings.ini gains the path.
8. Library screenshot is opaque dark UI; text is readable. Reader translucency does not leak.

Thumbnail cache:

```bash
# After the library has been shown once:
find ~/.cache -path '*mangaviewer*' -name '*.jpg' | head
# At least one JPEG under CacheLocation/thumbnails after covers load.
```

Progress restore:

```bash
# Open Alpha Series/ch2, go to a later page, quit cleanly, relaunch with no CLI.
# Reader resumes ch2 at the stored page (file index).
# progress.json contains lastPage for that chapter and lastChapter for the series.
```

Regression:

```bash
# Plain image folder still loads
# CBZ chapter still loads
# Left on first chapter: First chapter
# Right on last chapter: Last chapter
# Space still scrolls
# Ctrl+Comma still opens settings
python3 -m py_compile tools/scraper.py tools/merge_photos.py
```

## Acceptance criteria

The job is done only when all of the following are true:

1. Clean `cd src && qmake mangaviewer.pro && make -j$(nproc)` with zero errors; `src/mangaviewer` exists; link includes QtConcurrent.
2. CLI / last-read / drag-drop / open dialog / library open of `Alpha Series`, `Nested Series`, and `漫画シリーズ` loads a chapter and does **not** show `Folder has no images` for those series roots.
3. First open of an unread series lands on the first chapter in natural order (`ch1`, or `Vol1/ch1`, or `第1話`).
4. After reading a later chapter, opening the series again lands on that last-read chapter.
5. Right/Left move within the series, including onto `ch7.cbz` in Alpha Series, and across nested volumes; no wrap; `ch2` before `ch10`.
6. `/tmp/mv-images-win` loads root images (images win).
7. Startup with empty last-read and Manga Folders set shows `MangaViewer Library` with three series cards.
8. Ctrl+L opens the same library from the reader. Ctrl+Comma still opens settings.
9. Series page lists chapters with Unread / In progress / Completed and Continue reading opens the reader.
10. Search filters by title. Recently read updates after a chapter is read. Add folder persists to Manga Folders in `settings.ini` via the existing settings path helper.
11. Library UI is opaque, dark, readable; cards have hover; covers appear; UI does not freeze while thumbnails generate.
12. `progress.json` under AppDataLocation stores per-chapter `lastPage`/`completed` and per-series last chapter. `settings.ini` does not gain per-chapter maps. Reopen restores page.
13. Empty roots, unreadable dirs, empty archives, and unicode names do not crash.
14. Existing chapter folder open, CBZ open, settings dialog, and Space scroll still work.

## Out of scope

- QML, Qt Quick, web views, or new third-party UI libraries
- Online metadata, scrapers, or cover download
- Nested libraries deeper than MangaRoot/Series/Chapter and MangaRoot/Series/Volume/Chapter
- Syncing progress across machines
- Changing reader translucency or the settings dialog visual design
- Restoring real X11 global hotkeys
- Editing `runtimeConfigFile` / AppImage packaging
- README/ROADMAP updates (optional later docs package; this plan does not assign them)

## Notes for the orchestrator

- Base branch for executors: `pipeline/plan-library` after this plan is committed, or current `master` if the orchestrator rebases. Product code on the plan branch matches `master` at `2cf5066`.
- Six packages, disjoint files, one `.pro` owner.
- Assessment should rebuild the generated `/tmp/mv-library` exactly as specified (3 series, 8/6/5 chapters, mixed cbz, nested, unicode).
- Current failure to reproduce before the work: `./mangaviewer "/tmp/mv-library/Alpha Series"` shows `Folder has no images`.
