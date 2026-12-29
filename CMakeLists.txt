cmake_minimum_required(VERSION 3.22)
project(droid4linux VERSION 0.2.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 Network Concurrent Gui)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb xcb-shape)
qt_standard_project_setup(REQUIRES 6.8)

add_library(droid_core STATIC
    src/core/HardwareProbe.cpp
    src/core/MachineStore.cpp
    src/core/VirtualDisk.cpp
    src/core/QemuLauncher.cpp
    src/core/PlayerInput.cpp
    src/core/QmpClient.cpp
    src/core/Theme.cpp
)
target_include_directories(droid_core PUBLIC src/core)
target_link_libraries(droid_core PUBLIC Qt6::Network Qt6::Concurrent Qt6::Gui)
target_compile_options(droid_core PRIVATE -Wall -Wextra -Wpedantic)

qt_add_executable(droid4linux src/main.cpp src/core/SessionHub.h src/core/VmManager.cpp src/core/SdlWindow.cpp)
target_link_libraries(droid4linux PRIVATE droid_core Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent PkgConfig::XCB)
target_compile_options(droid4linux PRIVATE -Wall -Wextra -Wpedantic)
qt_add_resources(droid4linux ui PREFIX "/" BASE src/ui FILES src/ui/Main.qml src/ui/Player.qml src/ui/MachineEditor.qml src/ui/ActionButton.qml src/ui/DeviceIcon.qml)
set_source_files_properties("icons/box icon.png" PROPERTIES QT_RESOURCE_ALIAS "icons/box.png")
qt_add_resources(droid4linux icons PREFIX "/" FILES icons/icon.png "icons/box icon.png")
install(TARGETS droid4linux RUNTIME DESTINATION bin)

find_package(Qt6 6.8 REQUIRED COMPONENTS LinguistTools)
qt_add_translations(droid4linux TS_FILES i18n/pt.ts RESOURCE_PREFIX "/i18n")

include(CTest)
if(BUILD_TESTING)
    foreach(language IN ITEMS pt_BR pt_PT en_US fr_FR)
        add_test(NAME language_${language} COMMAND droid4linux --help)
        if(language MATCHES "^pt_")
            set(description "Abrir as instâncias")
        else()
            set(description "Open the instance manager")
        endif()
        set_tests_properties(language_${language} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;LANGUAGE=${language};LC_ALL=${language}.UTF-8"
            PASS_REGULAR_EXPRESSION "${description}")
    endforeach()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(core_tests tests/CoreTests.cpp)
    target_link_libraries(core_tests PRIVATE droid_core Qt6::Test)
    add_test(NAME core COMMAND core_tests)
    qt_add_executable(input_tests tests/InputTests.cpp)
    target_link_libraries(input_tests PRIVATE droid_core Qt6::Test)
    add_test(NAME player_input COMMAND input_tests)
    set_tests_properties(player_input PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME interface COMMAND droid4linux --smoke-test)
    set_tests_properties(interface PROPERTIES TIMEOUT 15 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
