# Host tool that extracts and patches the game sources from the CD image.
cmake_minimum_required(VERSION 3.16)
project(sp2prep CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(sp2prep sp2prep.cpp ../../compat/vfs.cpp)
if(MSVC)
  target_compile_definitions(sp2prep PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
