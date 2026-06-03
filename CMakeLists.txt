# ESP-IDF 项目入口 — 源码位于 sample_project/
cmake_minimum_required(VERSION 3.16)

# 将搜索路径指向 sample_project 下的真实组件
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/sample_project/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/sample_project/managed_components"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(main)
