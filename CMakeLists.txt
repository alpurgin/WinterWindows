cmake_minimum_required(VERSION 3.24)
project(WinterWindows VERSION 0.2.0 LANGUAGES CXX)

add_executable(WinterWindows WIN32
    src/main.cpp
    src/App.cpp
    src/Overlay.cpp
    src/WindowTracker.cpp
    src/SceneBuilder.cpp
    src/SnowEngine.cpp
    src/DecorationEngine.cpp
    src/Settings.cpp
    src/SettingsWindow.cpp
    WinterWindows.exe.manifest
    resources/Version.rc
)

target_compile_features(WinterWindows PRIVATE cxx_std_20)
target_compile_definitions(WinterWindows PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
target_compile_options(WinterWindows PRIVATE /W4 /permissive- /EHsc /utf-8)
target_include_directories(WinterWindows PRIVATE src)
target_link_libraries(WinterWindows PRIVATE
    d2d1
    d3d11
    dxgi
    dcomp
    dwmapi
    shell32
    shcore
    user32
    gdi32
    ole32
)

set_property(TARGET WinterWindows PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
