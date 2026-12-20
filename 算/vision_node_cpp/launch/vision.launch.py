import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    pkg_share = get_package_share_directory("vision_node_cpp")
    default_config = os.path.join(pkg_share, "config", "config.yaml")

    mode = LaunchConfiguration("mode")
    fire_enable = LaunchConfiguration("fire_enable")
    use_sim_time = LaunchConfiguration("use_sim_time")
    show_window = LaunchConfiguration("show_window")
    config_file = LaunchConfiguration("config_file")

    return LaunchDescription([
        DeclareLaunchArgument(
            "mode", default_value="0",
            description="0=detect only, 1=aim, 2=aim and fire"),
        DeclareLaunchArgument(
            "fire_enable", default_value="false",
            description="Explicit master switch for firing"),
        DeclareLaunchArgument(
            "use_sim_time", default_value="true",
            description="Use Gazebo /clock as ROS time"),
        DeclareLaunchArgument(
            "show_window", default_value="false",
            description="Open a local OpenCV window with the live camera image"),
        DeclareLaunchArgument(
            "config_file", default_value=default_config,
            description="Algorithm parameter YAML"),
        Node(
            package="vision_node_cpp",
            executable="vision_node_cpp",
            name="vision_node_cpp",
            output="screen",
            parameters=[{
                "use_sim_time": use_sim_time,
                "mode": mode,
                "fire_enable": fire_enable,
                "show_window": show_window,
                "config_file": config_file,
                "publish_debug_image": True,
            }],
        ),
    ])
