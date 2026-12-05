include(FetchContent)

# Pinned release, verified by hash. Downloaded into the build tree only.
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

add_executable(husmo_core_tests
    byte_reader_test.cpp
    decoder_test.cpp
    detail_test.cpp
    ethernet_test.cpp
    format_test.cpp
    hex_dump_test.cpp
    i18n_test.cpp
    icmp_test.cpp
    ipv4_test.cpp
    pcap_file_test.cpp
    robustness_test.cpp
    tcp_test.cpp
    udp_test.cpp
    version_test.cpp
)
target_include_directories(husmo_core_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(husmo_core_tests PRIVATE husmo::core GTest::gtest_main)
husmo_set_target_options(husmo_core_tests)

# Generates a synthetic capture for trying out husmo-cli.
add_executable(husmo-make-sample make_sample_pcap.cpp)
target_link_libraries(husmo-make-sample PRIVATE husmo::core)
target_include_directories(husmo-make-sample PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
husmo_set_target_options(husmo-make-sample)

add_executable(husmo_cli_tests
    command_line_test.cpp
)
target_link_libraries(husmo_cli_tests PRIVATE husmo_cli_support GTest::gtest_main)
husmo_set_target_options(husmo_cli_tests)

# Live capture library: the multi-source merger runs anywhere; the BPF filter
# tests skip themselves when Npcap is not installed (as on CI runners).
add_executable(husmo_capture_tests
    multi_capture_test.cpp
    packet_filter_test.cpp
)
target_include_directories(husmo_capture_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(husmo_capture_tests PRIVATE husmo::capture GTest::gtest_main)
husmo_set_target_options(husmo_capture_tests)

# PRE_TEST discovery runs the binaries at test time, not at build time, so the
# build does not depend on the ASan runtime being on PATH. Listing the tests of
# an ASan build can take longer than the default 5 seconds on a cold CI runner.
set(husmo_discovery_timeout 60)
gtest_discover_tests(husmo_core_tests DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT ${husmo_discovery_timeout})
gtest_discover_tests(husmo_cli_tests DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT ${husmo_discovery_timeout})
gtest_discover_tests(husmo_capture_tests DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT ${husmo_discovery_timeout})

if(HUSMO_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(husmo_gui_tests
        packet_detail_model_test.cpp
        packet_table_model_test.cpp
        protocol_style_test.cpp
    )
    target_include_directories(husmo_gui_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(husmo_gui_tests PRIVATE husmo_gui_model Qt6::Test GTest::gtest_main)
    husmo_set_target_options(husmo_gui_tests)
    husmo_deploy_qt(husmo_gui_tests)
    gtest_discover_tests(husmo_gui_tests DISCOVERY_MODE PRE_TEST
        DISCOVERY_TIMEOUT ${husmo_discovery_timeout})

    add_test(NAME Translations.SpanishIsComplete
        COMMAND "${CMAKE_COMMAND}"
                -DTS_FILE=${PROJECT_SOURCE_DIR}/gui/translations/husmo_es.ts
                -P "${PROJECT_SOURCE_DIR}/cmake/CheckTranslations.cmake")
endif()
