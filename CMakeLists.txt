CMAKE_MINIMUM_REQUIRED_VERSION(VERSION 3.16)
project(kinectv1_ros2)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)

find_package(PkgConfig REQUIRED)

pkg_check_modules(LIBFREENECT REQUIRED IMPORTED_TARGET libfreenect)

add_library(kinectv1_ros2_component SHARED
  src/kinect_driver_node.cpp
)

target_compile_features(kinectv1_ros2_component PUBLIC cxx_std_17)

target_include_directories(kinectv1_ros2_component PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

ament_target_dependencies(kinectv1_ros2_component
  rclcpp
  rclcpp_components

)

target_link_libraries(kinectv1_ros2_component
  PkgConfig::LIBFREENECT
)

rclcpp_components_register_node(kinectv1_ros2_component
  PLUGIN "kinect_driver::KinectDriverNode"
  EXECUTABLE kinect_driver_node
)

install(TARGETS kinectv1_ros2_component
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(DIRECTORY include/
  DESTINATION include
)

install(DIRECTORY launch config
  DESTINATION share/${PROJECT_NAME}
)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()