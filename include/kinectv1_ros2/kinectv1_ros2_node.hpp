#ifndef KINECTV1_ROS2_NODE_HPP
#define KINECTV1_ROS2_NODE_HPP

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <memory>

#include "image_transport/image_transport.hpp"
#include "libfreenect/libfreenect.h"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "camera_info_manager/camera_info_manager.hpp"

namespace kinectv1_ros2 {

class KinectV1ROS2Pub : public rclcpp::Node {
public:
    explicit KinectV1ROS2Pub(const rclcpp::NodeOptions & options = rclcpp::NodeOptions());
    virtual ~KinectV1ROS2Pub();

private:
    void capture_loop();
    void publish_loop();

    static void video_callback(freenect_device * dev, void * video, uint32_t timestamp);
    static void depth_callback(freenect_device * dev, void * depth, uint32_t timestamp);

    void on_video_frame(void * video);
    void on_depth_frame(void * depth);

    // Parameters
    int device_index_{0};
    bool depth_registered_{true};
    bool use_ir_{false};
    std::string rgb_frame_id_;
    std::string ir_frame_id_;
    std::string depth_frame_id_;
    bool reliable_qos_{false};
    std::shared_ptr<camera_info_manager::CameraInfoManager> video_cinfo_mgr_;
    std::shared_ptr<camera_info_manager::CameraInfoManager> depth_cinfo_mgr_;

    // libfreenect handles
    freenect_context * f_ctx_{nullptr};
    freenect_device * f_dev_{nullptr};

    // Threading & synchronization
    std::atomic<bool> running_{false};
    bool has_new_video_frame_{false};
    bool has_new_depth_frame_{false};
    std::mutex frame_mutex_;
    std::condition_variable frame_cv_;
    std::thread capture_thread_;
    std::thread publish_thread_;
    std::atomic<int64_t> last_video_ns_{0};
    std::atomic<int64_t> last_depth_ns_{0};

    // Staging buffers
    rclcpp::Time video_stamp_;
    rclcpp::Time depth_stamp_;
    std::vector<uint8_t> video_staging_;
    std::vector<uint16_t> depth_staging_;

    // ROS 2 publishers
    image_transport::CameraPublisher video_publisher_;
    image_transport::CameraPublisher depth_publisher_;
};

}

#endif