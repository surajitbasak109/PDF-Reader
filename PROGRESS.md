# Progress

## Completed
- Added startup support for local PDF paths, including Windows Open with.
- Added a custom PDF Reader icon with a folded PDF page, open-book shape, coral bookmark, and teal reading accent. The PNG is embedded for the window icon, and a multi-size ICO is compiled into Windows executables.
- Simplified the icon with larger shapes after the title-bar version proved too subtle. Enabled CMake AUTORCC so the window icon resource is compiled, and added the ICO as a tracked resource dependency so icon edits rebuild the executable.
- Added an MIT license for the PDF Reader project source and documented that third-party components retain their own license terms.
- Match-case search detaches Qt's case-insensitive highlight model while retaining filtered result counts and navigation.
- Milestone 1 implementation: added a CMake Qt 6 Widgets application shell with a central placeholder and File > Exit action.
- Added initial Windows build instructions and unverified Linux/macOS build guidance.
- Milestone 2 implementation: added local PDF opening with `QPdfDocument` and `QPdfView`, filename/page-count feedback, password prompts, understandable load errors, and single-file drag-and-drop.
- Milestone 3 implementation: added previous/next page actions, validated page number entry, current/total page feedback, zoom in/out, fit width, fit page, and keyboard shortcuts.
- Added a right sidebar with the document outline and page bookmarks stored in application settings.
- Added an open toolbar icon, previous/next arrow icons, zoom percentage and a fit-width continuous mode. Fit page switches to single-page mode.
- Added closable, movable document tabs. Each tab owns its viewer and document, and the toolbar and sidebar follow the active tab; dropping multiple local files opens multiple tabs.
- Added per-tab text search with previous/next navigation, result feedback, highlighting and Ctrl+F. Qt 6.6 is now the minimum version for the PDF view search API.
- Added a frequently read overview on the empty screen and hide the reading toolbar when no document is open; the Open button remains available.
- Changed the overview to a grid of first-page previews and filenames, with an Open a document button. Missing or protected files show a placeholder; previews are generated on demand and are not saved.
- Added a Print action for the active PDF, with the system print dialog, page selection, progress, cancellation, and error feedback.
- Added toolbar icons for zoom in/out and the fit width, fit page, and continuous fit-width modes, retaining action names and tooltips.
- Formatted the page count and zoom in the toolbar with spaces and parentheses, for example `1 of 258 (100%)`.
- Added local persistence for window geometry and each PDF's last page, zoom mode, zoom factor, and page mode on tab close or normal exit.
- Added controls to remove an item or clear the frequently read history, and a helpful prompt when an entry's file is missing.
- Added File > Recent documents, listing up to ten recently opened PDFs and handling missing files through the same history controls.
- The Open dialog accepts multiple PDFs, and File > Close tab provides the standard close shortcut for the active tab.
- Added a View menu to show or hide the navigation sidebar and access the existing zoom and page fitting actions.
- Added a Windows portable-folder deployment helper using the installed Qt kit's `windeployqt`.
- Added a persistent hide/show control for the frequently read overview without clearing its history.

## Verification
- Built and deployed Release in `build-preview/portable`. With PATH limited to Windows directories, the packaged app opened the generated mixed.pdf, displayed its filename in the window title, loaded Qt PDF, PDF Widgets and qwindows from the package, and closed normally. Clean-machine, multiple startup files and Explorer integration remain unverified.
- `git status --short --branch` confirms this is a Git repository and the working tree was clean before Milestone 2 changes.
- Configured and built the Release app with Visual Studio 2022 and Qt 6.12.1; rebuilt successfully after adding document tabs and search. GUI interactions and PDF behavior remain unverified.
- The home screen changes compiled and built successfully in `build-home`; linking in `build-msvc` failed because the existing executable could not be opened for writing. The overview and history persistence have not been checked in the GUI.
- Built the thumbnail overview in `build-preview` after the existing `build-home` executable could not be opened for writing. Thumbnail appearance and interactions have not been checked in the GUI.
- Built printing successfully in `build-print` using Qt 6.12.1 and Visual Studio 2022. The print dialog, page ranges, cancellation, and printer output have not been exercised.
- Built the toolbar icon changes successfully in `build-icons`; their appearance and tooltips have not been checked in the GUI.
- Built the reading-position and window-geometry changes successfully in `build-print`; persistence across restarts has not been checked in the GUI.
- Built the frequently read history controls successfully in `build-preview`; the menus, clear action and missing-file prompt have not been checked in the GUI.
- Built the recent documents menu successfully in `build-msvc`; menu behavior and missing-file handling have not been checked in the GUI.
- Built multi-file open and close-tab changes successfully in `build-icons`; multi-selection, cancellation and the keyboard shortcut have not been checked in the GUI.
- Built the View menu successfully in `build-print`; sidebar toggling and menu actions have not been checked in the GUI.
- Ran `cmake -DQT_ROOT=C:/Qt/6.12.1/msvc2022_64 -DBUILD_DIR=build-print -DOUTPUT_DIR=build-print/portable -P scripts/deploy-windows.cmake` successfully. Confirmed the copied executable matches the Release build and that Qt PDF, PDF Widgets, Print Support and the Windows platform plugin are present. Launching from the folder and checking it on a clean Windows machine remain outstanding.

## Decisions and limitations
- Added the Qt 6 Pdf and PdfWidgets CMake components and uses the built-in PDFium-based viewer path specified by the plan.
- Drag-and-drop accepts local files and opens each in a separate tab.
- The viewer uses Qt's multi-page continuous mode; fit page and fit width are available from the reading toolbar.
- Password handling depends on the installed Qt PDF backend returning `IncorrectPassword`; unsupported encryption methods are reported to the user.
- Added per-tab Aa filtering for result counts and navigation. Case-sensitive mode suppresses Qt's case-insensitive highlights. Scans need embedded text.
- Release build passed in build-preview. An isolated two-page PDF check verified five hits for apple and two exact hits at indices 1 and 3. GUI and complex text layouts remain unverified.
- Release build passed in `build-preview` after suppressing Qt's case-insensitive highlights in match-case mode. GUI highlight, count, navigation and tab-switch behavior still needs manual checking.
- The overview ranks up to 20 files by successful opens, breaking ties by recency. Up to 100 file paths, counts and open timestamps are stored locally in QSettings; document contents and passwords are not stored there. Preview generation runs one file at a time on the UI thread, so complex PDFs may briefly slow the overview.
- Printing renders pages as images at up to approximately 200 DPI with a 16-megapixel per-page cap; text may appear less sharp than vector printing. Rendering occurs on the UI thread, with cancellation between pages; a partially sent job may already have printed.
- Added per-tab rotation using a graphics proxy. Continuous pages and scrollbars turn with the view. Printing follows the angle. Release built in build-label. An offscreen two-page check retained page 2 and search result index 3 through four quarter turns. Physical printing and mouse interactions remain unverified.
- Reading positions are bounded to 100 paths. If multiple tabs show the same PDF when exiting, the active tab's position is saved last. Scroll offset within a page is not restored.
- Clearing the frequently read history removes its paths, counts and timestamps only; saved bookmarks and reading positions remain.
- The project source uses MIT. Qt and bundled components keep their own licenses; required third-party notices still need review for a release package.
- Inspection found a mixed Qt 6.12.1 kit: Core is 6.12.1, while QtPdf and QtPdfWidgets are 6.140.1. Added a configure-time check that rejects mismatched Qt components. Earlier builds using this kit should not be treated as release validation.
- Configured and built Release successfully with the consistent Qt 6.11.3 MinGW kit and MinGW 13.1 in `build-qt6113`. A launch smoke check loaded Qt6Core, Qt6Pdf, Qt6PdfWidgets, and Qt6Widgets from that kit. GUI behavior and portable deployment remain unverified.
- Rebuilt and restaged after adding the icon. The executable contains a Windows resource section with the icon, and the 16-pixel associated icon was extracted and inspected. Manual taskbar and title-bar appearance remains unverified.
- Rebuilt after enabling AUTORCC, confirming CMake generated and compiled the Qt resource file. Restaged the portable app and extracted its 16-pixel executable icon to verify the updated, higher-contrast artwork.
- The deployment helper can now refresh a non-empty output folder when `REPLACE_EXISTING=ON`, preserving the previous folder as a timestamped backup under `BUILD_DIR`. Refreshed `build-qt6113/portable`; with PATH limited to Windows directories, the app stayed running and loaded Qt PDF and MinGW runtimes from the portable folder.
- Extended the Windows deployment helper to support both `Release/` and single-configuration build layouts and optional compiler runtimes. Staged `build-qt6113/portable` with Qt 6.11.3 MinGW and compiler runtimes. With PATH limited to Windows system directories, the app stayed running and loaded Qt PDF and MinGW runtime DLLs from the staged folder. GUI interaction and clean-machine behavior remain unverified.
- Portable staging excludes the compiler runtime; the target may require the official Microsoft Visual C++ Redistributable. License and third-party notice review, signing, and clean-machine validation remain before public distribution.

## Next step
- Review and bundle matching Qt and PDFium third-party notices. Manually check GUI search with Aa on and off, including switching tabs, then verify rotated printing and reading-position persistence on the packaged build.
- The page context menu includes Bookarms and PDF outline navigation, a working per-view scrollbar toggle, and an annotation submenu. Copy and Select All remain disabled because this Qt QPdfView setup exposes no selection interaction here. Mouse-level GUI verification is still needed.
