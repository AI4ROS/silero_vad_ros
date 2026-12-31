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

#include "silero_vad/frame_buffer.hpp"

#include <algorithm>
#include <stdexcept>

#include "silero_vad/audio_buffer.hpp"

namespace silero_vad {

FrameBuffer::FrameBuffer(std::size_t frame_size) : frame_size_(frame_size) {
  if (this->frame_size_ == 0) {
    throw std::invalid_argument("FrameBuffer frame size must be positive");
  }
}

void FrameBuffer::push(const audio_common_msgs::msg::AudioStamped &audio) {
  if (audio.audio.info.channels != 1) {
    throw std::invalid_argument("FrameBuffer only supports mono audio");
  }

  const std::size_t count =
      audio_sample_count(audio.audio.audio_data, audio.audio.info.format);
  if (count == 0) {
    return;
  }

  if (!this->chunks_.empty()) {
    const auto &info = this->chunks_.front().audio.info;
    if (info.format != audio.audio.info.format ||
        info.channels != audio.audio.info.channels ||
        info.rate != audio.audio.info.rate) {
      throw std::invalid_argument(
          "Audio metadata does not match buffered audio");
    }
  }

  this->chunks_.push_back(audio);
  this->pending_ += count;
}

bool FrameBuffer::pop(audio_common_msgs::msg::AudioStamped &frame) {
  if (this->pending_ < this->frame_size_) {
    return false;
  }

  AudioBuffer frame_buffer;
  std::size_t remaining = this->frame_size_;
  while (remaining > 0) {
    const auto &front = this->chunks_.front();
    const std::size_t total =
        audio_sample_count(front.audio.audio_data, front.audio.info.format);
    const std::size_t available = total - this->front_offset_;
    const std::size_t take = std::min(remaining, available);
    frame_buffer.append_from(front, this->front_offset_, take);

    this->front_offset_ += take;
    remaining -= take;
    if (this->front_offset_ >= total) {
      this->chunks_.pop_front();
      this->front_offset_ = 0;
    }
  }

  this->pending_ -= this->frame_size_;
  frame = frame_buffer.message();
  return true;
}

void FrameBuffer::clear() {
  this->chunks_.clear();
  this->front_offset_ = 0;
  this->pending_ = 0;
}

std::size_t FrameBuffer::pending() const { return this->pending_; }

} // namespace silero_vad
