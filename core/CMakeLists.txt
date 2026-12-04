add_library(husmo_core STATIC
    src/decoder.cpp
    src/detail.cpp
    src/ethernet.cpp
    src/format.cpp
    src/hex_dump.cpp
    src/i18n.cpp
    src/icmp.cpp
    src/ipv4.cpp
    src/pcap_file.cpp
    src/tcp.cpp
    src/udp.cpp
    src/version.cpp
)
add_library(husmo::core ALIAS husmo_core)

target_include_directories(husmo_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(husmo_core PUBLIC cxx_std_20)
target_compile_definitions(husmo_core PRIVATE
    HUSMO_VERSION_STRING="${PROJECT_VERSION}")
husmo_set_target_options(husmo_core)
