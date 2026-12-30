cmake_minimum_required(VERSION 3.16)
project(fella VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

set(FELLA_SOURCES
    src/config.h
    src/config.cpp
    src/logging.h
    src/logging.cpp
    src/assets.h
    src/assets.cpp
    src/pet_window.h
    src/pet_window.cpp
    src/app.h
    src/app.cpp
    src/behavior/perimeter.h
    src/behavior/perimeter.cpp
    src/behavior/policy.h
    src/behavior/policy.cpp
    src/behavior/clicks.h
    src/behavior/clicks.cpp
    src/behavior/mood.h
    src/behavior/mood.cpp
    src/behavior/wander.h
    src/behavior/wander.cpp
    src/tracking/base.h
    src/tracking/base.cpp
    src/tracking/process_name.h
    src/tracking/process_name.cpp
    src/tracking/win32_tracker.h
    src/tracking/win32_tracker.cpp
    src/tracking/x11_tracker.h
    src/tracking/x11_tracker.cpp
    src/tracking/tracker_factory.h
    src/tracking/tracker_factory.cpp
    src/ui/settings_dialog.h
    src/ui/settings_dialog.cpp
)

# OBJECT library so the Qt resource initializer is always linked into executables
# (a plain static archive would drop the unreferenced initializer member).
add_library(fella_resources OBJECT resources/fella.qrc)
target_link_libraries(fella_resources PRIVATE Qt6::Core)

add_library(fella_resource_objects INTERFACE)
target_sources(fella_resource_objects INTERFACE $<TARGET_OBJECTS:fella_resources>)
target_link_libraries(fella_resource_objects INTERFACE Qt6::Core)

add_library(fella_core STATIC ${FELLA_SOURCES})
target_include_directories(fella_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(fella_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)

if(WIN32)
    target_link_libraries(fella_core PUBLIC user32 psapi)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(X11 REQUIRED)
    target_link_libraries(fella_core PUBLIC X11::X11)
endif()

qt_add_executable(fella src/main.cpp)
target_link_libraries(fella PRIVATE fella_core fella_resource_objects)

if(WIN32)
    set_target_properties(fella PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(fella PRIVATE packaging/fella.rc)
elseif(APPLE)
    set_target_properties(fella PROPERTIES MACOSX_BUNDLE TRUE)
endif()

include(GNUInstallDirs)
install(TARGETS fella
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(WIN32)
    install(FILES packaging/fella.ico DESTINATION ${CMAKE_INSTALL_BINDIR})
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(FILES packaging/fella.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/fella.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/32x32/apps)
endif()

if(WIN32 AND Qt6_VERSION VERSION_GREATER_EQUAL 6.3)
    # Bundle Qt runtime DLLs/plugins on Windows; Linux uses distro Qt packages.
    qt_generate_deploy_app_script(
        TARGET fella
        OUTPUT_SCRIPT qt_deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
        DEPLOY_TOOL_OPTIONS --compiler-runtime
    )
    install(SCRIPT ${qt_deploy_script})

    # windeployqt can miss MinGW/toolchain DLLs when Qt and the compiler are in
    # different prefixes or PATH is unset during install; resolve the full PE
    # dependency graph and copy anything still missing into the install bin dir.
    get_target_property(_qt_core_loc Qt6::Core IMPORTED_LOCATION_RELEASE)
    if(NOT _qt_core_loc)
        get_target_property(_qt_core_loc Qt6::Core IMPORTED_LOCATION)
    endif()
    set(FELLA_QT_SEARCH_DIRS "")
    if(_qt_core_loc)
        get_filename_component(_qt_core_bin "${_qt_core_loc}" DIRECTORY)
        list(APPEND FELLA_QT_SEARCH_DIRS "${_qt_core_bin}")
    endif()
    get_filename_component(_qt_cmake_bin "${Qt6Core_DIR}/../../../bin" ABSOLUTE)
    if(EXISTS "${_qt_cmake_bin}")
        list(APPEND FELLA_QT_SEARCH_DIRS "${_qt_cmake_bin}")
    endif()
    list(REMOVE_DUPLICATES FELLA_QT_SEARCH_DIRS)
    string(REPLACE ";" "|" FELLA_QT_SEARCH_DIRS_ESC "${FELLA_QT_SEARCH_DIRS}")

    get_filename_component(FELLA_COMPILER_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(FELLA_OBJDUMP "")
    if(MINGW)
        find_program(FELLA_OBJDUMP NAMES objdump
            HINTS "${FELLA_COMPILER_BIN_DIR}" NO_DEFAULT_PATH)
    endif()
    set(FELLA_INSTALL_BINDIR "${CMAKE_INSTALL_BINDIR}")
    configure_file(
        packaging/windows_deploy.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/windows_deploy.cmake"
        @ONLY
    )
    install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/windows_deploy.cmake")
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
