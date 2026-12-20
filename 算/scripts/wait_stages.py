#!/usr/bin/env python3
"""等待四阶段有效命中数全部达到目标值（演示/自动测试用）。

用法：
    python3 scripts/wait_stages.py --required 5 --timeout 240

退出码 0 表示四个阶段的 mode_hits 都 >= required。
"""
import argparse
import sys
import time

import rclpy
from rclpy.node import Node
from robomini_interfaces.msg import ScoreBoard


class StageWaiter(Node):
    def __init__(self, required, timeout):
        super().__init__("stage_waiter")
        self.required = required
        self.deadline = time.monotonic() + timeout
        self.last = None
        self.done = False
        self.failed = False
        self.create_subscription(ScoreBoard, "/score", self.on_score, 10)
        self.create_timer(0.5, self.check_timeout)

    def on_score(self, msg):
        hits = list(msg.mode_hits)
        if hits != self.last:
            print(
                f"mode_hits={hits} total={msg.total} shots={msg.balls_fired}",
                flush=True,
            )
            self.last = hits
        if all(h >= self.required for h in hits):
            print(
                f"OK: 四阶段均达到 {self.required} 次有效命中，"
                f"total={msg.total} shots={msg.balls_fired}",
                flush=True,
            )
            self.done = True
            rclpy.shutdown()

    def check_timeout(self):
        if time.monotonic() > self.deadline:
            print("TIMEOUT: 等待四阶段完成超时", flush=True)
            self.failed = True
            rclpy.shutdown()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--required", type=int, default=5)
    parser.add_argument("--timeout", type=float, default=240.0)
    args = parser.parse_args()

    rclpy.init()
    node = StageWaiter(args.required, args.timeout)
    try:
        rclpy.spin(node)
    except (KeyboardInterrupt, rclpy.executors.ExternalShutdownException):
        node.failed = True
    finally:
        node.destroy_node()
        if rclpy.ok():
            rclpy.shutdown()
    sys.exit(1 if node.failed else 0)


if __name__ == "__main__":
    main()
