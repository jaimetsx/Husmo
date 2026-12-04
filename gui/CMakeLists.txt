# Qt Widgets front end. Qt is located through HUSMO_QT_DIR (cache variable),
# the QT_ROOT_DIR environment variable or the default install path below.
if(DEFINED ENV{QT_ROOT_DIR})
    set(qt_dir_default "$ENV{QT_ROOT_DIR}")
else()
    set(qt_dir_default "C:/Qt/6.12.1/msvc2022_64")
endif()
set(HUSMO_QT_DIR "${qt_dir_default}" CACHE PATH "Qt installation (contains lib/cmake/Qt6)")
list(APPEND CMAKE_PREFIX_PATH "${HUSMO_QT_DIR}")

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(husmo-gui WIN32
    src/elevation.cpp
    src/elevation.hpp
    src/main.cpp
    src/main_window.cpp
    src/main_window.hpp
)
target_link_libraries(husmo-gui PRIVATE husmo::capture Qt6::Widgets)
husmo_set_target_options(husmo-gui)

# Copies the Qt DLLs and plugins next to the executable so it runs straight
# from the build folder (double click, or the Visual Studio debugger).
find_program(HUSMO_WINDEPLOYQT windeployqt
    HINTS "${HUSMO_QT_DIR}/bin" NO_DEFAULT_PATH REQUIRED)
add_custom_command(TARGET husmo-gui POST_BUILD
    COMMAND "${HUSMO_WINDEPLOYQT}" --no-compiler-runtime --no-system-d3d-compiler
            --no-opengl-sw --verbose 0 "$<TARGET_FILE:husmo-gui>"
    COMMENT "Deploying Qt next to husmo-gui"
    VERBATIM)
