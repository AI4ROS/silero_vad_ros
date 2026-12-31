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

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "audio_common_dsp/sample_format.hpp"
#include "audio_common_msgs/msg/audio_stamped.hpp"
#include "silero_vad/frame_buffer.hpp"

using silero_vad::FrameBuffer;

namespace {

audio_common_msgs::msg::AudioStamped
make_float_audio(const std::vector<float> &samples, int32_t stamp_sec = 0) {
  audio_common_msgs::msg::AudioStamped msg;
  msg.header.stamp.sec = stamp_sec;
  msg.audio.info.format = audio_common_dsp::kPaFloat32;
  msg.audio.info.channels = 1;
  msg.audio.info.rate = 16000;
  msg.audio.info.chunk = static_cast<int32_t>(samples.size());
  msg.audio.audio_data.float32_data = samples;
  return msg;
}

audio_common_msgs::msg::AudioStamped
make_int16_audio(const std::vector<int16_t> &samples, int32_t stamp_sec = 0) {
  audio_common_msgs::msg::AudioStamped msg;
  msg.header.stamp.sec = stamp_sec;
  msg.audio.info.format = audio_common_dsp::kPaInt16;
  msg.audio.info.channels = 1;
  msg.audio.info.rate = 16000;
  msg.audio.info.chunk = static_cast<int32_t>(samples.size());
  msg.audio.audio_data.int16_data = samples;
  return msg;
}

} // namespace

TEST(FrameBuffer, EmitsFixedSizeFramesFromPartialChunks) {
  FrameBuffer buffer(4);
  audio_common_msgs::msg::AudioStamped frame;

  buffer.push(make_float_audio({1.0f, 2.0f}, 1));
  EXPECT_FALSE(buffer.pop(frame));
  EXPECT_EQ(buffer.pending(), 2u);

  buffer.push(make_float_audio({3.0f, 4.0f, 5.0f}, 2));
  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.header.stamp.sec, 1);
  EXPECT_EQ(frame.audio.info.format, audio_common_dsp::kPaFloat32);
  EXPECT_EQ(frame.audio.info.channels, 1);
  EXPECT_EQ(frame.audio.info.rate, 16000);
  EXPECT_EQ(frame.audio.info.chunk, 4);
  EXPECT_EQ(frame.audio.audio_data.float32_data,
            (std::vector<float>{1.0f, 2.0f, 3.0f, 4.0f}));
  EXPECT_FALSE(buffer.pop(frame));
  EXPECT_EQ(buffer.pending(), 1u);

  buffer.push(make_float_audio({6.0f, 7.0f, 8.0f, 9.0f}, 3));
  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.header.stamp.sec, 2);
  EXPECT_EQ(frame.audio.audio_data.float32_data,
            (std::vector<float>{5.0f, 6.0f, 7.0f, 8.0f}));
  EXPECT_FALSE(buffer.pop(frame));
  EXPECT_EQ(buffer.pending(), 1u);
}

TEST(FrameBuffer, PreservesNativeInt16SamplesAcrossChunks) {
  FrameBuffer buffer(4);
  audio_common_msgs::msg::AudioStamped frame;

  buffer.push(make_int16_audio({100, -200, 300}, 10));
  buffer.push(make_int16_audio({-400, 500, 600}, 11));

  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.header.stamp.sec, 10);
  EXPECT_EQ(frame.audio.info.format, audio_common_dsp::kPaInt16);
  EXPECT_EQ(frame.audio.info.chunk, 4);
  EXPECT_EQ(frame.audio.audio_data.int16_data,
            (std::vector<int16_t>{100, -200, 300, -400}));
  EXPECT_TRUE(frame.audio.audio_data.float32_data.empty());
  EXPECT_EQ(buffer.pending(), 2u);
}

TEST(FrameBuffer, ClearDropsPendingSamples) {
  FrameBuffer buffer(4);
  audio_common_msgs::msg::AudioStamped frame;

  buffer.push(make_float_audio({1.0f, 2.0f, 3.0f}));
  buffer.clear();
  EXPECT_EQ(buffer.pending(), 0u);
  buffer.push(make_float_audio({4.0f, 5.0f, 6.0f, 7.0f}));

  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.audio.audio_data.float32_data,
            (std::vector<float>{4.0f, 5.0f, 6.0f, 7.0f}));
}

TEST(FrameBuffer, EmitsMultipleFramesFromOnePush) {
  FrameBuffer buffer(4);
  audio_common_msgs::msg::AudioStamped frame;

  buffer.push(
      make_float_audio({1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f}));

  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.audio.audio_data.float32_data,
            (std::vector<float>{1.0f, 2.0f, 3.0f, 4.0f}));
  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.audio.audio_data.float32_data,
            (std::vector<float>{5.0f, 6.0f, 7.0f, 8.0f}));
  EXPECT_FALSE(buffer.pop(frame));
  EXPECT_EQ(buffer.pending(), 1u);

  buffer.push(make_float_audio({10.0f, 11.0f, 12.0f}));
  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.audio.audio_data.float32_data,
            (std::vector<float>{9.0f, 10.0f, 11.0f, 12.0f}));
  EXPECT_FALSE(buffer.pop(frame));
  EXPECT_EQ(buffer.pending(), 0u);
}

TEST(FrameBuffer, EmptyPushKeepsPendingSamples) {
  FrameBuffer buffer(4);
  audio_common_msgs::msg::AudioStamped frame;

  buffer.push(make_float_audio({1.0f, 2.0f, 3.0f}));
  buffer.push(make_float_audio({}));
  EXPECT_FALSE(buffer.pop(frame));
  EXPECT_EQ(buffer.pending(), 3u);

  buffer.push(make_float_audio({4.0f}));
  ASSERT_TRUE(buffer.pop(frame));
  EXPECT_EQ(frame.audio.audio_data.float32_data,
            (std::vector<float>{1.0f, 2.0f, 3.0f, 4.0f}));
}

TEST(FrameBuffer, RejectsZeroFrameSize) {
  EXPECT_THROW(FrameBuffer(0), std::invalid_argument);
}

TEST(FrameBuffer, RejectsMetadataMismatchWhileSamplesPending) {
  FrameBuffer buffer(4);
  audio_common_msgs::msg::AudioStamped frame;

  buffer.push(make_float_audio({1.0f, 2.0f}));
  EXPECT_THROW(buffer.push(make_int16_audio({3, 4})), std::invalid_argument);
  EXPECT_EQ(buffer.pending(), 2u);
}

TEST(FrameBuffer, RejectsNonMonoAudio) {
  FrameBuffer buffer(4);
  auto audio = make_float_audio({1.0f, 2.0f});
  audio.audio.info.channels = 2;

  EXPECT_THROW(buffer.push(audio), std::invalid_argument);
}

TEST(FrameBuffer, RejectsUnsupportedFormat) {
  FrameBuffer buffer(4);
  auto audio = make_float_audio({1.0f, 2.0f});
  audio.audio.info.format = 99;

  EXPECT_THROW(buffer.push(audio), std::invalid_argument);
}
