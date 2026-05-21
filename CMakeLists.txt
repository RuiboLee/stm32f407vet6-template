cmake_minimum_required(VERSION 3.20)

project(key_oled C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(FIRMWARE_TARGET ${PROJECT_NAME} CACHE STRING "Firmware target name")
set(LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/LDScripts/STM32F407VETx_FLASH.ld" CACHE FILEPATH "Linker script")

find_program(OPENOCD_EXECUTABLE NAMES openocd)
set(OPENOCD_INTERFACE "interface/cmsis-dap.cfg" CACHE STRING "OpenOCD debug adapter config")
set(OPENOCD_TARGET "target/stm32f4x.cfg" CACHE STRING "OpenOCD target config")
set(OPENOCD_ADAPTER_SPEED "1000" CACHE STRING "OpenOCD SWD/JTAG adapter speed in kHz")

set(CPU_FLAGS
    -mcpu=cortex-m4
    -mthumb
    -mfpu=fpv4-sp-d16
    -mfloat-abi=hard
)

set(COMMON_FLAGS
    ${CPU_FLAGS}
    -ffunction-sections
    -fdata-sections
    -Wall
    -Wextra
    -Wno-unused-parameter
    -g3
)

set(USER_SOURCES
    Core/Src/main.c
    Core/Src/app_config.c
    Core/Src/key_input.c
    Core/Src/ssd1306.c
    Core/Src/ui_engine.c
    Core/Src/ui_menu.c
    Core/Src/stm32f4xx_it.c
    Core/Src/stm32f4xx_hal_msp.c
    Core/Src/syscalls.c
    Core/Src/sysmem.c
    Core/Src/system_stm32f4xx.c
)

set(HAL_SOURCES
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_exti.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ramfunc.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_i2c_ex.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc_ex.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim.c
    Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim_ex.c
)

set(STARTUP_SOURCE Startup/startup_stm32f407xx.s)

add_executable(${FIRMWARE_TARGET}
    ${USER_SOURCES}
    ${HAL_SOURCES}
    ${STARTUP_SOURCE}
)

set_target_properties(${FIRMWARE_TARGET} PROPERTIES
    SUFFIX ".elf"
)

target_compile_definitions(${FIRMWARE_TARGET} PRIVATE
    USE_HAL_DRIVER
    STM32F407xx
)

target_include_directories(${FIRMWARE_TARGET} PRIVATE
    Core/Inc
    Drivers/STM32F4xx_HAL_Driver/Inc
    Drivers/STM32F4xx_HAL_Driver/Inc/Legacy
    Drivers/CMSIS/Device/ST/STM32F4xx/Include
    Drivers/CMSIS/Include
)

target_compile_options(${FIRMWARE_TARGET} PRIVATE
    ${COMMON_FLAGS}
    $<$<CONFIG:Debug>:-Og>
    $<$<CONFIG:Release>:-O2>
    $<$<CONFIG:RelWithDebInfo>:-O2>
    $<$<CONFIG:MinSizeRel>:-Os>
    $<$<COMPILE_LANGUAGE:ASM>:-x assembler-with-cpp>
)

target_link_options(${FIRMWARE_TARGET} PRIVATE
    ${CPU_FLAGS}
    -T${LINKER_SCRIPT}
    -specs=nano.specs
    -specs=nosys.specs
    -Wl,-Map=${CMAKE_BINARY_DIR}/${FIRMWARE_TARGET}.map,--cref
    -Wl,--gc-sections
)

target_link_libraries(${FIRMWARE_TARGET} PRIVATE
    c
    m
    nosys
)

add_custom_command(TARGET ${FIRMWARE_TARGET} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex
            $<TARGET_FILE:${FIRMWARE_TARGET}>
            ${CMAKE_BINARY_DIR}/${FIRMWARE_TARGET}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary -S
            $<TARGET_FILE:${FIRMWARE_TARGET}>
            ${CMAKE_BINARY_DIR}/${FIRMWARE_TARGET}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${FIRMWARE_TARGET}>
    COMMENT "Generating hex/bin and printing size"
)

if(NOT OPENOCD_EXECUTABLE)
    set(OPENOCD_EXECUTABLE openocd)
endif()

add_custom_target(flash
    COMMAND ${OPENOCD_EXECUTABLE} -f ${OPENOCD_INTERFACE}
            -c "adapter speed ${OPENOCD_ADAPTER_SPEED}"
            -c "gdb_port disabled"
            -c "tcl_port disabled"
            -c "telnet_port disabled"
            -f ${OPENOCD_TARGET}
            -c init
            -c "reset halt"
            -c "program $<TARGET_FILE:${FIRMWARE_TARGET}> verify reset"
            -c shutdown
    DEPENDS ${FIRMWARE_TARGET}
    USES_TERMINAL
)

add_custom_target(flash_fast
    COMMAND ${OPENOCD_EXECUTABLE} -f ${OPENOCD_INTERFACE}
            -c "adapter speed ${OPENOCD_ADAPTER_SPEED}"
            -c "gdb_port disabled"
            -c "tcl_port disabled"
            -c "telnet_port disabled"
            -f ${OPENOCD_TARGET}
            -c init
            -c halt
            -c "program $<TARGET_FILE:${FIRMWARE_TARGET}> verify reset"
            -c shutdown
    DEPENDS ${FIRMWARE_TARGET}
    USES_TERMINAL
)

add_custom_target(flash_reset_halt
    COMMAND ${OPENOCD_EXECUTABLE} -f ${OPENOCD_INTERFACE}
            -c "adapter speed ${OPENOCD_ADAPTER_SPEED}"
            -c "gdb_port disabled"
            -c "tcl_port disabled"
            -c "telnet_port disabled"
            -f ${OPENOCD_TARGET}
            -c init
            -c "reset halt"
            -c "program $<TARGET_FILE:${FIRMWARE_TARGET}> verify"
            -c "reset halt"
            -c shutdown
    DEPENDS ${FIRMWARE_TARGET}
    USES_TERMINAL
)

add_custom_target(erase
    COMMAND ${OPENOCD_EXECUTABLE} -f ${OPENOCD_INTERFACE}
            -c "adapter speed ${OPENOCD_ADAPTER_SPEED}"
            -c "gdb_port disabled"
            -c "tcl_port disabled"
            -c "telnet_port disabled"
            -f ${OPENOCD_TARGET}
            -c init
            -c halt
            -c "stm32f2x mass_erase 0"
            -c shutdown
    USES_TERMINAL
)

add_custom_target(unlock
    COMMAND ${OPENOCD_EXECUTABLE} -f ${OPENOCD_INTERFACE}
            -c "adapter speed ${OPENOCD_ADAPTER_SPEED}"
            -c "gdb_port disabled"
            -c "tcl_port disabled"
            -c "telnet_port disabled"
            -f ${OPENOCD_TARGET}
            -c init
            -c halt
            -c "stm32f2x unlock 0"
            -c shutdown
    USES_TERMINAL
)

add_custom_target(probe
    COMMAND ${OPENOCD_EXECUTABLE} -f ${OPENOCD_INTERFACE}
            -c "adapter speed ${OPENOCD_ADAPTER_SPEED}"
            -c "gdb_port disabled"
            -c "tcl_port disabled"
            -c "telnet_port disabled"
            -f ${OPENOCD_TARGET}
            -c init
            -c targets
            -c shutdown
    USES_TERMINAL
)

source_group(TREE "${CMAKE_SOURCE_DIR}" FILES
    ${USER_SOURCES}
    ${HAL_SOURCES}
    ${STARTUP_SOURCE}
)
