// MIT License
//
// Copyright (c) 2024 Miguel Ángel González Santamarta
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#ifndef SILERO_VAD__SILERO_VAD_NODE_HPP_
#define SILERO_VAD__SILERO_VAD_NODE_HPP_

#include <atomic>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_lifecycle/lifecycle_node.hpp>

#include "audio_common_msgs/msg/audio_stamped.hpp"
#include "std_msgs/msg/empty.hpp"
#include "std_srvs/srv/set_bool.hpp"

#include "silero_vad/audio_buffer.hpp"
#include "silero_vad/frame_buffer.hpp"
#include "silero_vad/vad_iterator.hpp"
#include "silero_vad/vad_predictor.hpp"

namespace silero_vad {

/// @class SileroVadNode
/// @brief A ROS 2 lifecycle node for performing voice activity detection.
class SileroVadNode : public rclcpp_lifecycle::LifecycleNode {

public:
  /// @brief Constructs a new SileroVadNode object.
  SileroVadNode();

  /// @brief Callback for configuring the lifecycle node.
  /// @param state The current state of the node.
  /// @return Success or failure of configuration.
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_configure(const rclcpp_lifecycle::State &state);

  /// @brief Callback for activating the lifecycle node.
  /// @param state The current state of the node.
  /// @return Success or failure of activation.
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_activate(const rclcpp_lifecycle::State &state);

  /// @brief Callback for deactivating the lifecycle node.
  /// @param state The current state of the node.
  /// @return Success or failure of deactivation.
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_deactivate(const rclcpp_lifecycle::State &state);

  /// @brief Callback for cleaning up the lifecycle node.
  /// @param state The current state of the node.
  /// @return Success or failure of cleanup.
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_cleanup(const rclcpp_lifecycle::State &state);

  /// @brief Callback for shutting down the lifecycle node.
  /// @param state The current state of the node.
  /// @return Success or failure of shutdown.
  rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::CallbackReturn
  on_shutdown(const rclcpp_lifecycle::State &state);

protected:
  /// Indicates if VAD is enabled.
  std::atomic<bool> enabled;
  /// Indicates if VAD is in listening mode.
  std::atomic<bool> listening;
  /// Indicates if audio data should be published.
  std::atomic<bool> publish;
  /// Buffer for storing native-format utterance audio data.
  AudioBuffer data;
  /// Pointer to the VAD iterator.
  std::unique_ptr<VadPredictor> vad_iterator;
  /// Buffer that turns arbitrary input chunks into VAD-sized frames.
  std::unique_ptr<FrameBuffer> frame_buffer;

  /// @brief Creates the VAD predictor used by the node.
  virtual std::unique_ptr<VadPredictor> create_vad_iterator();

  /// @brief Runs the VAD state machine for one complete input frame.
  /// @param frame Frame with exactly frame_size_ms of audio in its native
  /// encoding.
  void process_frame(const audio_common_msgs::msg::AudioStamped &frame);

private:
  /// Rolling history of recent audio samples used to prepend speech padding.
  AudioBuffer history;
  /// Path to the VAD model.
  std::string model_path_;
  /// Sampling rate of the audio data.
  int sample_rate_;
  /// Frame size in milliseconds.
  int frame_size_ms_;
  /// Threshold for VAD decision-making.
  float threshold_;
  /// Minimum silence duration in milliseconds.
  int min_silence_ms_;
  /// Padding duration for detected speech in milliseconds.
  int speech_pad_ms_;

  /// Publisher for VAD output.
  rclcpp::Publisher<audio_common_msgs::msg::AudioStamped>::SharedPtr publisher_;
  /// Publisher signaling the onset of speech, before the utterance audio is
  /// published.
  rclcpp::Publisher<std_msgs::msg::Empty>::SharedPtr speech_started_publisher_;
  /// Subscription for audio input.
  rclcpp::Subscription<audio_common_msgs::msg::AudioStamped>::SharedPtr
      subscription_;
  /// Service for enabling/disabling VAD.
  rclcpp::Service<std_srvs::srv::SetBool>::SharedPtr enable_srv_;

  /// @brief Callback for handling incoming audio data.
  /// @param msg The audio message containing the audio data.
  void
  audio_callback(const audio_common_msgs::msg::AudioStamped::SharedPtr msg);

  /// @brief Callback for enabling/disabling the VAD.
  /// @param request The service request containing the desired enable state.
  /// @param response The service response indicating success or failure.
  void enable_cb(const std::shared_ptr<std_srvs::srv::SetBool::Request> request,
                 std::shared_ptr<std_srvs::srv::SetBool::Response> response);
};

} // namespace silero_vad

#endif
