cmake_minimum_required(VERSION 3.24)
project(FKProbe VERSION 0.2.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Network Quick)
qt_standard_project_setup(REQUIRES 6.10)
set(VENDOR "${CMAKE_CURRENT_SOURCE_DIR}/vendor")
file(GLOB LUA_SOURCES "${VENDOR}/lua-5.4.8/src/*.c")
list(FILTER LUA_SOURCES EXCLUDE REGEX "/(lua|luac|onelua)[.]c$")
add_library(lua54 STATIC ${LUA_SOURCES})
target_include_directories(lua54 PUBLIC "${VENDOR}/lua-5.4.8/src")
if(IOS)
    # Lua's iOS port avoids the unavailable system() call in loslib.c.
    target_compile_definitions(lua54 PRIVATE LUA_USE_IOS)
    add_library(crypto STATIC IMPORTED)
    set_target_properties(crypto PROPERTIES
        IMPORTED_LOCATION "${VENDOR}/openssl-3.5.10/libcrypto.a"
        INTERFACE_INCLUDE_DIRECTORIES "${VENDOR}/openssl-3.5.10/include")
else()
    find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)
    add_library(crypto ALIAS OpenSSL::Crypto)
endif()

add_library(fktransport STATIC vendor/network/client_socket.cpp vendor/network/client_socket.h)
target_include_directories(fktransport PUBLIC "${VENDOR}")
target_precompile_headers(fktransport PRIVATE <QtCore/QtCore> <QtNetwork/QtNetwork>)
target_link_libraries(fktransport PUBLIC Qt6::Core Qt6::Network crypto)
qt_add_executable(FKProbe MACOSX_BUNDLE main.cpp Lobby.cpp Lobby.h)
if(IOS)
    enable_language(OBJCXX)
    target_sources(FKProbe PRIVATE Keychain.mm)
    set_source_files_properties(Keychain.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_target_properties(FKProbe PROPERTIES OBJCXX_STANDARD 17)
    target_link_libraries(FKProbe PRIVATE "-framework Security" "-framework Foundation")
else()
    target_sources(FKProbe PRIVATE mock.cpp)
endif()
qt_add_qml_module(FKProbe URI Lab.Probe VERSION 1.0 QML_FILES Main.qml Hall.qml)
target_link_libraries(FKProbe PRIVATE Qt6::Quick fktransport lua54)
set_target_properties(FKProbe PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.example.fkprobe"
    MACOSX_BUNDLE_BUNDLE_VERSION "3"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "0.2.1"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "org.example.fkprobe")
