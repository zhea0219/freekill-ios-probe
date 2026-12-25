cmake_minimum_required(VERSION 3.24)
project(FKProbe VERSION 0.3.2 LANGUAGES C CXX OBJCXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Network Gui GuiPrivate Widgets Qml Quick QuickControls2 Concurrent Multimedia Svg ShaderTools)
qt_standard_project_setup(REQUIRES 6.10)
set(VENDOR "${CMAKE_CURRENT_SOURCE_DIR}/vendor")
set(FK "${VENDOR}/upstream/src")
set(DEPS "${VENDOR}/ios-libs")
file(GLOB LUA_SOURCES "${VENDOR}/lua-5.4.8/src/*.c")
list(FILTER LUA_SOURCES EXCLUDE REGEX "/(lua|luac|onelua)[.]c$")
add_library(lua54 STATIC ${LUA_SOURCES})
target_include_directories(lua54 PUBLIC "${VENDOR}/lua-5.4.8/src")
target_compile_definitions(lua54 PRIVATE LUA_USE_IOS)
qt_add_executable(FKProbe MACOSX_BUNDLE Mobile.cpp Keychain.mm Audio.mm)
# Only use AVFoundation on Apple devices. The static FFmpeg plugin requires
# separate codec libraries which aren't distributed in this SDK.
qt_import_plugins(FKProbe INCLUDE_BY_TYPE multimedia Qt6::QDarwinMediaPlugin
    EXCLUDE Qt6::QFFmpegMediaPlugin)
set_source_files_properties(Keychain.mm Audio.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
set_target_properties(FKProbe PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.example.fkprobe"
    MACOSX_BUNDLE_BUNDLE_VERSION "6"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "org.example.fkprobe")
qt_add_qml_module(FKProbe URI Device.Entry VERSION 1.0 QML_FILES Launch.qml Imports.qml)
add_subdirectory(vendor/upstream/src)
target_link_libraries(FKProbe PRIVATE engine Qt6::QuickControls2 Qt6::Multimedia Qt6::Svg
    "-framework Security" "-framework Foundation" "-framework AVFoundation" "-framework CoreFoundation" "-framework SystemConfiguration")
