# `libfreenect` Comprehensive Reference & Ubuntu Linux Guide (Kinect v1)

> **Scope:** Complete technical documentation for **OpenKinect `libfreenect`** (Xbox 360 Kinect / Kinect v1), covering Ubuntu Linux (including Ubuntu 22.04 LTS & 24.04 LTS), kernel/USB setup, TLP power-management configuration, CLI utilities, `fakenect` simulation, hardware architecture, ROS 2 Jazzy integration patterns, and the full C/C++ API reference.

## 1. Overview & Hardware Compatibility

### 1.1 What `libfreenect` Is

`libfreenect` is an open-source, cross-platform userspace USB driver for the **Microsoft Kinect v1** family, built on top of `libusb-1.0`. It is dual-licensed under the **Apache License 2.0** and **GNU General Public License v2.0** (`Apache-2.0 OR GPL-2.0-only`).

> **Important Distinction (`libfreenect` vs. `libfreenect2`):**
>
> * **`libfreenect`** is strictly for **Kinect v1** (Xbox 360 Kinect & Kinect for Windows v1, USB 2.0, PrimeSense structured-light IR dot projector).
>
> * **`libfreenect2`** is a completely separate library with an incompatible API (`Freenect2Device`, Time-of-Flight depth, USB 3.0) designed exclusively for **Kinect v2** (Xbox One).

### 1.2 Design Philosophy

`libfreenect` intentionally provides low-level hardware access and USB protocol handling—nothing more.

* **What it provides:** Synchronized/asynchronous RGB, raw Bayer, Infrared (IR), and Depth streams; hardware depth-to-RGB registration; tilt motor actuation; 3-axis accelerometer readout; LED control; IR projector intensity/auto-exposure flags; and 4-channel microphone array capture.

* **What it omits:** Computer vision algorithms (use **OpenCV** / **PCL**), skeletal tracking, or multi-sensor abstraction (use **OpenNI2** via `libfreenect`'s optional OpenNI2 driver).

### 1.3 Supported Hardware Revisions & USB IDs

All Kinect v1 devices share Microsoft's USB Vendor ID (`0x045e`), exposing three logical sub-devices over an internal USB hub (Camera, Motor, and Audio):

| Hardware Model | Sub-Device | USB `idVendor:idProduct` | Notes | 
| :--- | :--- | :--- | :--- | 
| **Xbox 360 Kinect (Model 1414)** | Camera | `045e:02ae` | Standard original Kinect | 
| **Xbox 360 Kinect (Model 1414)** | Motor / Accel / LED | `045e:02b0` | Works out-of-the-box without extra firmware | 
| **Xbox 360 Kinect (Model 1414)** | Audio Array | `045e:02ad` | Requires `audios.bin` firmware upload for audio | 
| **Xbox 360 Kinect (Model 1473)** | Motor / Audio | `045e:02c2` / `045e:02ad` | Revised Xbox 360 unit; requires `audios.bin` firmware upload for motor/LED & audio | 
| **Kinect for Windows (K4W / 1517)** | Motor / Audio | `045e:02bf` / variants | Supports `FREENECT_NEAR_MODE` (`0.4m` range); requires runtime firmware for motor/LED | 

## 2. Installation & Setup on Ubuntu Linux

### 2.1 Option A: Install Pre-Built Packages via `apt` (Not Recommended)

Ubuntu's `universe` repository packages `libfreenect` (version `0.5.3` on Ubuntu 22.04 Jammy and Ubuntu 24.04 Noble):

```bash
sudo apt update
sudo apt install -y \
  freenect \
  libfreenect-dev \
  libfreenect-bin \
  libfreenect-doc
```

* `libfreenect0.5t64` (24.04) / `libfreenect0.5` (22.04): Shared runtime library.

* `libfreenect-dev`: C/C++ headers (installed in `/usr/include/libfreenect/` or `/usr/include/` depending on version) and CMake/pkg-config metadata.

* `libfreenect-bin`: Example viewers and `fakenect` utilities.

* `libfreenect-doc`: Offline Doxygen HTML documentation in `/usr/share/doc/libfreenect-doc/html/index.html`.

> **Why build from source instead?** Ubuntu's `0.5.3` package lacks several years of upstream bug fixes (`v0.5.4` through `v0.6.4` / `0.7.5`), modern OpenGL imports, and `c_sync` thread-unlocking fixes. Also, while testing using `kinectv1_ros2` the apt package make this ros2 package doens't work correctly. It is recomended to uninstall this binary package before using `kinectv1_ros2`.

### 2.2 Option B: Build Upstream from Source (Recommended)

#### Step 1: Install Build Dependencies

```bash
sudo apt update
sudo apt install -y \
  git \
  cmake \
  build-essential \
  pkg-config \
  libusb-1.0-0-dev

# Optional: Required for OpenGL examples (freenect-glview, freenect-cppview, etc.)
sudo apt install -y freeglut3-dev libxmu-dev libxi-dev
```

*(Requirements: `CMake >= 3.12.4`, `libusb >= 1.0.18`.)*

#### Step 2: Clone, Configure, and Compile

```bash
git clone https://github.com/OpenKinect/libfreenect.git
cd libfreenect
mkdir build && cd build

# Inspect all available CMake options
cmake -L ..

# Standard C/C++ + Sync + Fakenect + Examples build
cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo

# Compile using all CPU threads and install to /usr/local
cmake --build . -j$(nproc)
sudo make install
sudo ldconfig
```

#### Step 3: Complete CMake Build Options Reference

| CMake Flag | Default | Description | 
| :--- | :--- | :--- | 
| `BUILD_C_SYNC` | `ON` | Builds `libfreenect_sync` (blocking synchronous C wrapper library). | 
| `BUILD_CPP` | `ON` | Installs `libfreenect.hpp` and builds C++ OpenGL examples (`freenect-cppview`, `freenect-cpp_pcview`). | 
| `BUILD_CV` | `ON` | Builds `libfreenect_cv` (legacy OpenCV 1/2 `IplImage` bridge; disable with `-DBUILD_CV=OFF` if compiling against modern OpenCV 4/5 causes conflicts). | 
| `BUILD_EXAMPLES` | `ON` | Builds all CLI test utilities and OpenGL viewers. | 
| `BUILD_FAKENECT` | `ON` | Builds `fakenect` shared preload library and `fakenect-record`. | 
| `BUILD_OPENNI2_DRIVER` | `OFF` | Builds `libFreenectDriver.so` plugin for OpenNI2. | 
| `BUILD_PYTHON` / `BUILD_PYTHON2` / `BUILD_PYTHON3` | `OFF` | Builds Cython-based Python NumPy bindings. | 
| `BUILD_REDIST_PACKAGE` | `ON` | If set to `OFF`, runs `fwfetcher.py` at build time to download `audios.bin` firmware for Model 1414/1473. | 
| `BUILD_AS3_SERVER` | `OFF` | Builds ActionScript 3 TCP bridge server. | 
| `BUILD_CPACK_DEB` / `RPM` / `TGZ` | `OFF` | Enables packaging targets (`cpack`) to generate `.deb`, `.rpm`, or `.tar.gz` installers. | 
| `CMAKE_BUILD_TYPE` | *(empty)* | `Debug`, `Release`, or `RelWithDebInfo`. | 

> **Ubuntu 24.04 / Python 3.12+ Caveat:** Enabling `-DBUILD_PYTHON3=ON` on Ubuntu 24.04 (Python 3.12+ / NumPy 2.x) commonly fails during Cython compilation with `error: 'PyArray_Descr' has no member named 'subarray'` or missing `distutils`. For Python on modern Ubuntu, either patch the Cython NumPy C-API calls or stick to C++ / ROS 2 wrappers.

### 2.3 Linux Kernel, USB Permissions & Power Management Setup

#### 1. Configure `udev` Rules (Non-Root Access & Autosuspend)

Without `udev` rules, `libusb` cannot open the Kinect unless you run programs with `sudo`. Additionally, Linux USB autosuspend can put the Kinect's internal hub to sleep mid-enumeration, causing a 6-second disconnect/reset loop. Create `/etc/udev/rules.d/51-kinect.rules`:

```bash
sudo tee /etc/udev/rules.d/51-kinect.rules << 'EOF'
# Permissions + disable USB autosuspend for all Microsoft Kinect v1 endpoints
ACTION=="add|bind|change", SUBSYSTEM=="usb", ATTR{idVendor}=="045e", TEST=="power/control", ATTR{power/control}="on"
SUBSYSTEM=="usb", ATTR{idVendor}=="045e", ATTR{idProduct}=="02c2", MODE="0666", GROUP="plugdev"
SUBSYSTEM=="usb", ATTR{idVendor}=="045e", ATTR{idProduct}=="02ad", MODE="0666", GROUP="plugdev"
SUBSYSTEM=="usb", ATTR{idVendor}=="045e", ATTR{idProduct}=="02ae", MODE="0666", GROUP="plugdev"
SUBSYSTEM=="usb", ATTR{idVendor}=="045e", ATTR{idProduct}=="02b0", MODE="0666", GROUP="plugdev"
SUBSYSTEM=="usb", ATTR{idVendor}=="045e", ATTR{idProduct}=="02be", MODE="0666", GROUP="plugdev"
SUBSYSTEM=="usb", ATTR{idVendor}=="045e", ATTR{idProduct}=="02bf", MODE="0666", GROUP="plugdev"
EOF
```

Add your user to `video` and `plugdev`, then reload `udev`:

```bash
sudo usermod -aG video,plugdev $USER
sudo udevadm control --reload-rules
sudo udevadm trigger
```

*(Log out and back in—or reboot—for group membership changes to take effect.)*

#### 2. Whitelist the Kinect in `tlp` (Laptop Power Management)

If you use `tlp` on a laptop (`which tlp` returns `/usr/sbin/tlp`), TLP will override `udev` rules and reset `power/control` back to `auto` on boot, plug-in, or AC/battery transitions. Permanently exclude all Kinect v1 USB IDs in `/etc/tlp.d/50-kinect.conf`:

```bash
sudo tee /etc/tlp.d/50-kinect.conf << 'EOF'
# Exclude Xbox 360 Kinect v1 (1414 / 1473 / K4W) from USB autosuspend
USB_DENYLIST="045e:02c2 045e:02ad 045e:02ae 045e:02b0 045e:02be 045e:02bf"
EOF

sudo tlp start
```

Verify that autosuspend is disabled (`on`) on the Kinect's USB hub node (e.g., `3-1` from `lsusb -t`):

```bash
cat /sys/bus/usb/devices/3-1/power/control
# Expected output: on
```

#### 3. Blacklist the Kernel `gspca_kinect` Driver

The Linux kernel includes a built-in Video4Linux (`V4L2`) webcam driver named `gspca_kinect`. When you plug in the Kinect, the kernel may automatically bind `gspca_kinect` to the RGB camera (`045e:02ae`), blocking `libfreenect` (`libusb`) from claiming the USB interface.

Disable it permanently:

```bash
echo "blacklist gspca_kinect" | sudo tee /etc/modprobe.d/blacklist-kinect.conf
sudo modprobe -r gspca_kinect 2>/dev/null || true
```

#### 4. Verify Hardware Detection

Plug the Kinect's USB adapter into your PC **and** plug its external 12V AC power brick into the wall (USB bus power alone is insufficient for the motor, IR projector, and cameras). Run:

```bash
lsusb | grep 045e
```

Expected output on a Model 1473:

```text
Bus 003 Device 111: ID 045e:02c2 Microsoft Corp. Kinect for Windows NUI Motor
Bus 003 Device 113: ID 045e:02ad Microsoft Corp. Xbox NUI Audio
Bus 003 Device 114: ID 045e:02ae Microsoft Corp. Xbox NUI Camera
```

*(If only `045e:02b0` or `045e:02c2` Motor appears, the 12V power adapter is disconnected or faulty, or USB autosuspend is resetting the internal hub.)*

### 2.4 Audio & Model 1473/1517 Firmware Handling (`audios.bin`)

* **Model 1414:** RGB, Depth, Tilt, Accelerometer, and LED work immediately without firmware. Audio requires `audios.bin`.
* **Models 1473 & 1517 (K4W):** These newer hardware revisions route motor/LED control through the audio microprocessor (`045e:02ad`). Without `audios.bin`, programs that open the motor/LED (like `freenect-glview` or `freenect-cpp_pcview`) will fail with `Failed to set the LED of K4W or 1473 device: LIBUSB_ERROR_IO` and can stall `02ad` (`error=-110`).

#### Fetching & Installing `audios.bin`

```bash
cd ~/libfreenect
python3 ./src/fwfetcher.py
sudo mkdir -p /usr/local/share/libfreenect
sudo mv ./audios.bin /usr/local/share/libfreenect/
```

#### Runtime Firmware Upload Behavior
`libfreenect` only uploads `audios.bin` into the Kinect's RAM when `FREENECT_DEVICE_AUDIO` is selected in `freenect_select_subdevices()`.
* **For `freenect-cpp_pcview` / `freenect-glview`:** If the Kinect was just plugged in, run `./build/bin/freenect-wavrecord /tmp/test.wav` for 2 seconds (`Ctrl+C` to stop) to upload `audios.bin` to `02ad`—it stays in RAM until the 12V power is unplugged.
* **For custom C++/ROS 2 nodes:**
  * **Camera-only (cleanest for 3D scanning):** Call `freenect_select_subdevices(ctx, FREENECT_DEVICE_CAMERA);` to skip the motor/audio endpoints completely.
  * **With LED/Tilt/Audio:** Call `freenect_select_subdevices(ctx, (freenect_device_flags)(FREENECT_DEVICE_CAMERA | FREENECT_DEVICE_MOTOR | FREENECT_DEVICE_AUDIO));` so `libfreenect` automatically uploads `/usr/local/share/libfreenect/audios.bin` on startup.

## 3. Running & Testing Built-in Tools & `fakenect`

### 3.1 Built-in CLI Utilities & Viewers

When built with `-DBUILD_EXAMPLES=ON` (or via `libfreenect-bin`), the following tools are available:

| Binary | Purpose | Key Controls / Usage | 
| :--- | :--- | :--- | 
| `freenect-glview [idx]` | Live C OpenGL RGB + Depth viewer | `ESC`: quit; `W`/`S`/`X`: tilt up/zero/down; `0`–`6`: LED mode; `F`: cycle video format; `M`: mirror; `O`: accelerometer rotation; `E`: auto-exposure; `B`: white balance; `R`: raw color; `N`: Near Mode (K4W); `+`/`-`: IR brightness. | 
| `freenect-cppview` | C++ (`libfreenect.hpp`) OpenGL demo | `W`/`S`/`X`: tilt; `E`/`C`: set tilt `+10°`/`-10°`; `F`: video format; `0`–`6`: LED. | 
| `freenect-cpp_pcview` | C++ live 3D colored point cloud viewer | Mouse Left: rotate; Mouse Wheel: zoom; `C`: toggle color; `Q`/`ESC`: quit. | 
| `freenect-glpclview` | C live 3D point cloud OpenGL viewer | Visualizes 3D depth unprojection in C. | 
| `freenect-regview` | Registered RGB-to-Depth overlay viewer | Demonstrates `FREENECT_DEPTH_REGISTERED` pixel alignment. | 
| `freenect-regtest` | Registration math verification | Tests `freenect_camera_to_world()` and registration tables. | 
| `freenect-hiview` | High-resolution viewer | Streams `FREENECT_RESOLUTION_HIGH` (1280×1024). | 
| `freenect-camtest` | Headless camera stream benchmark | Prints frame rates/packet diagnostics without OpenGL. | 
| `freenect-chunkview` | Depth chunk callback test | Demonstrates low-level `freenect_set_depth_chunk_callback()`. | 
| `freenect-micview` | Audio array visualizer | Displays live waveforms from the 4-microphone array (requires firmware). | 
| `freenect-wavrecord` | Audio recorder | Records multi-channel microphone audio to `.wav` files. | 
| `freenect-tiltdemo` | Tilt & accelerometer CLI test | Exercises motor range and prints accelerometer telemetry. | 

*(Note: For OpenGL/GLUT viewers, click inside the graphics window to focus it before pressing keyboard shortcuts.)*

### 3.2 Recording & Offline Replay with `fakenect`

`fakenect` is an invaluable debugging tool for robotics/ROS 2 development: it lets you record real Kinect RGB, Depth, and Accelerometer streams to disk and replay them later into **any** `libfreenect`-linked C/C++/ROS 2 executable without plugging in a physical Kinect.

#### Recording a Session

```bash
mkdir -p ~/kinect_session
freenect-record ~/kinect_session
# Press Ctrl+C when finished recording
```

#### Replaying into Any Application

`fakenect` works via dynamic linker interception (`LD_PRELOAD`), replacing `libfreenect.so` calls with file reads from `FAKENECT_PATH`:

```bash
# Example with built-in viewer
LD_PRELOAD=/usr/local/lib/fakenect/libfreenect.so \
FAKENECT_PATH=~/kinect_session \
freenect-glview

# Example with your custom ROS 2 C++ driver node
LD_PRELOAD=/usr/local/lib/freenect/libfreenect.so \
FAKENECT_PATH=~/kinect_session \
ros2 run my_kinect_pkg kinect_driver_node
```

*(Note: If installed via `apt`, the path to `fakenect`'s `libfreenect.so` is typically `/usr/lib/freenect/libfreenect.so` or `/usr/lib/x86_64-linux-gnu/fakenect/libfreenect.so`.)*

## 4. Architecture & Features Deep Dive

### 4.1 Core Architecture: Context vs. Device

`libfreenect` divides state into two opaque structs:

1. **`freenect_context`:** Manages the underlying `libusb` session, logging configuration, sub-device selection, and thread-safety across multiple devices.

2. **`freenect_device`:** Represents a single physical Kinect unit and manages its USB isochronous video/depth transfers, motor/LED control endpoints, and frame callbacks.

**Asynchronous Event Model:** `libfreenect` is event-driven. Your application registers callbacks and repeatedly calls `freenect_process_events(ctx)` (typically in a dedicated background `std::thread`) to pump USB transfers and fire callbacks. If you prefer blocking calls without managing an event thread, `libfreenect_sync` wraps this model in a singleton thread for you.

### 4.2 Video & IR Modes (`freenect_video_format` & `freenect_resolution`)

| Format Enum | Resolution(s) Supported | Pixel Layout / Notes | 
| :--- | :--- | :--- | 
| `FREENECT_VIDEO_RGB` | `MEDIUM` (640×480 @ 30 Hz), `HIGH` (1280×1024 @ 10–15 Hz) | Decompressed 24-bit `R,G,B` (3 bytes/pixel). | 
| `FREENECT_VIDEO_BAYER` | `MEDIUM`, `HIGH` | Raw 8-bit Bayer mosaic directly from the CMOS sensor (1 byte/pixel; lowest USB/CPU load). | 
| `FREENECT_VIDEO_YUV_RGB` | `MEDIUM` (640×480) | Decompressed RGB converted from hardware UYVY stream. | 
| `FREENECT_VIDEO_YUV_RAW` | `MEDIUM` (640×480) | Raw 16-bit UYVY (`YUV422`, 2 bytes/pixel). | 
| `FREENECT_VIDEO_IR_8BIT` | `MEDIUM` (640×480), `HIGH` (1280×1024) | 8-bit grayscale stream from the **IR camera** (1 byte/pixel). | 
| `FREENECT_VIDEO_IR_10BIT` | `MEDIUM`, `HIGH` | Unpacked 10-bit IR values stored in `uint16_t` (2 bytes/pixel). | 
| `FREENECT_VIDEO_IR_10BIT_PACKED` | `MEDIUM`, `HIGH` | Raw bit-packed 10-bit IR stream from USB. | 

> **Hardware Limitation:** The Kinect's internal video bus cannot stream RGB and IR simultaneously; selecting an IR video format switches the color pipeline to the IR sensor.

### 4.3 Depth Modes (`freenect_depth_format`) & Disparity Math

All depth modes run at `FREENECT_RESOLUTION_MEDIUM` (**640×480 @ 30 Hz**):

| Format Enum | Units & Alignment | Bytes/Pixel | Invalid / Blind Spot Value | 
| :--- | :--- | :--- | :--- | 
| `FREENECT_DEPTH_11BIT` | Raw 11-bit disparity (`0`–`2047`) in `uint16_t`, unaligned (IR frame) | 2 | `FREENECT_DEPTH_RAW_NO_VALUE` (`2047`) | 
| `FREENECT_DEPTH_10BIT` | Raw 10-bit disparity in `uint16_t`, unaligned | 2 | `2047` | 
| `FREENECT_DEPTH_11BIT_PACKED` | Raw bit-packed 11-bit USB payload | ~1.375 | `2047` | 
| `FREENECT_DEPTH_10BIT_PACKED` | Raw bit-packed 10-bit USB payload | 1.25 | `2047` | 
| `FREENECT_DEPTH_MM` | Depth in **millimeters** (`0`–`10000`), unaligned (IR camera perspective) | 2 (`uint16_t`) | `FREENECT_DEPTH_MM_NO_VALUE` (`0`) | 
| `FREENECT_DEPTH_REGISTERED` | Depth in **millimeters** (`0`–`10000`), **warped/aligned to the 640×480 RGB camera perspective** | 2 (`uint16_t`) | `FREENECT_DEPTH_MM_NO_VALUE` (`0`) | 

* **Raw 11-bit Disparity ($d$) to Meters ($Z$) Formula:**
  If you use `FREENECT_DEPTH_11BIT` instead of `FREENECT_DEPTH_MM`, a widely used empirical conversion is:
  $$Z_{\text{meters}} = \frac{1.0}{-0.0030711016 \cdot d + 3.3309495161}$$
  *(Or equivalently $Z \approx 0.1236 \cdot \tan\left(\frac{d}{2842.5} + 1.1863\right)$.)* Using `FREENECT_DEPTH_MM` or `FREENECT_DEPTH_REGISTERED` delegates this conversion to the Kinect's factory-calibrated internal zero-plane parameters (`freenect_zero_plane_info`), which is far more accurate per unit.

## 5. Exhaustive API Reference

All headers install into `<prefix>/include/libfreenect/`. Include them as:

```c
#include <libfreenect/libfreenect.h>
#include <libfreenect/libfreenect_registration.h>
#include <libfreenect/libfreenect_audio.h>
#include <libfreenect/libfreenect_sync.h>
```

### 5.1 Core Asynchronous C API (`libfreenect.h`)

#### Key Constants & Macros

* `FREENECT_COUNTS_PER_G` (`819`): Raw accelerometer counts corresponding to $1g$ ($9.80665\text{ m/s}^2$).
* `FREENECT_DEPTH_MM_MAX_VALUE` (`10000`): Max valid millimeter depth ($10\text{ m}$).
* `FREENECT_DEPTH_MM_NO_VALUE` (`0`): Invalid/occluded pixel sentinel for `MM` and `REGISTERED` modes.
* `FREENECT_DEPTH_RAW_NO_VALUE` (`2047`): Invalid pixel sentinel for raw `10BIT` / `11BIT` modes.

#### Enumerations

* **`freenect_device_flags`:** Bitmask selecting which sub-devices to claim:
  * `FREENECT_DEVICE_MOTOR = 0x01`
  * `FREENECT_DEVICE_CAMERA = 0x02`
  * `FREENECT_DEVICE_AUDIO = 0x04`
* **`freenect_resolution`:** `FREENECT_RESOLUTION_LOW` (QVGA 320×240, limited support), `FREENECT_RESOLUTION_MEDIUM` (VGA 640×480), `FREENECT_RESOLUTION_HIGH` (SXGA 1280×1024).
* **`freenect_led_options`:** `LED_OFF` (`0`), `LED_GREEN` (`1`), `LED_RED` (`2`), `LED_YELLOW` (`3`), `LED_BLINK_GREEN` (`4`), `LED_BLINK_RED_YELLOW` (`6`).
* **`freenect_tilt_status_code`:** `TILT_STATUS_STOPPED` (`0x00`), `TILT_STATUS_LIMIT` (`0x01`), `TILT_STATUS_MOVING` (`0x04`).
* **`freenect_loglevel`:** `FREENECT_LOG_FATAL` (`0`), `FREENECT_LOG_ERROR`, `FREENECT_LOG_WARNING`, `FREENECT_LOG_NOTICE`, `FREENECT_LOG_INFO`, `FREENECT_LOG_DEBUG`, `FREENECT_LOG_SPEW`, `FREENECT_LOG_FLOOD`.
* **`freenect_flag` & `freenect_flag_value` (`FREENECT_OFF=0`, `FREENECT_ON=1`):**
  * `FREENECT_AUTO_EXPOSURE` — Toggle RGB auto-exposure.
  * `FREENECT_AUTO_WHITE_BALANCE` — Toggle RGB auto white balance.
  * `FREENECT_RAW_COLOR` — Bypass internal color matrix.
  * `FREENECT_MIRROR_DEPTH` / `FREENECT_MIRROR_VIDEO` — Hardware horizontal flip.
  * `FREENECT_NEAR_MODE` — Enables 0.4m–3.0m close-range mode (**Kinect for Windows only**).

#### Core Structures

```c
struct freenect_device_attributes {
    struct freenect_device_attributes* next;
    const char* camera_serial;
};

typedef struct {
    uint32_t reserved;              // Used internally by libfreenect
    freenect_resolution resolution;
    union {
        int32_t dummy;
        freenect_video_format video_format;
        freenect_depth_format depth_format;
    };
    int32_t bytes;                  // Total buffer size in bytes for one frame
    int16_t width;                  // Frame width in pixels
    int16_t height;                 // Frame height in pixels
    int8_t data_bits_per_pixel;     // Valid data bits per pixel
    int8_t padding_bits_per_pixel;  // Padding bits per pixel
    int8_t framerate;               // Approximate frame rate (Hz)
    int8_t is_valid;                // 1 if valid mode, 0 otherwise
} freenect_frame_mode;

typedef struct {
    int16_t accelerometer_x;
    int16_t accelerometer_y;
    int16_t accelerometer_z;
    int8_t  tilt_angle;             // Raw angle (-64..64 roughly corresponds to -32..+32 deg)
    freenect_tilt_status_code tilt_status;
} freenect_raw_tilt_state;
```

#### Function Reference — Initialization, Enumeration & Event Loop

| Function Signature | Description | 
| :--- | :--- | 
| `int freenect_init(freenect_context** ctx, freenect_usb_context* usb_ctx)` | Initializes a `libfreenect` context. Pass `NULL` for `usb_ctx` to let `libfreenect` create its own `libusb_context`. Returns `0` on success. | 
| `int freenect_shutdown(freenect_context* ctx)` | Closes all devices and frees the context. | 
| `void freenect_set_log_level(freenect_context* ctx, freenect_loglevel level)` | Sets verbosity threshold. | 
| `void freenect_set_log_callback(freenect_context* ctx, freenect_log_cb cb)` | Registers a custom log handler `void cb(freenect_context*, freenect_loglevel, const char* msg)`. | 
| `int freenect_process_events(freenect_context* ctx)` | Blocks briefly to service USB events and trigger callbacks. Call continuously in a loop. | 
| `int freenect_process_events_timeout(freenect_context* ctx, struct timeval* timeout)` | Same as `freenect_process_events`, with a custom USB wait timeout. | 
| `int freenect_num_devices(freenect_context* ctx)` | Returns the number of connected Kinect camera devices (or `< 0` on error). | 
| `int freenect_list_device_attributes(freenect_context* ctx, struct freenect_device_attributes** attribute_list)` | Populates a linked list of connected devices and their serial numbers. | 
| `void freenect_free_device_attributes(struct freenect_device_attributes* attribute_list)` | Frees the list allocated by `freenect_list_device_attributes()`. | 
| `freenect_device_flags freenect_supported_subdevices(void)` | Bitmask of subdevices compiled/supported on the current OS. | 
| `void freenect_select_subdevices(freenect_context* ctx, freenect_device_flags subdevs)` | Selects which subdevices (`MOTOR \| CAMERA \| AUDIO`) future `freenect_open_device` calls will claim. | 
| `freenect_device_flags freenect_enabled_subdevices(freenect_context* ctx)` | Returns subdevices actually opened (useful on newer models where motor/audio may be disabled without firmware). | 
| `int freenect_open_device(freenect_context* ctx, freenect_device** dev, int index)` | Opens device at `index` (`0`-based). Returns `0` on success. | 
| `int freenect_open_device_by_camera_serial(freenect_context* ctx, freenect_device** dev, const char* camera_serial)` | Opens a specific Kinect by its USB serial string (essential for multi-Kinect rigs). | 
| `int freenect_close_device(freenect_device* dev)` | Stops streams and closes the USB handles for `dev`. | 
| `void freenect_set_user(freenect_device* dev, void* user)` | Stores an arbitrary pointer (e.g., C++ `this`) inside `dev` for access inside C callbacks. | 
| `void* freenect_get_user(freenect_device* dev)` | Retrieves the user pointer stored via `freenect_set_user()`. | 

#### Function Reference — Video & Depth Streams

| Function Signature | Description | 
| :--- | :--- | 
| `int freenect_get_video_mode_count(void)` | Number of supported video modes. | 
| `freenect_frame_mode freenect_get_video_mode(int mode_num)` | Returns descriptor for video mode index `mode_num`. | 
| `freenect_frame_mode freenect_get_current_video_mode(freenect_device* dev)` | Returns the currently configured video mode on `dev`. | 
| `freenect_frame_mode freenect_find_video_mode(freenect_resolution res, freenect_video_format fmt)` | Looks up a video mode by resolution and format; check `.is_valid` before using. | 
| `int freenect_set_video_mode(freenect_device* dev, freenect_frame_mode mode)` | Applies a video mode (device stream must be stopped first). | 
| `int freenect_get_depth_mode_count(void)` | Number of supported depth modes. | 
| `freenect_frame_mode freenect_get_depth_mode(int mode_num)` | Returns descriptor for depth mode index `mode_num`. | 
| `freenect_frame_mode freenect_get_current_depth_mode(freenect_device* dev)` | Returns the currently configured depth mode on `dev`. | 
| `freenect_frame_mode freenect_find_depth_mode(freenect_resolution res, freenect_depth_format fmt)` | Looks up a depth mode by resolution and format. | 
| `int freenect_set_depth_mode(freenect_device* dev, freenect_frame_mode mode)` | Applies a depth mode. | 
| `void freenect_set_video_callback(freenect_device* dev, freenect_video_cb cb)` | Registers `void cb(freenect_device* dev, void* video, uint32_t timestamp)`. | 
| `void freenect_set_depth_callback(freenect_device* dev, freenect_depth_cb cb)` | Registers `void cb(freenect_device* dev, void* depth, uint32_t timestamp)`. | 
| `void freenect_set_depth_chunk_callback(freenect_device* dev, freenect_chunk_cb cb)` | Registers a low-level per-USB-packet/chunk callback for ultra-low-latency processing. | 
| `int freenect_set_video_buffer(freenect_device* dev, void* buf)` | Supplies a pre-allocated buffer (size = `mode.bytes`) so `libfreenect` writes directly into your memory (zero-copy). Pass `NULL` to revert to internal buffering. | 
| `int freenect_set_depth_buffer(freenect_device* dev, void* buf)` | Supplies a pre-allocated depth buffer of size `mode.bytes`. | 
| `int freenect_start_video(freenect_device* dev)` / `freenect_stop_video(...)` | Starts/stops the RGB/IR USB isochronous stream. | 
| `int freenect_start_depth(freenect_device* dev)` / `freenect_stop_depth(...)` | Starts/stops the Depth USB isochronous stream. | 

#### Function Reference — Motor, Accelerometer, LED, Flags & Firmware

| Function Signature | Description | 
| :--- | :--- | 
| `int freenect_set_tilt_degs(freenect_device* dev, double angle)` | Commands tilt motor (`-27.0` to `+27.0` degrees hardware safe range, clamped internally around ±30°). | 
| `int freenect_update_tilt_state(freenect_device* dev)` | Polls the motor/accelerometer over USB and caches the result. | 
| `freenect_raw_tilt_state* freenect_get_tilt_state(freenect_device* dev)` | Returns pointer to cached `freenect_raw_tilt_state` (call `freenect_update_tilt_state` first!). | 
| `double freenect_get_tilt_degs(freenect_raw_tilt_state* state)` | Converts raw tilt angle into degrees. | 
| `freenect_tilt_status_code freenect_get_tilt_status(freenect_raw_tilt_state* state)` | Returns `TILT_STATUS_STOPPED`, `LIMIT`, or `MOVING`. | 
| `void freenect_get_mks_accel(freenect_raw_tilt_state* state, double* x, double* y, double* z)` | Converts raw accelerometer counts into $\text{m/s}^2$ (`MKS` units). | 
| `int freenect_set_led(freenect_device* dev, freenect_led_options option)` | Sets the front status LED color/blink pattern. | 
| `int freenect_set_flag(freenect_device* dev, freenect_flag flag, freenect_flag_value value)` | Sets hardware flags (`FREENECT_AUTO_EXPOSURE`, `FREENECT_NEAR_MODE`, etc.). | 
| `int freenect_get_ir_brightness(freenect_device* dev)` | Reads current IR projector brightness (`1`–`50`) on supported models. | 
| `int freenect_set_ir_brightness(freenect_device* dev, uint16_t brightness)` | Sets IR projector intensity (`1`–`50`). | 
| `void freenect_set_fw_address_nui(freenect_context* ctx, unsigned char* fw_ptr, unsigned int num_bytes)` | Provides in-memory audio/motor firmware buffer for Xbox 360 Kinect (1414/1473). | 
| `void freenect_set_fw_address_k4w(freenect_context* ctx, unsigned char* fw_ptr, unsigned int num_bytes)` | Provides in-memory firmware buffer for Kinect for Windows (K4W / 1517). | 

### 5.2 Synchronous C API (`libfreenect_sync.h`)

Link with `-lfreenect_sync`. Designed for quick prototypes, MATLAB/Python bindings, or single-threaded polling loops. Under the hood, `libfreenect_sync` spawns its own background thread running `freenect_process_events()` and caches the newest frames behind a mutex.

| Function Signature | Description | 
| :--- | :--- | 
| `int freenect_sync_get_video(void** video, uint32_t* timestamp, int index, freenect_video_format fmt)` | Returns pointer to latest video buffer and timestamp for device `index`. Automatically initializes/starts the camera on first call. | 
| `int freenect_sync_get_video_with_res(void** video, uint32_t* timestamp, int index, freenect_resolution res, freenect_video_format fmt)` | Same as above, allowing `FREENECT_RESOLUTION_HIGH` or `MEDIUM`. | 
| `int freenect_sync_get_depth(void** depth, uint32_t* timestamp, int index, freenect_depth_format fmt)` | Returns pointer to latest depth buffer and timestamp for device `index`. | 
| `int freenect_sync_get_depth_with_res(void** depth, uint32_t* timestamp, int index, freenect_resolution res, freenect_depth_format fmt)` | Resolution-explicit depth getter. | 
| `int freenect_sync_set_tilt_degs(int angle, int index)` | Sets tilt angle synchronously. | 
| `int freenect_sync_get_tilt_state(freenect_raw_tilt_state** state, int index)` | Polls and returns tilt/accelerometer state. | 
| `int freenect_sync_set_led(freenect_led_options led, int index)` | Sets LED state synchronously. | 
| `int freenect_sync_camera_to_world(int cx, int cy, int wz, double* wx, double* wy, int index)` | Projects pixel `(cx, cy)` with millimeter depth `wz` to metric world `(wx, wy)`. | 
| `void freenect_sync_stop(void)` | Tears down the background sync thread and closes all devices. | 

> **Warning for Robotics / ROS 2:** Do **not** mix `libfreenect_sync` and the asynchronous `libfreenect.h` API in the same process—`libfreenect_sync` owns a global `freenect_context` and will conflict with your own context. Furthermore, `freenect_sync_get_video()` returns a pointer to an internal buffer owned by `libfreenect_sync` (do not `free()` it).

### 5.3 Registration & 3D Geometry API (`libfreenect_registration.h`)

Exposes the Kinect's internal factory calibration parameters and lookup tables used to align IR depth pixels onto the RGB sensor and unproject pixels into metric 3D space:

```c
typedef struct {
    float dcmos_emitter_dist;   // Baseline between IR camera and IR projector (cm, ~7.5 cm)
    float dcmos_rcmos_dist;     // Baseline between IR camera and RGB camera (cm, ~2.5 cm)
    float reference_distance;   // Focal length of IR camera (mm)
    float reference_pixel_size; // Pixel size at zero plane (mm)
} freenect_zero_plane_info;

typedef struct {
    freenect_reg_info reg_info;
    freenect_reg_pad_info reg_pad_info;
    freenect_zero_plane_info zero_plane_info;
    double const_shift;
    uint16_t* raw_to_mm_shift;
    int32_t* depth_to_rgb_shift;
    int32_t (*registration_table)[2]; // 640*480 table of (x, y) shifts
} freenect_registration;
```

| Function Signature | Description | 
| :--- | :--- | 
| `freenect_registration freenect_copy_registration(freenect_device* dev)` | Copies the device's calibration structs and lookup tables so you can perform registration offline or in custom shaders/CUDA. | 
| `int freenect_destroy_registration(freenect_registration* reg)` | Frees memory allocated by `freenect_copy_registration()`. | 
| `void freenect_camera_to_world(freenect_device* dev, int cx, int cy, int wz, double* wx, double* wy)` | Converts depth pixel `(cx, cy)` with depth `wz` (mm) into world `(wx, wy)` coordinates (mm) using `zero_plane_info`. | 

### 5.4 Audio API (`libfreenect_audio.h`)

Supports the Kinect's 4-element linear microphone array (16 kHz, 32-bit PCM per channel) and echo-cancellation loopback channels (when `audios.bin` firmware is loaded).

| Function / Type | Description | 
| :--- | :--- | 
| `freenect_sample_51` | Struct containing 6 channels (`int16_t` 5.1-style output frame for `freenect_audio_out_cb`). | 
| `void freenect_set_audio_in_callback(freenect_device* dev, freenect_audio_in_cb cb)` | Registers callback receiving `num_samples` of 32-bit `int32_t*` samples across `mic1`, `mic2`, `mic3`, `mic4`, plus `cancelled` and `unknown` buffers. | 
| `void freenect_set_audio_out_callback(freenect_device* dev, freenect_audio_out_cb cb)` | Registers callback supplying audio playback/echo-reference samples. | 
| `int freenect_start_audio(freenect_device* dev)` | Begins USB audio streaming. | 
| `int freenect_stop_audio(freenect_device* dev)` | Stops USB audio streaming. | 

### 5.5 Official C++ Wrapper (`libfreenect.hpp`)

`libfreenect.hpp` is a **header-only** thin OOP wrapper in the `Freenect` namespace (`Freenect::Freenect`, `Freenect::FreenectDevice`, `Freenect::FreenectTiltState`). `Freenect::Freenect` automatically spawns and manages a background POSIX thread (`pthread`) calling `freenect_process_events()`.

#### Key Classes & Methods

* **`Freenect::Freenect`:**
  * `template <typename ConcreteDevice> ConcreteDevice& createDevice(int _index)` — Instantiates your subclass of `FreenectDevice` for Kinect `_index`.
  * `void deleteDevice(int _index)` — Stops and destroys device `_index`.
  * `int deviceCount()` — Returns number of connected Kinects.
* **`Freenect::FreenectTiltState`:**
  * `void getAccelerometers(double* x, double* y, double* z)` — Wraps `freenect_get_mks_accel()`.
  * `double getTiltDegs()` — Wraps `freenect_get_tilt_degs()`.
  * `freenect_tilt_status_code getTiltStatus()` — Wraps `freenect_get_tilt_status()`.
* **`Freenect::FreenectDevice` (Subclass and override virtual callbacks):**
  * `virtual void VideoCallback(void* video, uint32_t timestamp)` — Called on every RGB/IR frame.
  * `virtual void DepthCallback(void* depth, uint32_t timestamp)` — Called on every Depth frame.
  * `void startVideo()`, `void stopVideo()`, `void startDepth()`, `void stopDepth()`.
  * `void setVideoFormat(freenect_video_format fmt, freenect_resolution res = FREENECT_RESOLUTION_MEDIUM)`.
  * `void setDepthFormat(freenect_depth_format fmt, freenect_resolution res = FREENECT_RESOLUTION_MEDIUM)`.
  * `void setTiltDegrees(double _angle)`, `void setLed(freenect_led_options _option)`, `int setFlag(freenect_flag flag, bool value)`.
  * `void updateState()`, `FreenectTiltState getState() const`.
  * `const freenect_device* getDevice()` — Exposes raw pointer if you need `freenect_camera_to_world()` or registration tables.

> **Thread-Safety Note:** `VideoCallback` and `DepthCallback` execute inside `Freenect::Freenect`'s background `pthread`. Always guard shared frame buffers with a `std::mutex` before reading them on your main/ROS thread.

## 6. Minimal Working Code Examples

### 6.1 Synchronous C Example (`libfreenect_sync.h`)

```c
#include <stdio.h>
#include <stdint.h>
#include <libfreenect/libfreenect_sync.h>

int main() {
    void* depth = NULL;
    void* rgb = NULL;
    uint32_t timestamp;

    // Fetch 10 frames
    for (int i = 0; i < 10; ++i) {
        if (freenect_sync_get_depth(&depth, &timestamp, 0, FREENECT_DEPTH_REGISTERED) != 0) {
            fprintf(stderr, "Failed to get depth\n");
            break;
        }
        if (freenect_sync_get_video(&rgb, &timestamp, 0, FREENECT_VIDEO_RGB) != 0) {
            fprintf(stderr, "Failed to get video\n");
            break;
        }

        uint16_t* depth_mm = (uint16_t*)depth;
        uint16_t center_mm = depth_mm[240 * 640 + 320];
        printf("Frame %d | Center depth: %u mm\n", i, center_mm);
    }

    freenect_sync_stop();
    return 0;
}
```

Compile: `gcc sync_test.c $(pkg-config --cflags --libs libfreenect) -lfreenect_sync -o sync_test`

### 6.2 C++ Wrapper Example (`libfreenect.hpp`)

```cpp
#include <iostream>
#include <mutex>
#include <vector>
#include <thread>
#include <chrono>
#include <cstring>
#include <libfreenect/libfreenect.hpp>

class MyKinect : public Freenect::FreenectDevice {
public:
    MyKinect(freenect_context* ctx, int index)
        : Freenect::FreenectDevice(ctx, index),
          rgb_buf_(640 * 480 * 3, 0),
          depth_buf_(640 * 480, 0) {}

    void VideoCallback(void* video, uint32_t /*timestamp*/) override {
        std::lock_guard<std::mutex> lock(mtx_);
        std::memcpy(rgb_buf_.data(), video, rgb_buf_.size());
    }

    void DepthCallback(void* depth, uint32_t /*timestamp*/) override {
        std::lock_guard<std::mutex> lock(mtx_);
        std::memcpy(depth_buf_.data(), depth, depth_buf_.size() * sizeof(uint16_t));
    }

    uint16_t getCenterDepthMm() {
        std::lock_guard<std::mutex> lock(mtx_);
        return depth_buf_[240 * 640 + 320];
    }

private:
    std::mutex mtx_;
    std::vector<uint8_t> rgb_buf_;
    std::vector<uint16_t> depth_buf_;
};

int main() {
    Freenect::Freenect freenect;
    MyKinect& device = freenect.createDevice<MyKinect>(0);
    device.setVideoFormat(FREENECT_VIDEO_RGB);
    device.setDepthFormat(FREENECT_DEPTH_REGISTERED);

    device.startVideo();
    device.startDepth();

    std::this_thread::sleep_for(std::chrono::seconds(2));
    std::cout << "Center depth: " << device.getCenterDepthMm() << " mm\n";

    device.stopVideo();
    device.stopDepth();
    return 0;
}
```

Compile: `g++ -O2 cpp_test.cpp $(pkg-config --cflags --libs libfreenect) -lpthread -o cpp_test`

## 7. Integration, CMake Linking & ROS 2 Jazzy Notes

### 7.1 ROS 2 (`ament_cmake`) `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.8)
project(kinect_driver)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBFREENECT REQUIRED libfreenect)

add_executable(kinect_driver_node src/kinect_driver_node.cpp)
ament_target_dependencies(kinect_driver_node rclcpp sensor_msgs)
target_include_directories(kinect_driver_node PUBLIC ${LIBFREENECT_INCLUDE_DIRS})
target_link_libraries(kinect_driver_node ${LIBFREENECT_LIBRARIES})

install(TARGETS kinect_driver_node DESTINATION lib/${PROJECT_NAME})
ament_package()
```

*(Note: If you build `libfreenect` from source to `/usr/local/lib`, ensure `/usr/local/lib/pkgconfig` is in `PKG_CONFIG_PATH` if CMake still finds an `apt`-installed copy in `/usr/lib`—or purge `libfreenect-dev` via `apt` first to avoid mixed headers.)*

### 7.2 ROS 2 Optical Frame Conventions

When publishing `sensor_msgs/msg/Image` and `sensor_msgs/msg/CameraInfo` to ROS 2 / RViz2:

* **Optical Frame (`kinect_rgb_optical_frame`):** $+X$ points **right**, $+Y$ points **down**, $+Z$ points **forward** (out of the lens).
* **Base Link (`kinect_link`):** $+X$ points **forward**, $+Y$ points **left**, $+Z$ points **up**.
* Use a `static_transform_publisher` (`tf2_ros`) with rotation `roll=-1.5708, pitch=0, yaw=-1.5708` to connect `kinect_link` $\rightarrow$ `kinect_rgb_optical_frame` so point clouds appear upright in RViz2.

## 8. Multi-Kinect Setup & Troubleshooting

### 8.1 Multi-Kinect USB Bandwidth

A single Kinect v1 streaming 640×480 RGB + Depth saturates roughly **55%–60% of a USB 2.0 host controller's 480 Mbps isochronous bandwidth**.

* **Do NOT plug two Kinects into the same USB hub or shared root hub.** Even on a laptop with multiple physical USB ports, those ports often share a single internal host controller.
* Use `lsusb -t` to verify each Kinect is on a separate USB root bus (`Bus 01`, `Bus 02`, etc.)—or on a desktop PC, install a multi-channel PCIe USB controller card.
* Always open multiple Kinects via `freenect_open_device_by_camera_serial()` rather than numeric index, since USB enumeration order can change across reboots.

### 8.2 Common Linux Troubleshooting Guide

| Symptom / Error | Cause | Fix | 
| :--- | :--- | :--- | 
| `Could not open device` / works only with `sudo` | Missing `udev` rule or user not in `plugdev`/`video`. | Install `/etc/udev/rules.d/51-kinect.rules`, add user to groups, reload `udev`, re-plug Kinect. | 
| `libusb_claim_interface error -6` (`LIBUSB_ERROR_BUSY`) | Linux kernel `gspca_kinect` driver already claimed the camera. | Blacklist `gspca_kinect` in `/etc/modprobe.d/blacklist-kinect.conf` and `sudo modprobe -r gspca_kinect`. | 
| 6-second USB disconnect/reset loop (`dmesg` shows hub `3-1` resetting) | USB autosuspend enabled, or `tlp` overriding `udev` `power/control` back to `auto`. | Add `USB_DENYLIST` in `/etc/tlp.d/50-kinect.conf` and run `sudo tlp start`, or test a separate `xhci_hcd` root bus (`lsusb -t`). | 
| Only `045e:02b0` / `045e:02c2` Motor shows in `lsusb`; no Camera/Audio | 12V AC wall power brick on the adapter is unplugged, dead, or loose. | Check wall outlet and LED on the Kinect's inline power brick; re-seat the breakaway connector. | 
| `[Stream 70] Lost too many packets, resyncing...` / dropped frames | USB 2.0 isochronous bandwidth contention or VM/WSL2 USB passthrough. | Unplug high-bandwidth USB devices from the same bus; avoid VMs (VirtualBox/VMware/WSL2 `usbipd` struggle with isochronous Kinect streams). | 
| `Failed to set the LED of K4W or 1473 device: LIBUSB_ERROR_IO` or `error=-110` on `02ad` | Model 1473/1517 requires `audios.bin` firmware upload before motor/LED respond. | Run `python3 ./src/fwfetcher.py`, move `audios.bin` to `/usr/local/share/libfreenect/`, and open with `FREENECT_DEVICE_AUDIO` (or use `FREENECT_DEVICE_CAMERA` only). | 
| Kinect LED stays **Red** or won't initialize | Hardware/USB hub stall, or stale Windows firmware in RAM after dual-boot reboot. | Unplug both USB and 12V power brick for 10 seconds, then plug back in; check `dmesg -w`. | 
| `Invalid magic` or corrupted depth image | USB 3.0 `xhci_hcd` controller quirk on some older chipsets. | Try a different port on another root bus (`lsusb -t`), or test through a powered USB 2.0 hub. | 

## References

 1. **OpenKinect Official GitHub Repository (`README.md`, headers, examples, udev rules):** <https://github.com/OpenKinect/libfreenect>
 2. **OpenKinect `libfreenect` Releases (`v0.6.4` and release history):** <https://github.com/openkinect/libfreenect/releases>
 3. **ROS Doxygen API Reference for `libfreenect` (`libfreenect.h`, `libfreenect_registration.h`, `Freenect::FreenectDevice`):** <https://docs.ros.org/en/lunar/api/libfreenect/html/index.html>
 4. **Ubuntu 24.04 (`noble`) `libfreenect` Source & Binary Packages:** <https://packages.ubuntu.com/source/noble/libfreenect>
 5. **Ubuntu Manpages (`freenect-glview` & `freenect-cppview`):** <https://manpages.ubuntu.com/manpages/noble/man1/freenect-glview.1.html> & <https://manpages.ubuntu.com/manpages/jammy/man1/freenect-cppview.1.html>
 6. **NeuroDebian `libfreenect-doc` & `libfreenect-bin` Package Matrix:** <https://neuro.debian.net/pkgs/libfreenect-doc.html>
 7. **OpenKinect Issue Tracker (Python 3.12+ / `udev` / Model 1473 & 1517 firmware / `fakenect`):** <https://github.com/openkinect/libfreenect/issues>
 8. **`libfreenect_registration.h` Source Header:** <https://github.com/OpenKinect/libfreenect/blob/master/include/libfreenect_registration.h>
 9. **`libfreenect2` API Reference (Distinction from Kinect v1):** <https://openkinect.github.io/libfreenect2/>
10. **Downstream `libfreenect` `0.7.5` Packaging (Fedora / Homebrew):** <https://formulae.brew.sh/formula/libfreenect> & <https://packages.fedoraproject.org/pkgs/libfreenect/libfreenect>