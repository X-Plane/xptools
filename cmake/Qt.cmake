# Qt toolkit, linked statically.
#
# xpt_use_qt(<target>) puts a target on Qt: links it and compiles the plugin imports in.

find_package(Qt6 REQUIRED)

# The Conan recipe declares no targets for some of the plugins that src/UI/XQtPlugins.qt.cpp imports. Link those by
# file. The package also has a <plugin>_init object for each; it only repeats Q_IMPORT_PLUGIN, so leave it out.
if(LINUX)
	set(QT_PLUGIN_FILES
		platforms/libqwayland.a
		wayland-shell-integration/libxdg-shell.a
		wayland-graphics-integration-client/libqt-plugin-wayland-egl.a
		wayland-decoration-client/libbradient.a
		xcbglintegrations/libqxcb-egl-integration.a
		platforminputcontexts/libcomposeplatforminputcontextplugin.a
		platformthemes/libqxdgdesktopportal.a
	)
	set(QT_PLUGIN_TARGETS
		Qt6::QXcbIntegrationPlugin
		Qt6::XcbQpaPrivate
		Qt6::WaylandClient
		Qt6::DBus
		wayland::wayland-cursor
		wayland::wayland-egl
		egl::egl
	)
elseif(APPLE)
	set(QT_PLUGIN_FILES styles/libqmacstyle.a)
	set(QT_PLUGIN_TARGETS Qt6::QCocoaIntegrationPlugin)
elseif(WIN32)
	set(QT_PLUGIN_FILES)
	set(QT_PLUGIN_TARGETS Qt6::QWindowsIntegrationPlugin Qt6::QModernWindowsStylePlugin)
endif()

string(TOUPPER "${CMAKE_BUILD_TYPE}" QT_CONFIG)
if(QT_PLUGIN_FILES AND NOT qt_PACKAGE_FOLDER_${QT_CONFIG})
	message(FATAL_ERROR "No Qt package for CMAKE_BUILD_TYPE '${CMAKE_BUILD_TYPE}'. Configure with cmake.sh.")
endif()
list(TRANSFORM QT_PLUGIN_FILES PREPEND "${qt_PACKAGE_FOLDER_${QT_CONFIG}}/plugins/")

function(xpt_use_qt target)
	target_sources(${target} PRIVATE ${CMAKE_SOURCE_DIR}/src/UI/XQtPlugins.qt.cpp)
	target_link_libraries(${target} PRIVATE
		${QT_PLUGIN_FILES}
		${QT_PLUGIN_TARGETS}
		Qt6::OpenGLWidgets
		Qt6::OpenGL
		Qt6::Widgets
		Qt6::Gui
		Qt6::Core
		opengl::opengl
	)
	# For private/qkeymapper_p.h, private/qdialog_p.h, qpa/qplatformwindow.h and qpa/qwindowsysteminterface.h. Only headers: the code is in Qt6::Gui and Qt6::Widgets.
	foreach(module QtCore QtGui QtWidgets)
		set(dir "${qt_PACKAGE_FOLDER_${QT_CONFIG}}/include/${module}/${Qt6_VERSION_STRING}")
		target_include_directories(${target} SYSTEM PRIVATE "${dir}" "${dir}/${module}")
	endforeach()
	if(LINUX)
		target_compile_options(${target} PRIVATE -fPIC)		# Qt's headers insist on it, -fPIE is not enough
		# Conan's xorg package names every X11 library there is; need only those really used.
		target_link_options(${target} PRIVATE -Wl,--as-needed)
		# So that src/UI/XQtPlugins.qt.cpp can correct a mistake of Qt on X11
		target_link_options(${target} PRIVATE -Wl,--wrap=eglGetProcAddress)
	elseif(MSVC)
		# Windows shuts DLLs down in reverse load order. Imported by a static Qt, UIAutomationCore loads before OLEAUT32 and
		# then still uses it when it is gone. That ends the process at once, before the C library writes what stdout and
		# other open files still hold. Loaded on first use, UIAutomationCore goes first.
		target_link_options(${target} PRIVATE /DELAYLOAD:UIAutomationCore.dll)
		target_link_libraries(${target} PRIVATE delayimp)
	endif()
	# For scripts/list_linked_licenses.py
	set(link_map "${CMAKE_BINARY_DIR}/${target}.map")
	if(MSVC)
		target_link_options(${target} PRIVATE "/MAP:${link_map}")
	elseif(APPLE)
		target_link_options(${target} PRIVATE "-Wl,-map,${link_map}")
	else()
		target_link_options(${target} PRIVATE "-Wl,-Map,${link_map}")
	endif()
	set_target_properties(${target} PROPERTIES
		# No path into the Conan cache: the program must load the system's libwayland-client, as the GL driver does.
		SKIP_BUILD_RPATH ON
	)
endfunction()

add_executable(QtProbe test/qt/QtProbe.cpp)
target_compile_definitions(QtProbe PRIVATE ${BASIC_PLATFORM_DEFINES})
xpt_use_qt(QtProbe)

# Tests of the platform layer without WED. Every test/qt/test_*.cpp registers its own test class.
add_executable(XWinQtTest
	test/qt/XWinQtTest.cpp
	test/qt/XWinQtTest.h
	test/qt/ActiveWindow.h
	test/qt/NeedPopups.h
	test/qt/NestedLoop.h
	test/qt/test_app.cpp
	test/qt/test_xwin.cpp
	test/qt/test_xwingl.cpp
	test/qt/test_keys.cpp
	test/qt/test_menus.cpp
	test/qt/test_dialogs.cpp
	test/qt/test_pixelscale.cpp
	test/qt/test_services.cpp
	test/qt/test_portal.cpp
	test/qt/test_tools.cpp
	src/GUI/GUI_Clipboard.qt.cpp
	src/GUI/GUI_Clipboard.h
	src/GUI/GUI_Destroyable.cpp
	src/GUI/GUI_Destroyable.h
	src/GUI/GUI_Timer.qt.cpp
	src/GUI/GUI_Timer.h
	src/GUI/GUI_PixelScale.cpp
	src/GUI/GUI_PixelScale.h
	src/UI/XMenuModel.h
	src/UI/XQtApp.qt.cpp
	src/UI/XQtApp.qt.h
	src/UI/XQtGlew.qt.cpp
	src/UI/XQtKeys.qt.cpp
	src/UI/XQtKeys.qt.h
	src/UI/XQtMenus.qt.cpp
	src/UI/XQtMenus.qt.h
	src/UI/XWin.qt.cpp
	src/UI/XWin.qt.h
	src/UI/XWinGL.qt.cpp
	src/UI/XWinPanelStrip.qt.cpp
	src/UI/XWinPanels.qt.cpp
	src/UI/XWinQtCanvas.qt.h
	src/UI/XWinTools.qt.cpp
	src/Utils/AssertUtils.cpp
	src/Utils/AssertUtils.h
	src/Utils/PlatformUtils.qt.cpp
)
# WED=1 as in WED itself, so that LOG_MSG works
target_compile_definitions(XWinQtTest PRIVATE ${BASIC_PLATFORM_DEFINES} WED=1)
if(MSVC)
	target_compile_options(XWinQtTest PRIVATE /FI ${CMAKE_SOURCE_DIR}/src/Obj/XDefs.h)
else()
	target_compile_options(XWinQtTest PRIVATE -include ${CMAKE_SOURCE_DIR}/src/Obj/XDefs.h)
endif()
target_include_directories(XWinQtTest PRIVATE src/UI src/GUI src/Obj src/Utils)
target_link_libraries(XWinQtTest PRIVATE Qt6::Test)
if(APPLE)
	target_sources(XWinQtTest PRIVATE src/Utils/PlatformUtils.mac.mm)
else()
	target_link_libraries(XWinQtTest PRIVATE GLEW::glew_s)
endif()
xpt_use_qt(XWinQtTest)
set_target_properties(XWinQtTest PROPERTIES AUTOMOC ON)
if(UNIX AND NOT APPLE)
	set_target_properties(XWinQtTest PROPERTIES ENABLE_EXPORTS ON)		# names in the stack that a test prints when it hangs
endif()
add_test(NAME XWinQtTest COMMAND XWinQtTest)
set_tests_properties(XWinQtTest PROPERTIES TIMEOUT 500)		# with room for tests that hang, see WatchForHangs
