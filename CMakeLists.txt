cmake_minimum_required(VERSION 3.20)
project(BedrockInjector LANGUAGES CXX)

add_executable(BedrockInjector WIN32 BedrockInjector.cpp BedrockInjector.rc bedrock-injector.manifest)
target_compile_features(BedrockInjector PRIVATE cxx_std_17)
target_compile_definitions(BedrockInjector PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
# Statically linked CRT (/MT): the exe carries its own runtime, so it
# runs on a clean Windows install with nothing else to install.
# (gdiplus/shlwapi are Windows system libraries, always present.)
set_property(TARGET BedrockInjector PROPERTY
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
target_link_libraries(BedrockInjector PRIVATE shell32 comdlg32 gdiplus shlwapi)
