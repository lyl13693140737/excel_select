cmake_minimum_required(VERSION 3.21)

project(OemFinder VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Sql Test)

qt_standard_project_setup()

add_library(oemfinder_core
    src/OemNormalizer.cpp
    src/OemNormalizer.h
    src/CsvReader.cpp
    src/CsvReader.h
    src/IndexDatabase.cpp
    src/IndexDatabase.h
    src/XlsxReader.cpp
    src/XlsxReader.h
    src/CatalogScanner.cpp
    src/CatalogScanner.h
    src/IndexBuildWorker.cpp
    src/IndexBuildWorker.h
    src/SearchInputParser.cpp
    src/SearchInputParser.h
    src/SpreadsheetTypes.h
)

target_include_directories(oemfinder_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(oemfinder_core PUBLIC
    Qt6::Core
    Qt6::Sql
)

qt_add_executable(OemFinder
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    resources/app.qrc
)

target_link_libraries(OemFinder PRIVATE
    oemfinder_core
    Qt6::Widgets
)

if(WIN32)
    target_sources(OemFinder PRIVATE resources/windows.rc)
endif()

set_target_properties(OemFinder PROPERTIES
    WIN32_EXECUTABLE TRUE
)

enable_testing()

add_subdirectory(tests)
