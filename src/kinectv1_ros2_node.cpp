#include "kinectv1_ros2/kinectv1_ros2_node.hpp"

#include <chrono>
#include <cstring>

#include "rclcpp_components/register_node_macro.hpp"

using namespace std::chrono_literals;

namespace kinectv1_ros2 {

KinectV1ROS2Pub::KinectV1ROS2Pub(const rclcpp::NodeOptions & options)
: Node("kinectv1_ros2_node", options) {
    device_index_ = this->declare_parameter<int>("device_index", 0);
    depth_registered_ = this->declare_parameter<bool>("depth_registered", true);
    rgb_frame_id_ = this->declare_parameter<std::string>("rgb_frame_id", "kinect_rgb_optical_frame");
    depth_frame_id_ = this->declare_parameter<std::string>("depth_frame_id", "kinect_depth_optical_frame");
    use_ir_ = this->declare_parameter<bool>("use_ir", false);
    ir_frame_id_ = this->declare_parameter<std::string>("ir_frame_id", "kinect_ir_optical_frame");
    reliable_qos_ = this->declare_parameter<bool>("reliable_qos", false);
    std::string rgb_info_url = this->declare_parameter<std::string>("rgb_camera_info_url", "");
    std::string ir_info_url = this->declare_parameter<std::string>("ir_camera_info_url", "");
    std::string depth_info_url = this->declare_parameter<std::string>("depth_camera_info_url", "");
    std::string active_video_url = use_ir_ ? ir_info_url : rgb_info_url;

    if (depth_registered_) {
        depth_frame_id_ = rgb_frame_id_;
    }

    if (depth_info_url.empty()) {
        depth_info_url = depth_registered_ ? rgb_info_url : ir_info_url;
    }
    
    video_cinfo_mgr_ = std::make_shared<camera_info_manager::CameraInfoManager>(this, use_ir_ ? "kinect_ir" : "kinect_rgb", active_video_url);
    depth_cinfo_mgr_ = std::make_shared<camera_info_manager::CameraInfoManager>(this, "kinect_depth", depth_info_url);

    auto set_default_info = [](const std::shared_ptr<camera_info_manager::CameraInfoManager> & mgr) {
        if (!mgr->isCalibrated()) {
            sensor_msgs::msg::CameraInfo info;
            info.width = 640;
            info.height = 480;
            info.distortion_model = "plumb_bob";
            info.d = {0.0, 0.0, 0.0, 0.0, 0.0};
            info.k = {525.0, 0.0, 319.5, 0.0, 525.0, 239.5, 0.0, 0.0, 1.0};
            info.r = {1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0};
            info.p = {525.0, 0.0, 319.5, 0.0, 0.0, 525.0, 239.5, 0.0, 0.0, 0.0, 1.0, 0.0};
            mgr->setCameraInfo(info);
        }
    };
    set_default_info(video_cinfo_mgr_);
    set_default_info(depth_cinfo_mgr_);

    rmw_qos_profile_t qos = rmw_qos_profile_sensor_data;
    if (reliable_qos_) {
      qos.reliability = RMW_QOS_POLICY_RELIABILITY_RELIABLE;
      qos.depth = 10;
    }

    const std::vector<std::string> video_publisher_plugin  ={
        "image_transport/raw",
        "image_transport/compressed"
    };

    const std::vector<std::string> depth_publisher_plugin = {
        "image_transport/raw",
        "image_transport/compressedDepth"
    };

    this->declare_parameter<std::vector<std::string>>("kinect.video.image_raw.enable_pub_plugins", video_publisher_plugin);
    this->declare_parameter<std::vector<std::string>>("kinect.depth.image_raw.enable_pub_plugins", depth_publisher_plugin);

    video_publisher_ = image_transport::create_camera_publisher(this, "kinect/video/image_raw", qos);
    depth_publisher_ = image_transport::create_camera_publisher(this, "kinect/depth/image_raw", qos);

    video_staging_.resize(use_ir_ ? (640 * 480) : (640 * 480 * 3));
    depth_staging_.resize(640 * 480);

    running_ = true;
    capture_thread_ = std::thread(&KinectV1ROS2Pub::capture_loop, this);
    publish_thread_ = std::thread(&KinectV1ROS2Pub::publish_loop, this);
}

KinectV1ROS2Pub::~KinectV1ROS2Pub() {
    running_ = false;
    frame_cv_.notify_all();

    if (capture_thread_.joinable()) capture_thread_.join();
    if (publish_thread_.joinable()) publish_thread_.join();

    if (f_dev_ != nullptr) {
        freenect_stop_video(f_dev_);
        freenect_stop_depth(f_dev_);
        freenect_close_device(f_dev_);
        f_dev_ = nullptr;
    }
    if (f_ctx_ != nullptr) {
        freenect_shutdown(f_ctx_);
        f_ctx_ = nullptr;
    }
}

void KinectV1ROS2Pub::video_callback(freenect_device * dev, void * video, uint32_t /*timestamp*/) {
    auto * self = static_cast<KinectV1ROS2Pub *>(freenect_get_user(dev));
    if (self) {
        self->on_video_frame(video);
    }
}

void KinectV1ROS2Pub::depth_callback(freenect_device * dev, void * depth, uint32_t /*timestamp*/) {
    auto * self = static_cast<KinectV1ROS2Pub *>(freenect_get_user(dev));
    if (self) {
        self->on_depth_frame(depth);
    }
}

void KinectV1ROS2Pub::on_video_frame(void * video) {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    last_video_ns_.store(this->now().nanoseconds());
    video_stamp_ = this->now();
    std::memcpy(video_staging_.data(), video, video_staging_.size());
    has_new_video_frame_ = true;
    frame_cv_.notify_one();
}

void KinectV1ROS2Pub::on_depth_frame(void * depth) {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    last_depth_ns_.store(this->now().nanoseconds());
    depth_stamp_ = this->now();
    std::memcpy(depth_staging_.data(), depth, depth_staging_.size() * sizeof(uint16_t));
    has_new_depth_frame_ = true;
    frame_cv_.notify_one();
}

void KinectV1ROS2Pub::capture_loop() {
    while (running_.load() && rclcpp::ok()){
        RCLCPP_INFO(this->get_logger(), "Initializing Kinect V1 (device_index=%d)...", device_index_);
    
        while (freenect_init(&f_ctx_, nullptr) < 0 && running_.load() && rclcpp::ok()) {
            RCLCPP_ERROR_THROTTLE(this->get_logger(), *this->get_clock(), 2000,
                                  "Failed to initialize libfreenect. Retrying...");
            rclcpp::sleep_for(250ms);
        }
        if (!running_.load() || !rclcpp::ok()) break;
    
        RCLCPP_INFO(this->get_logger(), "Initializing Kinect V1 Sucsesfull!!! Searching for The Device...");
    
        freenect_select_subdevices(f_ctx_, FREENECT_DEVICE_CAMERA);
    
        while (freenect_num_devices(f_ctx_) <= device_index_ && running_.load() && rclcpp::ok()) {
            RCLCPP_ERROR_THROTTLE(this->get_logger(), *this->get_clock(), 2000,
                                  "Kinect not found. Waiting for device...");
            rclcpp::sleep_for(250ms);
        }
        if (!running_.load() || !rclcpp::ok()) break;

        rclcpp::sleep_for(1000ms);
    
        RCLCPP_INFO(this->get_logger(), "%d Device FOUND!!! Opening the Kinect...", freenect_num_devices(f_ctx_));
    
        while (freenect_open_device(f_ctx_, &f_dev_, device_index_) < 0 && running_.load() && rclcpp::ok()) {
            RCLCPP_ERROR_THROTTLE(this->get_logger(), *this->get_clock(), 2000,
                                  "Failed to open Kinect device. Retrying...");
            rclcpp::sleep_for(250ms);
        }
        if (!running_.load() || !rclcpp::ok()) break;
    
        RCLCPP_INFO(this->get_logger(), "Kinect is Opened!!!");
    
        freenect_set_user(f_dev_, this);
    
        freenect_video_format video_fmt = use_ir_ ? FREENECT_VIDEO_IR_8BIT : FREENECT_VIDEO_RGB;
        freenect_depth_format depth_fmt = depth_registered_ ? FREENECT_DEPTH_REGISTERED : FREENECT_DEPTH_MM;
    
        freenect_set_video_mode(f_dev_, freenect_find_video_mode(FREENECT_RESOLUTION_MEDIUM, video_fmt));
        freenect_set_depth_mode(f_dev_, freenect_find_depth_mode(FREENECT_RESOLUTION_MEDIUM, depth_fmt));
    
        freenect_set_video_callback(f_dev_, video_callback);
        freenect_set_depth_callback(f_dev_, depth_callback);
    
        bool stream_ok = true;

        int video_retries = 0;
        while (freenect_start_video(f_dev_) < 0 && running_.load() && rclcpp::ok()) {
            if (++video_retries >= 5) {
                RCLCPP_ERROR(this->get_logger(), "Failed to start Kinect video stream after 5 attempts.");
                stream_ok = false;
                break;
            }
            RCLCPP_WARN(this->get_logger(), "Retrying video stream start (%d/5)...", video_retries);
            rclcpp::sleep_for(200ms);
        }
    
        int depth_retries = 0;
        while (freenect_start_depth(f_dev_) < 0 && running_.load() && rclcpp::ok()) {
            if (++depth_retries >= 5) {
                RCLCPP_ERROR(this->get_logger(), "Failed to start Kinect depth stream after 5 attempts.");
                stream_ok = false;
                break;
            }
            RCLCPP_WARN(this->get_logger(), "Retrying depth stream start (%d/5)...", depth_retries);
            rclcpp::sleep_for(200ms);
        }
        
        if (stream_ok && running_.load() && rclcpp::ok()){
            RCLCPP_INFO(this->get_logger(), "Kinect V1 streaming started.");

            const int64_t start_ns = this->now().nanoseconds();
            last_video_ns_.store(start_ns);
            last_depth_ns_.store(start_ns);
        
            timeval timeout{0, 10000};  // 10 ms
            int error_count = 0;
            constexpr int64_t kStreamTimeoutNs = 3'000'000'000;
            
            while (running_.load() && rclcpp::ok()) {
                if (freenect_process_events_timeout(f_ctx_, &timeout) < 0) {
                    if (++error_count >= 10){
                        RCLCPP_ERROR_THROTTLE(this->get_logger(), *this->get_clock(), 2000, "Lost connection to Kinect V1. Attempting to reconnect...");
                        break;
                    }
                    rclcpp::sleep_for(100ms);
                } else {
                    error_count = 0;

                    const int64_t current_ns = this->now().nanoseconds();
                    if ((current_ns - last_video_ns_.load()) > kStreamTimeoutNs || (current_ns - last_depth_ns_.load()) > kStreamTimeoutNs) {
                        RCLCPP_WARN(this->get_logger(), "Kinect stream stalled (no frames for 3s). Reconnecting...");
                        break;
                    }
                }
            }
        }
        if (f_dev_ != nullptr) {
            freenect_stop_video(f_dev_);
            freenect_stop_depth(f_dev_);
            freenect_close_device(f_dev_);
            f_dev_ = nullptr;
        }
        if (f_ctx_ != nullptr) {
            freenect_shutdown(f_ctx_);
            f_ctx_ = nullptr;
        }
    
        if (running_.load() && rclcpp::ok()) {
            rclcpp::sleep_for(500ms);
        }
    }

}

void KinectV1ROS2Pub::publish_loop() {
    while (running_.load() && rclcpp::ok()) {
        std::unique_lock<std::mutex> lock(frame_mutex_);
        frame_cv_.wait(lock, [this]() {
            return !running_.load() || has_new_video_frame_ || has_new_depth_frame_;
        });

        if (!running_.load()) break;

        bool pub_video = has_new_video_frame_;
        bool pub_depth = has_new_depth_frame_;

        sensor_msgs::msg::Image video;
        sensor_msgs::msg::Image depth;

        if (pub_video) {
            video.header.stamp = video_stamp_;
            video.header.frame_id = use_ir_ ? ir_frame_id_ : rgb_frame_id_;
            video.height = 480;
            video.width = 640;
            video.step = use_ir_ ? 640 : (640 * 3);
            video.encoding = use_ir_ ? "mono8" : "rgb8";
            video.data.resize(video_staging_.size());
            std::memcpy(video.data.data(), video_staging_.data(), video.data.size());
            has_new_video_frame_ = false;
        }

        if (pub_depth) {
            depth.header.stamp = depth_stamp_;
            depth.header.frame_id = depth_frame_id_;
            depth.height = 480;
            depth.width = 640;
            depth.step = 640 * sizeof(uint16_t);
            depth.encoding = "16UC1";
            depth.data.resize(depth_staging_.size() * sizeof(uint16_t));
            std::memcpy(depth.data.data(), depth_staging_.data(), depth.data.size());
            has_new_depth_frame_ = false;
        }

        lock.unlock();

        if (pub_video) {
            auto video_info = video_cinfo_mgr_->getCameraInfo();
            video_info.header = video.header;
            video_publisher_.publish(video, video_info);
        }
        if (pub_depth) {
            auto depth_info = depth_cinfo_mgr_->getCameraInfo();
            depth_info.header = depth.header;
            depth_publisher_.publish(depth, depth_info);
        }
    }
}

}

RCLCPP_COMPONENTS_REGISTER_NODE(kinectv1_ros2::KinectV1ROS2Pub)