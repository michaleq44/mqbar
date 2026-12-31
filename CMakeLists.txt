cmake_minimum_required(VERSION 4.4)
project(mqbar C)

option(WITH_ALSA "Enable ALSA volume listener" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED xcb)

set(SOURCES
    src/main.c
    src/modules.c
)

add_executable(mqbar ${SOURCES})
target_include_directories(mqbar PRIVATE inc ${XCB_INCLUDE_DIRS})
target_link_libraries(mqbar PRIVATE ${XCB_LIBRARIES})

if(WITH_ALSA)
    pkg_check_modules(ALSA REQUIRED alsa)
    target_sources(mqbar PRIVATE src/vol.c)
    target_include_directories(mqbar PRIVATE ${ALSA_INCLUDE_DIRS})
    target_link_libraries(mqbar PRIVATE ${ALSA_LIBRARIES})
    target_compile_definitions(mqbar PRIVATE WITH_ALSA)
endif()

target_compile_options(mqbar PRIVATE
        -Wall -Wextra $<$<CONFIG:Release>:-march=native -flto>
)
target_link_options(mqbar PRIVATE
        $<$<CONFIG:Release>:-flto>
)

include(GNUInstallDirs)
install(TARGETS mqbar RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})