cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../components/io_sabertooth"
                         "${CMAKE_CURRENT_LIST_DIR}/../../components/comms")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(motor_motion)
