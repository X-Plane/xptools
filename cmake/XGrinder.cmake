set(XGRINDER_SOURCES
    src/Utils/EndianUtils.c
    src/Utils/EndianUtils.h
    src/Utils/zip.c
    src/Utils/zip.h
    src/Utils/AssertUtils.cpp
    src/Utils/AssertUtils.h
    src/UI/XGrinderApp.cpp
    src/UI/XGrinderApp.h
    src/Utils/XUtils.cpp
    src/Utils/XUtils.h
    src/Utils/MemFileUtils.cpp
    src/Utils/MemFileUtils.h
    src/Utils/FileUtils.cpp
    src/Utils/FileUtils.h
    src/GUI/GUI_Unicode.cpp
    src/GUI/GUI_Unicode.h
    src/Utils/unzip.c
    src/Utils/unzip.h
    src/XPTools/XGrinderShell.cpp
    src/XPTools/XGrinderShell.h
    src/UI/XQtApp.qt.cpp
    src/UI/XQtApp.qt.h
    src/UI/XQtGlew.qt.cpp
    src/UI/XQtKeys.qt.cpp
    src/UI/XQtKeys.qt.h
    src/UI/XQtMenus.qt.cpp
    src/UI/XQtMenus.qt.h
    src/UI/XWin.qt.cpp
    src/UI/XWin.qt.h
    src/UI/XWinPanelStrip.qt.cpp
    src/UI/XWinPanels.qt.cpp
    src/UI/XWinTools.qt.cpp
    src/Utils/PlatformUtils.qt.cpp
)

if (APPLE)
    set(XGRINDER_SOURCES ${XGRINDER_SOURCES}
        src/Utils/PlatformUtils.mac.mm
    )
elseif(LINUX)
    set(XGRINDER_SOURCES ${XGRINDER_SOURCES}
        src/Utils/PlatformUtils.lin.cpp
    )
elseif(WIN32)
    set(XGRINDER_SOURCES ${XGRINDER_SOURCES}
        src/Utils/PlatformUtils.win.cpp
    )
endif()

if (WIN32)
    add_executable(XGrinder WIN32 ${XGRINDER_SOURCES})
else()
    add_executable(XGrinder ${XGRINDER_SOURCES})
endif()

if(MSVC)
    target_compile_options(XGrinder PRIVATE /FI ${CMAKE_SOURCE_DIR}/src/Obj/XDefs.h)
else()
    target_compile_options(XGrinder PRIVATE -include ${CMAKE_SOURCE_DIR}/src/Obj/XDefs.h)
endif()

target_compile_definitions(XGrinder PRIVATE ${BASIC_PLATFORM_DEFINES})
target_link_libraries(XGrinder PRIVATE
    ZLIB::ZLIB
)

target_include_directories(XGrinder PRIVATE
    src/GUI
    src/Utils
    src/Obj
    src/UI
)

if (APPLE)
	target_link_libraries(XGrinder PRIVATE
		${CARBON_FRAMEWORK}
		${APPKIT_FRAMEWORK}
	)
endif()

if(APPLE)
	set(icon ${CMAKE_SOURCE_DIR}/src/XPTools/XGrinder_icons.icns)
	target_sources(XGrinder PRIVATE ${icon})
	set_source_files_properties(${icon} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
	set_target_properties(XGrinder PROPERTIES
		MACOSX_BUNDLE ON
		MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/src/XPTools/XGrinder.plist
		MACOSX_BUNDLE_GUI_IDENTIFIER "com.laminar_research.XGrinder"
	)
elseif(MSVC)
	target_link_options(XGrinder PRIVATE /ENTRY:mainCRTStartup)		# main() in a program without a console
endif()
if(NOT APPLE)
	target_link_libraries(XGrinder PRIVATE GLEW::glew_s)
endif()
xpt_use_qt(XGrinder)
