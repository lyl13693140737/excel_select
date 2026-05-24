function(add_oemfinder_test target source)
    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE
        oemfinder_core
        Qt6::Test
    )
    add_test(NAME ${target} COMMAND ${target})
    get_filename_component(MINGW_RUNTIME_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set_tests_properties(${target} PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;PATH=path_list_prepend:${MINGW_RUNTIME_DIR}"
    )
endfunction()

add_oemfinder_test(test_oem_normalizer TestOemNormalizer.cpp)
add_oemfinder_test(test_csv_reader TestCsvReader.cpp)
add_oemfinder_test(test_index_database TestIndexDatabase.cpp)
add_oemfinder_test(test_xlsx_reader TestXlsxReader.cpp)
add_oemfinder_test(test_catalog_scanner TestCatalogScanner.cpp)
add_oemfinder_test(test_index_build_worker TestIndexBuildWorker.cpp)
add_oemfinder_test(test_search_input_parser TestSearchInputParser.cpp)
add_oemfinder_test(test_main_window_search TestMainWindowSearch.cpp)
target_sources(test_main_window_search PRIVATE ${CMAKE_SOURCE_DIR}/src/MainWindow.cpp ${CMAKE_SOURCE_DIR}/src/MainWindow.h)
target_link_libraries(test_main_window_search PRIVATE Qt6::Widgets)
