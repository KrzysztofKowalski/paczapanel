cmake_minimum_required(VERSION 3.20)
project(paczapanel VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O2")

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Concurrent)
find_package(PkgConfig REQUIRED)
pkg_check_modules(HIDAPI REQUIRED IMPORTED_TARGET hidapi-hidraw)

add_executable(paczapanel
    src/main.cpp
    src/cli.cpp
    src/hid_util.cpp
    src/realtek_hid.cpp
    src/monitor_ddc.cpp
    src/monitor_cache.cpp
    src/rgb_ite8595.cpp
    src/rgb_aura.cpp
    src/gui/mainwindow.cpp
    src/gui/display_tab.cpp
    src/gui/monitor_rgb_tab.cpp
    src/gui/case_rgb_tab.cpp
    src/gui/gaming_tab.cpp
)

target_include_directories(paczapanel PRIVATE src)

target_link_libraries(paczapanel PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Concurrent
    PkgConfig::HIDAPI
)

install(TARGETS paczapanel RUNTIME DESTINATION bin)
