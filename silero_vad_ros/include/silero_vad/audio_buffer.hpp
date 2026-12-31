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

#ifndef SILERO_VAD__AUDIO_BUFFER_HPP_
#define SILERO_VAD__AUDIO_BUFFER_HPP_

#include <cstddef>

#include "audio_common_msgs/msg/audio_data.hpp"
#include "audio_common_msgs/msg/audio_stamped.hpp"

namespace silero_vad {

/// @brief Returns the number of mono samples stored in @p data for @p format.
/// @throws std::invalid_argument if @p format is unsupported.
std::size_t audio_sample_count(const audio_common_msgs::msg::AudioData &data,
                               int format);

/// @brief Accumulates mono audio in its original AudioStamped encoding.
class AudioBuffer {
public:
  /// @brief Appends all samples from @p audio.
  void append(const audio_common_msgs::msg::AudioStamped &audio);

  /// @brief Appends @p count samples starting at @p offset from @p audio.
  void append_from(const audio_common_msgs::msg::AudioStamped &audio,
                   std::size_t offset, std::size_t count);

  /// @brief Removes the oldest @p count samples.
  void trim_front(std::size_t count);

  /// @brief Appends @p count silence samples in the buffer's format.
  void pad_silence(std::size_t count);

  /// @brief Drops all samples and metadata.
  void clear();

  /// @return True when no samples are buffered.
  bool empty() const;

  /// @return Number of buffered samples.
  std::size_t size() const;

  /// @return Buffered audio message, including metadata and header.
  const audio_common_msgs::msg::AudioStamped &message() const;

private:
  void
  ensure_compatible(const audio_common_msgs::msg::AudioStamped &audio) const;

  audio_common_msgs::msg::AudioStamped buffer_;
  std::size_t samples_{0};
  bool initialized_{false};
};

} // namespace silero_vad

#endif // SILERO_VAD__AUDIO_BUFFER_HPP_
