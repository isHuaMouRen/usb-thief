cmake_minimum_required(VERSION 3.10.0)
project(usb-thief VERSION 0.1.0 LANGUAGES C CXX)

add_executable(usb-thief src/main.cpp)
target_compile_features(usb-thief PRIVATE cxx_std_20)

