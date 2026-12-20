#!/usr/bin/env bash
# 启动仿真（无头或 GUI），把 ROBOMINI_SIM_ROOT 指到本仓库自带的 sim/。
#   ./scripts/run_sim.sh            # 无头，推荐算法开发
#   ./scripts/run_sim.sh gui        # Gazebo GUI（需要 DISPLAY）
#   ./scripts/run_sim.sh stop
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [ -z "${ROS_DISTRO:-}" ] && [ -f /opt/ros/jazzy/setup.bash ]; then
  # shellcheck disable=SC1091
  source /opt/ros/jazzy/setup.bash
fi
# shellcheck disable=SC1091
source "$ROOT/install/setup.bash"
export ROBOMINI_SIM_ROOT="$ROOT/sim"
MODE="${1:-headless}"
case "$MODE" in
  headless)
    exec ros2 launch robomini_sim sim.launch.py \
      gui:=false partition:=${GZ_PARTITION:-robomini} render_backend:=${RENDER_BACKEND:-auto}
    ;;
  gui)
    exec ros2 launch robomini_sim sim.launch.py \
      gui:=true partition:=${GZ_PARTITION:-robomini} render_backend:=${RENDER_BACKEND:-cpu}
    ;;
  stop)
    pkill -f "gz sim" 2>/dev/null || true
    pkill -f "ros2 launch robomini_sim" 2>/dev/null || true
    pkill -f "parameter_bridge" 2>/dev/null || true
    pkill -f "robomini_sim/launcher_node" 2>/dev/null || true
    pkill -f "robomini_sim/rune_referee" 2>/dev/null || true
    echo "已停止仿真相关进程"
    ;;
  *)
    echo "用法: $0 [headless|gui|stop]" >&2
    exit 1
    ;;
esac
