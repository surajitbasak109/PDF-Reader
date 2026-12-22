cmake_minimum_required(VERSION 3.21)

project(pdf-reader VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.6 REQUIRED COMPONENTS Widgets Pdf PdfWidgets PrintSupport)

# Widgets and PrintSupport ship with Qt, so their versions must match exactly.
foreach(component IN ITEMS Widgets PrintSupport)
    set(component_version "Qt6${component}_VERSION")
    if(DEFINED ${component_version} AND NOT "${Qt6_VERSION}" VERSION_EQUAL "${${component_version}}")
        message(FATAL_ERROR
            "Qt ${component} ${${component_version}} does not match Qt ${Qt6_VERSION}. "
            "Install matching Qt components before building or packaging.")
    endif()
endforeach()

# Qt PDF has its own version numbers from Qt 6.12, but its two modules should match each other.
if(NOT "${Qt6Pdf_VERSION}" VERSION_EQUAL "${Qt6PdfWidgets_VERSION}")
    message(FATAL_ERROR
        "Qt Pdf ${Qt6Pdf_VERSION} does not match Qt PdfWidgets ${Qt6PdfWidgets_VERSION}.")
endif()

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

qt_add_executable(pdf-reader
    src/main.cpp
    src/main_window.cpp
    src/main_window.h
    assets/pdf-reader.qrc
)

if(WIN32)
    enable_language(RC)
    set(APP_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/pdf-reader.ico")
    configure_file(assets/pdf-reader.rc.in "${CMAKE_CURRENT_BINARY_DIR}/pdf-reader-icon.rc" @ONLY)
    target_sources(pdf-reader PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/pdf-reader-icon.rc")
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/pdf-reader-icon.rc"
        PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/pdf-reader.ico")
endif()

target_link_libraries(pdf-reader PRIVATE Qt6::Widgets Qt6::Pdf Qt6::PdfWidgets Qt6::PrintSupport)

set_target_properties(pdf-reader PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)
