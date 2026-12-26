cmake_minimum_required(VERSION 3.14)
project(DulcianaOS VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra)

# Everything ends up in one folder: DulcianaOS looks for dulciana-worker there
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})

find_package(Qt5 5.15 REQUIRED COMPONENTS Core Widgets)
find_package(Threads REQUIRED)

# ---- Kernel: only QtCore, so it cannot depend on windows ----
add_library(dulciana_kernel STATIC
    kernel/program.h
    kernel/pcb.h                 kernel/pcb.cpp
    kernel/process_manager.h     kernel/process_manager.cpp
    kernel/scheduler.h           kernel/scheduler.cpp
    kernel/memory_manager.h      kernel/memory_manager.cpp
    kernel/sync_manager.h        kernel/sync_manager.cpp
    kernel/deadlock_detector.h   kernel/deadlock_detector.cpp
    kernel/system_logger.h       kernel/system_logger.cpp
    kernel/interrupt_handler.h   kernel/interrupt_handler.cpp
    kernel/resource_allocator.h  kernel/resource_allocator.cpp
    kernel/filesystem.h          kernel/filesystem.cpp
    kernel/file_job.h            kernel/file_job.cpp
    kernel/host_process.h        kernel/host_process.cpp
    kernel/kernel.h              kernel/kernel.cpp
)
target_include_directories(dulciana_kernel PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(dulciana_kernel PUBLIC Qt5::Core Threads::Threads)

# ---- The program every simulated process execs (no Qt) ----
add_executable(dulciana-worker kernel/worker_main.cpp kernel/file_job.cpp kernel/file_job.h kernel/host_process.h)
target_include_directories(dulciana-worker PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(dulciana-worker PRIVATE Threads::Threads)
set_target_properties(dulciana-worker PROPERTIES AUTOMOC OFF)

# ---- Desktop and applications ----
add_library(dulciana_gui STATIC
    gui/theme.h               gui/theme.cpp
    gui/wallpaper.h
    gui/boot_screen.h         gui/boot_screen.cpp
    gui/desktop.h             gui/desktop.cpp
    gui/taskbar.h             gui/taskbar.cpp
    gui/app_window.h          gui/app_window.cpp
    gui/charts.h              gui/charts.cpp
    apps/os_app.h             apps/os_app.cpp
    apps/document_app.h       apps/document_app.cpp
    apps/file_app.h           apps/file_app.cpp
    apps/calculator_app.h     apps/calculator_app.cpp
    apps/notepad_app.h        apps/notepad_app.cpp
    apps/clock_app.h          apps/clock_app.cpp
    apps/file_creator_app.h   apps/file_creator_app.cpp
    apps/file_deleter_app.h   apps/file_deleter_app.cpp
    apps/file_info_app.h      apps/file_info_app.cpp
    apps/copy_file_app.h      apps/copy_file_app.cpp
    apps/move_file_app.h      apps/move_file_app.cpp
    apps/snake_game_app.h     apps/snake_game_app.cpp
    apps/music_player_app.h   apps/music_player_app.cpp
    apps/alarm_app.h          apps/alarm_app.cpp
    apps/system_monitor_app.h apps/system_monitor_app.cpp
    apps/text_editor_app.h    apps/text_editor_app.cpp
    apps/random_gen_app.h     apps/random_gen_app.cpp
    apps/task_manager_app.h   apps/task_manager_app.cpp
    apps/kernel_lab_app.h     apps/kernel_lab_app.cpp
)
target_link_libraries(dulciana_gui PUBLIC dulciana_kernel Qt5::Widgets)

add_executable(DulcianaOS main.cpp)
target_link_libraries(DulcianaOS PRIVATE dulciana_gui)
add_dependencies(DulcianaOS dulciana-worker)

# ---- Tests: ./build.sh --test ----
enable_testing()
find_package(Qt5 COMPONENTS Test QUIET)
if(Qt5Test_FOUND)
    add_executable(kernel_tests tests/kernel_tests.cpp)
    target_link_libraries(kernel_tests PRIVATE dulciana_kernel Qt5::Test)
    add_dependencies(kernel_tests dulciana-worker)
    add_test(NAME kernel_tests COMMAND kernel_tests)

    add_executable(gui_tests tests/gui_tests.cpp)
    target_link_libraries(gui_tests PRIVATE dulciana_gui Qt5::Test)
    add_test(NAME gui_tests COMMAND gui_tests)
endif()

# Prints CPU shares, the effect of the time quantum, and memory use
add_executable(measurements tests/measurements.cpp)
target_link_libraries(measurements PRIVATE dulciana_kernel)
