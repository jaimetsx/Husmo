# Argument parsing and messages, kept apart from main.cpp so they can be tested.
add_library(husmo_cli_support STATIC
    src/command_line.cpp
    src/messages.cpp
)
target_include_directories(husmo_cli_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(husmo_cli_support PUBLIC husmo::core)
husmo_set_target_options(husmo_cli_support)

add_executable(husmo-cli src/main.cpp)
target_link_libraries(husmo-cli PRIVATE husmo_cli_support husmo::capture)
husmo_set_target_options(husmo-cli)
