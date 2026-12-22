# Do not change the order of these commands
cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS ../components ./main/test)
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(ltag)
idf_build_set_property(COMPILE_DEFINITIONS "-DHW_TARGET_LTAG" APPEND)