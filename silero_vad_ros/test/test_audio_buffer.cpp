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

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "audio_common_dsp/sample_format.hpp"
#include "audio_common_msgs/msg/audio_stamped.hpp"
#include "silero_vad/audio_buffer.hpp"

using silero_vad::AudioBuffer;

namespace {

audio_common_msgs::msg::AudioStamped
make_float_audio(const std::vector<float> &samples) {
  audio_common_msgs::msg::AudioStamped msg;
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

audio_common_msgs::msg::AudioStamped
make_uint8_audio(const std::vector<uint8_t> &samples) {
  audio_common_msgs::msg::AudioStamped msg;
  msg.audio.info.format = audio_common_dsp::kPaUInt8;
  msg.audio.info.channels = 1;
  msg.audio.info.rate = 16000;
  msg.audio.info.chunk = static_cast<int32_t>(samples.size());
  msg.audio.audio_data.uint8_data = samples;
  return msg;
}

} // namespace

TEST(AudioBuffer, AppendsAndSlicesNativeAudio) {
  AudioBuffer buffer;

  buffer.append_from(make_int16_audio({10, 20, 30, 40}, 7), 1, 2);
  ASSERT_EQ(buffer.size(), 2u);
  EXPECT_FALSE(buffer.empty());
  EXPECT_EQ(buffer.message().header.stamp.sec, 7);
  EXPECT_EQ(buffer.message().audio.info.format, audio_common_dsp::kPaInt16);
  EXPECT_EQ(buffer.message().audio.info.chunk, 2);
  EXPECT_EQ(buffer.message().audio.audio_data.int16_data,
            (std::vector<int16_t>{20, 30}));
  EXPECT_TRUE(buffer.message().audio.audio_data.float32_data.empty());

  buffer.append(make_int16_audio({50}, 99));
  EXPECT_EQ(buffer.size(), 3u);
  EXPECT_EQ(buffer.message().audio.info.chunk, 3);
  EXPECT_EQ(buffer.message().audio.audio_data.int16_data,
            (std::vector<int16_t>{20, 30, 50}));
  EXPECT_EQ(buffer.message().header.stamp.sec, 7);
}

TEST(AudioBuffer, TrimsFrontAndClears) {
  AudioBuffer buffer;
  buffer.append(make_int16_audio({1, 2, 3, 4}, 5));

  buffer.trim_front(1);
  ASSERT_EQ(buffer.size(), 3u);
  EXPECT_EQ(buffer.message().audio.audio_data.int16_data,
            (std::vector<int16_t>{2, 3, 4}));
  EXPECT_EQ(buffer.message().audio.info.chunk, 3);
  EXPECT_EQ(buffer.message().header.stamp.sec, 4);
  EXPECT_EQ(buffer.message().header.stamp.nanosec, 999937500u);

  buffer.trim_front(3);
  EXPECT_TRUE(buffer.empty());
  EXPECT_EQ(buffer.size(), 0u);
}

TEST(AudioBuffer, PadsSilenceWithZeroForSignedFormats) {
  AudioBuffer buffer;
  buffer.append(make_int16_audio({1, 2}));

  buffer.pad_silence(2);
  ASSERT_EQ(buffer.size(), 4u);
  EXPECT_EQ(buffer.message().audio.info.chunk, 4);
  EXPECT_EQ(buffer.message().audio.audio_data.int16_data,
            (std::vector<int16_t>{1, 2, 0, 0}));
}

TEST(AudioBuffer, PadsSilenceWithMidpointForUInt8) {
  AudioBuffer buffer;
  buffer.append(make_uint8_audio({10, 20}));

  buffer.pad_silence(2);
  ASSERT_EQ(buffer.size(), 4u);
  EXPECT_EQ(buffer.message().audio.audio_data.uint8_data,
            (std::vector<uint8_t>{10, 20, 128, 128}));
}

TEST(AudioBuffer, RejectsMetadataMismatch) {
  AudioBuffer buffer;
  buffer.append(make_int16_audio({1, 2}));

  EXPECT_THROW(buffer.append(make_float_audio({1.0f})), std::invalid_argument);
  EXPECT_EQ(buffer.size(), 2u);
}

TEST(AudioBuffer, RejectsOutOfRangeSlice) {
  AudioBuffer buffer;
  const auto source = make_int16_audio({1, 2, 3});

  EXPECT_THROW(buffer.append_from(source, 2, 2), std::out_of_range);
  EXPECT_THROW(buffer.append_from(source, 4, 0), std::out_of_range);
  EXPECT_TRUE(buffer.empty());
}

TEST(AudioBuffer, RejectsPaddingEmptyBuffer) {
  AudioBuffer buffer;

  EXPECT_THROW(buffer.pad_silence(1), std::logic_error);
}

TEST(AudioBuffer, RejectsNonMonoAudio) {
  AudioBuffer buffer;
  auto audio = make_int16_audio({1, 2});
  audio.audio.info.channels = 2;

  EXPECT_THROW(buffer.append(audio), std::invalid_argument);
}

TEST(AudioBuffer, RejectsUnsupportedFormatInSampleCount) {
  audio_common_msgs::msg::AudioData data;

  EXPECT_THROW(silero_vad::audio_sample_count(data, 99), std::invalid_argument);
}
