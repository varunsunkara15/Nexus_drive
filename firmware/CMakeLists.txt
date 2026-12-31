cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME nexus_drive)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    Core/Src/nexus_status_led.c
    Core/Src/nexus_fault.c
    Core/Src/nexus_can.c
    Core/Src/nexus_pwm.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Board option: DRIVE (default) or NUCLEO (NUCLEO-G474RE test build,
# 24 MHz crystal, see Core/Src/nexus_board_nucleo.c)
set(NEXUS_BOARD "DRIVE" CACHE STRING "Target board: DRIVE or NUCLEO")
set_property(CACHE NEXUS_BOARD PROPERTY STRINGS DRIVE NUCLEO)
message("Nexus board: " ${NEXUS_BOARD})
if(NEXUS_BOARD STREQUAL "NUCLEO")
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE Core/Src/nexus_board_nucleo.c)
    target_compile_definitions(stm32cubemx INTERFACE NEXUS_BOARD_NUCLEO HSE_VALUE=24000000UL)
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE -Wl,--wrap=HAL_RCC_OscConfig)
endif()

# CAN mode (firmware step 2, see Core/Inc/nexus_can.h):
#   NORMAL        - the real bus: transceiver awake, frames go out
#   LOOPBACK_INT  - frames stay inside the chip, transceiver in standby.
#                   Needs no transceiver, no second node, no termination,
#                   and cannot disturb a live bus. The NUCLEO default.
#   LOOPBACK_EXT  - real bits on the wire, own frames received back.
#                   For checking bit time and sample point on a scope.
#                   Needs a transceiver; never on a live bus.
# A loopback build also compiles the probe that sends test traffic and
# shows the result on the status LED.
if(NEXUS_BOARD STREQUAL "NUCLEO")
    set(NEXUS_CAN_MODE_DEFAULT "LOOPBACK_INT")
else()
    set(NEXUS_CAN_MODE_DEFAULT "NORMAL")
endif()
set(NEXUS_CAN_MODE "${NEXUS_CAN_MODE_DEFAULT}" CACHE STRING "CAN mode: NORMAL, LOOPBACK_INT or LOOPBACK_EXT")
set_property(CACHE NEXUS_CAN_MODE PROPERTY STRINGS NORMAL LOOPBACK_INT LOOPBACK_EXT)
message("Nexus CAN mode: " ${NEXUS_CAN_MODE})
if(NEXUS_CAN_MODE STREQUAL "LOOPBACK_INT")
    set(NEXUS_CAN_BUILD_MODE 1)
elseif(NEXUS_CAN_MODE STREQUAL "LOOPBACK_EXT")
    set(NEXUS_CAN_BUILD_MODE 2)
elseif(NEXUS_CAN_MODE STREQUAL "NORMAL")
    set(NEXUS_CAN_BUILD_MODE 0)
else()
    message(FATAL_ERROR "NEXUS_CAN_MODE must be NORMAL, LOOPBACK_INT or LOOPBACK_EXT")
endif()
target_compile_definitions(stm32cubemx INTERFACE NEXUS_CAN_BUILD_MODE=${NEXUS_CAN_BUILD_MODE})
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE NEXUS_CAN_BUILD_MODE=${NEXUS_CAN_BUILD_MODE})
if(NOT NEXUS_CAN_BUILD_MODE EQUAL 0)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE Core/Src/nexus_can_probe.c)
endif()

# PWM bring-up demo (firmware step 7, see Core/Inc/nexus_pwm_demo.h).
# It ENABLES THE GATE DRIVER, so it is on by default only on a NUCLEO,
# which has none. On a drive board turn it on deliberately and with the
# motor disconnected: -DNEXUS_PWM_DEMO=ON
if(NEXUS_BOARD STREQUAL "NUCLEO")
    set(NEXUS_PWM_DEMO_DEFAULT ON)
else()
    set(NEXUS_PWM_DEMO_DEFAULT OFF)
endif()
option(NEXUS_PWM_DEMO "Run the step-7 PWM and break sequence" ${NEXUS_PWM_DEMO_DEFAULT})
message("Nexus PWM demo: " ${NEXUS_PWM_DEMO})
if(NEXUS_PWM_DEMO)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE Core/Src/nexus_pwm_demo.c)
    target_compile_definitions(stm32cubemx INTERFACE NEXUS_PWM_DEMO_BUILD=1)
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE NEXUS_PWM_DEMO_BUILD=1)
else()
    target_compile_definitions(stm32cubemx INTERFACE NEXUS_PWM_DEMO_BUILD=0)
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE NEXUS_PWM_DEMO_BUILD=0)
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
