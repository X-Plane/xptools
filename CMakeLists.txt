cmake_minimum_required(VERSION 3.10)
cmake_policy(SET CMP0091 NEW) # Required by conan 2

# Which UI toolkit the GUI tools are built on
set(WED_TOOLKIT "native" CACHE STRING "UI toolkit: native (Cocoa, Win32, FLTK) or qt")
set_property(CACHE WED_TOOLKIT PROPERTY STRINGS native qt)
if(NOT WED_TOOLKIT MATCHES "^(native|qt)$")
    message(FATAL_ERROR "WED_TOOLKIT must be native or qt, not '${WED_TOOLKIT}'")
endif()

if(APPLE)
    if(WED_TOOLKIT STREQUAL "qt")
        set(MIN_MACOS "14.4")       # as the prebuilt Qt; keep equal to conan/profiles/qt-macos
    else()
        set(MIN_MACOS "10.15")
    endif()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "${MIN_MACOS}" CACHE STRING
    "Minimum macOS deployment version")
endif()

project(xptools)

if (APPLE)
	if("${CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL "")
		message(FATAL_ERROR "CMAKE_OSX_DEPLOYMENT_TARGET is empty. The apps state it as the oldest macOS they run on; set it, e.g. -DCMAKE_OSX_DEPLOYMENT_TARGET=${MIN_MACOS}")
	endif()
	include(cmake/mac.cmake)
endif()

# Set C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 1 in targets that call xpt_use_qt(), 0 in all others
add_compile_definitions(TOOLKIT_QT=$<BOOL:$<TARGET_PROPERTY:XPT_USE_QT>>)

find_package(expat REQUIRED)
find_package(proj REQUIRED)
find_package(freetype REQUIRED)
find_package(ZLIB REQUIRED)
find_package(PNG REQUIRED)
find_package(TIFF REQUIRED)
find_package(geotiff REQUIRED)
find_package(JPEG REQUIRED)
find_package(libsquish REQUIRED)
find_package(shapelib REQUIRED)
find_package(CURL REQUIRED)
find_package(opengl_system REQUIRED)
find_package(glew REQUIRED)
find_package(jsoncpp REQUIRED)
find_package(httplib REQUIRED)

if (APPLE)
	find_library(CARBON_FRAMEWORK Carbon REQUIRED)
	find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
elseif(LINUX)
    find_package(glu REQUIRED)
    if(WED_TOOLKIT STREQUAL "native")
        find_package(fltk REQUIRED)
    endif()
    find_package(egl REQUIRED)
endif()

if(WIN32)
    set(BASIC_PLATFORM_DEFINES
        LIN=0
        IBM=1
        APL=0
    )
elseif(APPLE)
    set(BASIC_PLATFORM_DEFINES
        LIN=0
        IBM=0
        APL=1
        _LIBCPP_ENABLE_CXX17_REMOVED_UNARY_BINARY_FUNCTION=1
    )
elseif(UNIX)
    set(BASIC_PLATFORM_DEFINES
        LIN=1
        IBM=0
        APL=0
        _LIBCPP_ENABLE_CXX17_REMOVED_UNARY_BINARY_FUNCTION=1
    )
endif()

# Build-type specific definitions
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	set(BASIC_PLATFORM_DEFINES "${BASIC_PLATFORM_DEFINES};DEV=1;BIG=0;LIL=1")
else()
	set(BASIC_PLATFORM_DEFINES "${BASIC_PLATFORM_DEFINES};DEV=0;BIG=0;LIL=1")
endif()

if(WED_TOOLKIT STREQUAL "qt")
	enable_testing()
	include(cmake/Qt.cmake)
endif()
include(cmake/DDSTool.cmake)
include(cmake/DSFTool.cmake)
include(cmake/ObjView.cmake)
include(cmake/WED.cmake)
include(cmake/XGrinder.cmake)
include(cmake/OneOffs.cmake)

source_group(TREE "${PROJECT_SOURCE_DIR}")
