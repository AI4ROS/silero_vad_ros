# silero_vad_ros

ROS 2 packages for [Silero VAD](https://github.com/snakers4/silero-vad), using [audio_common](https://github.com/mgonzs13/audio_common) for audio input. This repository provides a reusable VAD node for ASR projects.

## Packages

| Package                  | Description                                              |
| ------------------------ | -------------------------------------------------------- |
| `silero_vad_ros`         | `silero_vad_node` lifecycle node and Silero VAD iterator |
| `silero_vad_bringup`     | Launch file and parameter files                          |
| `silero_vad_hfhub_vendor`| Hugging Face Hub C++ client vendor package               |

## Installation

```shell
cd ~/ros2_ws/src
git clone https://github.com/AI4ROS/silero_vad_ros.git
cd ~/ros2_ws
vcs import src < src/silero_vad_ros/dependencies.repos
rosdep install --from-paths src --ignore-src -r -y
colcon build
```

## Usage

```shell
ros2 launch silero_vad_bringup silero-vad.launch.py
```

To run it in a namespace matching an ASR node, for example `/whisper`:

```shell
ros2 launch silero_vad_bringup silero-vad.launch.py namespace:=whisper
```

Other launch arguments:

| Argument                 | Default             | Description                                  |
| ------------------------ | ------------------- | -------------------------------------------- |
| `namespace`              | `silero_vad`        | ROS namespace for `silero_vad_node`          |
| `silero_vad_enabled`     | `False`             | Enable VAD on startup                        |
| `vad_audio_topic`        | `/audio/in`         | Input audio topic remapped to `audio`        |
| `silero_vad_params_file` | `config/silero_vad.yaml` | Path to the parameter file              |

## Interfaces

| Interface                      | Type                                 | Description                                  |
| ------------------------------ | ------------------------------------ | -------------------------------------------- |
| `/silero_vad/audio` (remapped) | `audio_common_msgs/msg/AudioStamped` | Audio input                                  |
| `/silero_vad/vad`              | `std_msgs/msg/Float32MultiArray`     | Detected speech segments (16 kHz float32)    |
| `/silero_vad/enable_vad`       | `std_srvs/srv/SetBool`               | Enables/disables VAD                         |

In a namespace such as `whisper`, the topics are `/whisper/vad` and `/whisper/enable_vad`.

## Parameters

| Param            | Type    | Default                      | Description                                                          |
| ---------------- | ------- | ---------------------------- | -------------------------------------------------------------------- |
| `enabled`        | `bool`  | `false`                      | Enable VAD                                                           |
| `model.repo`     | `string`| `"mgonzs13/silero-vad-onnx"` | Hugging Face repository for the model                                |
| `model.filename` | `string`| `"silero_vad.onnx"`          | Model filename in the repository                                     |
| `model.path`     | `string`| `""`                         | Local model path; if empty, downloaded from `model.repo`             |
| `sample_rate`    | `int`   | `16000`                      | Audio sample rate (Hz)                                               |
| `frame_size_ms`  | `int`   | `32`                         | VAD frame size (ms)                                                  |
| `threshold`      | `float` | `0.5`                        | Speech probability threshold                                         |
| `min_silence_ms` | `int`   | `500`                        | Silence duration to end speech (ms)                                  |
| `speech_pad_ms`  | `int`   | `100`                        | Padding around speech segments (ms)                                  |

## License

MIT License. See `LICENSE`.
