#!/usr/bin/env python3
"""自动跑一轮四阶段考核，输出成绩 JSON / 日志（可选同时录像）。

运行前必须已激活 ROS 2 环境并 source install/setup.bash，且没有其他仿真进程。

用法：
    python3 scripts/run_trial.py --run-dir /tmp/trial1 --record
    python3 scripts/run_trial.py --run-dir /tmp/trial2 --vision-param gain:=0.8 \
        --vision-param lead_enable:=false --vision-param aim_tolerance_deg:=1.5

脚本会：
  1. 启动无头仿真（partition 唯一，避免串扰）
  2. 等待 /camera/image_raw、/rune/state、/score 就绪
  3. 启动视觉节点（mode=2, fire_enable=true），可选启动 demo_recorder
  4. 等到四个阶段的 mode_hits 都 >= required，停下并写 summary.json
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

import rclpy
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Image

from robomini_interfaces.msg import RuneState, ScoreBoard


ROOT = Path(__file__).resolve().parent.parent
# 自动把仿真根目录传给 ros2 launch，避免依赖仓库根目录下的软链接或外部环境变量。
os.environ.setdefault("ROBOMINI_SIM_ROOT", str(ROOT / "sim"))


def log(msg: str) -> None:
    print(f"[trial] {msg}", flush=True)


class Monitor(Node):
    def __init__(self) -> None:
        super().__init__("trial_monitor")
        self.score: ScoreBoard | None = None
        self.state: RuneState | None = None
        self.camera_frames = 0
        self.score_cb_count = 0
        self.create_subscription(ScoreBoard, "/score", self._on_score, 10)
        self.create_subscription(RuneState, "/rune/state", self._on_state, 10)
        self.create_subscription(
            Image, "/camera/image_raw", self._on_image, qos_profile_sensor_data)

    def _on_score(self, msg: ScoreBoard) -> None:
        self.score = msg
        self.score_cb_count += 1

    def _on_state(self, msg: RuneState) -> None:
        self.state = msg

    def _on_image(self, _msg: Image) -> None:
        self.camera_frames += 1


def stop_process(proc: subprocess.Popen | None, name: str) -> None:
    if proc is None or proc.poll() is not None:
        return
    log(f"停止 {name} (pid={proc.pid})")
    try:
        os.killpg(os.getpgid(proc.pid), signal.SIGINT)
    except ProcessLookupError:
        return
    try:
        proc.wait(timeout=8)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
            except ProcessLookupError:
                pass
    log(f"{name} 已停止")


def start_process(cmd: list[str], log_path: Path) -> subprocess.Popen:
    fh = open(log_path, "w", encoding="utf-8")
    log(f"启动: {' '.join(cmd)}")
    proc = subprocess.Popen(
        cmd, cwd=str(ROOT), stdout=fh, stderr=subprocess.STDOUT,
        start_new_session=True, text=True)
    # 让日志文件句柄在子进程退出后自动关闭（不影响子进程持有 fd）
    proc._log_handle = fh  # type: ignore[attr-defined]
    return proc


def parse_vision_log(log_path: Path) -> dict:
    found: list[float] = []
    aim: list[float] = []
    fps: list[float] = []
    pattern = re.compile(
        r"fps=\s*([0-9.]+)\s+found=\s*([0-9.]+)%\s+aim=\s*([0-9.]+)%")
    try:
        for line in log_path.read_text(encoding="utf-8", errors="replace").splitlines():
            m = pattern.search(line)
            if m:
                fps.append(float(m.group(1)))
                found.append(float(m.group(2)))
                aim.append(float(m.group(3)))
    except OSError:
        pass

    def avg(xs: list[float]) -> float | None:
        return round(sum(xs) / len(xs), 2) if xs else None

    return {
        "samples": len(found),
        "fps_avg": avg(fps),
        "found_avg_pct": avg(found),
        "aim_avg_pct": avg(aim),
        "found_min_pct": min(found) if found else None,
        "aim_min_pct": min(aim) if aim else None,
    }


def parse_hits(sim_log: Path) -> dict:
    valid = 0
    invalid = 0
    stages = 0
    try:
        text = sim_log.read_text(encoding="utf-8", errors="replace")
    except OSError:
        text = ""
    for line in text.splitlines():
        if "有效命中:" in line:
            valid += 1
        elif "命中无效:" in line:
            invalid += 1
        elif "阶段/轮完成!" in line:
            stages += 1
    return {"valid_hit_logs": valid, "invalid_hit_logs": invalid, "stage_completions": stages}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--run-dir", required=True)
    parser.add_argument("--required", type=int, default=5)
    parser.add_argument("--timeout", type=float, default=240.0)
    parser.add_argument("--record", action="store_true")
    parser.add_argument("--render-backend", default="cpu")
    parser.add_argument("--fire-stable-frames", type=int, default=5)
    parser.add_argument("--vision-param", action="append", default=[],
                        help="额外节点参数，如 gain:=0.8（可多次指定）")
    parser.add_argument("--config", default=None)
    args = parser.parse_args()

    run_dir = Path(args.run_dir).resolve()
    if args.record and run_dir.exists():
        # 只删录像帧目录，避免误删别的东西
        frames = run_dir / "frames"
        if frames.exists():
            shutil.rmtree(frames)
    run_dir.mkdir(parents=True, exist_ok=True)
    frames_dir = run_dir / "frames"
    frames_dir.mkdir(exist_ok=True)

    install_setup = ROOT / "install" / "setup.bash"
    config = args.config or str(
        ROOT / "install" / "vision_node_cpp" / "share" / "vision_node_cpp" /
        "config" / "config.yaml")

    rclpy.init()
    monitor = Monitor()

    sim_proc = vision_proc = rec_proc = None
    summary: dict = {
        "run_dir": str(run_dir),
        "started_at": time.strftime("%Y-%m-%d %H:%M:%S"),
        "required": args.required,
        "vision_params": args.vision_param,
        "fire_stable_frames": args.fire_stable_frames,
        "record": bool(args.record),
    }
    wall_start = time.monotonic()
    try:
        partition = f"trial_{os.getpid()}"
        sim_proc = start_process(
            [
                "ros2", "launch", "robomini_sim", "sim.launch.py",
                "gui:=false", f"render_backend:={args.render_backend}",
                f"partition:={partition}",
            ],
            run_dir / "sim.log",
        )

        # 等话题就绪
        log("等待仿真话题 /camera/image_raw /rune/state /score ...")
        deadline = time.monotonic() + 60.0
        while time.monotonic() < deadline:
            rclpy.spin_once(monitor, timeout_sec=0.2)
            if monitor.camera_frames > 20 and monitor.state is not None and monitor.score is not None:
                break
        else:
            raise RuntimeError("仿真未在 60s 内就绪（检查 run_dir/sim.log）")
        log(
            f"仿真就绪: camera_frames={monitor.camera_frames} "
            f"target_states={list(monitor.state.target_states)}")

        vision_cmd = [
            "ros2", "run", "vision_node_cpp", "vision_node_cpp", "--ros-args",
            "-p", "use_sim_time:=true",
            "-p", "mode:=2",
            "-p", "fire_enable:=true",
            "-p", "publish_debug_image:=true",
            "-p", f"config_file:={config}",
            "-p", f"fire_stable_frames:={args.fire_stable_frames}",
        ]
        for item in args.vision_param:
            vision_cmd += ["-p", item]
        vision_proc = start_process(vision_cmd, run_dir / "vision.log")
        vision_start = time.monotonic()

        if args.record:
            rec_proc = start_process(
                [
                    "ros2", "run", "vision_node_cpp", "demo_recorder",
                    "--ros-args", "-p", f"out_dir:={frames_dir}",
                ],
                run_dir / "recorder.log",
            )

        log("开始四阶段测试 ...")
        last_progress = None
        complete = False
        end_wall = None
        while time.monotonic() - vision_start < args.timeout:
            rclpy.spin_once(monitor, timeout_sec=0.2)
            if monitor.score is not None:
                hits = list(monitor.score.mode_hits)
                progress = (tuple(hits), int(monitor.score.balls_fired), int(monitor.score.total))
                if progress != last_progress:
                    stage = int(monitor.state.stage) if monitor.state else -1
                    log(f"mode_hits={hits} shots={monitor.score.balls_fired} "
                        f"total={monitor.score.total} stage={stage}")
                    last_progress = progress
                if all(h >= args.required for h in hits):
                    complete = True
                    end_wall = time.monotonic()
                    summary["completion"] = {
                        "elapsed_s": round(end_wall - vision_start, 2),
                        "score_total": int(monitor.score.total),
                        "mode_hits": [int(v) for v in hits],
                        "balls_fired": int(monitor.score.balls_fired),
                    }
                    break
        if not complete:
            log("TIMEOUT: 未在限定时间内完成四阶段")

        # 让录像多收几帧稳定的终局画面
        if complete:
            end_time = time.monotonic() + 2.0
            while time.monotonic() < end_time:
                rclpy.spin_once(monitor, timeout_sec=0.1)

        summary.update({
            "completed": complete,
            "elapsed_s": round((end_wall or time.monotonic()) - vision_start, 2),
            "score_total": int(monitor.score.total) if monitor.score else None,
            "mode_hits": [int(v) for v in monitor.score.mode_hits] if monitor.score else None,
            "balls_fired": int(monitor.score.balls_fired) if monitor.score else None,
            "penalty": int(monitor.score.penalty) if monitor.score else None,
            "camera_frames_at_end": monitor.camera_frames,
        })
        if monitor.score and monitor.score.balls_fired:
            summary["valid_hit_rate"] = round(
                sum(monitor.score.mode_hits) / monitor.score.balls_fired, 4)
    except Exception as exc:  # noqa: BLE001
        log(f"ERROR: {exc}")
        summary["error"] = repr(exc)
    finally:
        stop_process(rec_proc, "demo_recorder")
        stop_process(vision_proc, "vision_node")
        stop_process(sim_proc, "sim")
        summary["vision"] = parse_vision_log(run_dir / "vision.log")
        summary["hits"] = parse_hits(run_dir / "sim.log")
        summary["wall_elapsed_s"] = round(time.monotonic() - wall_start, 2)
        summary["finished_at"] = time.strftime("%Y-%m-%d %H:%M:%S")
        (run_dir / "summary.json").write_text(
            json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
        log("summary: " + json.dumps(summary, ensure_ascii=False))
        monitor.destroy_node()
        if rclpy.ok():
            rclpy.shutdown()
    return 0 if summary.get("completed") else 1


if __name__ == "__main__":
    sys.exit(main())
