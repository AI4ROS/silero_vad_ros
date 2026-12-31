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

#include "silero_vad/audio_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "audio_common_dsp/sample_format.hpp"
#include "builtin_interfaces/msg/time.hpp"

namespace silero_vad {
namespace {

template <typename Fn>
decltype(auto) visit_audio_array(audio_common_msgs::msg::AudioData &data,
                                 int format, Fn &&fn) {
  switch (format) {
  case audio_common_dsp::kPaFloat32:
    return fn(data.float32_data);
  case audio_common_dsp::kPaInt32:
    return fn(data.int32_data);
  case audio_common_dsp::kPaInt16:
    return fn(data.int16_data);
  case audio_common_dsp::kPaInt8:
    return fn(data.int8_data);
  case audio_common_dsp::kPaUInt8:
    return fn(data.uint8_data);
  default:
    throw std::invalid_argument("Unsupported audio format: " +
                                std::to_string(format));
  }
}

template <typename Fn>
decltype(auto) visit_audio_array(const audio_common_msgs::msg::AudioData &data,
                                 int format, Fn &&fn) {
  switch (format) {
  case audio_common_dsp::kPaFloat32:
    return fn(data.float32_data);
  case audio_common_dsp::kPaInt32:
    return fn(data.int32_data);
  case audio_common_dsp::kPaInt16:
    return fn(data.int16_data);
  case audio_common_dsp::kPaInt8:
    return fn(data.int8_data);
  case audio_common_dsp::kPaUInt8:
    return fn(data.uint8_data);
  default:
    throw std::invalid_argument("Unsupported audio format: " +
                                std::to_string(format));
  }
}

void shift_stamp_front(builtin_interfaces::msg::Time &stamp, int rate,
                       std::size_t samples) {
  if (rate <= 0 || samples == 0) {
    return;
  }
  const int64_t removed_ns =
      static_cast<int64_t>((static_cast<double>(samples) * 1e9) / rate);
  int64_t total_ns = static_cast<int64_t>(stamp.sec) * 1000000000LL +
                     stamp.nanosec - removed_ns;
  if (total_ns < 0) {
    total_ns = 0;
  }
  stamp.sec = static_cast<int32_t>(total_ns / 1000000000LL);
  stamp.nanosec = static_cast<uint32_t>(total_ns % 1000000000LL);
}

} // namespace

std::size_t audio_sample_count(const audio_common_msgs::msg::AudioData &data,
                               int format) {
  return visit_audio_array(data, format,
                           [](const auto &samples) { return samples.size(); });
}

void AudioBuffer::append(const audio_common_msgs::msg::AudioStamped &audio) {
  this->append_from(
      audio, 0,
      audio_sample_count(audio.audio.audio_data, audio.audio.info.format));
}

void AudioBuffer::append_from(const audio_common_msgs::msg::AudioStamped &audio,
                              std::size_t offset, std::size_t count) {
  if (audio.audio.info.channels != 1) {
    throw std::invalid_argument("Only mono audio is supported");
  }

  const int format = audio.audio.info.format;
  const std::size_t source_size =
      audio_sample_count(audio.audio.audio_data, format);
  if (offset > source_size || count > source_size - offset) {
    throw std::out_of_range("Audio slice is out of range");
  }
  if (count == 0) {
    return;
  }

  if (!this->initialized_) {
    this->buffer_ = audio_common_msgs::msg::AudioStamped();
    this->buffer_.header = audio.header;
    this->buffer_.audio.info = audio.audio.info;
    this->buffer_.audio.info.chunk = 0;
    this->initialized_ = true;
    this->samples_ = 0;
  } else {
    this->ensure_compatible(audio);
  }

  visit_audio_array(
      this->buffer_.audio.audio_data, this->buffer_.audio.info.format,
      [&](auto &dst) {
        visit_audio_array(audio.audio.audio_data, format, [&](const auto &src) {
          const auto first = src.begin() + static_cast<std::ptrdiff_t>(offset);
          dst.insert(dst.end(), first,
                     first + static_cast<std::ptrdiff_t>(count));
        });
      });

  this->samples_ += count;
  this->buffer_.audio.info.chunk = static_cast<int32_t>(this->samples_);
}

void AudioBuffer::trim_front(std::size_t count) {
  if (count == 0) {
    return;
  }
  if (count >= this->samples_) {
    this->clear();
    return;
  }

  visit_audio_array(this->buffer_.audio.audio_data,
                    this->buffer_.audio.info.format, [count](auto &samples) {
                      samples.erase(samples.begin(),
                                    samples.begin() +
                                        static_cast<std::ptrdiff_t>(count));
                    });
  shift_stamp_front(this->buffer_.header.stamp, this->buffer_.audio.info.rate,
                    count);

  this->samples_ -= count;
  this->buffer_.audio.info.chunk = static_cast<int32_t>(this->samples_);
}

void AudioBuffer::pad_silence(std::size_t count) {
  if (count == 0) {
    return;
  }
  if (!this->initialized_) {
    throw std::logic_error("Cannot pad an empty audio buffer");
  }

  const int format = this->buffer_.audio.info.format;
  visit_audio_array(
      this->buffer_.audio.audio_data, format, [count, format](auto &samples) {
        using Sample = typename std::decay_t<decltype(samples)>::value_type;
        const Sample silence = format == audio_common_dsp::kPaUInt8
                                   ? static_cast<Sample>(128)
                                   : static_cast<Sample>(0);
        samples.insert(samples.end(), count, silence);
      });

  this->samples_ += count;
  this->buffer_.audio.info.chunk = static_cast<int32_t>(this->samples_);
}

void AudioBuffer::clear() {
  this->buffer_ = audio_common_msgs::msg::AudioStamped();
  this->samples_ = 0;
  this->initialized_ = false;
}

bool AudioBuffer::empty() const { return this->samples_ == 0; }

std::size_t AudioBuffer::size() const { return this->samples_; }

const audio_common_msgs::msg::AudioStamped &AudioBuffer::message() const {
  return this->buffer_;
}

void AudioBuffer::ensure_compatible(
    const audio_common_msgs::msg::AudioStamped &audio) const {
  if (this->buffer_.audio.info.format != audio.audio.info.format ||
      this->buffer_.audio.info.channels != audio.audio.info.channels ||
      this->buffer_.audio.info.rate != audio.audio.info.rate) {
    throw std::invalid_argument("Audio metadata does not match buffered audio");
  }
}

} // namespace silero_vad
