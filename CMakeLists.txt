cmake_minimum_required(VERSION 3.22)
project(droid4linux VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 Network Concurrent)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)
qt_standard_project_setup(REQUIRES 6.8)

add_library(droid_core STATIC
    src/core/HardwareProbe.cpp
    src/core/QemuLauncher.cpp
    src/core/QmpClient.cpp
)
target_include_directories(droid_core PUBLIC src/core)
target_link_libraries(droid_core PUBLIC Qt6::Network)
target_compile_options(droid_core PRIVATE -Wall -Wextra -Wpedantic)

qt_add_executable(droid4linux src/main.cpp src/core/VmManager.cpp src/core/SdlWindow.cpp)
target_link_libraries(droid4linux PRIVATE droid_core Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent PkgConfig::XCB)
target_compile_options(droid4linux PRIVATE -Wall -Wextra -Wpedantic)
qt_add_resources(droid4linux ui PREFIX "/" BASE src/ui FILES src/ui/Main.qml)
install(TARGETS droid4linux RUNTIME DESTINATION bin)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(core_tests tests/CoreTests.cpp)
    target_link_libraries(core_tests PRIVATE droid_core Qt6::Test)
    add_test(NAME core COMMAND core_tests)
    add_test(NAME interface COMMAND droid4linux --smoke-test)
    set_tests_properties(interface PROPERTIES TIMEOUT 15 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
