cmake_minimum_required(VERSION 4.4)
project(mqbar C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED xcb alsa)

include_directories(inc/)
add_executable(mqbar src/main.c
        inc/main.h
        src/modules.c
        inc/modules.h)

target_include_directories(mqbar PRIVATE ${DEPS_INCLUDE_DIRS})
target_link_libraries(mqbar PRIVATE ${DEPS_LIBRARIES})

target_compile_options(mqbar PRIVATE
        -Wall -Wextra $<$<CONFIG:Release>:-march=native -flto>
)
target_link_options(mqbar PRIVATE
        $<$<CONFIG:Release>:-flto>
)

include(GNUInstallDirs)
install(TARGETS mqbar RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})