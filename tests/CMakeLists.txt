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
    ethernet_test.cpp
    icmp_test.cpp
    ipv4_test.cpp
    tcp_test.cpp
    udp_test.cpp
    version_test.cpp
)
target_link_libraries(husmo_core_tests PRIVATE husmo::core GTest::gtest_main)
husmo_set_target_options(husmo_core_tests)

# PRE_TEST discovery runs the binaries at test time, not at build time, so the
# build does not depend on the ASan runtime being on PATH.
gtest_discover_tests(husmo_core_tests DISCOVERY_MODE PRE_TEST)
