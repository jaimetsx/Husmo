# Qt Widgets front end. Qt is located through HUSMO_QT_DIR (cache variable),
# the QT_ROOT_DIR environment variable or the default install path below.
if(DEFINED ENV{QT_ROOT_DIR})
    set(qt_dir_default "$ENV{QT_ROOT_DIR}")
else()
    set(qt_dir_default "C:/Qt/6.12.1/msvc2022_64")
endif()
set(HUSMO_QT_DIR "${qt_dir_default}" CACHE PATH "Qt installation (contains lib/cmake/Qt6)")
list(APPEND CMAKE_PREFIX_PATH "${HUSMO_QT_DIR}")

find_package(Qt6 6.7 REQUIRED COMPONENTS Widgets Svg LinguistTools)
qt_standard_project_setup()

# Copies the Qt DLLs and plugins next to an executable so it runs straight
# from the build folder (double click, the Visual Studio debugger or ctest).
find_program(HUSMO_WINDEPLOYQT windeployqt
    HINTS "${HUSMO_QT_DIR}/bin" NO_DEFAULT_PATH REQUIRED)
function(husmo_deploy_qt target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${HUSMO_WINDEPLOYQT}" --no-compiler-runtime --no-system-d3d-compiler
                --no-opengl-sw --verbose 0 "$<TARGET_FILE:${target}>"
        COMMENT "Deploying Qt next to ${target}"
        VERBATIM)
endfunction()

# Everything that does not need widgets, so it can be tested without a window.
qt_add_library(husmo_gui_model STATIC
    src/elapsed_time.cpp
    src/elapsed_time.hpp
    src/packet_detail_model.cpp
    src/packet_detail_model.hpp
    src/packet_table_model.cpp
    src/packet_table_model.hpp
    src/protocol_style.cpp
    src/protocol_style.hpp
)
target_include_directories(husmo_gui_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(husmo_gui_model PUBLIC husmo::core Qt6::Core Qt6::Gui)
husmo_set_target_options(husmo_gui_model)

qt_add_executable(husmo-gui WIN32
    src/capture_worker.cpp
    src/capture_worker.hpp
    src/detail_delegate.cpp
    src/detail_delegate.hpp
    src/elevation.cpp
    src/elevation.hpp
    src/filter_bar.cpp
    src/filter_bar.hpp
    src/hex_view.cpp
    src/hex_view.hpp
    src/icons.cpp
    src/icons.hpp
    src/language.cpp
    src/language.hpp
    src/main.cpp
    src/main_window.cpp
    src/main_window.hpp
    src/start_page.cpp
    src/start_page.hpp
    src/theme.cpp
    src/theme.hpp
)
target_link_libraries(husmo-gui PRIVATE husmo_gui_model husmo::capture Qt6::Widgets Qt6::Svg)

# husmo's own icons, drawn by src/icons.cpp with Qt SVG (check.svg is used
# by the style sheet in src/theme.cpp).
qt_add_resources(husmo-gui icons
    PREFIX /icons
    BASE icons
    FILES
        icons/check.svg
        icons/clear.svg
        icons/filter.svg
        icons/husmo.svg
        icons/interfaces.svg
        icons/layer.svg
        icons/refresh.svg
        icons/start.svg
        icons/stop.svg
)
husmo_set_target_options(husmo-gui)
husmo_deploy_qt(husmo-gui)

# Spanish translation of the interface. English is the source language.
# `cmake --build --preset <preset> --target update_translations` refreshes the
# .ts file from the tr() calls; edit it with Qt Linguist. The compiled .qm is
# embedded in the executable under :/i18n.
qt_add_translations(
    TARGETS husmo-gui
    SOURCE_TARGETS husmo-gui husmo_gui_model
    TS_FILES translations/husmo_es.ts
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none)
