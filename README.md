**[English](README.md) | [简体中文](README.zh-CN.md)**

# KBQuick Demo V0.16.2

A simple and fast local text editor with Markdown support. It combines QScintilla-based pure-text editing with embedded cmark-gfm parsing and real-time browser preview, offering low memory usage, background residency, and one-key invocation via a global hotkey.

---

## Project Overview

KBQuick is a local, native Markdown editor for Windows, built around the principles of **fast startup, smooth editing, and background residency**. It follows a "Source Editor + cmark-gfm C API + External Browser Live Preview" architecture: the editor focuses on plain-text input, cmark-gfm performs high-performance Markdown→HTML fragment conversion, and the system browser handles rendering — avoiding heavyweight runtimes such as embedded Chromium/WebView.

> **Beta notice**: The current build is a beta version; data persistence may be unstable. It is intended for daily, non-critical use only!

![Overview](README/i01.jpg)

### Core Features

- **QScintilla text engine**: A production-grade text editor based on QScintilla 2.14.1 with native IME support, Undo/Redo, large-file editing, and syntax highlighting
- **Embedded cmark-gfm parsing**: Press Ctrl+B to launch browser preview instantly; the cmark-gfm 0.29.0.gfm.13 C API converts Markdown to HTML fragments directly (no external process), with support for GFM extensions (tables, strikethrough, task lists, autolinks, etc.)
- **GitHub-style rendering**: Bundles github-markdown-css + Prism.js syntax highlighting + KaTeX math rendering + automatic code-block wrapping for a preview consistent with GitHub
- **Runtime rendering runtime**: A complete front-end asset directory (CSS/JS/KaTeX/Mermaid/Prism) referenced by the browser through absolute `file://` URLs (unaffected by `<base>` tags); leverages browser caching and keeps the HTML files extremely small
- **Template injection**: cmark-gfm emits HTML fragments → `preview_template.html` placeholders `{{CONTENT}}` / `{{CSS_DIR}}` / `{{JS_DIR}}` are substituted → complete page
- **Live reload**: `version.js` + `<script>` tag injection (the only reliable approach under the `file://` protocol): C++ bumps the version number → the browser polls for changes → auto `location.reload()`
- **Working-directory mechanism**: A single folder acts as the working directory (implicitly determined by the working document); all new documents are created inside it
- **One folder, one document**: Each document is a `.kbqnote` folder (backward-compatible with the legacy `.note`), keeping Markdown text and image assets together for easy packaging, transfer, and backup
- **Background residency**: After startup, minimizes to the system tray and takes no taskbar space
- **Global hotkey**: Press `Alt + Z` to summon/hide the window
- **Autosave**: Debounced save 500 ms after typing stops (with a dirty-flag check); documents are saved before switching; if a save fails, the original file is left untouched, the status block stays red, and the save is retried every 3 seconds
- **Floating line-number overlay**: Double-click the line/column area on the right side of the status bar to toggle the overlay; it auto-hides while scrolling (performance optimization) and can be dismissed by clicking it
- **Search**: Ctrl+Alt+/ opens the search bar with text search, case-sensitive, whole-word, and regex matching plus match highlighting; F3/Shift+F3 navigate matches; plain-text search uses the native Scintilla API (zero copy)
- **Editor enhancements**: Bracket-match highlighting, visual line-wrap markers, whitespace visualization (indentation trailing spaces shown as small dots), current-line highlighting, multiple cursors/rectangular selection (Ctrl+click for multiple cursors, Alt+drag for rectangular selection), zoom (Ctrl+wheel / Ctrl+= / Ctrl+- / Ctrl+0), and a dark-gray background for selected text
- **File management**: Double-click the file name in the status bar to enter the file-management view; the left pane lists recently opened files and the right pane lists working-directory files, both arranged bottom-up and anchored to the bottom; double-click to open, Esc to exit
- **File renaming**: Rename the current file from the editor's context menu; in file-management mode, Ctrl+double-click a list item or the status-bar file name to enter rename mode; Enter confirms, Esc cancels, duplicate names are detected, and case-only renames are supported; `\ / : * ? " < > |` and reserved Windows names such as CON or NUL are rejected
- **Status indicator**: The status color block at the far left of the status bar reflects the document's save state in real time (green = saved, red = unsaved); double-click it to open the pending-items view for details
- **Recent files**: Automatically records the 20 most recently opened documents, persisted to the configuration file, together with each document's last cursor position so it is restored on reopen (captured when switching documents, losing focus, hiding, or quitting, so editing itself pays no cost)
- **Launch at startup**: Can register a Windows startup entry to silently reside in the background after boot
- **Clipboard history**: Monitors the system clipboard in the background, automatically recording text, images, and file/folder list history; single-click the tray icon or the "Clipboard History" menu item to show the floating panel; single-click an entry to copy it back to the clipboard; supports pausing monitoring and clearing history
- **Always on top**: The main editor window stays above all other windows by default, so it is immediately visible when summoned with Alt+Z; the "Always on Top" tray menu toggle can be switched at any time and its state is persisted
- **Performance optimizations**: Eliminates full-text deep copies on keystroke, caches cmark-gfm extensions, caches HTML templates, fetches text on demand, single-instance detection via QLockFile, removes fsync from preview files, caches resource paths, line-number fonts, and HtmlTemplate URLs, migrates MetaJson to QJsonDocument, defers ConfigManager saves, optimizes new-document name checks and cmark-gfm encoding conversion, achieves a zero-copy UTF-8 preview pipeline, eliminates dual text storage in Document, writes UTF-8 directly on save, and optimizes search-container memory

### Configuration Storage

All settings are stored in `setting/config.json` (JSON format) in the same directory as the executable:

- Window position and size
- Working-document path (implicitly determines the working directory = the document's parent directory)
- Recently opened files list (up to 20 entries)
- Last cursor position of each recent file (`recent_cursors`, value formatted as `line:column`; not stored when both are 0)
- Always-on-top toggle (`always_on_top`, enabled by default)
- Clipboard history entry limit (default 2000 entries)
- Clipboard monitoring toggle (enabled by default)
- Clipboard history display window (default 180 days; disk data is retained)
- Maximum lines per clipboard history shard (default 10000 lines)

```json
{
    "window_x": 100,
    "window_y": 100,
    "window_w": 800,
    "window_h": 600,
    "work_document": "D:/Notes/快速笔记.kbqnote",
    "recent_files": [
        "D:/Notes/快速笔记.kbqnote",
        "D:/Notes/会议记录.kbqnote"
    ],
    "recent_cursors": {
        "d:/notes/快速笔记.kbqnote": "128:4",
        "d:/notes/会议记录.kbqnote": "36:0"
    },
    "always_on_top": true,
    "clipboard_max_entries": 2000,
    "clipboard_monitor_enabled": true,
    "clipboard_history_days": 180,
    "clipboard_file_max_lines": 10000
}
```

### Document Format

```
MyDoc.kbqnote/
├── content.md      # Markdown content
├── meta.json       # Document metadata (title, creation time, etc.)
└── assets/         # Asset files (images, etc.)
```

If another program (a sync client or another editor) modifies `content.md`: when KBQuick has no unsaved changes, the document is reloaded automatically when you switch back to the window; when it does, the version on disk is first saved as `content.external-<time>.md` in the same folder before KBQuick writes its content, so neither set of changes is lost.

`content.md` is read and written as UTF-8. UTF-16 files with a BOM and non-UTF-8 files (decoded with the system default code page, e.g. GBK) are converted when opened, with a notice showing the original encoding; later saves write UTF-8.

---

## How It Works

### 1. Startup and Welcome Screen

- On launch, the **welcome screen** is shown first, displaying hints, a shortcut overview, and the version number.
- **Click anywhere on the welcome screen** or **press Esc** to proceed.

### 2. Working-Directory Initialization

- The app checks whether a working document is already set:
  - **First run (not set)**: the "Select Working Directory" dialog appears → the user chooses a folder → the app creates a new `.kbqnote` document in that folder → opens it in the editor
  - **Working document already set**: the editor opens directly and loads that document; if the document content cannot be read, the reason is shown and the app stays on the welcome screen, and clicking again retries
- In autostart mode (`--autostart`), if the working document is temporarily unavailable (for example, its drive is not connected yet), summoning the window shows the welcome screen, and clicking it retries opening the document

### 3. Switching Between Editor and Welcome Screen

- **To the welcome screen**: press Esc in the editor (with multiple cursors or a rectangular selection, the first Esc cancels them; while search, file management, or the pending-items view is open, Esc exits that mode first)
- **Back to the editor**: click anywhere on the welcome screen or press Esc

### 4. Core Operations

| Shortcut | Action | Auto-save before switching |
|--------|------|:---:|
| `Ctrl+S` | Manually save the current document | — |
| `Ctrl+N` | Create a new `.kbqnote` document in the current working directory and switch to it | ✓ |
| `Ctrl+O` | Choose an existing document, set its parent directory as the new working directory, and open it | ✓ |
| `Ctrl+Shift+S` | Set a new working directory, create a `.kbqnote` document there, and switch to it | ✓ |
| `Ctrl+B` | Start/stop browser preview | — |
| `Ctrl+Alt+/` | Open/close the search bar | — |
| `Ctrl+=` | Zoom in | — |
| `Ctrl+-` | Zoom out | — |
| `Ctrl+0` | Reset zoom | — |
| `F3` / `Shift+F3` | Search: next/previous match | — |

### 5. Search

- **Activation**: press `Ctrl+Alt+/` in normal editing mode; the status bar switches to the search bar
- **Search bar**: input box (incremental matching) + ↑↓ navigation + Aa (case) / ab (whole word) / .* (regex) toggle buttons + ✕ to close
- **Match highlighting**: all matches get a light-yellow background; the current match gets an orange border
- **Navigation**: F3 / Shift+F3 / Enter / Shift+Enter to jump between matches
- **Exit**: ✕ button / Ctrl+Alt+/ (toggle) / Esc

### 6. File Management

- **Entering**: double-click the file name on the left side of the status bar; the edit area is replaced by a two-pane file list
  - Left pane: recently opened documents (up to 20), oldest at the top and newest at the bottom
  - Right pane: all `.kbqnote` documents in the working directory, still sorted by name ascending but displayed bottom-up (the first name sits at the bottom)
- **Layout and positioning**: lists are anchored to the bottom of each pane, with empty space above when they do not fill the pane; when a list overflows, entering the view scrolls to the current document
- **Scroll bars**: both panes use the same slim scroll bar as the clipboard history panel (6 px, no arrow buttons)
- **Open a file**: double-click an entry to open it and exit file management; the document reopens at the cursor position where you left it
- **Cursor position**: captured when switching documents, losing window focus, hiding the window, or quitting, and saved together with the recent files list
- **Select a file**: single-click an entry; the status bar shows the selected file name
- **Rename**: Ctrl+double-click an entry or the status-bar file name → inline editing → Enter to confirm / Esc to cancel (duplicate names show a prompt)
- **Exit**: close button / Esc

### 7. Status Indicator and Pending Items

The status color block at the far left of the status bar reflects the current document's save state in real time:

- **Green**: the document is saved with no unsaved changes
- **Red**: the document has unsaved changes (turns red automatically after editing and back to green after saving; stays red if a save fails)

**When the color changes**:

- Opening a document → green
- After editing (the autosave timer is armed) → red
- After saving (manual Ctrl+S or autosave) → green
- When a save fails → stays red and a dialog shows the reason (autosave reports a run of consecutive failures only once; Ctrl+S reports every failure), then the save is retried every 3 seconds

**Pending-items view**: double-click the status color block to replace the edit area with the pending-items panel, which shows:

- Document save state (saved/unsaved)
- Last save time (read from `meta.json`)
- Document save path

Currently the pending-items view only contains the document save state as a notification; it does not affect the color block (the block always stays green). More pending-item types can be added in the future.

**Exit**: close button / Esc

### 8. Unified Rules for Switching Documents

Whenever the current document is switched via Ctrl+N, Ctrl+O, Ctrl+Shift+S, or similar operations, **the current document is always saved first**, and only then does the switch proceed. If that save fails, the reason is shown and the switch is cancelled, leaving the unsaved changes in the editor. The tray menu's "Exit" also asks for confirmation when the save fails.

### 9. Clipboard History Panel

- **Summoning**: single-click the tray icon or the "Clipboard History" item in the tray context menu
- **Panel**: a borderless floating panel above the tray (about 1/4 of the screen width); entries are ordered oldest → newest, and the newest entry is auto-selected when the panel opens
- **Copying**: single-click an entry to copy it to the clipboard and close the panel; Ctrl+click copies without closing; Enter copies the selected entry and closes; Ctrl+C copies only
- **Navigation**: ↑/↓ to select entries, Esc to close; the panel closes automatically when it loses focus and restores focus to the previously active window
- **Management**: the tray menu's "Pause Monitoring" pauses recording (no backfill after resuming); "Clear History" wipes the recorded history
- **Data storage**: `clipboard_data/history/` stores text/file-list entries as JSONL shards; `clipboard_data/images/` stores image originals and thumbnails in date-based directories

### 10. Always on Top

- The main editor window is **always on top** by default, staying above all other windows; it remains on top after being summoned/hidden with Alt+Z and is visible as soon as the hotkey is pressed
- The "Always on Top" tray menu toggle can be enabled/disabled at any time; the state is saved to `always_on_top` in `setting/config.json` (enabled by default)
- Only the main editor window is always on top; the clipboard panel, browser preview, and other windows are not

---

## Build Guide

### Prerequisites

1. Visual Studio 2022 Community (with the "Desktop development with C++" workload)
2. Qt 6.8.3 for MSVC 2022 64-bit
3. CMake ≥ 3.16

### Build Steps

```powershell
# Configure (spdlog logging enabled by default; links spdlog + fmt)
cmake -B build -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"

# Configure (logging disabled; zero-overhead release mode; does not link spdlog + fmt)
# cmake -B build -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" "-DCMAKE_POLICY_VERSION_MINIMUM=3.5" -DKBQUICK_ENABLE_LOGGING=OFF

cmake --build build --config Release
# Deploys the Qt runtime + runtime/ automatically
```

> **Logging build switch**: the `KBQUICK_ENABLE_LOGGING` option controls whether spdlog logging is enabled (default `ON`; `build-release.ps1` turns it off). After toggling it, you must re-run `cmake -B build`; running only `cmake --build` is not enough.
>
> **Qt path**: a `-DCMAKE_PREFIX_PATH` passed on the command line takes precedence; without it, CMake falls back to `C:/Qt/6.8.3/msvc2022_64`.

Or use the build scripts (committed as templates with empty environment paths; fill in your local paths at the top before running: `$vcvars`, `$cmake`, `$windeployqt`, `$qtPrefix`):

```powershell
.\build-release.ps1   # Release build
.\build-debug.ps1     # Debug build
```

Both scripts are essentially equivalent to the manual commands above (the release script additionally disables logging) and automatically perform "clean → configure → build → windeployqt Qt runtime deployment". Differences:

| Script | CMake config | Logging | windeployqt | Output directory | Use case |
| --- | --- | --- | --- | --- | --- |
| `build-release.ps1` | `--config Release` | Off (`-DKBQUICK_ENABLE_LOGGING=OFF`) | `--release` | `build-release\Release\KBQuick.exe` | Release / distribution |
| `build-debug.ps1` | `--config Debug` | On (default) | `--debug` | `build-debug\Debug\KBQuick.exe` | Development / debugging (with debug symbols) |

> Notes:
> - `build-release.ps1` / `build-debug.ps1` replace the legacy `build.ps1` / `build.bat`; the old scripts are no longer used.
> - The scripts contain **no machine-specific paths**; environment paths (MSVC `vcvarsall.bat`, `cmake.exe`, `windeployqt6.exe`, and the Qt prefix) must be filled in by each developer.
> - Both scripts are committed to the repository as **templates** (allowed by the `!build-release.ps1` / `!build-debug.ps1` rules in `.gitignore`). After filling in local paths, **do not commit your personal paths**; restore them before committing, or run `git update-index --skip-worktree build-release.ps1 build-debug.ps1` to ignore local changes.
> - They use separate build directories (`build-release` / `build-debug`), so both sets of artifacts can coexist without overwriting each other; these directories remain ignored by the `*build-*` rule in `.gitignore`.

### Deployment Artifacts

The output directory depends on the build method:

- Manual build: `build/Release/`
- `build-release.ps1`: `build-release/Release/`
- `build-debug.ps1`: `build-debug/Debug/`

The directory layout is identical (shown here for the Release output):

```
build-release/Release/
├── KBQuick.exe
├── runtime/
│   ├── css/
│   ├── js/
│   ├── templates/
│   └── preview/
├── Qt6Core.dll / Qt6Gui.dll / Qt6Widgets.dll / ...
└── platforms/ iconengines/ ...
```

---

## Shortcuts

| Shortcut | Action | Save before switching |
|--------|------|:---:|
| `Click / Esc` | Enter the editor from the welcome screen | — |
| `Esc` | Return to the welcome screen from the editor / exit search / exit file management | — |
| `Ctrl+S` | Save the current document | — |
| `Ctrl+N` | Create a new document in the working directory | ✓ |
| `Ctrl+O` | Open a document (sets its parent directory as the working directory) | ✓ |
| `Ctrl+Shift+S` | Set a new working directory | ✓ |
| `Ctrl+B` | Start/stop browser preview | — |
| `Ctrl+Alt+/` | Open/close the search bar | — |
| `F3` / `Shift+F3` | Search: next/previous match | — |
| `Ctrl+Z` / `Ctrl+Y` | Undo/redo | — |
| `Alt+Z` | Summon/hide the window globally | — |

### Status-Bar Interactions

| Action | Effect | Applicable state |
|------|------|---------|
| Double-click status color block | Open the pending-items view | Normal editing |
| Double-click file name in the status bar | Enter file management | Normal editing |
| Double-click line/column numbers in the status bar | Toggle the line-number overlay | Normal editing |
| Drag the status bar | Move the window | Any |
| Ctrl+double-click file name in the status bar | Enter rename mode | File management |
| Ctrl+double-click list item | Enter rename mode | File management |
| Esc | Close search / exit file management / exit pending items / cancel rename | Search / file management / pending items |

### Editor Interactions

| Action | Effect |
|------|------|
| Double-click the line/column area in the status bar | Toggle the line-number overlay |
| Scroll the page | Auto-hide the line-number overlay (performance optimization) |
| Click the line-number overlay | Close the line-number overlay |
| Ctrl+wheel | Zoom the editor font |
| Ctrl+click | Add multiple cursors |
| Alt+drag | Rectangular selection |
| Context menu | Rename the current file |
| Hover over the right edge | Show the scrollbar |
| Move the mouse away from the right edge | Hide the scrollbar after 800 ms |

### Clipboard Panel Interactions

| Action | Effect |
|------|------|
| Single-click the tray icon | Open the clipboard panel |
| Single-click an entry | Copy to the clipboard and close the panel |
| Ctrl+single-click an entry | Copy only, keep the panel open |
| ↑ / ↓ | Select previous / next entry |
| Enter | Copy the selected entry and close the panel |
| Ctrl+C | Copy the selected entry |
| Esc | Close the panel |

---

## Command-Line Arguments

| Argument | Description |
|------|------|
| `--autostart` | Autostart mode: the app launches silently and minimizes to the system tray without showing the main window. Passed automatically by the Windows startup entry; not needed for normal launches. |

Examples:

```powershell
KBQuick.exe              # Normal launch; shows the main window
KBQuick.exe --autostart  # Silent launch; minimized to the tray
```

---

## FAQ

### The app exits after the directory-selection dialog on first launch

If the "Select Working Directory" dialog is canceled, the app exits. In normal use, please select a folder as the working directory.

### cmark-gfm conversion fails

cmark-gfm is embedded in KBQuick.exe as a static library and requires no external files. If the preview returns empty results, check the logs for a "cmark-gfm extension not found" warning.

### Preview styles are missing

Make sure the `runtime/` directory is in the same directory as KBQuick.exe. The CMake build copies it automatically. The preview HTML references CSS/JS/KaTeX and other assets through absolute `file://` URLs, so it is unaffected by `<base>` tags.

### Math formulas (KaTeX) do not render

cmark-gfm does not process math formulas; `$...$` and `$$...$$` are preserved as plain text. KaTeX's `auto-render.min.js` scans text nodes and renders the formulas. If formulas still do not render, check the browser console for font-loading errors.

### Mermaid diagram rendering

Mermaid is enabled. Write diagrams in Markdown using a fenced code block labeled `mermaid`, and they render in the browser preview. The runtime artifact `runtime/mermaid/mermaid.min.js` ships with the app; no extra build is required.

### The global hotkey does not work

Run the program as administrator. Some security software may block global hotkey registration.

### Preview/logs do not work after installing to Program Files

KBQuick needs write access to its application directory for logs (`log/`) and preview temporary files (`runtime/preview/`). If installed in a protected directory such as `Program Files`, non-admin users lack write permission. On startup the app detects this and shows a prompt; choose "Rerun as administrator", or install to an unprotected directory (e.g., `D:\KBQuick`).

### Crashes with Chinese paths or Chinese document names

KBQuick uses `std::wstring` (UTF-16) throughout to construct `std::filesystem::path`, ensuring Chinese paths and document names (e.g., "未命名文档.kbqnote" / "Untitled Document.kbqnote") work correctly on Windows MSVC. `meta.title` is stored in UTF-8 and converted with `QString::toUtf8()` / `QString::fromUtf8()` when reading and writing.

### Where is the clipboard history stored?

KBQuick creates `clipboard_data/` next to the executable to store clipboard history: `history/` holds JSONL shards (one record per line; text/file lists), and `images/` stores image originals and thumbnails in date-based directories. The display window (default 180 days), entry limit (default 2000), and shard line limit (default 10000) can be adjusted in `setting/config.json`. Delete the `clipboard_data/` directory to clear all history.

---

# Changelog

## v0.16.2

**File management**
- The two panes are swapped: the left pane now lists recently opened files and the right pane lists working-directory files. Both lists are arranged bottom-up, so an entry that used to appear above now appears below; the underlying sort order is unchanged.
- Lists are anchored to the bottom: when the entries fit on one screen, the empty space stays above them; when they overflow, entering the view scrolls to keep the current document visible.
- Scroll bars now match the clipboard-history style: 6 px wide, no arrow buttons, translucent rounded thumb that darkens on hover.

**Cursor position**
- Reopening a document returns to where you left the cursor; the position is captured when switching documents, losing window focus, hiding the window, or quitting, so editing itself adds no overhead.
- Positions are stored with the recent-files list in `setting/config.json` under `recent_cursors` (value formatted as `line:column`); they are dropped when the file falls out of the 20-entry list or when both line and column are 0.
- Renaming a document moves its position to the new path; if the text was changed externally and the saved position is out of range, it is clamped to the current content.

## v0.16.1

**Editing and search**
- Regex search matches no longer drift by one more position per line from the second line on (CRLF line endings and emoji caused offsets); `.` no longer matches the `\r` at the end of a line.
- Starting a search, or typing into the search box, stops at the first match after the cursor instead of skipping it.
- Autosave no longer resets the status bar's line/column to "Line 1, Col 0".
- After inserting an image/video reference, the cursor moves past it, so consecutive pastes keep their order; a selection is replaced; multi-line references use the document's line endings.
- Images and videos whose file names contain spaces, parentheses, `%`, `#`, or `?` now render after insertion (reference paths are percent-encoded); square brackets in file names are escaped.
- Esc now behaves as documented: Esc in the editor goes to the welcome screen, Esc on the welcome screen enters the editor, Esc while renaming cancels the rename; while search, file management, or the pending-items view is open, Esc exits that mode first.
- Documents containing `\0` are no longer truncated at that byte; non-UTF-8 files (GBK, UTF-16) are converted when opened, with a notice showing the original encoding, instead of being garbled on the first save.
- When another program modifies `content.md`: with no unsaved changes, the document is reloaded when you switch back to the window; with unsaved changes, the version on disk is saved as `content.external-<time>.md` before saving, instead of being overwritten.

**File management and renaming**
- The file-management and pending-items views appear above the status bar instead of pushing it to the top of the window.
- In file-management mode, Ctrl+double-clicking the status-bar file name starts a rename; in normal mode, Ctrl+double-click no longer enters an invisible rename state; leaving file management cancels an unfinished rename.
- Renaming no longer leaves duplicate or stale entries in the recent-files list, and the current-file highlight keeps working; case-only renames are supported; invalid characters and reserved Windows names are rejected, so a document cannot be moved out of its folder; the status-bar file name changes only when the current document is renamed; renaming the working document no longer breaks the next startup.
- After renaming the current document, images in the browser preview keep working; clearing the document also refreshes the preview.
- The preview page is written to a temporary file and then replaced as a whole, so the browser never loads a half-written page and stops auto-refreshing.

**Clipboard history**
- Esc and Ctrl+C work in the clipboard panel (Ctrl+C copies the original entry rather than the list's display text, and no longer records an extra history entry); the panel closes when it loses focus.
- After opening the panel from the tray, closing it no longer "restores" focus to the taskbar; with the taskbar at the top of the screen, the panel opens downward instead of being only about 60 px tall.
- Image fingerprints are computed over all pixels, so similar screenshots are no longer dropped as duplicates; each entry gets its own image file, so images no longer overwrite each other.
- Previews are shown as plain text (copied HTML source is no longer rendered), and only the beginning of very long text is previewed, so hovering no longer stalls; content copied from Excel or Word is recorded as text.
- The tray menu's "Pause Monitoring" check state now matches the configuration.
- Fixed several latent issues in clipboard storage: entry ids no longer restart from 1 when the newest shard has fully expired; rewriting a shard no longer writes not-yet-appended entries and creates duplicates; shard file names use UTC and are sorted by time, so daylight-saving changes no longer reorder them; entries beyond the display window are pruned when the panel opens; startup reads only the last shard.

**Window and system**
- Holding Alt+Z no longer makes the window flicker between shown and hidden; Alt+Z restores a minimized window.
- Window position and size are saved on exit, including when exiting from the tray while the window is hidden.
- The tray icon is removed and the main window is released on exit, so no stale tray icon is left behind.
- Dropping media files no longer keeps File Explorer waiting until the dialog closes and the files are copied; a wait cursor is shown while copying.
- Fixed a crash when opening the pending-items view if the save time in `meta.json` is negative.

**Build and logging**
- The async logger thread is shut down before exit, so exiting no longer hangs and the last log lines are no longer lost; the log file is also created when the install path contains non-ASCII characters (e.g. Chinese).
- `build-release.ps1` disables logging (zero-overhead release).
- CMake no longer overrides a `-DCMAKE_PREFIX_PATH` passed on the command line; windeployqt is looked up in the Qt installation actually in use first; AUTORCC is enabled, so the icon in `resources.qrc` is compiled into the program.

## v0.16.0

- **Failed saves are no longer shown as saved**: Saving now writes a temporary file, flushes it to disk, and only then replaces `content.md`. If opening, writing (including a full disk), or replacing (the file is locked by another program) fails, the original file is left untouched, the document stays unsaved with a red status block, and the save is retried every 3 seconds; a failed autosave reports the reason once, and a failed Ctrl+S reports it every time.
- **Unsaved changes are kept when a save fails**: Before Ctrl+N, Ctrl+O, Ctrl+Shift+S, or opening a document from file management, a failed save of the current document shows the reason and cancels the switch; the tray menu's "Exit" asks for confirmation if the save fails.
- **Unreadable documents are no longer opened as empty**: If `content.md` cannot be read, the reason is shown and opening is cancelled, so a later autosave cannot overwrite the file with empty content.
- **Autostart with an unavailable working document**: If the working document's drive is not connected yet or the document cannot be read, summoning the window shows the welcome screen, and clicking it retries opening instead of entering a blank editor that cannot be saved.
- **Creating a document never overwrites existing content**: Existing items with the same name (including hidden folders and files) are skipped, and new documents are only created in a brand-new folder; if creation or writing fails, the reason is shown and the partially created files are removed.
- **Correct exit on duplicate launch and elevation**: When another instance is already running, after choosing "Rerun as administrator", or when the window fails to be created, the current process now exits instead of lingering in the background.
- **Exit cleanup on sign-out/shutdown**: Exit cleanup (saving the document, clipboard history, and settings) now runs from Qt's `aboutToQuit` signal, so it also runs when Windows signs out or shuts down.

## v0.15.0

- **Media insertion by drag & drop / paste**: Dropping image or video files onto the editor window, or pasting copied files with Ctrl+V, inserts a Markdown reference at the cursor and copies the asset into the current document bundle under `assets/images/` or `assets/videos/`; name collisions are resolved by generating a unique file name instead of overwriting.
- **Media size threshold**: Files exceeding the configurable limit (default 10 MB, key `media_size_limit_mb` in `setting/config.json`) prompt a choice between copying the file into the document or referencing its absolute path, with an explicit warning that an absolute reference breaks once the source file is moved, renamed, or deleted.
- **Video preview**: Video references use the same standard Markdown syntax as images — `![title](assets/videos/x.mp4)` — and are rendered as a playable `<video>` element in the browser preview based on the file extension, with no proprietary markup introduced.
- **Mermaid diagram rendering**: ` ```mermaid ` fenced code blocks are rendered as diagrams in the browser preview, powered by a local UMD build of Mermaid (`runtime/mermaid/mermaid.min.js`) that works fully offline; when rendering fails, the original code block is kept so the source stays visible for troubleshooting.


## v0.14.1

- Optimized web rendering of Markdown


## v0.14.0

- **Clipboard history**: Added a clipboard-history subsystem (monitor/storage/panel) that runs in the background to record copied content, supporting text, images, and file/folder lists.
- **Clipboard monitoring**: QClipboard `dataChanged` as the primary channel with a 500 ms `GetClipboardSequenceNumber` polling fallback, 200 ms debounce merging, and three-layer deduplication (sequence number / content fingerprint / self-write-back) to avoid duplicate records.
- **Clipboard storage**: In-memory sliding window (default up to 2000 entries) + JSONL shard persistence in `clipboard_data/history/` (up to 10000 lines per shard); image originals and thumbnails stored in date-based directories; disk history is retained permanently, with a default display window of 180 days.
- **Clipboard panel**: Borderless floating panel above the tray (1/4 of screen width) with entries ordered oldest → newest; single-click copies and closes, Ctrl+click copies only; supports ↑/↓/Enter/Ctrl+C/Esc keyboard navigation; auto-closes on focus loss and restores focus to the previously active window; thumbnails are lazily loaded and cached.
- **Tray integration**: Added "Clipboard History", "Pause Monitoring", and "Clear History" to the tray menu; single-clicking the tray icon opens the clipboard panel directly.
- **Main-window always on top**: The main editor window stays above all other windows by default, so it is immediately visible when summoned with Alt+Z and is never obscured; added an "Always on Top" toggle to the tray menu.
- **Always-on-top persistence**: The toggle state is saved to the `always_on_top` field in `setting/config.json` and restored on restart (enabled by default).


