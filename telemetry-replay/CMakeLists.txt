cmake_minimum_required(VERSION 3.16)

project(TelemetryReplay LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(telemetry
    src/main.cpp
    src/telemetry/LogParser.cpp
    src/gui/MainWindow.cpp
)

# macOS uses the bundle identifier to present the native file picker.
set_target_properties(telemetry PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.uw-midsun.telemetry-replay"
)

target_link_libraries(telemetry PRIVATE Qt6::Widgets)

set(system_dbc "${CMAKE_CURRENT_SOURCE_DIR}/../can/tools/system_dbc.dbc")
set_source_files_properties("${system_dbc}" PROPERTIES QT_RESOURCE_ALIAS "assets/system_dbc.dbc")

qt_add_resources(telemetry "replay_assets"
    PREFIX "/"
    FILES "${system_dbc}" assets/replay_extra.dbc assets/team-logo.png
)
