# MangaViewer library executor packages

Orchestrator output for branch `pipeline/orchestration-library`.
Product code is unchanged on this branch.
Base: `pipeline/plan-library` at `effc242` (plan only; product code matches `master` at `2cf5066`).
Source of truth for behavior: `docs/PLAN-library.md`.

Repo: `ALIAQIL/mangaviewer`. Every executor starts from
`pipeline/orchestration-library`. Build directory is `src/` at the repository
root. Replace `/workspace` in older notes with the actual checkout path.

## Decision

- **Executor count: 6.** The work splits on disjoint files into compile list,
  series-path resolution, JSON progress, scan/thumbnails, the library window,
  and viewer wiring. Five executors would glue two of those jobs into one
  oversized brief for a lightweight model (the designed window plus viewer
  startup/progress/shortcuts is the usual failure). Seven would split
  `shortcuts.xml`, the default map, `readme.html`, and the Shortcuts tab away
  from the viewer even though those files share one `ToggleLibrary` contract,
  or split the card delegate from the window that owns the models. One to four
  executors serialize independent backends or overload a single brief.
- **Serial package 0: not used.** `src/librarytypes.h` and `src/mangaviewer.pro`
  do **not** land first. All six packages start together from
  `pipeline/orchestration-library`. Every package that does not own
  `src/librarytypes.h` writes the **identical** local copy in the Canonical
  local copies section and **must not commit it**. Every package that does not
  own `src/mangaviewer.pro` applies the identical local `.pro` recipe and
  **must not commit it**. `pkg-library-data` is the only owner of
  `src/librarytypes.h`. `pkg-library-build` is the only owner of
  `src/mangaviewer.pro`.

## File ownership (disjoint)

| Package | Branch | Owns (commit only these) |
| --- | --- | --- |
| `pkg-library-build` | `exec3/library-build` | `src/mangaviewer.pro` |
| `pkg-series-resolve` | `exec3/series-resolve` | `src/seriesresolver.h`, `src/seriesresolver.cpp`, `src/filemanager.h`, `src/filemanager.cpp` |
| `pkg-progress` | `exec3/progress` | `src/readingprogress.h`, `src/readingprogress.cpp` |
| `pkg-library-data` | `exec3/library-data` | `src/librarytypes.h`, `src/libraryscanner.h`, `src/libraryscanner.cpp`, `src/thumbnailcache.h`, `src/thumbnailcache.cpp` |
| `pkg-library-ui` | `exec3/library-ui` | `src/librarytheme.h`, `src/librarycarddelegate.h`, `src/librarycarddelegate.cpp`, `src/librarywindow.h`, `src/librarywindow.cpp` |
| `pkg-library-integrate` | `exec3/library-integrate` | `src/qgraphicsmanagaview.h`, `src/qgraphicsmanagaview.cpp`, `src/main.cpp`, `src/viewercommand.cpp`, `src/resources/shortcuts.xml`, `src/shortcutmanager.cpp`, `src/resources/readme.html`, `src/settingsdialog.cpp` |

No two packages edit the same file. New files are listed with their owner.

Do **not** add `src/settings.cpp`, `src/mainwindow.cpp`, or `src/mainwindow.h`.
Do **not** edit `src/common.h`, `src/common.cpp`, `src/settingsdialog.h`,
`src/settingsdialog.ui`, `src/shortcutmanager.h`, `src/viewercommand.h`,
`src/pagemanager.*`, `src/qgraphicsgridscrollitem.*`, `docs/PLAN-library.md`,
or this file.

## Canonical local copies

Copy these bytes exactly. Do not invent alternate names, fields, or `.pro`
entries.

### Identical `src/librarytypes.h` (owner: `pkg-library-data`)

Packages that do not own this file: if the header is missing, write this exact
text to `src/librarytypes.h` for local compile only. Before commit:

```bash
# If you do not own librarytypes.h:
if git ls-files --error-unmatch src/librarytypes.h >/dev/null 2>&1; then
  git checkout -- src/librarytypes.h
else
  rm -f src/librarytypes.h
fi
```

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

Identity rules (all packages):

- Store and compare paths as `QFileInfo::canonicalFilePath()` when the path
  exists, otherwise `absoluteFilePath()`.
- Series title is the series folder name, including unicode.
- Chapter title is the chapter folder or archive file name (`ch2.cbz` keeps
  the suffix).
- `pageCount` counts files whose suffix `FileManager::isSuffixAcceptable`
  accepts (`jpg`/`jpeg`/`png`/`bmp`). Archives may report `-1` until opened;
  the scanner should try to count archive images and use `0` if the archive
  has none or cannot be read.

### Identical local `src/mangaviewer.pro` recipe (owner: `pkg-library-build`)

Packages that do not own the `.pro` apply this locally, compile, then restore:

```bash
# LOCAL ONLY. Do not git add src/mangaviewer.pro unless this brief owns it.
# 1) After the existing line "QT += widgets" add:
#      QT += concurrent
# 2) Append to SOURCES (keep the existing last entry "common.cpp" and add a
#    trailing backslash on that line):
#      seriesresolver.cpp \
#      readingprogress.cpp \
#      libraryscanner.cpp \
#      thumbnailcache.cpp \
#      librarycarddelegate.cpp \
#      librarywindow.cpp
# 3) Append to HEADERS (keep the existing last entry "gotodialog.h" and add a
#    trailing backslash on that line):
#      librarytypes.h \
#      seriesresolver.h \
#      readingprogress.h \
#      libraryscanner.h \
#      thumbnailcache.h \
#      librarytheme.h \
#      librarycarddelegate.h \
#      librarywindow.h
# 4) Do not add .ui files. Do not change the post-link copy rules.
# Then: cd src && qmake mangaviewer.pro && make -j$(nproc)
# Before commit:
#   git checkout -- src/mangaviewer.pro
#   git status   # must show only owned files
```

If a sibling `exec3/*` branch has already landed, you may merge it locally for
testing. Still commit only owned files.

## Shared API signatures

Copy these signatures exactly. Every brief that produces or consumes an API
repeats the signatures it needs. Local-only stubs must match these signatures
and must be reverted before commit.

### `SeriesResolver` (`pkg-series-resolve` implements; data, UI, integrate consume)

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

`firstImagePath` returns the absolute path of the first acceptable image for a
folder chapter, or empty for an archive (thumbnail code opens the archive
itself) or when none exist.

### `FileManager` (`pkg-series-resolve` implements; integrate consumes)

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

### `ReadingProgress` (`pkg-progress` implements; data, UI, integrate consume)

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

`instance()` is a process singleton. `setChapterProgress` updates memory
immediately and schedules `sync()`. `sync()` writes JSON.

### `LibraryScanner` (`pkg-library-data` implements; UI consumes)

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

### `ThumbnailCache` (`pkg-library-data` implements; UI consumes)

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

### `LibraryWindow` (`pkg-library-ui` implements; integrate consumes)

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

### Viewer (`pkg-library-integrate` implements)

```cpp
void openLibrary();
void toggleLibrary();
int openChapter(const QString &chapterPath, int page = 0);
```

`openChapter` calls resolving `load()`, then `init` to the requested file page.

`LibraryWindow::chapterActivated` connects to a viewer slot that calls
`openChapter`.

## Common rules for every executor

- Create the named branch from `pipeline/orchestration-library`. Do not work
  on `pipeline/plan-library` or `pipeline/orchestration-library`.
- Edit only owned files. Do not edit `docs/PLAN-library.md` or
  `docs/PACKAGES-library.md`.
- Keep settings I/O on `runtimeConfigFile(QStringLiteral("settings.ini"))`.
- Progress JSON goes under `QStandardPaths::AppDataLocation`. Thumbnail cache
  goes under `QStandardPaths::CacheLocation`. Neither uses `runtimeConfigFile`.
- Local-only stubs and the local `.pro` / `librarytypes.h` copies must be
  reverted before commit. `git status` must list only owned files.
- Commit with a clear message, `git push -u origin <branch>`, and **do not
  open a PR**.
- Acceptance for a package is: owned files implement the brief; local build
  with stubs succeeds; the package verification commands pass. Full
  application acceptance is the assessor's job after merge.

## Generated library, settings, and build helpers

Every package uses these helpers. ImageMagick `convert` and `zip` are required.

### Build

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

`make` exit code must be 0 after local `.pro` edits and any local stubs.

### Generated library

Three series, 5-12 chapters each, mixed folders/cbz, one nested, one unicode
name.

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

### Point settings at the library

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

Manga Folders numbered array format (same as `SettingsDialog::saveSettings()`):

```
m_setting.remove("MangaFolders");
m_setting.beginWriteArray("MangaFolders", paths.size());
for (int i = 0; i < paths.size(); ++i) {
    m_setting.setArrayIndex(i);
    m_setting.setValue("path", paths.at(i));
}
m_setting.endArray();
m_setting.sync();
```

Read roots with a fresh
`QSettings s(runtimeConfigFile(QStringLiteral("settings.ini")), QSettings::IniFormat)`
and the numbered `MangaFolders` array, with the legacy `folders` list as
fallback (`src/settingsdialog.cpp` lines 217-248).

---

## pkg-library-build

**Branch:** `exec3/library-build` from `pipeline/orchestration-library`.

**Goal:** make `qmake && make` compile the new units and link QtConcurrent.

**Owned files (commit only these):**

- `src/mangaviewer.pro`

**Does not own:** every other file, including `src/librarytypes.h`.

**Serial package 0:** none. Start immediately. Other packages apply the same
`.pro` recipe locally.

### Shared APIs

This package produces no C++ API. It only lists the translation units that
implement the APIs in `docs/PACKAGES-library.md`.

### Steps

1. Create branch `exec3/library-build` from `pipeline/orchestration-library`.
2. Edit `src/mangaviewer.pro` only:
   - Add `QT += concurrent` next to the existing `QT += widgets` (line 9).
   - Append to `SOURCES`: `seriesresolver.cpp`, `readingprogress.cpp`,
     `libraryscanner.cpp`, `thumbnailcache.cpp`, `librarycarddelegate.cpp`,
     `librarywindow.cpp`.
   - Append to `HEADERS`: `librarytypes.h`, `seriesresolver.h`,
     `readingprogress.h`, `libraryscanner.h`, `thumbnailcache.h`,
     `librarytheme.h`, `librarycarddelegate.h`, `librarywindow.h`.
3. Do not add `.ui` files. Library UI is code-built widgets.
4. Do not change the post-link copy rules (lines 167-174).
5. Until other packages land, `qmake` may warn about missing files. Once those
   files exist, `make` must succeed. If `make` is run before sources exist,
   that is expected for this package alone.
6. Commit only `src/mangaviewer.pro`. Push `exec3/library-build`. Do not open
   a PR.

### Verify

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
grep -n concurrent mangaviewer.pro
grep -n seriesresolver mangaviewer.pro
grep -n readingprogress mangaviewer.pro
grep -n libraryscanner mangaviewer.pro
grep -n thumbnailcache mangaviewer.pro
grep -n librarycarddelegate mangaviewer.pro
grep -n librarywindow mangaviewer.pro
grep -n librarytypes mangaviewer.pro
grep -n librarytheme mangaviewer.pro
# Confirm post-link rules still present:
grep -n QMAKE_POST_LINK mangaviewer.pro
git -C "$ROOT" diff --name-only
# must list only src/mangaviewer.pro
```

If sibling packages have already been merged locally and their sources exist:

```bash
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

Then generate `/tmp/mv-library` with the Generated library helper and, after
copying settings, run:

```bash
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer "/tmp/mv-library/Alpha Series/ch1"
```

The process must stay up until timeout. Full library-window xvfb checks belong
to `pkg-library-ui` and `pkg-library-integrate`.

---

## pkg-series-resolve

**Branch:** `exec3/series-resolve` from `pipeline/orchestration-library`.

**Goal:** classify and resolve series folders; make Right/Left walk the series.

**Owned files (commit only these):**

- `src/seriesresolver.h` (new)
- `src/seriesresolver.cpp` (new)
- `src/filemanager.h`
- `src/filemanager.cpp`

**Implements:** `SeriesResolver` and FileManager series APIs.

**Local copies required:** identical `src/librarytypes.h` (do not commit).
Identical local `.pro` recipe (do not commit).

### Shared APIs this package produces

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

Keep on `FileManager`:

```cpp
QStringList chapterPaths() const;
QString nextChapterPath() const;
QString previousChapterPath() const;
```

Add on `FileManager`:

```cpp
QString seriesRoot() const;
void setSeriesRoot(const QString &seriesPath);
```

Types from `librarytypes.h` (include that header; do not redefine):

```cpp
enum class ChapterKind { Folder = 0, Archive = 1 };
enum class PathKind {
    Missing = 0,
    Chapter = 1,
    Series = 2,
    LibraryContainer = 3,
    Empty = 4
};
struct ChapterInfo {
    QString path;
    QString title;
    ChapterKind kind;
    int pageCount;
};
```

This package does **not** consume `ReadingProgress`. `resolveOpenPath` takes
`lastChapterHint` from the caller.

### Path classification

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

`folderHasImages(dirPath)` is true when the directory contains at least one
file whose suffix `FileManager::isSuffixAcceptable` accepts. Reuse the same
image-suffix test as `directoryHasAcceptableImages` in `src/filemanager.cpp`
lines 21-30.

### `listChapters(seriesRoot)`

1. If `seriesRoot` has images, return a single chapter `{seriesRoot}` (images
   win).
2. Otherwise collect, from **direct children** of `seriesRoot`:
   - archives (`ZipFileLoader::isZipFile`)
   - child directories that contain acceptable images
3. For each child directory with **no** images and **no** archives of its own,
   collect **that child's** chapter directories and archives (nested one extra
   level: `Series/Volume/Chapter/images`). Do not recurse further.
4. Skip `.` / `..`, unreadable entries, empty dirs, `notes.txt`, and other
   files.
5. Sort with `QCollator`, `setNumericMode(true)`,
   `setCaseSensitivity(Qt::CaseInsensitive)`, comparing the path **relative to
   the series root** so `ch2` < `ch10` and `Vol1/ch2` < `Vol1/ch10` <
   `Vol2/ch1`.
6. Fill `ChapterInfo`: `path` absolute, `title` = `QFileInfo(path).fileName()`,
   `kind` Folder or Archive, `pageCount` = acceptable image count (try to
   count archive images; `0` if none or unreadable; `-1` only if unknown).

Natural order must put `ch2` before `ch10`.

### `resolveOpenPath(path, lastChapterHint)`

- Chapter or archive: return that chapter path (if `path` is an image file,
  return the parent folder).
- Series: if `lastChapterHint` canonical path is in `listChapters(path)` and
  still exists, return it; else return the first chapter path; if the list is
  empty, return empty.
- LibraryContainer / Empty / Missing: return empty. Do **not** flatten a
  library root into one mega-series.

### `seriesRootForChapter(chapterPath)`

- Parent of the chapter (archive parent dir, or parent of chapter folder).
- If parent classifies as Series, return parent.
- If parent classifies as LibraryContainer or Chapter, return empty (no
  series).
- If parent has no images and the chapter is nested (`Series/Volume/ch1`),
  and `classify(grandparent)==Series`, return grandparent.
- Do not walk into a Manga Folders root.

### `firstImagePath(chapterPath)`

- Folder chapter: absolute path of the first acceptable image in natural file
  order (`fileNameLessThan` / existing folder listing order is fine if it
  matches `LocalFolderLoader` + `isSuffixAcceptable`).
- Archive chapter: return empty (thumbnail code opens the archive itself).
- None exist: return empty.

### FileManager series memory

Add a private `QString m_seriesRoot;` (or equivalent) in `filemanager.cpp`
only if you can keep the header change limited to the two new public methods.
If the member must live on the class, add it as a private member in
`filemanager.h`. Do not change existing method signatures.

- `setSeriesRoot` stores the canonical/absolute series path (empty clears).
- `seriesRoot()` returns the stored value.
- `chapterPaths()`: if `seriesRoot()` is non-empty, return
  `SeriesResolver::listChapters(seriesRoot())` paths. Else infer
  `seriesRootForChapter(currentFolder())`; if that is non-empty, use it; else
  keep today's sibling listing so a lone chapter folder whose parent is not a
  series still behaves as in round 2.
- `nextChapterPath()` / `previousChapterPath()` keep signatures and no-wrap
  behavior. They must not call `load()`.
- `FileManager::load()` stays a chapter/archive/image-file loader. Series
  resolution happens in the **viewer** `load()`, not inside
  `FileManager::load()`.

`src/seriesresolver.h` must include `librarytypes.h` and declare the class
above. `src/seriesresolver.cpp` may include `filemanager.h` and
`zipfileloader.h`. Do not call viewer code. Do not read progress files.

### Steps

1. Create branch `exec3/series-resolve` from `pipeline/orchestration-library`.
2. Write the identical local `src/librarytypes.h` if it is not already in the
   tree. Do not commit it.
3. Apply the identical local `.pro` recipe. Do not commit `mangaviewer.pro`.
4. Implement the four owned files as specified.
5. Build. Run the verification snippet below against `/tmp/mv-library`.
6. Revert local `librarytypes.h` and `mangaviewer.pro`. Delete any throwaway
   snippet. `git status` must show only the four owned files.
7. Commit, push `exec3/series-resolve`, do not open a PR.

### Verify

Generate `/tmp/mv-library` with the Generated library helper. Apply local
`.pro` + `librarytypes.h`. Build:

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

Write a **local-only** throwaway program (do not commit) that links the same
objects or compiles `seriesresolver.cpp` + `filemanager.cpp` + existing
loaders and prints:

```text
classify("/tmp/mv-library")                  -> LibraryContainer
classify("/tmp/mv-library/Alpha Series")     -> Series
classify("/tmp/mv-library/Alpha Series/ch1") -> Chapter
classify("/tmp/mv-images-win")               -> Chapter
listChapters Alpha titles in order:
  ch1, ch2, ch3, ch4, ch5, ch6, ch7.cbz, ch10
  (ch2 before ch10; ch7.cbz included)
listChapters Nested Series titles:
  Vol1/ch1, Vol1/ch2, Vol1/ch3, Vol2/ch1, Vol2/ch2, Vol2/ch3
listChapters 漫画シリーズ count: 5
resolveOpenPath("/tmp/mv-library/Alpha Series") -> .../Alpha Series/ch1
resolveOpenPath("/tmp/mv-library") -> empty
resolveOpenPath("/tmp/mv-images-win") -> /tmp/mv-images-win
seriesRootForChapter(".../Nested Series/Vol1/ch1") -> .../Nested Series
firstImagePath(".../Alpha Series/ch1") ends with page01.png
firstImagePath(".../Alpha Series/ch7.cbz") is empty
```

Also confirm images-win `listChapters` returns itself as the only chapter.

xvfb smoke (current app still loads a plain chapter; series CLI still fails
until integrate lands — that is expected for this package):

```bash
cd "$ROOT/src"
cp resources/settings.ini settings.ini
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer "/tmp/mv-library/Alpha Series/ch1"
```

The process must stay up until timeout.

---

## pkg-progress

**Branch:** `exec3/progress` from `pipeline/orchestration-library`.

**Goal:** persist per-chapter and per-series progress outside `settings.ini`.

**Owned files (commit only these):**

- `src/readingprogress.h` (new)
- `src/readingprogress.cpp` (new)

**Implements:** `ReadingProgress`.

**Local copies required:** identical `src/librarytypes.h` (do not commit).
Identical local `.pro` recipe (do not commit).

### Shared APIs this package produces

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

Types from `librarytypes.h`:

```cpp
enum class ReadState {
    Unread = 0,
    InProgress = 1,
    Completed = 2
};
struct ChapterProgress {
    QString chapterPath;
    int lastPage;
    int pageCount;
    bool completed;
    qint64 lastReadMs;
};
struct SeriesProgress {
    QString seriesPath;
    QString lastChapterPath;
    qint64 lastReadMs;
};
```

### Store rules

File: `QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("progress.json")`.

On Linux this is typically `~/.local/share/mangaviewer/progress.json`. Create
the directory if missing. If AppDataLocation is empty, fall back to
`QDir::home().filePath(".local/share/mangaviewer/progress.json")`.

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

- Canonicalize keys with `QFileInfo::canonicalFilePath()` when the path
  exists, otherwise `absoluteFilePath()`.
- `lastPage` is a **0-based file index**.
- `setChapterProgress` updates memory immediately, sets `lastReadMs` to
  `QDateTime::currentMSecsSinceEpoch()`, emits `progressChanged`, and
  schedules `sync()` with a 1000 ms debounce timer.
- `setLastChapterForSeries` updates memory, stamps `lastReadMs`, emits
  `progressChanged`, and schedules the same debounce.
- `sync()` writes JSON atomically (write a temp file in the same directory,
  then rename over `progress.json`).
- Corrupt or missing JSON: start empty, do not crash, rewrite on next save.
- `chapterProgress` for an unknown path returns a record with empty
  `chapterPath` or the requested path, `lastPage=0`, `pageCount=0`,
  `completed=false`, `lastReadMs=0`.
- `lastChapterForSeries` returns empty if unknown.
- `recentlyReadSeries(limit)` returns series with `lastReadMs>0`, newest
  first, at most `limit` (default 12).
- Never open or write `settings.ini`. Never put progress keys in
  `settings.ini`.

Read state:

- Unread: no chapter record, or `lastPage<=0` and not completed.
- InProgress: record exists, not completed, and (`lastPage>0` or the chapter
  is the series last chapter).
- Completed: `completed==true`.

`readingprogress.h` must include `librarytypes.h`, inherit `QObject`, and use
`Q_OBJECT`. The `.pro` already runs moc on `HEADERS`.

### Steps

1. Create branch `exec3/progress` from `pipeline/orchestration-library`.
2. Write the identical local `src/librarytypes.h` if missing. Do not commit it.
3. Apply the identical local `.pro` recipe. Do not commit `mangaviewer.pro`.
4. Implement `readingprogress.h` and `readingprogress.cpp`.
5. Build. Run the local snippet below.
6. Revert local copies. Delete the snippet. Commit only the two owned files.
7. Push `exec3/progress`. Do not open a PR.

### Verify

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
# local .pro + librarytypes.h already applied
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

Generate `/tmp/mv-library`. Record `settings.ini` checksum first if the file
exists beside the binary.

Local-only snippet (do not commit): construct `QCoreApplication` with
`applicationName` `mangaviewer`, then:

```cpp
ReadingProgress *p = ReadingProgress::instance();
p->setChapterProgress("/tmp/mv-library/Alpha Series/ch2", 2, 3, false);
p->setLastChapterForSeries("/tmp/mv-library/Alpha Series",
                           "/tmp/mv-library/Alpha Series/ch2");
p->sync();
```

Then:

```bash
test -f "$(python3 - <<'PY'
from pathlib import Path
print(Path.home() / ".local/share/mangaviewer/progress.json")
PY
)" || test -f "$HOME/.local/share/mangaviewer/progress.json"
python3 - <<'PY'
import json, os
p = os.path.expanduser("~/.local/share/mangaviewer/progress.json")
data = json.load(open(p, encoding="utf-8"))
assert data.get("version") == 1
chapters = data["chapters"]
# find ch2 record
hits = [v for k,v in chapters.items() if k.endswith("/Alpha Series/ch2")]
assert hits and hits[0]["lastPage"] == 2
print("progress.json ok", p)
PY
# settings.ini must not gain progress maps
python3 - <<'PY'
from pathlib import Path
for cand in [Path("settings.ini"), Path.home()/".local/share/mangaviewer/settings.ini"]:
    if cand.exists():
        text = cand.read_text()
        assert "lastPage" not in text
        assert "[progress]" not in text.lower()
print("settings.ini has no progress maps")
PY
```

Reload in a second snippet process and read the same `lastPage`. Confirm
`readState` for that chapter is `InProgress`.

xvfb smoke of the still-unwired app (progress is unused until integrate):

```bash
cd "$ROOT/src"
cp resources/settings.ini settings.ini
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer "/tmp/mv-library/Alpha Series/ch1"
```

The process must stay up until timeout.

---

## pkg-library-data

**Branch:** `exec3/library-data` from `pipeline/orchestration-library`.

**Goal:** scan roots and produce cached covers without blocking the UI.

**Owned files (commit only these):**

- `src/librarytypes.h` (new) — **only owner of this header**
- `src/libraryscanner.h` (new)
- `src/libraryscanner.cpp` (new)
- `src/thumbnailcache.h` (new)
- `src/thumbnailcache.cpp` (new)

**Implements:** `librarytypes.h`, `LibraryScanner`, `ThumbnailCache`.

**Local copies required:** identical local `.pro` recipe (do not commit).
This package **commits** `librarytypes.h` using the Canonical local copies
text exactly.

### Shared APIs this package produces

`src/librarytypes.h` must be the exact Canonical header.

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

### Shared APIs this package consumes

From `pkg-series-resolve`:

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

From `pkg-progress`:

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

If those headers/sources are missing, write **local-only** stubs that match
the signatures and do not commit them. Stub `SeriesResolver::listChapters`
may return an empty list; stub `classify` may return `PathKind::Empty`; stub
`ReadingProgress` methods may return empty/Unread. Prefer merging
`exec3/series-resolve` and `exec3/progress` locally if those branches exist.

### Scanner rules

`LibraryScanner` runs on a worker `QThread` or `QtConcurrent::run`. It must
not touch widgets.

Input: `QStringList roots` from Manga Folders.

For each root:

- If missing or unreadable, emit `rootFailed(root, reason)` and continue.
- Each **direct child** directory or archive:
  - Chapter at the root (image folder or archive sitting in the Manga
    Folders root): treat as a one-chapter series whose path is that chapter,
    title is the chapter name.
  - Series folder: `SeriesResolver::listChapters`. Skip series with zero
    chapters.
  - LibraryContainer child: do not recurse as a second library level; skip.
- Archives with no images: include the series/chapter with `pageCount==0`.
- Two roots containing the same series path: emit once (canonical path).
- Fill `SeriesInfo`: `path`, `title` (folder name), `libraryRoot`,
  `chapters`, `coverChapterPath` (first chapter in sorted list),
  `lastChapterPath` from `ReadingProgress::lastChapterForSeries`,
  `completedCount` / `inProgressCount` from `ReadingProgress::readState`.
- Do not decode covers on the scan thread beyond recording
  `coverChapterPath`.
- Emit `seriesFound(SeriesInfo)` as each series is ready, then
  `scanFinished()`. A second `scan()` cancels the previous generation id so
  stale results are ignored.
- `cancel()` stops work. `isScanning()` reports the current generation.

Register `qRegisterMetaType` for `SeriesInfo` / `ChapterInfo` if queued
signals need it.

### Thumbnail rules

- Worker: `QThreadPool::globalInstance()` with
  `setMaxThreadCount(qMin(4, QThread::idealThreadCount()))` inside
  `ThumbnailCache`, or `QtConcurrent::run`.
- Cover source: first acceptable image of `coverChapterPath` (natural file
  order). For a folder, `SeriesResolver::firstImagePath`. For an archive,
  first acceptable name from `ZipFileLoader` after `open()`.
- Decode with `QImage::load` / `loadFromData`, scale to 160x220
  `KeepAspectRatioByExpanding` then crop center. Write JPEG quality 85.
- Disk cache: `QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbnails/"`.
  File name: `sha1(canonicalCoverChapterPath + "|" + mtime + "|" + size).jpg`.
  Create the directory if missing.
- Memory cache: `QCache<QString, QPixmap>` keyed by series path, cost-limited
  (e.g. 32 MB).
- `request(seriesPath, coverChapterPath)` returns immediately. If disk/memory
  hit, emit `thumbnailReady` queued to the UI thread. If miss, enqueue work.
- `cached(seriesPath)` returns the memory pixmap or a null pixmap.
- `placeholder(size)` returns a generated pixmap (fill `#343a4a`).
- Failures: emit `thumbnailReady` with a generated placeholder pixmap; do not
  retry in a tight loop.
- Do not write thumbnails next to the binary. Do not use `runtimeConfigFile`.

### Steps

1. Create branch `exec3/library-data` from `pipeline/orchestration-library`.
2. Write and **commit** `src/librarytypes.h` exactly as specified.
3. Apply the identical local `.pro` recipe. Do not commit `mangaviewer.pro`.
4. Add local stubs for `SeriesResolver` / `ReadingProgress` if those files
   are absent. Do not commit stubs.
5. Implement scanner and thumbnail cache.
6. Build. Scan `/tmp/mv-library`. Request a thumbnail.
7. Revert `.pro` and any stubs. Keep `librarytypes.h`. Commit only the five
   owned files. Push `exec3/library-data`. Do not open a PR.

### Verify

Generate `/tmp/mv-library`. Apply local `.pro`. Build:

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

Local-only Qt snippet (do not commit) with `QCoreApplication`:

- `LibraryScanner::setRoots({"/tmp/mv-library"})` then `scan()`.
- Expect `seriesFound` for **Alpha Series**, **Nested Series**, and
  **漫画シリーズ** (Empty Series skipped or zero chapters).
- Unicode title preserved as `漫画シリーズ`.
- Nested Series `chapters.size()==6`.
- Alpha Series chapter count 8 (or 9 if `empty.cbz` is listed with
  `pageCount==0`; 8 preferred if empty archives are omitted — either is
  acceptable if the process does not crash). Prefer listing `empty.cbz` with
  `pageCount==0` so the chapter remains visible.
- `ThumbnailCache::instance()->request(seriesPath, coverChapterPath)` then
  process events until `thumbnailReady` or a short timeout.

```bash
find ~/.cache -path '*mangaviewer*' -name '*.jpg' | head
# At least one JPEG under CacheLocation/thumbnails after a successful cover.
```

xvfb smoke:

```bash
cd "$ROOT/src"
cp resources/settings.ini settings.ini
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer "/tmp/mv-library/Alpha Series/ch1"
```

The process must stay up until timeout.

---

## pkg-library-ui

**Branch:** `exec3/library-ui` from `pipeline/orchestration-library`.

**Goal:** designed dark library window.

**Owned files (commit only these):**

- `src/librarytheme.h` (new)
- `src/librarycarddelegate.h` (new)
- `src/librarycarddelegate.cpp` (new)
- `src/librarywindow.h` (new)
- `src/librarywindow.cpp` (new)

**Implements:** `LibraryWindow`, delegates, theme tokens.

**Local copies required:** identical `src/librarytypes.h` (do not commit).
Identical local `.pro` recipe (do not commit). Local stubs for scanner,
thumbnail, progress, and resolver if those files are missing (do not commit).

### Design tokens (`src/librarytheme.h`)

Put every token below in `librarytheme.h` and build the opaque stylesheet
from these values only. Do not use translucent fills.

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

Contrast: body text `#f2f4f8` on `#12141a` / `#242836`.

### Shared APIs this package produces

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

### Shared APIs this package consumes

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

Local stub recipe if a consumed header is missing (do not commit):

- `seriesresolver.h` / `.cpp`: implement the six static methods; `classify`
  returns `PathKind::Series` for existing dirs; `listChapters` returns child
  image folders sorted by name.
- `readingprogress.h` / `.cpp`: singleton; empty records; `readState` returns
  `Unread`; `recentlyReadSeries` returns empty.
- `libraryscanner.h` / `.cpp`: on `scan()`, emit one `SeriesInfo` per direct
  child directory of each root, then `scanFinished()`.
- `thumbnailcache.h` / `.cpp`: `placeholder` fills `#343a4a`; `request` emits
  `thumbnailReady` with the placeholder.

Prefer merging sibling `exec3/*` branches locally when they exist.

### Window rules

`LibraryWindow` is a **top-level** `QWidget` with parent `nullptr`. It must
**not** be a child of `QGraphicsManagaView`.

Required window flags/attributes:

- `setAttribute(Qt::WA_TranslucentBackground, false)`
- `setAutoFillBackground(true)`
- Fusion style on the window and children
- Stylesheet from `librarytheme.h` only; do not inherit the reader stylesheet
- Window title: `MangaViewer Library`
- Default size 1100x740, minimum 800x560
- Not frameless; normal window frame

Home page widgets:

- Toolbar: title `Library`, `Add folder` button, `Rescan` button
- `QLineEdit` search, placeholder `Search series`
- Recently read: horizontal `QListView` IconMode, max 12 series with
  `lastReadMs>0`, newest first
- Series grid: `QListView` IconMode, `QListView::Adjust`, wrapping, custom
  `LibraryCardDelegate`
- Empty state label when there are no roots or no series

Series page (same window, `QStackedWidget`):

- Back button
- Series title, chapter count, progress text
- `Continue reading` button: last chapter if known, else first chapter; page
  from progress
- Chapter `QListView` (ListMode) with delegate showing title, state
  (`Unread` / `In progress` / `Completed`), and `page X/Y` when in progress
- Click chapter → `chapterActivated(chapterPath, lastPage or 0)`

Search filters series titles case-insensitively; empty query shows all.
Filter applies to the grid, not to Recently read.

Keyboard: Escape on series page goes Back; Escape on home closes the library
window and emits `libraryClosed()`. Enter activates the current item.

Add folder: `QFileDialog` directory picker, append the path if it is not
already present, write Manga Folders through
`QSettings(runtimeConfigFile("settings.ini"))` using the numbered array
format, `sync()`, emit `rootsChanged`, rescan.

`setRoots` stores roots and scans. `refresh()` rescans. `showSeries` switches
to the series page for that path.

Read Manga Folders on `refresh()` from a fresh `QSettings` on
`runtimeConfigFile("settings.ini")` when roots were not set, using the same
numbered array and legacy `folders` fallback as SettingsDialog.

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
- cover 160x220, rounded 12px, placeholder `#343a4a` with muted title initial
  if no thumb
- title, 16px, elide right, max 2 lines
- `N chapters` in muted 13px
- badge pill at bottom: `New` / `3/8` / `Done`

Hover: fill `cardHover`, 1px `accent` border. Selected: same as hover.

Series progress badge: `completedCount/chapterCount`, or `New` when
`completedCount==0 && inProgressCount==0`. If every chapter is completed,
badge text may be `Done`.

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

Chapter row height 44px. State colors use the badge tokens. Continue reading
uses accent fill.

### Empty / error

- No Manga Folders: `Add a manga folder to build your library.` plus Add
  folder.
- Roots present but scan finds nothing: `No series found in the configured
  folders.`
- Unreadable root: muted error line under the toolbar (`danger` color);
  other roots still show.

No QML. No new heavy dependencies.

### Steps

1. Create branch `exec3/library-ui` from `pipeline/orchestration-library`.
2. Write identical local `src/librarytypes.h` if missing. Do not commit it.
3. Apply identical local `.pro` recipe. Do not commit `mangaviewer.pro`.
4. Add local stubs for consumed APIs if missing. Do not commit stubs.
5. Implement the five owned files using the design tokens.
6. Build. Show the window under xvfb against `/tmp/mv-library`.
7. Revert `.pro`, `librarytypes.h`, and stubs. Commit only the five owned
   files. Push `exec3/library-ui`. Do not open a PR.

### Verify

Generate `/tmp/mv-library`. Point settings at the library. Apply local
copies/stubs. Build:

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

The stock `mangaviewer` binary does not open `LibraryWindow` until integrate
lands. For this package, build a **local-only** throwaway Qt Widgets `main`
(do not commit) that constructs `QApplication`, creates `LibraryWindow(0)`,
calls `setRoots({"/tmp/mv-library"})`, `show()`, and `exec()`. Compile it
against the same Qt modules (`widgets`, `concurrent`). Then:

```bash
xvfb-run -a -s "-screen 0 1280x800x24" bash -lc '
  ./librarywindow-check >/tmp/mv-lib-ui.log 2>&1 &
  pid=$!
  sleep 1.5
  lwid=$(xdotool search --name "MangaViewer Library" | head -1)
  test -n "$lwid"
  import -window "$lwid" /tmp/mv-lib-home.png
  # screenshot must not be near-black-on-black
  python3 - <<PY
from pathlib import Path
# ImageMagick identify mean; fail if the window is essentially empty/black
import subprocess
out = subprocess.check_output(["identify","-verbose","/tmp/mv-lib-home.png"], text=True)
print(out.split("mean:")[1].splitlines()[0] if "mean:" in out else out[:200])
PY
  kill $pid
'
```

Interactive checks on that throwaway window (xvfb + xdotool or screenshots):

1. Home grid shows **Alpha Series**, **Nested Series**, and **漫画シリーズ**
   when real scanner/resolver are merged; with stubs, at least the three
   series directory names appear.
2. Each card shows a cover or placeholder, title, chapter count, and a
   progress badge.
3. Search `Alpha` hides the other series; clearing search restores them.
4. Open Nested Series → series page lists 6 chapters in order `Vol1/ch1` …
   `Vol2/ch3` when `listChapters` is real.
5. Library screenshot is opaque dark UI; text is readable.

Also run the stock binary smoke:

```bash
cd "$ROOT/src"
xvfb-run -a -s "-screen 0 1280x800x24" timeout 8 ./mangaviewer "/tmp/mv-library/Alpha Series/ch1"
```

The process must stay up until timeout.

---

## pkg-library-integrate

**Branch:** `exec3/library-integrate` from `pipeline/orchestration-library`.

**Goal:** wire resolve, progress, library, shortcuts, and open-folder into
the running app.

**Owned files (commit only these):**

- `src/qgraphicsmanagaview.h`
- `src/qgraphicsmanagaview.cpp`
- `src/main.cpp`
- `src/viewercommand.cpp`
- `src/resources/shortcuts.xml`
- `src/shortcutmanager.cpp`
- `src/resources/readme.html`
- `src/settingsdialog.cpp`

**Local copies required:** identical `src/librarytypes.h` (do not commit).
Identical local `.pro` recipe (do not commit). Local stubs for every consumed
API whose files are missing (do not commit). Prefer merging sibling
`exec3/*` branches locally for xvfb acceptance when those branches exist.

### Shared APIs this package produces

```cpp
void openLibrary();
void toggleLibrary();
int openChapter(const QString &chapterPath, int page = 0);
```

Add these three methods on `QGraphicsManagaView` in
`src/qgraphicsmanagaview.h`. `openChapter` calls resolving `load()`, then
`init` to the requested file page (`pageManager->pageIndexOfFile(page)` when
split is on).

### Shared APIs this package consumes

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

QString seriesRoot() const;                 // FileManager
void setSeriesRoot(const QString &seriesPath);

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

Local stubs if missing (do not commit): `SeriesResolver::resolveOpenPath`
returns the input path; `classify` returns `Chapter` for existing paths;
`LibraryWindow` is an empty opaque `QWidget` titled `MangaViewer Library`
with the three signals; `ReadingProgress` no-ops. Full xvfb acceptance
requires the real sibling implementations merged locally.

### `load()` algorithm

1. Empty path → -1.
2. If path is a configured Manga Folders root, or
   `classify(path)==LibraryContainer`, do not load pages; show library;
   return -1 without the `Folder has no images` overlay if the library is
   shown.
3. `resolved = SeriesResolver::resolveOpenPath(path, ReadingProgress::instance()->lastChapterForSeries(seriesPathIfSeries))`.
   When `classify(path)==Series`, `seriesPathIfSeries` is `path`; otherwise
   use `seriesRootForChapter` after resolve.
4. If `resolved` is empty, keep today's failure overlays (`Can not load path`
   / `Folder has no images` / new `No chapters found: <path>`). Do not crash.
5. `pageManager->setPath(resolved)` as today. On success,
   `fileManager.setSeriesRoot(seriesRootForChapter(resolved))`.
6. Restore page: if progress exists for this chapter,
   `init(pageManager->pageIndexOfFile(lastPage))`; else page 0. `lastfile`
   from settings.ini remains the fallback when progress has no record.
7. Write `lastread/lastfolder` to the **resolved chapter path** (not the
   series folder) via `runtimeConfigFile("settings.ini")`.
8. Update progress: series last chapter, chapter last page.

`lastPage` stored is
`pageManager->fileIndexOfPage(scrollItem->progressRow())`. Do not store
split-page row indices.

`completed` is true when `pageCount>0` and the user has reached the last file
(`lastPage >= pageCount-1`) **and** the view is at the end (`progressRow()`
on the last file).

### Startup and window lifetime

Current `main()` constructs the viewer, optionally `load`s a CLI path, then
`w.show()`. After this job:

- CLI path present and exists: current behavior, plus series resolve. Do not
  force the library open.
- No CLI path, `lastfolder` non-empty and load succeeds (after resolve): show
  reader, hide library.
- No CLI path, nothing last read (`lastfolder` empty or last load failed):
  show `LibraryWindow`, **hide** the reader until a chapter is opened. If
  the user closes the library and no chapter was loaded, quit the
  application.
- Replace Manga Folders fallback auto-`load(root)` in the constructor
  (lines 107-122) with showing the library when `lastfolder` is empty.
- Ctrl+L toggles the library. If a chapter is loaded, reader stays available
  behind/beside the library.
- Opening a chapter from the library: `openChapter` / `load(chapter)`,
  restore progress page, show and raise the reader, hide the library.
- Reader `closeEvent` still quits the app. Persist progress first
  (`ReadingProgress::sync()`), then existing settings writes.
- Create `LibraryWindow` with parent `0`. Connect `chapterActivated` to a
  viewer slot that calls `openChapter`. Connect `rootsChanged` to
  `settingsDialog->loadSettings()` so the settings UI stays in sync. Connect
  `libraryClosed` to quit when nothing is loaded.
- After settings Apply/OK, if Manga Folders changed, the library rescans
  when next shown (`refresh()` / `setRoots`).

`main()` must not `w.show()` the reader when the library is the startup
surface. Keep `applicationName` as `mangaviewer`.

### Progress updates in the reader

Call `ReadingProgress` from:

- successful `load()`
- `nextChapter()` / `previousChapter()` **before** leaving the current
  chapter (save last page) and after the new chapter loads
- `go` / `back` / `nextPage` / `perviousPage` / wheel / `gotoPage` /
  progress-bar click: update in-memory last page, debounce save
- `closeEvent`

Keep writing `lastread/lastfolder` and `lastfile` for resume compatibility.
Do not put progress keys into `settings.ini`.

A practical hook is the end of `updateProgressBar()` plus explicit saves on
chapter switch and close.

### Ctrl+L

Handle Ctrl+L in `keyPressEvent` before shortcut lookup, same early-return
pattern as Ctrl+Comma (`src/qgraphicsmanagaview.cpp` lines 762-767):

```cpp
if(event->modifiers().testFlag(Qt::ControlModifier) && event->key() == Qt::Key_L)
{
    toggleLibrary();
    return;
}
```

Also bind the shortcut for the settings tab and XML:

- `src/resources/shortcuts.xml`: add
  `<shortcut command="ToggleLibrary"><key>Ctrl+L</key></shortcut>`
- `src/shortcutmanager.cpp` `installDefaultShortcuts()`: add
  `{"ToggleLibrary","Ctrl+L"}`. Keys stored uppercased.
- `src/viewercommand.cpp`: `REGISTER_COMMAND(ViewerToggleLibraryCommand)`
  whose `execute` calls `viewer->toggleLibrary()`.
- `src/settingsdialog.cpp`: add
  `{QStringLiteral("ToggleLibrary"), QStringLiteral("Toggle library")}` to
  `friendlyCommandName`, and add `<p>Ctrl+L: Toggle library</p>` to
  `shortcutsHtmlFallback()`.
- `src/resources/readme.html`: add a row documenting Ctrl+L / Toggle library.

Post-link copy does **not** overwrite an existing `shortcuts.xml` or
`readme.html` beside the binary. After editing the resource sources, copy
them onto `src/shortcuts.xml` and `src/readme.html` before testing.

### Open dialog

Change `ViewerOpenFileCommand` so a folder can be chosen:

- Keep `DontUseNativeDialog`.
- Set `QFileDialog::Directory` and `ShowDirsOnly` false so files and folders
  are visible and a folder can be selected.
- Keep the archive/image name filter, or drop the filter when the mode is
  Directory; folders must remain selectable.
- `viewer->load(selected)` then relies on series resolve.
- Cancel: no load.

Double-click still triggers OpenFile.

### Design tokens (library window is owned by UI; integrate must not restyle it)

The library window is created with parent `0` so it does not inherit the
reader's `background-color:transparent` / `Qt::WA_TranslucentBackground`.
Do not apply the reader stylesheet to the library. Tokens the UI package
uses, listed here so integrate does not override them:

| Token | Value |
| --- | --- |
| `bg` | `#12141a` |
| `surface` | `#1c1f2a` |
| `card` | `#242836` |
| `text` | `#f2f4f8` |
| `accent` | `#6ea8fe` |

Reader stays translucent (`src/qgraphicsmanagaview.cpp` lines 42-43).

### Steps

1. Create branch `exec3/library-integrate` from
   `pipeline/orchestration-library`.
2. Write identical local `src/librarytypes.h` if missing. Do not commit it.
3. Apply identical local `.pro` recipe. Do not commit `mangaviewer.pro`.
4. Add local stubs for consumed APIs if missing. Do not commit stubs.
5. Implement the eight owned files as specified.
6. Copy updated `shortcuts.xml` and `readme.html` beside the binary. Build.
7. Generate `/tmp/mv-library`, point settings at it, clear last-read, run
   the xvfb checks below. If sibling packages are not merged, stubbed runs
   only need to compile and keep the process alive; re-run the full checks
   after a local merge of `exec3/library-build`, `exec3/series-resolve`,
   `exec3/progress`, `exec3/library-data`, and `exec3/library-ui`.
8. Revert `.pro`, `librarytypes.h`, and stubs. Commit only the eight owned
   files. Push `exec3/library-integrate`. Do not open a PR.

### Verify

```bash
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT/src"
qmake mangaviewer.pro
make -j$(nproc)
test -x ./mangaviewer
```

Generate `/tmp/mv-library`. Point settings at the library. Clear last-read
(`lastfolder` empty). Then:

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

Interactive library checks after sibling merge:

1. Home grid shows **Alpha Series**, **Nested Series**, and **漫画シリーズ**.
2. Each card shows a cover (or placeholder then cover), title, chapter count
   (8 / 6 / 5), and a progress badge.
3. Search `Alpha` hides the other series; clearing search restores them.
4. Click Nested Series → series page lists 6 chapters in order `Vol1/ch1` …
   `Vol2/ch3`.
5. Continue reading opens a chapter in the reader.
6. After reading, Recently read contains that series.
7. Add folder can append another root; Manga Folders in settings.ini gains
   the path.
8. Library screenshot is opaque dark UI; text is readable. Reader
   translucency does not leak.

Thumbnail cache after the library has been shown once:

```bash
find ~/.cache -path '*mangaviewer*' -name '*.jpg' | head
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

---

## Execution order

1. All six packages start in parallel from `pipeline/orchestration-library`.
   There is no serial package 0.
2. Each package uses identical local copies of `librarytypes.h` and/or
   `mangaviewer.pro` when it does not own those files, plus local stubs for
   APIs owned by others. Stubs and unowned copies are reverted before commit.
3. Executors commit only owned files, push `exec3/<name>`, and open no PR.
4. Assessor merges the six branches, rebuilds from scratch, regenerates
   `/tmp/mv-library` exactly as specified (3 series, 8/6/5 chapters, mixed
   cbz, nested, unicode), and runs the plan acceptance checks.

## Notes for the assessor

- Current failure to reproduce before the work:
  `./mangaviewer "/tmp/mv-library/Alpha Series"` shows
  `Folder has no images`.
- Assessment should also check round-1/round-2 regressions: settings dialog,
  CLI chapter, Right/Left, CBZ, page counter.
- `src/mangaviewer.pro` after merge must contain `QT += concurrent` and every
  new source/header listed in `pkg-library-build`.
- `src/librarytypes.h` after merge must match the Canonical header.
