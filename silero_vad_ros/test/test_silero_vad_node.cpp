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
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include <rclcpp/rclcpp.hpp>

#include "audio_common_dsp/sample_format.hpp"
#include "audio_common_msgs/msg/audio_stamped.hpp"
#include "std_msgs/msg/empty.hpp"

#include "silero_vad/silero_vad_node.hpp"
#include "silero_vad/vad_predictor.hpp"

using namespace std::chrono_literals;

namespace {

class ScriptedVadPredictor : public silero_vad::VadPredictor {
public:
  void push(const silero_vad::Timestamp &timestamp) {
    std::lock_guard<std::mutex> lock(this->mutex_);
    this->timestamps_.push_back(timestamp);
  }

  void reset_states() override {}

  silero_vad::Timestamp predict(const std::vector<float> &frame) override {
    std::lock_guard<std::mutex> lock(this->mutex_);
    this->frames_.push_back(frame);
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

  std::size_t frame_count() const {
    std::lock_guard<std::mutex> lock(this->mutex_);
    return this->frames_.size();
  }

  std::vector<float> frame(std::size_t index) const {
    std::lock_guard<std::mutex> lock(this->mutex_);
    return this->frames_.at(index);
  }

private:
  mutable std::mutex mutex_;
  std::deque<silero_vad::Timestamp> timestamps_;
  std::vector<std::vector<float>> frames_;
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
        this->create_subscription<audio_common_msgs::msg::AudioStamped>(
            "vad", 10,
            [this](const audio_common_msgs::msg::AudioStamped::SharedPtr msg) {
              {
                std::lock_guard<std::mutex> lock(this->audio_mutex_);
                this->last_audio_ = *msg;
              }
              this->vad_audio_count_.fetch_add(1);
            });
  }

  int speech_started_count() const {
    return this->speech_started_count_.load();
  }
  int vad_audio_count() const { return this->vad_audio_count_.load(); }

  audio_common_msgs::msg::AudioStamped last_audio() const {
    std::lock_guard<std::mutex> lock(this->audio_mutex_);
    return this->last_audio_;
  }

private:
  rclcpp::Subscription<std_msgs::msg::Empty>::SharedPtr
      speech_started_subscription_;
  rclcpp::Subscription<audio_common_msgs::msg::AudioStamped>::SharedPtr
      vad_subscription_;
  mutable std::mutex audio_mutex_;
  audio_common_msgs::msg::AudioStamped last_audio_;
  std::atomic<int> speech_started_count_{0};
  std::atomic<int> vad_audio_count_{0};
};

class AudioPublisherNode : public rclcpp::Node {
public:
  AudioPublisherNode() : rclcpp::Node("silero_vad_test_audio_publisher") {
    this->publisher_ =
        this->create_publisher<audio_common_msgs::msg::AudioStamped>("audio",
                                                                     10);
  }

  rclcpp::Publisher<audio_common_msgs::msg::AudioStamped>::SharedPtr
  publisher() const {
    return this->publisher_;
  }

private:
  rclcpp::Publisher<audio_common_msgs::msg::AudioStamped>::SharedPtr publisher_;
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
    this->audio_publisher_ = std::make_shared<AudioPublisherNode>();
    this->executor_ =
        std::make_shared<rclcpp::executors::SingleThreadedExecutor>();
    this->executor_->add_node(this->node_->get_node_base_interface());
    this->executor_->add_node(this->receiver_);
    this->executor_->add_node(this->audio_publisher_);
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
    this->audio_publisher_.reset();
    this->receiver_.reset();
    this->executor_.reset();
    this->node_.reset();
  }

  std::shared_ptr<TestSileroVadNode> node_;
  std::shared_ptr<ReceiverNode> receiver_;
  std::shared_ptr<AudioPublisherNode> audio_publisher_;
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

  audio_common_msgs::msg::AudioStamped frame;
  frame.header.stamp.sec = 42;
  frame.header.stamp.nanosec = 123;
  frame.audio.info.format = audio_common_dsp::kPaFloat32;
  frame.audio.info.channels = 1;
  frame.audio.info.rate = 16000;
  frame.audio.info.chunk = 512;
  frame.audio.audio_data.float32_data.assign(512, 0.01f);
  this->node_->process_frame(frame);
  this->node_->process_frame(frame);

  for (int i = 0; i < 100 && this->receiver_->speech_started_count() == 0;
       i++) {
    std::this_thread::sleep_for(20ms);
  }
  // Speech onset must be published while the utterance is still ongoing and
  // before any utterance audio is emitted.
  EXPECT_EQ(this->receiver_->speech_started_count(), 1);
  EXPECT_EQ(this->receiver_->vad_audio_count(), 0);

  this->node_->process_frame(frame);
  this->node_->process_frame(frame);
  this->node_->process_frame(frame);

  for (int i = 0; i < 100 && this->receiver_->vad_audio_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  EXPECT_EQ(this->receiver_->speech_started_count(), 1);
  ASSERT_EQ(this->receiver_->vad_audio_count(), 1);

  const auto audio = this->receiver_->last_audio();
  EXPECT_EQ(audio.audio.info.format, audio_common_dsp::kPaFloat32);
  EXPECT_EQ(audio.audio.info.channels, 1);
  EXPECT_EQ(audio.audio.info.rate, 16000);
  EXPECT_EQ(audio.audio.info.chunk, 16512);
  EXPECT_EQ(audio.header.stamp.sec, 42);
  EXPECT_EQ(audio.header.stamp.nanosec, 123u);

  const auto &samples = audio.audio.audio_data.float32_data;
  ASSERT_EQ(samples.size(), 16512u);
  EXPECT_FLOAT_EQ(samples.front(), 0.01f);
  EXPECT_FLOAT_EQ(samples[2559], 0.01f);
  EXPECT_FLOAT_EQ(samples[2560], 0.0f);
  EXPECT_FLOAT_EQ(samples.back(), 0.0f);
}

TEST_F(SileroVadNodeTest, ConvertsIncomingFloatAudioWithAudioCommonDsp) {
  auto *predictor = this->node_->predictor();
  ASSERT_NE(predictor, nullptr);

  auto publisher = this->audio_publisher_->publisher();
  for (int i = 0; i < 150 && publisher->get_subscription_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  ASSERT_GT(publisher->get_subscription_count(), 0u);

  audio_common_msgs::msg::AudioStamped msg;
  msg.audio.info.format = audio_common_dsp::kPaFloat32;
  msg.audio.info.channels = 1;
  msg.audio.info.rate = 16000;
  msg.audio.info.chunk = 512;
  msg.audio.audio_data.float32_data.assign(512, 0.25f);
  msg.audio.audio_data.float32_data[0] =
      std::numeric_limits<float>::quiet_NaN();
  msg.audio.audio_data.float32_data[1] = 2.0f;
  msg.audio.audio_data.float32_data[2] = -2.0f;
  msg.audio.audio_data.float32_data[3] = std::numeric_limits<float>::infinity();

  predictor->push(silero_vad::Timestamp(-1, -1, 0.1f));
  publisher->publish(msg);

  for (int i = 0; i < 100 && predictor->frame_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  ASSERT_EQ(predictor->frame_count(), 1u);

  const auto frame = predictor->frame(0);
  ASSERT_EQ(frame.size(), 512u);
  EXPECT_FLOAT_EQ(frame[0], 0.0f);
  EXPECT_FLOAT_EQ(frame[1], 1.0f);
  EXPECT_FLOAT_EQ(frame[2], -1.0f);
  EXPECT_FLOAT_EQ(frame[3], 0.0f);
  EXPECT_FLOAT_EQ(frame[4], 0.25f);
}

TEST_F(SileroVadNodeTest, ConvertsIncomingInt16AudioWithAudioCommonDsp) {
  auto *predictor = this->node_->predictor();
  ASSERT_NE(predictor, nullptr);

  auto publisher = this->audio_publisher_->publisher();
  for (int i = 0; i < 150 && publisher->get_subscription_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  ASSERT_GT(publisher->get_subscription_count(), 0u);

  audio_common_msgs::msg::AudioStamped msg;
  msg.audio.info.format = audio_common_dsp::kPaInt16;
  msg.audio.info.channels = 1;
  msg.audio.info.rate = 16000;
  msg.audio.info.chunk = 512;
  msg.audio.audio_data.int16_data.assign(512, 0);
  msg.audio.audio_data.int16_data[0] = 16384;
  msg.audio.audio_data.int16_data[1] = -16384;

  predictor->push(silero_vad::Timestamp(-1, -1, 0.1f));
  publisher->publish(msg);

  for (int i = 0; i < 100 && predictor->frame_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  ASSERT_EQ(predictor->frame_count(), 1u);

  const auto frame = predictor->frame(0);
  ASSERT_EQ(frame.size(), 512u);
  EXPECT_FLOAT_EQ(frame[0], 0.5f);
  EXPECT_FLOAT_EQ(frame[1], -0.5f);
  EXPECT_FLOAT_EQ(frame[2], 0.0f);
}

TEST_F(SileroVadNodeTest, PreservesNativeInt16AudioInVadOutput) {
  auto *predictor = this->node_->predictor();
  ASSERT_NE(predictor, nullptr);

  auto publisher = this->audio_publisher_->publisher();
  for (int i = 0; i < 150 && publisher->get_subscription_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  ASSERT_GT(publisher->get_subscription_count(), 0u);

  predictor->push(silero_vad::Timestamp(-1, -1, 0.1f));
  predictor->push(silero_vad::Timestamp(0, -1, 0.9f));
  predictor->push(silero_vad::Timestamp(-1, -1, 0.9f));
  predictor->push(silero_vad::Timestamp(-1, 512, 0.1f));
  predictor->push(silero_vad::Timestamp(-1, -1, 0.1f));

  audio_common_msgs::msg::AudioStamped msg;
  msg.header.stamp.sec = 123;
  msg.header.stamp.nanosec = 456;
  msg.audio.info.format = audio_common_dsp::kPaInt16;
  msg.audio.info.channels = 1;
  msg.audio.info.rate = 16000;
  msg.audio.info.chunk = 2560;
  msg.audio.audio_data.int16_data.resize(2560);
  for (std::size_t i = 0; i < msg.audio.audio_data.int16_data.size(); i++) {
    msg.audio.audio_data.int16_data[i] =
        static_cast<int16_t>(static_cast<int>(i % 1000) - 500);
  }
  publisher->publish(msg);

  for (int i = 0; i < 100 && this->receiver_->vad_audio_count() == 0; i++) {
    std::this_thread::sleep_for(20ms);
  }
  EXPECT_EQ(this->receiver_->speech_started_count(), 1);
  ASSERT_EQ(this->receiver_->vad_audio_count(), 1);

  const auto audio = this->receiver_->last_audio();
  EXPECT_EQ(audio.audio.info.format, audio_common_dsp::kPaInt16);
  EXPECT_EQ(audio.audio.info.channels, 1);
  EXPECT_EQ(audio.audio.info.rate, 16000);
  EXPECT_EQ(audio.audio.info.chunk, 16512);
  EXPECT_EQ(audio.header.stamp.sec, 123);
  EXPECT_EQ(audio.header.stamp.nanosec, 456u);
  EXPECT_TRUE(audio.audio.audio_data.float32_data.empty());

  const auto &samples = audio.audio.audio_data.int16_data;
  ASSERT_EQ(samples.size(), 16512u);
  for (std::size_t i = 0; i < 2560; i++) {
    EXPECT_EQ(samples[i],
              static_cast<int16_t>(static_cast<int>(i % 1000) - 500));
  }
  EXPECT_EQ(samples[2560], 0);
  EXPECT_EQ(samples.back(), 0);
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
