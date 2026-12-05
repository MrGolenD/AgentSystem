# For more information about build system see
# https://docs.espressif.com/projects/esp-idf/en/latest/api-guides/build-system.html
# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)


add_compile_options(-fdiagnostics-color=always)

set(EXTRA_COMPONENT_DIRS ${CMAKE_SOURCE_DIR}/CODE)

# 组件间存在循环依赖(Contect<->AI<->HHTTPS 等)，
# 启用 start-group 让链接器循环扫描组件库以正确解析符号
set(__PROJECT_GROUP_LINK_COMPONENTS TRUE)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(Cloud)

# 与 IDF 自动添加的 --start-group 配对(追加到组件库之后)
target_link_libraries(${CMAKE_PROJECT_NAME}.elf PRIVATE "-Wl,--end-group")
