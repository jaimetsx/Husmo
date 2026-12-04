# Compiler settings shared by all husmo targets.

if(HUSMO_ENABLE_ASAN)
    if(NOT MSVC)
        message(FATAL_ERROR "HUSMO_ENABLE_ASAN is only wired up for MSVC")
    endif()
    # ASan must cover every translation unit (GoogleTest included), otherwise
    # the standard library containers annotations do not match at link time.
    add_compile_options(/fsanitize=address)
    # /RTC and incremental linking are incompatible with ASan.
    foreach(flags_var CMAKE_CXX_FLAGS_DEBUG CMAKE_CXX_FLAGS_RELWITHDEBINFO)
        string(REGEX REPLACE "/RTC[1csu]+" "" ${flags_var} "${${flags_var}}")
    endforeach()
    foreach(flags_var CMAKE_EXE_LINKER_FLAGS_DEBUG CMAKE_SHARED_LINKER_FLAGS_DEBUG)
        string(REPLACE "/INCREMENTAL" "/INCREMENTAL:NO" ${flags_var} "${${flags_var}}")
    endforeach()
endif()

# Strict warnings for code we own. Third-party code (GoogleTest) is left alone.
function(husmo_set_target_options target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 /WX /permissive- /utf-8 /Zc:__cplusplus)
        target_compile_definitions(${target} PRIVATE
            NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Werror)
    endif()
endfunction()
