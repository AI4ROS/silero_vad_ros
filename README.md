# silero_vad_ros

This repository provides a set of ROS 2 packages to integrate [Silero VAD](https://github.com/snakers4/silero-vad) into ROS 2 using [audio_common](https://github.com/mgonzs13/audio_common) for audio input and [huggingface-hub-cpp](https://github.com/AI4ROS/huggingface-hub-cpp) for model downloads. It provides a reusable VAD node for ASR projects such as [whisper_ros](https://github.com/mgonzs13/whisper_ros) and [tinyasr_ros](https://github.com/AI4ROS/tinyasr_ros).

<div align="center">

[![License: MIT](https://img.shields.io/badge/GitHub-MIT-informational)](https://opensource.org/license/mit) [![GitHub release](https://img.shields.io/github/release/AI4ROS/silero_vad_ros.svg)](https://github.com/AI4ROS/silero_vad_ros/releases) [![Code Size](https://img.shields.io/github/languages/code-size/AI4ROS/silero_vad_ros.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros?branch=main) [![Last Commit](https://img.shields.io/github/last-commit/AI4ROS/silero_vad_ros.svg)](https://github.com/AI4ROS/silero_vad_ros/commits/main) [![GitHub issues](https://img.shields.io/github/issues/AI4ROS/silero_vad_ros)](https://github.com/AI4ROS/silero_vad_ros/issues) [![GitHub pull requests](https://img.shields.io/github/issues-pr/AI4ROS/silero_vad_ros)](https://github.com/AI4ROS/silero_vad_ros/pulls) [![Contributors](https://img.shields.io/github/contributors/AI4ROS/silero_vad_ros.svg)](https://github.com/AI4ROS/silero_vad_ros/graphs/contributors) [![Python Formatter Check](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/python-formatter.yml/badge.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/python-formatter.yml?branch=main) [![C++ Formatter Check](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/cpp-formatter.yml/badge.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/cpp-formatter.yml?branch=main) [![Doxygen Deployment](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/doxygen-deployment.yml/badge.svg)](https://ai4ros.github.io/silero_vad_ros/latest)

| ROS 2 Distro |                           Branch                            |                                                                                                         Build status                                                                                                          |
| :----------: | :---------------------------------------------------------: | :---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------: |
|  **Humble**  | [`main`](https://github.com/AI4ROS/silero_vad_ros/tree/main) |  [![Humble Build](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/humble-build-test.yml/badge.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/humble-build-test.yml?branch=main)   |
|  **Jazzy**   | [`main`](https://github.com/AI4ROS/silero_vad_ros/tree/main) |    [![Jazzy Build](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/jazzy-build-test.yml/badge.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/jazzy-build-test.yml?branch=main)    |
|  **Kilted**  | [`main`](https://github.com/AI4ROS/silero_vad_ros/tree/main) |  [![Kilted Build](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/kilted-build-test.yml/badge.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/kilted-build-test.yml?branch=main)   |
| **Lyrical**  | [`main`](https://github.com/AI4ROS/silero_vad_ros/tree/main) | [![Lyrical Build](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/lyrical-build-test.yml/badge.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/lyrical-build-test.yml?branch=main) |
| **Rolling**  | [`main`](https://github.com/AI4ROS/silero_vad_ros/tree/main) | [![Rolling Build](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/rolling-build-test.yml/badge.svg?branch=main)](https://github.com/AI4ROS/silero_vad_ros/actions/workflows/rolling-build-test.yml?branch=main) |

</div>

## Table of Contents

1. [Packages](#packages)
2. [Related Projects](#related-projects)
3. [Installation](#installation)
4. [Docker](#docker)
5. [Usage](#usage)
6. [Interfaces](#interfaces)
7. [Params](#params)

## Packages

| Package              | Description                                              |
| -------------------- | -------------------------------------------------------- |
| `silero_vad_ros`     | `silero_vad_node` lifecycle node and Silero VAD iterator |
| `silero_vad_bringup` | Launch file and parameter files                          |

## Related Projects

- [whisper_ros](https://github.com/mgonzs13/whisper_ros) &rarr; Speech-to-text with whisper.cpp using `silero_vad_ros` for VAD.
- [tinyasr_ros](https://github.com/AI4ROS/tinyasr_ros) &rarr; Lightweight multilingual speech-to-text with tinyasr using `silero_vad_ros` for VAD.

## Installation

Silero VAD runs on CPU using the [onnxruntime_vendor](https://github.com/ros-controls/onnxruntime_vendor) package from the ROS distro.

```shell
cd ~/ros2_ws/src
git clone https://github.com/AI4ROS/silero_vad_ros.git
cd ~/ros2_ws
vcs import src < src/silero_vad_ros/dependencies.repos
rosdep install --from-paths src --ignore-src -r -y
colcon build
```

## Docker

Build the silero_vad_ros docker:

```shell
docker build -t silero_vad_ros .
```

Run the docker container:

```shell
docker run -it --rm silero_vad_ros
```

## Usage

Run Silero VAD:

```shell
ros2 launch silero_vad_bringup silero-vad.launch.py
```

To run it in a namespace matching an ASR node, for example `/whisper`:

```shell
ros2 launch silero_vad_bringup silero-vad.launch.py namespace:=whisper
```

Other launch arguments:

| Argument                 | Default                  | Description                           |
| ------------------------ | ------------------------ | ------------------------------------- |
| `namespace`              | `silero_vad`             | ROS namespace for `silero_vad_node`   |
| `silero_vad_enabled`     | `False`                  | Enable VAD on startup                 |
| `vad_audio_topic`        | `/audio/in`              | Input audio topic remapped to `audio` |
| `silero_vad_params_file` | `config/silero_vad.yaml` | Path to the parameter file            |

## Interfaces

| Interface                      | Type                                 | Description                               |
| ------------------------------ | ------------------------------------ | ----------------------------------------- |
| `/silero_vad/audio` (remapped) | `audio_common_msgs/msg/AudioStamped` | Audio input                               |
| `/silero_vad/vad`              | `std_msgs/msg/Float32MultiArray`     | Detected speech segments (16 kHz float32) |
| `/silero_vad/enable_vad`       | `std_srvs/srv/SetBool`               | Enables/disables VAD                      |

In a namespace such as `whisper`, the topics are `/whisper/vad` and `/whisper/enable_vad`.

## Params

### Model Parameters (`model.*`)

| Param            | Type     | Default                      | Description                                                      |
| ---------------- | -------- | ---------------------------- | ---------------------------------------------------------------- |
| `model.repo`     | `string` | `"mgonzs13/silero-vad-onnx"` | Hugging Face repository for the model.                           |
| `model.filename` | `string` | `"silero_vad.onnx"`          | Model filename in the repository.                                |
| `model.path`     | `string` | `""`                         | Local path to the model. If empty, downloaded from `model.repo`. |

### VAD Parameters

| Param            | Type    | Default | Description                          |
| ---------------- | ------- | ------- | ------------------------------------ |
| `enabled`        | `bool`  | `false` | Enable VAD.                          |
| `sample_rate`    | `int32` | `16000` | Audio sample rate (Hz).              |
| `frame_size_ms`  | `int32` | `32`    | VAD frame size (ms).                 |
| `threshold`      | `float` | `0.5`   | Speech probability threshold.        |
| `min_silence_ms` | `int32` | `500`   | Silence duration to end speech (ms). |
| `speech_pad_ms`  | `int32` | `100`   | Padding around speech segments (ms). |
