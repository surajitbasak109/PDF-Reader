# PDF Reader

A native desktop PDF reader built with C++17 and Qt 6 Widgets. Windows is the first target; the CMake project is structured to support Linux and macOS as well.

## Prerequisites

- CMake 3.21 or newer
- A C++17 compiler supported by Qt 6 (Visual Studio 2022 on Windows is a suitable choice)
- Qt 6 with the Widgets, PDF, and PDF Widgets modules

Install Qt using the official Qt installer and include a desktop kit matching your compiler, with the Widgets, PDF, and PDF Widgets modules selected. Ensure CMake can discover that Qt installation, for example by setting `CMAKE_PREFIX_PATH` to the Qt kit's CMake package directory.

## Build and run on Windows

From a Developer PowerShell for Visual Studio:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/<version>/msvc2022_64"
cmake --build build --config Release
./build/Release/pdf-reader.exe
```

For a Qt kit configured on `PATH`, omit `CMAKE_PREFIX_PATH`.

## Build and run on Linux or macOS

Install CMake, a C++17 compiler, and Qt 6 Widgets through the platform's package manager or the official Qt installer. Then run:

```sh
cmake -S . -B build
cmake --build build --config Release
./build/pdf-reader
```

Platform-specific package names and Qt setup vary. These platforms have not yet been verified for this project.

## Project status

The app can open and display local PDFs, reports loading errors, prompts for a password when Qt reports a protected document, and accepts a PDF dropped onto the window. It also provides page navigation, zoom controls, an outline, and saved page bookmarks in the right sidebar. Search, preferences, and packaging remain planned work in [pdf-reader-implementation-plan.md](pdf-reader-implementation-plan.md).

## License

No license has been selected yet. Until one is added, this source should not be assumed to be available for reuse or redistribution. Choose a license before presenting the project as open source.
