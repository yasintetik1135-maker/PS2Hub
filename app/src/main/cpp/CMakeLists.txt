cmake_minimum_required(VERSION 3.22.1)
project("ps2hub")

add_library(ps2hub SHARED
    ps2_core.cpp
    jni_bridge.cpp
)

find_library(log-lib log)
find_library(android-lib android)
find_library(vulkan-lib vulkan)

target_link_libraries(ps2hub
    ${log-lib}
    ${android-lib}
    ${vulkan-lib}
)
