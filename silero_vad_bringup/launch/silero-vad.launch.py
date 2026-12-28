# Copyright (c) 2026 Miguel Ángel González Santamarta
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.


import os
from launch_ros.actions import Node
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.parameter_descriptions import ParameterValue
from ament_index_python.packages import get_package_share_directory


def generate_launch_description():

    config_dir = os.path.join(get_package_share_directory("silero_vad_bringup"), "config")

    namespace = LaunchConfiguration("namespace")
    silero_vad_params_file = LaunchConfiguration("silero_vad_params_file")
    silero_vad_enabled = LaunchConfiguration("silero_vad_enabled")
    vad_audio_topic = LaunchConfiguration("vad_audio_topic")

    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "namespace",
                default_value="silero_vad",
                description="ROS namespace for the Silero VAD node",
            ),
            DeclareLaunchArgument(
                "silero_vad_params_file",
                default_value=os.path.join(config_dir, "silero_vad.yaml"),
                description="Path to the Silero VAD node parameters file",
            ),
            DeclareLaunchArgument(
                "silero_vad_enabled",
                default_value="False",
                description="Whether to enable Silero VAD on startup",
            ),
            DeclareLaunchArgument(
                "vad_audio_topic",
                default_value="/audio/in",
                description="Audio topic consumed by Silero VAD",
            ),
            Node(
                package="silero_vad_ros",
                executable="silero_vad_node",
                name="silero_vad_node",
                namespace=namespace,
                parameters=[
                    silero_vad_params_file,
                    {
                        "enabled": ParameterValue(silero_vad_enabled, value_type=bool),
                    },
                ],
                remappings=[("audio", vad_audio_topic)],
            ),
        ]
    )
