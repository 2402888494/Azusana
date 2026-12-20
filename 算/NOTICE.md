# 来源与许可说明

本仓库包含两部分来源不同的代码。

## 1. 仿真平台

`sim/` 来自赛事提供的 `robomini_sim`（ROBOMINI 自瞄仿真平台）。
其许可证为 MIT，见 `sim/LICENSE`；规则手册与比赛资料版权归华南虎机器人实验室（SCUT RobotLab）所有。
本队对仿真平台做了以下少量修复，以保证四阶段长时间稳定运行：

- `rune_referee.py`：灯效周期重发时间窗口由 5 s 增加到 3600 s，避免丢一条灯效消息后永久脱节；
- `rune_state_machine.py`：只剩最后一个未激活靶时不再执行 3 s 换靶，避免 `pending=None` 死锁；
- `RobominiSim.cc`：保留（并使用了）插件里针对未命中诊断的调试日志；
- `gz_plugins/CMakeLists.txt`：增加 `-Wl,--as-needed`，避免与视觉无关的 PulseAudio/FFmpeg 库被强行加载（便于在没有系统 ROS 的 conda 环境中构建）。

## 2. 视觉算法

视觉算法包 `vision_node_cpp/` 在公开仓库
<https://github.com/AustinFengbx/vision_node_cpp>（`package.xml` 中声明 MIT）
的参考实现基础上整理和修改。原作者：AustinFengbx。

本次新增或加强：

- 将 OpenCV 线程数限制为 1，解决 60 fps 下 OpenCV 多线程开销反而拖慢处理的问题；
- 目标角速度估计改为“云台角速度 + 位姿相对角速度”，并修正增量控制中提前量的增益缩放；
- 稳定性门控、单发冷却、本机实时窗口、演示录制节点；
- 离线自检中的灯条间距改为读取配置，避免测距与模型不一致；
- 自动四阶段测试脚本、技术文档、演示视频。

## 3. 参考的公开资料

- 华南理工大学 华南虎战队，RM2025 能量机关自瞄算法开源（神符多角点识别方案）：
  <https://bbs.robomaster.com/article/803708>
- 同济大学 SuperPower 战队，RM2025 自瞄算法开源 `sp_vision_25`：
  <https://bbs.robomaster.com/article/803315>
- 仿真平台 `robomini_sim` 与本文档提到的其他开源资料，均按其各自许可证使用。
