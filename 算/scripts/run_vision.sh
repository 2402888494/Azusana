#!/usr/bin/env bash
# 启动视觉节点。
#   ./scripts/run_vision.sh 0      # 只识别、不控制云台
#   ./scripts/run_vision.sh 1      # 闭环瞄准、不开火
#   ./scripts/run_vision.sh 2      # 闭环瞄准 + 单发开火（默认自动打开 fire_enable）
# 可选环境变量：SHOW_WINDOW=true 打开本地 OpenCV 实时窗口；FIRE_ENABLE=false 显式关闭开火。
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [ -z "${ROS_DISTRO:-}" ] && [ -f /opt/ros/jazzy/setup.bash ]; then
  # shellcheck disable=SC1091
  source /opt/ros/jazzy/setup.bash
fi
# shellcheck disable=SC1091
source "$ROOT/install/setup.bash"
MODE="${1:-0}"
FIRE_DEFAULT=false
if [ "$MODE" = "2" ]; then
  FIRE_DEFAULT=true
fi
FIRE="${FIRE_ENABLE:-$FIRE_DEFAULT}"
CONFIG="${CONFIG_FILE:-$ROOT/install/vision_node_cpp/share/vision_node_cpp/config/config.yaml}"
exec ros2 run vision_node_cpp vision_node_cpp --ros-args \
  -p use_sim_time:=true -p mode:="$MODE" -p fire_enable:="$FIRE" \
  -p config_file:="$CONFIG" -p show_window:="${SHOW_WINDOW:-false}"
