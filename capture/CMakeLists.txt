# Live capture through Npcap. The SDK is never part of the repository: point
# NPCAP_SDK_DIR (cache or environment variable) at a local copy.
if(DEFINED ENV{NPCAP_SDK_DIR})
    set(npcap_sdk_default "$ENV{NPCAP_SDK_DIR}")
else()
    set(npcap_sdk_default "C:/npcap-sdk-1.17")
endif()
set(NPCAP_SDK_DIR "${npcap_sdk_default}" CACHE PATH "Npcap SDK root (contains Include/ and Lib/)")

find_path(NPCAP_INCLUDE_DIR pcap.h
    PATHS "${NPCAP_SDK_DIR}/Include" NO_DEFAULT_PATH REQUIRED)
find_library(NPCAP_WPCAP_LIBRARY wpcap
    PATHS "${NPCAP_SDK_DIR}/Lib/x64" NO_DEFAULT_PATH REQUIRED)

add_library(husmo_capture STATIC
    src/multi_capture.cpp
    src/npcap_capture.cpp
)
add_library(husmo::capture ALIAS husmo_capture)

target_include_directories(husmo_capture PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
# SYSTEM: warnings inside the SDK headers are not ours to fix.
target_include_directories(husmo_capture SYSTEM PRIVATE "${NPCAP_INCLUDE_DIR}")
target_link_libraries(husmo_capture
    PUBLIC husmo::core
    PRIVATE "${NPCAP_WPCAP_LIBRARY}" delayimp iphlpapi)
# wpcap.dll is loaded on first use from the Npcap folder (see npcap_capture.cpp),
# so executables start even when Npcap is not installed.
target_link_options(husmo_capture INTERFACE /DELAYLOAD:wpcap.dll)
husmo_set_target_options(husmo_capture)
