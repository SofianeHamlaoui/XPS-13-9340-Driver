# Dell XPS 13 9340 webcam on Arch Linux

Makes the built-in webcam (OmniVision **OV02C10** behind Intel **IPU6**, Meteor Lake) work on Arch Linux
with correct black level, gain and exposure.

No kernel driver is needed: the kernel already drives the camera. What was missing is OV02C10 support in
[libcamera](https://libcamera.org), the userspace camera stack PipeWire uses. This repo adds it.

## Requirements

- Dell XPS 13 9340 (or another Meteor Lake laptop with an OV02C10 sensor)
- Arch Linux, kernel ≥ 6.10 (`ov02c10`, `intel_ipu6`, `ivsc_csi` modules, all in the stock `linux` kernel)
- PipeWire + WirePlumber
- `sudo pacman -S --needed base-devel git pipewire-libcamera`

Check the sensor is detected:

```sh
cam -l    # should list: Internal front camera (\_SB_.PC00.LNK1)
```

## Install

```sh
git clone https://github.com/SofianeHamlaoui/XPS-13-9340-Driver.git
cd XPS-13-9340-Driver
./install.sh
```

`install.sh` asks for your password and:

1. builds Arch's libcamera 0.7.2 with the OV02C10 patch and installs it as `libcamera 0.7.2-4.1`
   (about 5 minutes; libcamera's test suite runs during the build)
2. disables `v4l2-relayd` and unloads `v4l2loopback`, if present. Older IPU6 guides install these to relay
   Intel's proprietary `icamerasrc`. Without that HAL the relay's "Virtual Camera" never delivers frames,
   yet PipeWire picks it as the default camera.
3. restarts PipeWire

Verify:

```sh
pacman -Q libcamera   # libcamera 0.7.2-4.1
qcam                  # live preview window
```

## Use

The camera appears in apps as **"Built-in Front Camera"** through PipeWire.

| App | How |
|---|---|
| Firefox | works directly (try [webcamtests.com](https://webcamtests.com)) |
| Chrome / Chromium / Brave | `chrome://flags/#enable-webrtc-pipewire-camera` → **Enabled**, relaunch |
| OBS | Add source → **Video Capture Device (PipeWire)** |
| Camera app | `snapshot` (GNOME) or `kamoso` (KDE) |
| Terminal | `gst-launch-1.0 pipewiresrc ! videoconvert ! autovideosink` |

Apps that only read `/dev/video*` directly (some native Zoom/Discord builds) won't see it: use their
browser version in Chromium with the flag above.

## Troubleshooting

- **Image dark for the first seconds.** Auto-exposure ramps up over a few seconds in dim rooms. Expected.
- **`wpctl status` shows no video source.** It lists `ov02c10 [libcamera]` under Devices only; the
  camera still works. Confirm with `pw-cli ls Node | grep -A3 libcamera_input`.
- **`modprobe -r v4l2loopback`: module in use.** Close apps using the camera and run
  `systemctl --user restart wireplumber pipewire`, or reboot.
- **Stopped working after a system update.** An Arch `libcamera` update replaces this build.
  Run `./install.sh` again.

## Uninstall

```sh
sudo pacman -S libcamera libcamera-ipa libcamera-tools   # back to the Arch build
sudo systemctl enable --now v4l2-relayd                   # only if you used it before
```

## What the patch does

`libcamera/0001-ov02c10-sensor-support.patch` adds an OV02C10 camera sensor helper and static
properties. Without them libcamera's software ISP guesses the black level from every frame and treats
gain register codes as linear multipliers, giving a grey, contrastless image.

| Parameter | Value | Source |
|---|---|---|
| Black level | 64 @ 10 bit | kernel BLC target `0x4002/3 = 0x0040`; dark-frame median 64.17 |
| Analogue gain | linear, code / 16 | measured 15.57× for codes 16 → 248 (15.5× expected) |
| Sensor delays | exposure 2, gain 2 | exposure and gain measured to latch on the same frame (`tools/ctldelay.c`) |
| Pixel size | 1.116 µm | OmniVision OV02C product brief |

Measured at ~2 lux, image contrast (σ): 0.003 stock → 0.027 patched 0.7.2 → 0.086 libcamera master + patch.

`tools/ctldelay.c` measures sensor control latency on raw frames:

```sh
cc -O2 -o ctldelay tools/ctldelay.c
./ctldelay /dev/videoN /dev/v4l-subdevN   # ISYS capture node and sensor subdev, see media-ctl -p
```

## Upstream

`libcamera/upstream/` holds the same change for libcamera master (0.8), formatted for
`libcamera-devel@lists.libcamera.org`. On master, the new auto-exposure plus this helper converges in under
a second even in a dark room. Once merged and shipped by Arch, this repo is no longer needed.
