// MIT License
//
// Copyright (c) 2026 Miguel Ángel González Santamarta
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

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <deque>
#include <memory>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include <rclcpp/rclcpp.hpp>

#include "std_msgs/msg/empty.hpp"
#include "std_msgs/msg/float32_multi_array.hpp"

#include "silero_vad/silero_vad_node.hpp"
#include "silero_vad/vad_predictor.hpp"

using namespace std::chrono_literals;

namespace {

class ScriptedVadPredictor : public silero_vad::VadPredictor {
public:
  void push(const silero_vad::Timestamp &timestamp) {
    this->timestamps_.push_back(timestamp);
  }

  void reset_states() override {}

  silero_vad::Timestamp predict(const std::vector<float> &) override {
    if (this->timestamps_.empty()) {
      return silero_vad::Timestamp();
    }
    const silero_vad::Timestamp &next = this->timestamps_.front();
    const int start = next.start;
    const int end = next.end;
    const float speech_prob = next.speech_prob;
    this->timestamps_.pop_front();
    return silero_vad::Timestamp(start, end, speech_prob);
  }

private:
  std::deque<silero_vad::Timestamp> timestamps_;
};

class TestSileroVadNode : public silero_vad::SileroVadNode {
public:
  using SileroVadNode::process_frame;

  std::unique_ptr<silero_vad::VadPredictor> create_vad_iterator() override {
    auto predictor = std::make_unique<ScriptedVadPredictor>();
    this->predictor_ = predictor.get();
    return predictor;
  }

  ScriptedVadPredictor *predictor() const { return this->predictor_; }

private:
  ScriptedVadPredictor *predictor_{nullptr};
};

class ReceiverNode : public rclcpp::Node {
public:
  ReceiverNode() : rclcpp::Node("silero_vad_test_receiver") {
    this->speech_started_subscription_ =
        this->create_subscription<std_msgs::msg::Empty>(
            "vad_started", 10, [this](const std_msgs::msg::Empty::SharedPtr) {
              this->speech_started_count_.fetch_add(1);
            });
    this->vad_subscription_ =
        this->create_subscription<std_msgs::msg::Float32MultiArray>(
            "vad", 10,
            [this](const std_msgs::msg::Float32MultiArray::SharedPtr) {
              this->vad_audio_count_.fetch_add(1);
            });
  }

  int speech_started_count() const {
    return this->speech_started_count_.load();
  }
  int vad_audio_count() const { return this->vad_audio_count_.load(); }

private:
  rclcpp::Subscription<std_msgs::msg::Empty>::SharedPtr
      speech_started_subscription_;
  rclcpp::Subscription<std_msgs::msg::Float32MultiArray>::SharedPtr
      vad_subscription_;
  std::atomic<int> speech_started_count_{0};
  std::atomic<int> vad_audio_count_{0};
};

class SileroVadNodeTest : public ::testing::Test {
protected:
  void SetUp() override {
    this->node_ = std::make_shared<TestSileroVadNode>();
    this->node_->set_parameter(rclcpp::Parameter("model.path", "/unused"));
    this->node_->set_parameter(rclcpp::Parameter("enabled", true));
    ASSERT_EQ(this->node_->on_configure(this->node_->get_current_state()),
              rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::
                  CallbackReturn::SUCCESS);
    ASSERT_EQ(this->node_->on_activate(this->node_->get_current_state()),
              rclcpp_lifecycle::node_interfaces::LifecycleNodeInterface::
                  CallbackReturn::SUCCESS);

    this->receiver_ = std::make_shared<ReceiverNode>();
    this->executor_ =
        std::make_shared<rclcpp::executors::SingleThreadedExecutor>();
    this->executor_->add_node(this->receiver_);
    this->spin_thread_ = std::thread([this]() { this->executor_->spin(); });

    for (int i = 0;
         i < 150 && (this->node_->count_subscribers("vad_started") == 0 ||
                     this->node_->count_subscribers("vad") == 0);
         i++) {
      std::this_thread::sleep_for(20ms);
    }
  }

  void TearDown() override {
    this->executor_->cancel();
    if (this->spin_thread_.joinable()) {
      this->spin_thread_.join();
    }
    this->receiver_.reset();
    this->executor_.reset();
    this->node_.reset();
  }

  std::shared_ptr<TestSileroVadNode> node_;
  std::shared_ptr<ReceiverNode> receiver_;
  std::shared_ptr<rclcpp::executors::SingleThreadedExecutor> executor_;
  std::thread spin_thread_;
};

TEST_F(SileroVadNodeTest, PublishesSpeechStartedAtOnsetAndAudioAtUtteranceEnd) {
  auto *predictor = this->node_->predictor();
  ASSERT_NE(predictor, nullptr);
  predictor->push(silero_vad::Timestamp(-1, -1, 0.1f));
  predictor->push(silero_vad::Timestamp(0, -1, 0.9f));
  predictor->push(silero_vad::Timestamp(-1, -1, 0.9f));
  predictor->push(silero_vad::Timestamp(-1, 512, 0.1f));
  predictor->push(silero_vad::Timestamp(-1, -1, 0.1f));

  const std::vector<float> frame(512, 0.01f);
  this->node_->process_frame(frame, 16000);
  this->node_->process_frame(frame, 16000);

  for (int i = 0; i < 100 && this->receiver_->speech_started_count() == 0;
       i++) {
    std::this_thread::sleep_for(20ms);
  }
  // Speech onset must be published while the utterance is still ongoing and
  // before any utterance audio is emitted.
  EXPECT_EQ(this->receiver_->speech_started_count(), 1);
  EXPECT_EQ(this->receiver_->vad_audio_count(), 0);

  this->node_->process_frame(frame, 16000);
  this->node_->process_frame(frame, 16000);
  this->node_->process_frame(frame, 16000);

  for (int i = 0; i < 100 && this->receiver_->vad_audio_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  EXPECT_EQ(this->receiver_->speech_started_count(), 1);
  EXPECT_EQ(this->receiver_->vad_audio_count(), 1);
}

} // namespace

int main(int argc, char **argv) {
  if (getenv("ROS_DOMAIN_ID") == nullptr) {
    const int domain_id = 1 + (static_cast<int>(getpid()) % 229);
    setenv("ROS_DOMAIN_ID", std::to_string(domain_id).c_str(), 1);
  }
  rclcpp::init(argc, argv);
  ::testing::InitGoogleTest(&argc, argv);
  const int result = RUN_ALL_TESTS();
  if (rclcpp::ok()) {
    rclcpp::shutdown();
  }
  return result;
}
