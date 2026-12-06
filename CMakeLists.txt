cmake_minimum_required(VERSION 3.16)
project(kinectv1_ros2)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(image_transport REQUIRED)
find_package(PkgConfig REQUIRED)
find_package(camera_info_manager REQUIRED)

pkg_check_modules(LIBFREENECT REQUIRED IMPORTED_TARGET libfreenect)

add_library(kinectv1_ros2_component SHARED
  src/kinectv1_ros2_node.cpp
)

target_compile_features(kinectv1_ros2_component PUBLIC cxx_std_17)

target_include_directories(kinectv1_ros2_component PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

ament_target_dependencies(kinectv1_ros2_component
  rclcpp
  rclcpp_components
  sensor_msgs
  image_transport
  camera_info_manager
)

target_link_libraries(kinectv1_ros2_component
  PkgConfig::LIBFREENECT
)

rclcpp_components_register_node(kinectv1_ros2_component
  PLUGIN "kinectv1_ros2::KinectV1ROS2Pub"
  EXECUTABLE kinectv1_ros2_node
)

install(TARGETS kinectv1_ros2_component
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(DIRECTORY include/
  DESTINATION include
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()