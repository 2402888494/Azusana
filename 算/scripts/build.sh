#!/usr/bin/env bash
# 一键构建：Gazebo 系统插件 + 单个 colcon 工作区（interfaces / sim / vision）
# 适用：Ubuntu 24.04 + ROS 2 Jazzy + Gazebo Harmonic
#
#   ./scripts/build.sh
#   ./scripts/build.sh --packages-select vision_node_cpp
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
JOBS="$(nproc 2>/dev/null || echo 4)"

# ROS 2 的 rosidl 生成器在含中文/非 ASCII 字符的路径下会生成出截断路径并构建失败。
# 这里提前拦截，给出可执行的修复办法（复制到纯 ASCII 路径）。
if printf '%s' "$ROOT" | LC_ALL=C grep -q '[^ -~]'; then
  cat >&2 <<'EOF'
[build] 错误：工程路径包含中文或其他非 ASCII 字符：
EOF
  echo "        $ROOT" >&2
  cat >&2 <<EOF
        ROS 2 rosidl 在非 ASCII 路径下会构建失败。请先把整个工程复制到纯英文路径，例如：
          cp -a "$ROOT" ~/robomini_build
          cd ~/robomini_build && ./scripts/build.sh
        （复制后不要继续在原中文路径下执行 colcon build。）
EOF
  exit 1
fi

if [ -z "${ROS_DISTRO:-}" ]; then
  if [ -f /opt/ros/jazzy/setup.bash ]; then
    # shellcheck disable=SC1091
    source /opt/ros/jazzy/setup.bash
  else
    echo "请先激活 ROS 2 Jazzy 环境（source /opt/ros/jazzy/setup.bash 或 conda activate ...）" >&2
    exit 1
  fi
fi

echo "[build] 1/2 Gazebo 插件 -> sim/gz_plugins/install"
cmake -S "$ROOT/sim/gz_plugins" -B "$ROOT/sim/gz_plugins/build" -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build "$ROOT/sim/gz_plugins/build" -j"$JOBS"
cmake --install "$ROOT/sim/gz_plugins/build"

echo "[build] 2/2 colcon 工作区 -> $ROOT/install"
cd "$ROOT"
# ROS setup.bash 在 set -u 下不兼容，colcon 由已激活环境提供
set +u
colcon build --base-paths sim/ros2_ws/src vision_node_cpp --symlink-install \
  --cmake-args -DCMAKE_BUILD_TYPE=Release "$@"
set -u

echo "[build] 完成。运行前请："
echo "  source ${ROS_DISTRO:+/opt/ros/$ROS_DISTRO/setup.bash}"
echo "  source $ROOT/install/setup.bash"
echo "  export ROBOMINI_SIM_ROOT=$ROOT/sim"
