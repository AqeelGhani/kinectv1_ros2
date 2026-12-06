# Microsoft Kinect V1 ROS2 Wrapper

A lightweight, resilient ROS 2 C++17 wrapper for the **Microsoft Kinect V1 (1414 / 1473 / K4W)** built on `libfreenect` and `rclcpp_components`. Designed for low-latency 3D scanning and general-purpose robotics, it features hot-plug support, automatic reconnection, a stream watchdog, and `camera_info_manager` integration.

![KinectV1 ROS2 Demo](https://github.com/user-attachments/assets/314f608d-0869-4e7a-931b-239238962821)

## Features

* **Resilient Device Handling:**
  * **Hot-plug & Auto-reconnect:** Safely detects USB disconnects and waits for the device to re-enumerate without crashing or turning into a zombie node.
  * **USB Endpoint Settle Delay:** Prevents silent video initialization failures when plugging the Kinect in while the node is already running.
  * **Stream Watchdog:** Monitors incoming frame timestamps and automatically triggers a clean reconnect if either the video or depth endpoint silently stalls for more than 3 seconds.
* **Composable Node (`rclcpp_components`):** Registered as `kinectv1_ros2::KinectV1ROS2Pub` for zero-copy intra-process communication with downstream nodes like `depth_image_proc` or `rtabmap_ros`.
* **Optimized Transport & QoS:**
  * Uses `SensorDataQoS` (Best Effort) by default for low-latency streaming, with an optional `reliable_qos` fallback.
  * Integrates `image_transport` with `enable_pub_plugins` pre-configured to expose only `raw` and `compressed` (video) or `compressedDepth` (depth).
* **Calibration Support:** Uses `camera_info_manager` to load standard ROS `CameraInfo` YAML files, falling back to sensible default Kinect V1 intrinsics (`fx = fy = 525.0`) if no URL is provided.

## Dependencies

* **ROS 2** (Humble / Jazzy or compatible)
* `rclcpp`
* `rclcpp_components`
* `sensor_msgs`
* `image_transport`
* `compressed_image_transport`
* `compressed_depth_image_transport`
* `camera_info_manager`
* **System:** `libfreenect` (built from source), `libusb-1.0-dev`, `pkg-config`

### Installing `libfreenect` & System Dependencies

You must have `libfreenect` installed on your system before building this package. **Installing `libfreenect-dev` via `apt` is not recommended**, as packaged versions can cause stability and firmware/USB issues on Kinect V1 hardware.

Instead, build `libfreenect` from source and configure USB `udev` permissions by following the documentation included in the [Libfreenect Ubuntu Linux Documentation](docs/libfreenect_ubuntu_linux_documentation.md) directory.

Install the remaining system and ROS 2 dependencies via `apt`:

```bash
sudo apt update
sudo apt install -y libusb-1.0-dev pkg-config \
  ros-$ROS_DISTRO-image-transport \
  ros-$ROS_DISTRO-compressed-image-transport \
  ros-$ROS_DISTRO-compressed-depth-image-transport \
  ros-$ROS_DISTRO-camera-info-manager
```

*(Note: Ensure your user has USB permissions for the Kinect, typically via `udev` rules or `sudo adduser $USER plugdev`.)*

## Building

Clone this repository into your ROS 2 workspace `src/` directory, install any remaining dependencies with `rosdep`, and build with `colcon`:

```bash
cd ~/ros2_ws/src
git clone <your-repo-url> kinectv1_ros2
cd ~/ros2_ws
rosdep install --from-paths src --ignore-src -r -y
colcon build --packages-select kinectv1_ros2
source install/setup.bash
```

## Usage

### Standalone Node

```bash
ros2 run kinectv1_ros2 kinectv1_ros2_node
```

### With Custom Parameters (e.g., Calibration YAMLs & IR Mode)

```bash
ros2 run kinectv1_ros2 kinectv1_ros2_node --ros-args \
  -p depth_registered:=true \
  -p use_ir:=false \
  -p rgb_camera_info_url:=file:///path/to/rgb_calibration.yaml \
  -p ir_camera_info_url:=file:///path/to/ir_calibration.yaml
```

### As a Composable Node

Load `kinectv1_ros2::KinectV1ROS2Pub` into a `component_container` (for example, alongside `depth_image_proc` for zero-copy point cloud generation):

```bash
ros2 run rclcpp_components component_container
```

In another terminal:

```bash
ros2 component load /ComponentManager kinectv1_ros2 kinectv1_ros2::KinectV1ROS2Pub
```

## Topics

| Topic | Type | Description |
| ----- | ----- | ----- |
| `kinect/video/image_raw` | `sensor_msgs/msg/Image` | RGB (`rgb8`, 640x480) or IR (`mono8`, 640x480) stream depending on `use_ir`. |
| `kinect/video/image_raw/compressed` | `sensor_msgs/msg/CompressedImage` | Compressed video stream. |
| `kinect/video/camera_info` | `sensor_msgs/msg/CameraInfo` | Camera intrinsics for the active video stream. |
| `kinect/depth/image_raw` | `sensor_msgs/msg/Image` | Depth map (`16UC1`, 640x480, in millimeters). |
| `kinect/depth/image_raw/compressedDepth` | `sensor_msgs/msg/CompressedImage` | Compressed depth stream. |
| `kinect/depth/camera_info` | `sensor_msgs/msg/CameraInfo` | Camera intrinsics for the depth stream. |

## Parameters

| Parameter | Type | Default | Description |
| ----- | ----- | ----- | ----- |
| `device_index` | `int` | `0` | Index of the Kinect device to open. |
| `depth_registered` | `bool` | `true` | Aligns depth to the RGB camera frame (`FREENECT_DEPTH_REGISTERED`). If `false`, publishes raw depth (`FREENECT_DEPTH_MM`). |
| `use_ir` | `bool` | `false` | Streams 8-bit IR (`mono8`) instead of RGB (`rgb8`) on `kinect/video/image_raw`. |
| `reliable_qos` | `bool` | `false` | Uses `Reliable` QoS (depth 10) instead of `SensorDataQoS` (Best Effort). |
| `rgb_frame_id` | `string` | `"kinect_rgb_optical_frame"` | TF frame ID for RGB images (and registered depth). |
| `ir_frame_id` | `string` | `"kinect_ir_optical_frame"` | TF frame ID for IR images. |
| `depth_frame_id` | `string` | `"kinect_depth_optical_frame"` | TF frame ID for unregistered depth. Automatically overridden to `rgb_frame_id` when `depth_registered` is `true`. |
| `rgb_camera_info_url` | `string` | `""` | `file://` URL to the RGB calibration YAML. |
| `ir_camera_info_url` | `string` | `""` | `file://` URL to the IR calibration YAML. |
| `depth_camera_info_url` | `string` | `""` | Optional `file://` URL to a depth calibration YAML. If empty, automatically falls back to `rgb_camera_info_url` (when `depth_registered` is `true`) or `ir_camera_info_url` (when `false`). |

## License

This project is licensed under the **MIT License** — see the [LICENCE](LICENCE) file for details.
