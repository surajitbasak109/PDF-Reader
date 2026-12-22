# Progress

## Completed
- Milestone 1 implementation: added a CMake Qt 6 Widgets application shell with a central placeholder and File > Exit action.
- Added initial Windows build instructions and unverified Linux/macOS build guidance.
- Milestone 2 implementation: added local PDF opening with `QPdfDocument` and `QPdfView`, filename/page-count feedback, password prompts, understandable load errors, and single-file drag-and-drop.
- Milestone 3 implementation: added previous/next page actions, validated page number entry, current/total page feedback, zoom in/out, fit width, fit page, and keyboard shortcuts.
- Added a right sidebar with the document outline and page bookmarks stored in application settings.
- Added an open toolbar icon, previous/next arrow icons, zoom percentage and a fit-width continuous mode. Fit page switches to single-page mode.

## Verification
- `git status --short --branch` confirms this is a Git repository and the working tree was clean before Milestone 2 changes.
- Configured and built the Release app with Visual Studio 2022 and Qt 6.12.1, including the sidebar changes. GUI interactions and PDF behavior remain unverified.

## Decisions and limitations
- Added the Qt 6 Pdf and PdfWidgets CMake components and uses the built-in PDFium-based viewer path specified by the plan.
- Drag-and-drop opens the first local file in a drop operation.
- The viewer uses Qt's multi-page continuous mode; fit page and fit width are available from the reading toolbar.
- Password handling depends on the installed Qt PDF backend returning `IncorrectPassword`; unsupported encryption methods are reported to the user.
- No license has been selected. Open-source distribution requires choosing and adding a license.

## Next step
- Implement multi-document tabs and the remaining requested toolbar actions described in the implementation plan; exercise PDF opening, navigation, outline and bookmark persistence in the GUI.
