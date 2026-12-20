// demo_recorder —— 把 /vision/debug_image 与比赛状态合成到 1920x1080 演示画面，
// 同时写 telemetry.jsonl 供技术文档做数据统计。录像用的辅助工具，不参与闭环控制。
//
// 用法：
//   ros2 run vision_node_cpp demo_recorder --ros-args \
//     -p out_dir:=/tmp/robomini_demo -p fps:=30.0
//
// 录完的 JPEG 帧用 ffmpeg 合成 mp4（见 scripts/make_video.sh）。

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cv_bridge/cv_bridge.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>

#include "robomini_interfaces/msg/gimbal_to_vision.hpp"
#include "robomini_interfaces/msg/rune_hit.hpp"
#include "robomini_interfaces/msg/rune_state.hpp"
#include "robomini_interfaces/msg/score_board.hpp"

namespace {
// 录制分辨率保持 1600x900：相机画面不缩放（1280x720 原尺寸），只加右侧状态栏。
// 这样 60 Hz 视觉处理仍有足够 CPU，同时视频足够清晰。
constexpr int kOutW = 1600;
constexpr int kOutH = 900;
constexpr int kViewW = 1280;
constexpr int kViewH = 720;
constexpr int kTopH = 90;
constexpr int kPanelX = kViewW;
constexpr int kPanelW = kOutW - kViewW;

cv::Scalar stateColor(uint8_t s)
{
  if (s == 1) return cv::Scalar(80, 230, 80);      // pending = green
  if (s == 2) return cv::Scalar(40, 160, 255);     // activated = orange
  return cv::Scalar(80, 80, 80);                   // off
}

std::string stageName(uint8_t stage)
{
  switch (stage) {
    case 0: return "FIXED";
    case 1: return "RANDOM FIXED";
    case 2: return "SMALL RUNE";
    case 3: return "BIG RUNE";
    default: return "UNKNOWN";
  }
}

void text(
  cv::Mat & img, const std::string & value, int x, int y, double scale,
  const cv::Scalar & color, int thickness = 1, int font = cv::FONT_HERSHEY_SIMPLEX)
{
  cv::putText(img, value, cv::Point(x, y), font, scale, color, thickness, cv::LINE_AA);
}
}  // namespace

class DemoRecorder : public rclcpp::Node
{
public:
  DemoRecorder()
  : Node("demo_recorder")
  {
    out_dir_ = declare_parameter<std::string>("out_dir", "/tmp/robomini_demo_frames");
    image_topic_ = declare_parameter<std::string>("image_topic", "/vision/debug_image");
    fps_ = declare_parameter<double>("fps", 30.0);
    if (fps_ < 1.0) fps_ = 30.0;

    frames_dir_ = out_dir_ + "/frames";
    std::error_code ec;
    std::filesystem::create_directories(frames_dir_, ec);
    if (ec) {
      RCLCPP_FATAL(get_logger(), "无法创建输出目录 %s: %s", frames_dir_.c_str(), ec.message().c_str());
      rclcpp::shutdown();
      return;
    }
    meta_.open(out_dir_ + "/telemetry.jsonl", std::ios::out | std::ios::trunc);
    if (!meta_) {
      RCLCPP_FATAL(get_logger(), "无法写 %s/telemetry.jsonl", out_dir_.c_str());
      rclcpp::shutdown();
      return;
    }

    image_sub_ = create_subscription<sensor_msgs::msg::Image>(
      image_topic_, rclcpp::QoS(1).reliable(),
      std::bind(&DemoRecorder::onImage, this, std::placeholders::_1));
    state_sub_ = create_subscription<robomini_interfaces::msg::RuneState>(
      "/rune/state", 10,
      std::bind(&DemoRecorder::onState, this, std::placeholders::_1));
    score_sub_ = create_subscription<robomini_interfaces::msg::ScoreBoard>(
      "/score", 10,
      std::bind(&DemoRecorder::onScore, this, std::placeholders::_1));
    hit_sub_ = create_subscription<robomini_interfaces::msg::RuneHit>(
      "/rune/hit", 10,
      std::bind(&DemoRecorder::onHit, this, std::placeholders::_1));
    gimbal_sub_ = create_subscription<robomini_interfaces::msg::GimbalToVision>(
      "/gimbal_to_vision", 10,
      std::bind(&DemoRecorder::onGimbal, this, std::placeholders::_1));

    RCLCPP_INFO(
      get_logger(), "demo_recorder 就绪: topic=%s out=%s fps=%.1f",
      image_topic_.c_str(), out_dir_.c_str(), fps_);
  }

private:
  void onState(const robomini_interfaces::msg::RuneState::ConstSharedPtr msg)
  {
    state_ = msg;
  }

  void onScore(const robomini_interfaces::msg::ScoreBoard::ConstSharedPtr msg)
  {
    score_ = msg;
  }

  void onGimbal(const robomini_interfaces::msg::GimbalToVision::ConstSharedPtr msg)
  {
    gimbal_ = msg;
  }

  void onHit(const robomini_interfaces::msg::RuneHit::ConstSharedPtr msg)
  {
    hit_ = msg;
    last_hit_.target = msg->target;
    last_hit_.valid = msg->valid;
    last_hit_.score = msg->score;
    has_hit_ = true;
  }

  void onImage(const sensor_msgs::msg::Image::ConstSharedPtr msg)
  {
    const rclcpp::Time stamp(msg->header.stamp);
    const double t = stamp.seconds();
    const double min_dt = 1.0 / fps_;
    if (has_last_frame_ && t >= last_frame_t_ && (t - last_frame_t_) < min_dt - 1e-6) {
      return;
    }
    last_frame_t_ = t;
    has_last_frame_ = true;

    cv_bridge::CvImageConstPtr cv_ptr;
    try {
      cv_ptr = cv_bridge::toCvShare(msg, "bgr8");
    } catch (const cv_bridge::Exception & e) {
      RCLCPP_ERROR(get_logger(), "cv_bridge: %s", e.what());
      return;
    }

    cv::Mat canvas(kOutH, kOutW, CV_8UC3, cv::Scalar(18, 20, 24));
    cv::Mat view = cv_ptr->image;
    if (view.cols != kViewW || view.rows != kViewH) {
      cv::resize(view, view, cv::Size(kViewW, kViewH), 0, 0, cv::INTER_LINEAR);
    }
    view.copyTo(canvas(cv::Rect(0, kTopH, kViewW, kViewH)));

    drawTopBar(canvas, t);
    drawBottomBar(canvas);
    drawPanel(canvas);
    if (allStagesComplete()) {
      cv::rectangle(canvas, cv::Rect(24, 112, 610, 62), cv::Scalar(22, 92, 40), -1);
      cv::rectangle(canvas, cv::Rect(24, 112, 610, 62), cv::Scalar(80, 230, 80), 2);
      text(canvas, "ALL 4 STAGES COMPLETE", 44, 154, 0.75,
           cv::Scalar(235, 250, 235), 2);
    }
    cv::line(canvas, cv::Point(kPanelX, 0), cv::Point(kPanelX, kOutH),
             cv::Scalar(70, 70, 76), 2);

    char name[64];
    std::snprintf(name, sizeof(name), "frame_%06ld.jpg", frame_count_);
    std::vector<int> params{cv::IMWRITE_JPEG_QUALITY, 86};
    if (!cv::imwrite(frames_dir_ + "/" + name, canvas, params)) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 5000, "写帧失败: %s", name);
    }

    writeTelemetry(t);
    ++frame_count_;
    if (frame_count_ % 150 == 0) {
      RCLCPP_INFO(get_logger(), "已录 %ld 帧 (sim t=%.2fs)", frame_count_, t);
    }
  }

  void drawTopBar(cv::Mat & img, double t)
  {
    cv::rectangle(img, cv::Rect(0, 0, kViewW, kTopH), cv::Scalar(24, 26, 32), -1);
    cv::rectangle(img, cv::Rect(0, 0, 8, kTopH), cv::Scalar(40, 160, 255), -1);
    text(img, "ROBOMINI 2027  ENERGY-RUNE AUTO-AIM", 28, 46, 1.02,
         cv::Scalar(235, 238, 242), 2);
    char sub[160];
    std::snprintf(
      sub, sizeof(sub),
      "Gazebo Harmonic + ROS 2 Jazzy   |   camera 1280x720@60Hz   |   sim t = %.2fs", t);
    text(img, sub, 28, 74, 0.52, cv::Scalar(160, 170, 180), 1);
  }

  bool allStagesComplete() const
  {
    if (!score_) return false;
    for (int i = 0; i < 4; ++i) {
      if (score_->mode_hits[i] < 5) return false;
    }
    return true;
  }

  void drawBottomBar(cv::Mat & img)
  {
    const int y0 = kTopH + kViewH;
    cv::rectangle(img, cv::Rect(0, y0, kViewW, kOutH - y0), cv::Scalar(24, 26, 32), -1);
    text(img, "LIVE STREAM  /vision/debug_image", 28, y0 + 32, 0.48,
         cv::Scalar(180, 188, 198));
    text(img, "HSV light bars  ->  PnP pose  ->  lead-compensated gimbal command",
         28, y0 + 62, 0.44, cv::Scalar(130, 138, 148));
  }

  void drawPanel(cv::Mat & img)
  {
    const int x = kPanelX;
    cv::rectangle(img, cv::Rect(x, 0, kPanelW, kOutH), cv::Scalar(28, 30, 36), -1);

    const uint8_t stage = state_ ? state_->stage : 255;
    const double speed_deg = state_ ? state_->speed * 180.0 / CV_PI : 0.0;

    text(img, "STAGE", x + 24, 40, 0.46, cv::Scalar(130, 140, 150));
    std::ostringstream st;
    if (state_) {
      st << static_cast<int>(stage) + 1 << " / 4";
    } else {
      st << "- / 4";
    }
    text(img, st.str(), x + 24, 78, 0.88, cv::Scalar(240, 240, 240), 2);
    if (state_) {
      text(img, stageName(stage), x + 24, 106, 0.5, cv::Scalar(40, 160, 255), 2);
    }
    char sp[64];
    std::snprintf(sp, sizeof(sp), "speed  %6.1f deg/s", speed_deg);
    text(img, sp, x + 24, 132, 0.42, cv::Scalar(175, 182, 190));
    cv::line(img, cv::Point(x + 24, 148), cv::Point(x + kPanelW - 24, 148),
             cv::Scalar(62, 64, 72), 1);

    text(img, "TARGET LIGHTS", x + 24, 176, 0.46, cv::Scalar(130, 140, 150));
    for (int i = 0; i < 5; ++i) {
      const uint8_t s = state_ ? state_->target_states[i] : 0;
      const int cx = x + 44 + i * 54;
      cv::circle(img, cv::Point(cx, 210), 14, stateColor(s), -1, cv::LINE_AA);
      if (s == 1) {
        cv::circle(img, cv::Point(cx, 210), 18, cv::Scalar(80, 230, 80), 2, cv::LINE_AA);
      }
      char id[4];
      std::snprintf(id, sizeof(id), "%d", i);
      text(img, id, cx - 5, 216, 0.4, cv::Scalar(15, 15, 15), 1);
    }
    text(img, "PENDING", x + 24, 242, 0.37, cv::Scalar(80, 230, 80));
    text(img, "ACTIVATED", x + 118, 242, 0.37, cv::Scalar(40, 160, 255));
    text(img, "OFF", x + 226, 242, 0.37, cv::Scalar(120, 120, 120));
    cv::line(img, cv::Point(x + 24, 258), cv::Point(x + kPanelW - 24, 258),
             cv::Scalar(62, 64, 72), 1);

    text(img, "SCORE", x + 24, 288, 0.46, cv::Scalar(130, 140, 150));
    char sc[32];
    std::snprintf(sc, sizeof(sc), "%d", score_ ? score_->total : 0);
    text(img, sc, x + 24, 342, 1.5, cv::Scalar(240, 240, 240), 3);

    const char * names[4] = {"FIXED", "RANDOM", "SMALL", "BIG"};
    int valid_hits = 0;
    for (int i = 0; i < 4; ++i) {
      const int y = 382 + i * 30;
      text(img, names[i], x + 24, y, 0.42, cv::Scalar(150, 158, 168));
      char h[32];
      const int n = score_ ? score_->mode_hits[i] : 0;
      valid_hits += n;
      std::snprintf(h, sizeof(h), "%d", n);
      text(img, h, x + kPanelW - 70, y, 0.5,
           n > 0 ? cv::Scalar(80, 230, 80) : cv::Scalar(110, 110, 110), 2);
    }
    cv::line(img, cv::Point(x + 24, 488), cv::Point(x + kPanelW - 24, 488),
             cv::Scalar(62, 64, 72), 1);

    char flow[160];
    std::snprintf(
      flow, sizeof(flow), "VALID HITS  %d", valid_hits);
    text(img, flow, x + 24, 518, 0.5, cv::Scalar(230, 232, 236), 2);
    std::snprintf(
      flow, sizeof(flow), "BALLS FIRED  %u", score_ ? score_->balls_fired : 0u);
    text(img, flow, x + 24, 546, 0.42, cv::Scalar(160, 168, 178));
    cv::line(img, cv::Point(x + 24, 560), cv::Point(x + kPanelW - 24, 560),
             cv::Scalar(62, 64, 72), 1);

    text(img, "GIMBAL", x + 24, 590, 0.46, cv::Scalar(130, 140, 150));
    char gb[160];
    std::snprintf(
      gb, sizeof(gb), "yaw   %+7.2f deg", gimbal_ ? gimbal_->yaw * 180.0 / CV_PI : 0.0);
    text(img, gb, x + 24, 622, 0.46, cv::Scalar(225, 228, 232));
    std::snprintf(
      gb, sizeof(gb), "pitch %+7.2f deg", gimbal_ ? gimbal_->pitch * 180.0 / CV_PI : 0.0);
    text(img, gb, x + 24, 652, 0.46, cv::Scalar(225, 228, 232));
    std::snprintf(
      gb, sizeof(gb), "bullet %.1f m/s", gimbal_ ? gimbal_->bullet_speed : 0.0);
    text(img, gb, x + 24, 678, 0.4, cv::Scalar(160, 168, 178));

    text(img, "LAST HIT", x + 24, 712, 0.46, cv::Scalar(130, 140, 150));
    if (has_hit_) {
      char lh[128];
      std::snprintf(
        lh, sizeof(lh), "target #%d   %s   %+d",
        static_cast<int>(last_hit_.target), last_hit_.valid ? "VALID" : "INVALID",
        static_cast<int>(last_hit_.score));
      text(img, lh, x + 24, 744, 0.42,
           last_hit_.valid ? cv::Scalar(80, 230, 80) : cv::Scalar(80, 80, 230), 2);
    } else {
      text(img, "waiting for shot", x + 24, 744, 0.42, cv::Scalar(120, 120, 120));
    }

    cv::line(img, cv::Point(x + 24, 764), cv::Point(x + kPanelW - 24, 764),
             cv::Scalar(62, 64, 72), 1);
    text(img, "green circle  = PENDING", x + 24, 796, 0.38, cv::Scalar(80, 230, 80));
    text(img, "orange circle = ACTIVATED", x + 24, 824, 0.38, cv::Scalar(40, 160, 255));
    text(img, "left: /vision/debug_image", x + 24, 856, 0.36, cv::Scalar(140, 148, 158));
    text(img, "algorithm: HSV bars + PnP", x + 24, 882, 0.34, cv::Scalar(110, 115, 122));
  }

  void writeTelemetry(double t)
  {
    const int stage = state_ ? static_cast<int>(state_->stage) : -1;
    int pending = -1;
    if (state_) {
      for (int i = 0; i < 5; ++i) {
        if (state_->target_states[i] == 1) pending = i;
      }
    }
    meta_ << std::fixed << std::setprecision(4)
          << "{\"t\":" << t
          << ",\"frame\":" << frame_count_
          << ",\"stage\":" << stage
          << ",\"mode\":\"" << (state_ ? state_->mode : "") << "\""
          << ",\"pending\":" << pending
          << ",\"score\":" << (score_ ? score_->total : 0)
          << ",\"valid_hits\":";
    int total = 0;
    for (int i = 0; i < 4; ++i) total += score_ ? score_->mode_hits[i] : 0;
    meta_ << total
          << ",\"balls_fired\":" << (score_ ? score_->balls_fired : 0u)
          << ",\"targets\":[";
    for (int i = 0; i < 5; ++i) {
      if (i) meta_ << ",";
      meta_ << (state_ ? static_cast<int>(state_->target_states[i]) : 0);
    }
    meta_ << "],\"gimbal_yaw\":" << (gimbal_ ? gimbal_->yaw : 0.0)
          << ",\"gimbal_pitch\":" << (gimbal_ ? gimbal_->pitch : 0.0)
          << ",\"bullet_speed\":" << (gimbal_ ? gimbal_->bullet_speed : 0.0)
          << "}\n";
    meta_.flush();
  }

  std::string out_dir_;
  std::string frames_dir_;
  std::string image_topic_;
  double fps_{30.0};
  long frame_count_{0};
  bool has_last_frame_{false};
  double last_frame_t_{0.0};
  bool has_hit_{false};

  struct LastHit { uint8_t target{0}; bool valid{false}; int32_t score{0}; } last_hit_;

  robomini_interfaces::msg::RuneState::ConstSharedPtr state_;
  robomini_interfaces::msg::ScoreBoard::ConstSharedPtr score_;
  robomini_interfaces::msg::GimbalToVision::ConstSharedPtr gimbal_;
  robomini_interfaces::msg::RuneHit::ConstSharedPtr hit_;
  std::ofstream meta_;

  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub_;
  rclcpp::Subscription<robomini_interfaces::msg::RuneState>::SharedPtr state_sub_;
  rclcpp::Subscription<robomini_interfaces::msg::ScoreBoard>::SharedPtr score_sub_;
  rclcpp::Subscription<robomini_interfaces::msg::RuneHit>::SharedPtr hit_sub_;
  rclcpp::Subscription<robomini_interfaces::msg::GimbalToVision>::SharedPtr gimbal_sub_;
};

int main(int argc, char ** argv)
{
  cv::setNumThreads(1);
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<DemoRecorder>());
  rclcpp::shutdown();
  return 0;
}
