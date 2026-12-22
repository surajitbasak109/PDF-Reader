cmake_minimum_required(VERSION 3.21)

project(pdf-reader VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.6 REQUIRED COMPONENTS Widgets Pdf PdfWidgets PrintSupport)

qt_standard_project_setup()

qt_add_executable(pdf-reader
    src/main.cpp
    src/main_window.cpp
    src/main_window.h
)

target_link_libraries(pdf-reader PRIVATE Qt6::Widgets Qt6::Pdf Qt6::PdfWidgets Qt6::PrintSupport)

set_target_properties(pdf-reader PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)
