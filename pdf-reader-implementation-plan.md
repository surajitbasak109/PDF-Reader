# Native PDF Reader: Implementation Plan

## Purpose

Build a responsive desktop PDF reader in C++ with Qt. Target Windows first, while keeping the code portable to Linux and macOS. Work in small, reviewable milestones so a coding agent can resume in a new session.

The product name is undecided. Use `pdf-reader` as a temporary project name.

## Instructions for the coding agent

1. Inspect the repository, existing instructions, build tools, and current Git status before changing anything. Preserve existing user changes.
2. Read this plan and `PROGRESS.md` if it exists. Identify the next unfinished milestone and implement it. If the user asks for a specific milestone or broader scope, follow that request.
3. Do not assume Qt, a compiler, or dependencies are installed. Detect the environment and report missing prerequisites with concrete installation steps. Do not silently switch stacks.
4. Make small, cohesive changes. Use Qt's existing functionality before building a custom renderer. Avoid unnecessary dependencies and abstractions.
5. Build and run the applicable checks available in the environment. Perform meaningful manual checks when a GUI is available; explicitly state what could not be checked. Never claim a test passed without running it.
6. Update `PROGRESS.md` after each milestone with completed work, commands and results, limitations, decisions, and the next step. Mark acceptance criteria only when verified.
7. Report changed files, how to run the app, verification performed, and any remaining issues. Do not commit or publish unless requested.

## Technical choices

- **Language:** C++17 or newer supported by the installed Qt version.
- **UI:** Qt 6 Widgets; use normal Qt layouts, signals, and slots.
- **PDF:** Qt PDF and Qt PDF Widgets. `QPdfDocument` loads documents; `QPdfView` displays them; `QPdfSearchModel` provides search. Qt PDF uses PDFium internally.
- **Build:** CMake with Qt's package discovery and target-based linking. Avoid hard-coded paths.
- **Preferences:** QSettings for application preferences and a modest recent-document list.
- **Distribution:** Windows first. Use Qt's deployment tools and select a packaging method when distribution is needed.

Check the documentation for the installed Qt version before using APIs. Qt's available PDF features may vary by version. Review Qt and third-party licensing before distributing the application.

## Architecture

Keep the initial structure small. Introduce separate components when they have a clear responsibility, not just to match a diagram.

```text
pdf-reader/
├── CMakeLists.txt
├── README.md
├── PROGRESS.md
├── src/
│   ├── main.cpp
│   ├── main_window.h
│   └── main_window.cpp
└── resources/
```

The main window owns the document and viewer initially. As features grow, extract focused components such as a navigation toolbar, search panel, and recent-files service. Let Qt manage object ownership through parent-child relationships; use RAII for other resources. Keep PDF interaction separate from persistent settings where practical.

## Milestone 1: Buildable application

- Create a CMake project with a Qt Widgets window and a central placeholder.
- Set an application name and a File > Exit action.
- Document prerequisites and build/run commands for Windows; include Linux and macOS commands when verified.
- Create `PROGRESS.md`.

Acceptance: CMake configures and builds on the available development machine; the window opens and closes cleanly when GUI access is available.

## Milestone 2: Open and view PDFs

- Add File > Open and display a selected local PDF using Qt PDF.
- Show the filename and page count; retain a useful empty state before a file is opened.
- Explain load errors, missing files, and unsupported or malformed PDFs. Handle password-protected documents with a password prompt if supported by the installed Qt version; allow cancellation.
- Handle opening a second document without leaving stale UI state. Add drag-and-drop if it can be implemented cleanly.

Acceptance: A normal PDF opens and displays; an invalid file produces an understandable error; cancelling a dialog leaves the app usable. Record any password or drag-and-drop behavior that could not be checked.

## Milestone 3: Page navigation and zoom

- Support previous/next page, entering a page number, and display current/total pages. Validate input and disable actions when no document is open.
- Provide zoom in/out, fit width, and fit page; offer continuous and single-page modes if supported by the viewer.
- Add conventional shortcuts and tooltips; avoid shortcut conflicts.

Acceptance: Navigation respects document bounds, page numbers are correct, and zoom remains usable across document sizes.

## Milestone 4: Search and contents

- Add a search bar using `QPdfSearchModel`; provide next and previous result, result count or clear feedback, and a no-results state.
- Add an optional table-of-contents sidebar using the document's existing bookmarks. Handle documents without a contents tree.
- Clear or cancel stale search state when changing documents.

Acceptance: Search navigates results in a PDF with embedded text; an absent term and missing contents are handled cleanly. Scanned pages without text are not expected to be searchable; OCR is out of scope.

## Milestone 5: Preferences and reading position

- Store window geometry, display preferences, and a bounded list of recent documents using QSettings.
- Restore the last page and zoom for a reopened file when possible. Normalize file paths appropriately and handle moved/deleted files without crashing.
- Do not store document contents or passwords in settings.

Acceptance: Preferences persist across restarts, reopening a document restores its position, and missing recent files show a helpful message.

## Milestone 6: Performance measurement

- Measure first-page display time, scrolling and zoom responsiveness, and memory use. Record environment, file characteristics, method, and results in `PROGRESS.md`.
- Use representative small PDFs, long text documents, scans, and image-heavy PDFs. Do not commit private or copyrighted sample files to the repository.
- Identify bottlenecks before adding complexity. If justified, explore asynchronous rendering, cancellation of stale work, and a bounded cache of nearby pages. Respect Qt object thread affinity and keep UI updates on the UI thread.
- Verify that repeated opening, searching, and zooming do not cause unbounded memory growth. Compare results before and after changes.

Acceptance: The app stays responsive on the available representative documents, and measurements and known limits are documented. Set numerical performance targets after agreeing on hardware and test files; do not invent benchmark results.

## Milestone 7: Windows distribution

- Create a release build and deploy the required Qt libraries, plugins, and PDF dependencies using the appropriate Qt tools.
- Prepare an installer or portable directory and document the selected process.
- Check the packaged app on a clean Windows environment, including opening and searching a PDF, if one is available. Document any unverified steps.
- Address code signing separately before public distribution; do not disable operating-system security protections as a deployment step.

Acceptance: The packaged app launches without the development environment and can open a PDF on a clean test system, or the outstanding validation is clearly documented.

## Later milestones

### Context menu actions and Bookarms

- Add a page-view context menu matching the requested menu layout. Include copy selection, selection options, add current page, show the saved-page panel, show PDF bookmarks, show or hide scrollbars, and annotation actions.
- Label the current-page action `Add page X to Bookarms`. Rename the corresponding saved-page view label from `Show Favorites` to `Show Bookarms`. Keep PDF outline bookmarks clearly separate from app-saved Bookarms entries.
- Use menu states that reflect context. Disable copy and annotation actions when unavailable, toggle checkmarks for bookmarks and scrollbars, and enable page actions only when a PDF is open.
- Connect actions to existing page selection, sidebar, scrollbars, and saved bookmark functionality where possible. For annotation submenu/actions, inspect supported Qt APIs first and define clear disabled behavior for unsupported operations. Persist Bookarms entries per document using the existing settings approach.
- Verify menu labels, shortcuts, enabled states, page numbering, persistence, and behavior across document tabs. Record any annotation operations that cannot be implemented with the current Qt PDF API.

Acceptance: The context menu presents the requested actions with accurate states, adds/removes or shows saved pages under the Bookarms name, and keeps the PDF outline and app-saved page list distinct.

### Multiple documents and toolbar

- Add closable document tabs. Each tab owns its PDF document, viewer, page, zoom and search state; switching tabs updates the toolbar, window title, outline and saved bookmarks. Opening or dropping another PDF creates a tab; closing the last tab restores the empty state. Failed and cancelled opens leave existing tabs intact.
- Provide a folder icon for opening and a printer icon for printing the active document. Use the system print dialog and handle cancellation, page ranges, print errors and large documents without blocking the UI unnecessarily. Check Qt PDF and Qt PrintSupport capabilities and licensing before selecting the rendering path.
- Show current page, total pages and zoom percentage. Provide previous/next arrows, zoom in/out magnifying icons, and fit-width, fit-width continuous, and fit-single-page icons with accessible names and hover tooltips. Disable unavailable controls when no document is open.
- Add rotate-left and rotate-right icons and tooltips. Investigate support in the installed Qt PDF Widgets version: `QPdfView` may not expose rotation, so choose a supported rendering approach before implementing. Rotation is a per-tab view setting and must preserve navigation, search and printing consistency.
- Add a find field with previous/next result controls and a match-case toggle labelled or hinted `Aa`. Check installed `QPdfSearchModel` for case-sensitive search support; if unavailable, select an approach that searches actual PDF text correctly and highlights/navigates matching results. Give clear no-results feedback and clear stale results when switching documents.

Acceptance: Multiple documents retain independent state across switching and closing; all toolbar actions operate on the active tab, work with keyboard and mouse, and disable appropriately. Printing, rotation, search and case-sensitive matching are verified with representative documents, including cancellation and no-result cases.

Consider annotations and a library view after the reader is stable. Decide whether annotations belong inside the PDF or in separate app data before implementation. Evaluate library capabilities, compatibility, and licensing before selecting an editing library. OCR, cloud sync, and advanced PDF editing are separate projects unless explicitly requested.

## Session handoff template

At the end of each work session, update `PROGRESS.md` with:

```markdown
# Progress

## Completed
- Milestone and relevant behavior:

## Verification
- Commands run and results:
- Manual checks and environment:
- Not verified and why:

## Decisions and limitations
- 

## Next step
- 
```

## Prompt for a new Codex session

> Read `pdf-reader-implementation-plan.md` and `PROGRESS.md` if present. Inspect the repository and environment, then implement the next unfinished milestone. Build and verify what you can, update `PROGRESS.md`, and explain the changes and any limitations. Preserve existing work.
