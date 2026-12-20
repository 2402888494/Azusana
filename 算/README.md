# ROBOMINI 2027 机甲杯 · 能量机关自瞄算法考核

参赛队伍：**华夏奶龙队**

面向“算法考核”四项题目的完整实现：识别能量机关“待激活 / 已激活”灯效并标注、调用相机并实时显示、解算待激活靶位姿并计算枪管转角、在 Gazebo 仿真中完成四阶段击打。

工程包含：

- 可一键构建的视觉算法包 `vision_node_cpp`（C++17 / ROS 2 Jazzy / OpenCV）
- 竞赛方仿真平台副本 `sim/`（Gazebo Harmonic，含本队为完整复现所做的少量修复）
- 技术文档（Markdown / PDF / Word）、离线自检、演示录像与自动化测试脚本

![四阶段画面](docs/images/stages_contact.png)

## 一、实测结果

视频录自一次完整的默认配置运行（四阶段自动推进，`auto` 模式）：

| 阶段 | 难度 | 有效命中 / 发弹 | 单发分值 | 小计 |
|---|---|---:|---:|---:|
| 固定靶 | fixed | 5 / 5 | 30 | 150 |
| 随机固定靶 | random_fixed | 5 / 5 | 40 | 200 |
| 小能量机关 | small（60°/s） | 5 / 5 | 50 | 250 |
| 大能量机关 | big（峰值 120°/s） | 5 / 6 | 60 | 300 |
| **合计** | | **20 / 21（95.2%）** | | **900** |

- 四阶段完成时间：约 **28 秒**（仿真时钟）。
- 视觉处理：平均约 **56 fps**；相机 1280×720，实测约 59 fps。
- 整段识别统计：`found=97.0%`、`aim=98.7%`（包含阶段切换瞬间没有待激活靶的空帧）。
- 视频展示的一轮为 20/21；正常 60 fps 条件下多轮复测均能完成四阶段，单轮有效命中率在 80%–100% 之间波动，主要受渲染帧率和动靶提前量估计影响。若录像或 GUI 把相机帧率拖到 20 fps 左右，命中率会明显下降。
- 离线自检：灯效、位姿、提前量、模糊降级共 7 组用例全部通过。

演示视频：[demo/robomini_demo.mp4](demo/robomini_demo.mp4)（1600×900，H.264，约 38 秒，含片头、完整四阶段与成绩片尾）。

## 二、快速开始

环境要求：Ubuntu 24.04、ROS 2 Jazzy、Gazebo Harmonic（gz-sim 8.15/8.16）、C++17、OpenCV ≥ 4.6、cmake ≥ 3.16。

> **构建路径必须是纯 ASCII（不能含中文目录）**：ROS 2 的 rosidl 生成器在非 ASCII 路径下会写出截断路径并构建失败，`scripts/build.sh` 会提前检查并报错。若当前目录路径含中文，请先复制到英文路径再构建：
>
> ```bash
> cp -a . ~/robomini_build
> cd ~/robomini_build
> ./scripts/build.sh
> ```

```bash
# 1) 构建 Gazebo 插件 + 单个 colcon 工作区（interfaces / sim / vision）
source /opt/ros/jazzy/setup.bash
./scripts/build.sh

# 2) 启动无头仿真（推荐；GUI 渲染会明显拖慢相机帧率）
./scripts/run_sim.sh

# 3) 另开终端：启动视觉节点
#    0=只识别  1=只瞄准  2=瞄准+开火（模式 2 默认打开 fire_enable）
./scripts/run_vision.sh 2

# 4) 看识别标注
ros2 run vision_node_cpp snap --ros-args -p topic:=/vision/debug_image -p out:=snap.png
# 或 ros2 run rqt_image_view rqt_image_view /vision/debug_image
```

如需本地实时窗口（不依赖 rqt）：

```bash
SHOW_WINDOW=true ./scripts/run_vision.sh 2
```

`scripts/run_sim.sh` 和 `scripts/run_trial.py` 会自动设置 `ROBOMINI_SIM_ROOT`。如果你手动执行 `ros2 launch robomini_sim sim.launch.py`，请在仓库根目录先执行 `export ROBOMINI_SIM_ROOT=$PWD/sim`，否则 launch 找不到 `sim/` 下的场地与插件资源。

一键自动跑四阶段测试（会自行启动/停止仿真，并可选录像）：

```bash
source /opt/ros/jazzy/setup.bash
source install/setup.bash
python3 scripts/run_trial.py --run-dir /tmp/trial --record
# 输出：/tmp/trial/summary.json、vision.log、sim.log、frames/
```

> 运行前先确认没有残留的 `gz sim` / `parameter_bridge` / 视觉节点进程；CPU 被占用会把相机帧率从 60 拉到 20 以下，直接影响动靶命中率。

## 三、四项考核点对应实现

1. **识别两种灯效并标注**：HSV 红/蓝双阈值 → 轮廓与最小外接矩形筛选 → 自适应单链接聚类 → 按灯条数与共线关系判定 PENDING（4 条全亮）/ ACTIVATED（2 条对侧切向灯条）→ 绿圈 PENDING、橙圈 ACT、五靶轨迹圆与计数值叠加到原图。实现见 [vision_node_cpp/src/legacy/rune.cpp](vision_node_cpp/src/legacy/rune.cpp)。
2. **调用相机并实时显示**：订阅 `/camera/image_raw`（SensorDataQoS）与 `/camera/camera_info`，内参自动读取；`/vision/debug_image` 以 reliable QoS 发布；支持 rqt_image_view、`snap` 单帧、OpenCV 本地窗口三种查看方式。
3. **位姿与枪管转角**：四灯条十字点 PnP（IPPE + iterative，LM 精修）+ 灯条半径反推深度兜底；输出相对光轴偏航/俯仰，叠加相机—枪口偏置和弹道下坠补偿；详细公式见技术文档第 4 章。
4. **四阶段击打**：增量闭环（增益 0.8、死区 0.005 rad）+ 目标角速度估计与提前量 + 5 帧稳定门控（1.5°）+ 900 ms 单发冷却；丢目标 200 ms 内保持、连续丢失回到搜索位。实现见 [vision_node_cpp/src/vision_node.cpp](vision_node_cpp/src/vision_node.cpp)。

## 四、目录结构

```
robomini_submission/
├── README.md
├── LICENSE
├── NOTICE.md
├── scripts/
│   ├── build.sh              # 构建插件 + colcon 工作区
│   ├── run_sim.sh            # 启动/停止仿真
│   ├── run_vision.sh         # 启动视觉节点
│   ├── run_trial.py          # 自动四阶段测试 + 可选录像
│   └── wait_stages.py        # 等待四阶段完成（独立调试用）
├── vision_node_cpp/          # 视觉算法包
│   ├── src/vision_node.cpp   # ROS 管线、闭环、开火门控、本地显示
│   ├── src/detector.cpp      # 检测→位姿→瞄准适配层
│   ├── src/legacy/rune.cpp   # 灯条检测、聚类、灯效判定、标注
│   ├── src/legacy/pose.cpp   # PnP、枪管角、弹道、提前量
│   ├── src/legacy/selftest.cpp
│   ├── src/demo_recorder.cpp # 调试画面 + 状态侧栏 → JPEG 帧序列
│   └── config/config.yaml
├── sim/                      # robomini_sim 仿真平台副本
├── docs/
│   ├── ROBOMINI算法考核技术文档.pdf
│   ├── ROBOMINI算法考核技术文档.docx
│   ├── 技术文档.md
│   └── images/
├── demo/robomini_demo.mp4
```

注：仓库不再使用顶层软链接；仿真资源由脚本通过 `ROBOMINI_SIM_ROOT=sim` 定位。

## 五、已验证的环境与调参

本地实测环境：Ubuntu 24.04、ROS 2 Jazzy、Gazebo Harmonic 8.16、OpenCV 5.0、C++17。没有独立显卡时使用 `render_backend:=cpu`（headless + llvmpipe）也可以稳定跑到约 59 fps 的相机输出。

关键默认参数（节点参数用 `-p key:=value`，算法参数在 `config.yaml`）：

| 参数 | 默认值 | 说明 |
|---|---|---|
| `gain` | 0.8 | 60 fps、headless 下调出的闭环增益；相机帧率低于 40 时可降到 0.5–0.6 |
| `deadband` | 0.005 rad | 控制死区 |
| `lead_enable` | true | 用“云台角速度 + 相对图像角速度”估计目标角速度，再乘飞行/伺服延迟 |
| `lead_filter_alpha` | 0.05 | 角速度低通系数 |
| `gate_use_lead` | false | 开火门控使用原始残差；逐参数调节时可开启对照 |
| `aim_tolerance_deg` | 1.5 | 开火前稳定残差门限 |
| `fire_stable_frames` | 5 | 连续稳定帧数 |
| `single_shot` / `shot_interval_ms` | true / 900 | 单发模式与冷却，避免换靶后继续打旧靶 |
| `target.bar_span_mm` | 110 | 规则标称对侧灯条中心距；仿真模型几何约 95 mm，可改 95/98 对照 |
| `aim.muzzle_y_m` / `muzzle_z_m` | 0.075 / 0.059 | 相机与枪口位置差（仿真模型实测） |

如果自己机器的相机帧率或伺服响应不同，建议先在 `mode:=1` 下观察残差是否收敛，再调 `gain` 和 `lead_filter_alpha`，最后再打开 `mode:=2`。

## 六、提交前请确认

- 技术文档封面队伍名称为“华夏奶龙队”，`vision_node_cpp/package.xml` 的 maintainer 信息已填写。
- 机甲杯网站提交包不包含 `.git`；Git 历史与仓库托管请使用单独的 Git 上传包。
- 如果赛事要求原创声明，请按赛事规则确认对外部开源参考的引用方式。

## 七、来源与许可

- 仿真平台 `sim/`：来自赛事提供的 `robomini_sim`（MIT，见 `sim/LICENSE`）。本队仅修复了灯效刷新窗口、最后一个靶换靶死锁，以及构建链接时与本算法无关的库依赖问题。
- 视觉算法：在公开的 MIT 参考实现 [AustinFengbx/vision_node_cpp](https://github.com/AustinFengbx/vision_node_cpp) 基础上整理，并新增/加强了以下部分：OpenCV 单线程优化、目标角速度估计与提前量修正、开火门控与单发策略、本地实时窗口、演示录制节点、自动测试脚本、技术文档与视频。参考实现的作者与来源已在 `NOTICE.md` 中注明。
- 相关公开工作：华南理工大学 `rm_vision_core` 能量机关多角点方案、同济大学 `sp_vision_25` 自瞄框架（见 BBS 链接）。
