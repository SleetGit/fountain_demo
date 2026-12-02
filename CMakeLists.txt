# 本文件由 CMakeLists_template.txt 生成（CubeMX），改模板后重新生成会覆盖本文件；
# 手工追加的 target_sources / target_include_directories 请同步写进模板。
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_VERSION 1)
cmake_minimum_required(VERSION 4.4)

# specify cross-compilers and tools
set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER  arm-none-eabi-gcc)
set(CMAKE_AR arm-none-eabi-ar)
set(CMAKE_OBJCOPY arm-none-eabi-objcopy)
set(CMAKE_OBJDUMP arm-none-eabi-objdump)
set(SIZE arm-none-eabi-size)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# project settings
project(fountain_demo C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 11)

#Uncomment for hardware floating point
#add_compile_definitions(ARM_MATH_CM4;ARM_MATH_MATRIX_CHECK;ARM_MATH_ROUNDING)
#add_compile_options(-mfloat-abi=hard -mfpu=fpv4-sp-d16)
#add_link_options(-mfloat-abi=hard -mfpu=fpv4-sp-d16)

#Uncomment for software floating point
#add_compile_options(-mfloat-abi=soft)

add_compile_options(-mcpu=cortex-m3 -mthumb -mthumb-interwork)
add_compile_options(-ffunction-sections -fdata-sections -fno-common -fmessage-length=0)

# uncomment to mitigate c++17 absolute addresses warnings
#set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-register")

# Enable assembler files preprocessing
add_compile_options($<$<COMPILE_LANGUAGE:ASM>:-x$<SEMICOLON>assembler-with-cpp>)

if ("${CMAKE_BUILD_TYPE}" STREQUAL "Release")
    message(STATUS "Maximum optimization for speed")
    add_compile_options(-Ofast)
elseif ("${CMAKE_BUILD_TYPE}" STREQUAL "RelWithDebInfo")
    message(STATUS "Maximum optimization for speed, debug info included")
    add_compile_options(-Ofast -g)
elseif ("${CMAKE_BUILD_TYPE}" STREQUAL "MinSizeRel")
    message(STATUS "Maximum optimization for size")
    add_compile_options(-Os)
else ()
    message(STATUS "Minimal optimization, debug info included")
    add_compile_options(-Og -g)
endif ()

include_directories(Core/Inc Drivers/STM32F1xx_HAL_Driver/Inc Drivers/STM32F1xx_HAL_Driver/Inc/Legacy Drivers/CMSIS/Device/ST/STM32F1xx/Include Drivers/CMSIS/Include)

add_definitions(-DDEBUG -DUSE_HAL_DRIVER -DSTM32F103xB)

# 强制只收集 Core 和 Drivers 目录下的 .c 和 .s 文件，避免扫描到系统根目录
file(GLOB_RECURSE SOURCES "Core/*.*" "Drivers/*.*")


set(LINKER_SCRIPT ${CMAKE_SOURCE_DIR}/STM32F103C8TX_FLASH.ld)

add_link_options(-Wl,-gc-sections,--print-memory-usage,-Map=${PROJECT_BINARY_DIR}/${PROJECT_NAME}.map)
add_link_options(-mcpu=cortex-m3 -mthumb -mthumb-interwork)
add_link_options(-T ${LINKER_SCRIPT})

add_executable(${PROJECT_NAME}.elf ${SOURCES} ${LINKER_SCRIPT})

set(HEX_FILE ${PROJECT_BINARY_DIR}/${PROJECT_NAME}.hex)
set(BIN_FILE ${PROJECT_BINARY_DIR}/${PROJECT_NAME}.bin)

add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -Oihex $<TARGET_FILE:${PROJECT_NAME}.elf> ${HEX_FILE}
        COMMAND ${CMAKE_OBJCOPY} -Obinary $<TARGET_FILE:${PROJECT_NAME}.elf> ${BIN_FILE}
        COMMENT "Building ${HEX_FILE}
Building ${BIN_FILE}")

target_sources(${PROJECT_NAME}.elf
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/delay/delay.c
        ${CMAKE_CURRENT_SOURCE_DIR}/user_main/user_main.c
        #${CMAKE_CURRENT_SOURCE_DIR}/OLED/Src/driver_i2c.c
        ${CMAKE_CURRENT_SOURCE_DIR}/OLED/Src/driver_ssd1306.c
        ${CMAKE_CURRENT_SOURCE_DIR}/WS2812/WS2812.c
        ${CMAKE_CURRENT_SOURCE_DIR}/DS1302/DS1302.c
        ${CMAKE_CURRENT_SOURCE_DIR}/TB6612/TB6612.c
        ${CMAKE_CURRENT_SOURCE_DIR}/BT_uart/BT_uart.c
        ${CMAKE_CURRENT_SOURCE_DIR}/Keypad4x4/Keypad4x4.c
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/delay/delay.h
        ${CMAKE_CURRENT_SOURCE_DIR}/user_main/user_main.h
        #${CMAKE_CURRENT_SOURCE_DIR}/OLED/Inc/driver_i2c.h
        ${CMAKE_CURRENT_SOURCE_DIR}/OLED/Inc/driver_ssd1306.h
        ${CMAKE_CURRENT_SOURCE_DIR}/OLED/Inc/oledfont.h
        ${CMAKE_CURRENT_SOURCE_DIR}/WS2812/WS2812.h
        ${CMAKE_CURRENT_SOURCE_DIR}/DS1302/DS1302.h
        ${CMAKE_CURRENT_SOURCE_DIR}/TB6612/TB6612.h
        ${CMAKE_CURRENT_SOURCE_DIR}/BT_uart/BT_uart.h
        ${CMAKE_CURRENT_SOURCE_DIR}/Keypad4x4/Keypad4x4.h
)

target_include_directories(${PROJECT_NAME}.elf
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/delay
        ${CMAKE_CURRENT_SOURCE_DIR}/user_main
        ${CMAKE_CURRENT_SOURCE_DIR}/OLED/Inc
        ${CMAKE_CURRENT_SOURCE_DIR}/OLED/Src
        ${CMAKE_CURRENT_SOURCE_DIR}/WS2812
        ${CMAKE_CURRENT_SOURCE_DIR}/DS1302
        ${CMAKE_CURRENT_SOURCE_DIR}/TB6612
        ${CMAKE_CURRENT_SOURCE_DIR}/BT_uart
        ${CMAKE_CURRENT_SOURCE_DIR}/Keypad4x4
)

target_link_options(${PROJECT_NAME}.elf PRIVATE
    -specs=nano.specs
    -u _printf_float
#        -Wl,--no-warn-rwx-segments #消除 LOAD segment with RWX permissions 警告
)