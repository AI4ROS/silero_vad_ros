# Copyright (c) 2026 Miguel Ángel González Santamarta
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

cmake_minimum_required(VERSION 3.10)
project(silero_vad_ros)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_lifecycle REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)
find_package(audio_common_msgs REQUIRED)
find_package(audio_common_dsp REQUIRED)
find_package(onnxruntime_vendor REQUIRED)
find_package(huggingface_hub_cpp REQUIRED)

include_directories(include)

# silero_vad_node
add_executable(silero_vad_node
  src/silero_vad_main.cpp
  src/silero_vad/silero_vad_node.cpp
  src/silero_vad/audio_buffer.cpp
  src/silero_vad/frame_buffer.cpp
  src/silero_vad/vad_iterator.cpp
  src/silero_vad/timestamp.cpp
  src/silero_vad_utils/logs.cpp
  src/silero_vad_utils/download_model.cpp
)
target_link_libraries(silero_vad_node
  rclcpp::rclcpp
  rclcpp_lifecycle::rclcpp_lifecycle
  onnxruntime::onnxruntime
  huggingface_hub_cpp::huggingface_hub_cpp
  ${std_msgs_TARGETS}
  ${std_srvs_TARGETS}
  ${audio_common_msgs_TARGETS}
  audio_common_dsp::audio_common_dsp
)

# Emit DT_RPATH instead of DT_RUNPATH so the ONNX Runtime directory chosen at
# build time (onnxruntime_vendor) is searched before LD_LIBRARY_PATH. Without
# this, another libonnxruntime.so.1 earlier in LD_LIBRARY_PATH is loaded and
# the node fails at startup with "version `VERS_1.24.3' not found".
target_link_options(silero_vad_node PRIVATE "-Wl,--disable-new-dtags")

# Install
install(TARGETS
  silero_vad_node
  DESTINATION lib/${PROJECT_NAME}
)

# TEST
if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_frame_buffer
    test/test_frame_buffer.cpp
    src/silero_vad/audio_buffer.cpp
    src/silero_vad/frame_buffer.cpp)
  target_include_directories(test_frame_buffer PRIVATE include)
  target_link_libraries(test_frame_buffer
    ${audio_common_msgs_TARGETS}
    audio_common_dsp::audio_common_dsp
  )

  ament_add_gtest(test_audio_buffer
    test/test_audio_buffer.cpp
    src/silero_vad/audio_buffer.cpp)
  target_include_directories(test_audio_buffer PRIVATE include)
  target_link_libraries(test_audio_buffer
    ${audio_common_msgs_TARGETS}
    audio_common_dsp::audio_common_dsp
  )

  ament_add_gtest(test_silero_vad_node
    test/test_silero_vad_node.cpp
    src/silero_vad/silero_vad_node.cpp
    src/silero_vad/audio_buffer.cpp
    src/silero_vad/frame_buffer.cpp
    src/silero_vad/vad_iterator.cpp
    src/silero_vad/timestamp.cpp
    src/silero_vad_utils/logs.cpp
    src/silero_vad_utils/download_model.cpp)
  target_include_directories(test_silero_vad_node PRIVATE include)
  target_link_libraries(test_silero_vad_node
    rclcpp::rclcpp
    rclcpp_lifecycle::rclcpp_lifecycle
    onnxruntime::onnxruntime
    huggingface_hub_cpp::huggingface_hub_cpp
    ${std_msgs_TARGETS}
    ${std_srvs_TARGETS}
    ${audio_common_msgs_TARGETS}
    audio_common_dsp::audio_common_dsp
  )
  target_link_options(test_silero_vad_node PRIVATE "-Wl,--disable-new-dtags")

  find_package(ament_cmake_clang_format REQUIRED)
  ament_clang_format(CONFIG_FILE .clang-format)
endif()

ament_package()
