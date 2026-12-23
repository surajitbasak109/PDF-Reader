# Paperpicked PDF

A native desktop PDF reader built with C++17 and Qt 6 Widgets. Windows is the first target; the CMake project is structured to support Linux and macOS as well.

## Prerequisites

- CMake 3.21 or newer
- A C++17 compiler supported by Qt 6 (Visual Studio 2022 on Windows is a suitable choice)
- Qt 6.6 or newer with the Widgets, PDF, PDF Widgets, and Print Support modules

Install Qt using the official Qt installer and include a desktop kit matching your compiler, with the Widgets, PDF, PDF Widgets, and Print Support modules. All components must use the same Qt version. Ensure CMake can discover that Qt installation, for example by setting `CMAKE_PREFIX_PATH` to the Qt kit's CMake package directory. If CMake reports a component version mismatch, install that component for the same Qt version as the rest of the kit.

## Build and run on Windows

From a Developer PowerShell for Visual Studio:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/<version>/msvc2022_64"
cmake --build build --config Release
./build/Release/pdf-reader.exe
```

For a Qt kit configured on `PATH`, omit `CMAKE_PREFIX_PATH`.

## Prepare a Windows portable folder

After building a Release version with a matching Qt kit, run:

```powershell
cmake -DQT_ROOT="C:/Qt/<version>/msvc2022_64" -DBUILD_DIR="build-msvc" -DOUTPUT_DIR="build-msvc/portable" -P scripts/deploy-windows.cmake
```

Use the build directory from your CMake command and an empty output directory. The script copies the executable and uses Qt's `windeployqt` to collect Qt libraries and plugins. Add `-DREPLACE_EXISTING=ON` to refresh a non-empty output folder; the old folder is preserved as a timestamped backup under the build directory. Add `-DDEPLOY_COMPILER_RUNTIME=ON` for a MinGW build so the MinGW runtime DLLs are included. Run `pdf-reader.exe` from that directory. The target machine may also need the official Microsoft Visual C++ Redistributable for an MSVC build. Clean-machine testing, third-party notice review, and signing remain before public binary distribution.

Example for the matching Qt 6.11.3 MinGW kit:

```powershell
cmake -DQT_ROOT="C:/Qt/6.11.3/mingw_64" -DBUILD_DIR="build-qt6113" -DOUTPUT_DIR="build-qt6113/portable" -DDEPLOY_COMPILER_RUNTIME=ON -DREPLACE_EXISTING=ON -P scripts/deploy-windows.cmake
```

## Build and run on Linux or macOS

Install CMake, a C++17 compiler, and Qt 6 Widgets through the platform's package manager or the official Qt installer. Then run:

```sh
cmake -S . -B build
cmake --build build --config Release
./build/pdf-reader
```

Platform-specific package names and Qt setup vary. These platforms have not yet been verified for this project.

## Project status

Open or drop local PDFs into tabs. The reader supports password prompts, printing, page navigation, zoom, outlines and saved bookmarks.

Press Ctrl+F to search. Toggle **Aa** to match capitalization when counting and navigating results in the active tab. Qt may still highlight other capitalization variants in the background.

When no PDF is open, the home screen shows frequently opened files with first-page previews. File paths, open counts, and timestamps are stored locally in application settings; PDF contents, previews, and passwords are not stored there.

Right-click a file on the home screen to remove it from the overview, or use **Clear reading history** to remove the entire list. These controls do not delete PDFs or their saved bookmarks and reading positions.

Use **Hide frequently read** to hide the overview without clearing your history. Select **Show frequently read** to display it again; the choice is remembered.

Use **File → Recent documents** to reopen one of the ten most recently opened PDFs while another document is open.

Select multiple PDFs in the Open dialog to open them in separate tabs. Use **File → Close tab** or `Ctrl+W` to close the active tab.

You can also choose the portable executable in Windows **Open with**, or pass PDF paths when launching it from PowerShell. Each file opens in its own tab.

```powershell
.\pdf-reader.exe "C:\Books\First book.pdf" "C:\Books\Notes.pdf"
```

Use **View → Navigation sidebar** to show or hide the outline and bookmarks. The View menu also contains the zoom and page fitting controls.

Use **Rotate left** (Ctrl+Shift+L) or **Rotate right** (Ctrl+Shift+R) to turn the active tab by 90 degrees. The whole view turns, including scrollbars and the continuous page layout. Printing follows the rotation. Closing the tab resets it and leaves the PDF unchanged.

The app also remembers the window geometry and the last page and display settings for up to 100 PDFs when you close a tab or exit normally.

## License

## License

The PDF Reader project source is available under the MIT License in [LICENSE](LICENSE). Qt and other bundled third-party components retain their own licenses and notices. Review and include the required notices for each dependency when distributing a packaged build; the MIT license for this repository does not replace those terms. The current portable deployment helper does not assemble those third-party notices.
