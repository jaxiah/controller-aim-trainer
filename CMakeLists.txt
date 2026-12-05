cmake_minimum_required(VERSION 3.24)
project(joystick VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL3 3.2 CONFIG REQUIRED)
find_program(GLSLANG NAMES glslang glslangValidator REQUIRED)

add_library(training src/training.cpp src/snake_route.cpp)
target_include_directories(training PUBLIC src)
if(MSVC)
  target_compile_options(training PUBLIC /W4 /permissive- /utf-8 /EHsc)
else()
  target_compile_options(training PUBLIC -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_executable(training_tests tests/training_tests.cpp)
target_link_libraries(training_tests PRIVATE training)
add_test(NAME training_behavior COMMAND training_tests)

set(SHADER_OUTPUTS)
foreach(SHADER world.vert ui.vert color.frag ui.frag)
  set(OUTPUT "${CMAKE_BINARY_DIR}/bin/shaders/${SHADER}.spv")
  add_custom_command(OUTPUT "${OUTPUT}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/bin/shaders"
    COMMAND "${GLSLANG}" -V "${CMAKE_SOURCE_DIR}/shaders/${SHADER}" -o "${OUTPUT}"
    DEPENDS "${CMAKE_SOURCE_DIR}/shaders/${SHADER}" "${GLSLANG}" VERBATIM)
  list(APPEND SHADER_OUTPUTS "${OUTPUT}")
endforeach()
add_custom_target(shaders DEPENDS ${SHADER_OUTPUTS})
add_executable(joystick WIN32 src/main.cpp src/renderer.cpp)
target_link_libraries(joystick PRIVATE training SDL3::SDL3)
if(WIN32)
  target_link_libraries(joystick PRIVATE gdi32)
endif()
add_dependencies(joystick shaders)
set_target_properties(joystick PROPERTIES
  OUTPUT_NAME aim-trainer
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
add_custom_command(TARGET joystick POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:joystick>" VERBATIM)
