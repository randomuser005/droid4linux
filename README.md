# droid4linux

**Android Emulator for Linux using Qt**

droid4linux runs [Bliss OS](https://blissos.org/) in a hardware-accelerated virtual machine on x86-64 Linux. Choose a local ISO, allocate memory and CPU cores, and start Android from a Qt Quick window. QEMU provides the virtual hardware, KVM runs the guest CPU, and VirGL handles OpenGL ES graphics.

**Status · F0 feasibility prototype.** Android 13 has booted with working ADB and accelerated OpenGL ES on an NVIDIA RTX 4060 Ti. Intel, AMD, and Vulkan acceleration still need validation.

> [!IMPORTANT]
> Sessions run in **Live mode**. Restarting or closing the VM discards Android apps, files, and settings. Guest internet access is restricted. The current build is intended for testing.

![Bliss OS 16.9.7 running inside droid4linux, with the VM controls, NVIDIA host diagnostics, and Android boot log visible](docs/droid4linux-live.png)

[Build and run](#build-and-run) · [Controls](#controls) · [Troubleshooting](#troubleshooting) · [F0 test guide](docs/F0.md) · [Roadmap](#roadmap)

## What works today

- Boot directly from a compatible Bliss OS ISO without installing Android on a disk.
- Check KVM access, QEMU and SDL support, GPU capabilities, and ADB availability at startup.
- Adjust RAM and virtual CPU count, then choose VirGL or experimental Venus.
- Use the embedded SDL display on X11 or XWayland, or keep the QEMU window separate.
- Send keyboard and pointer input through virtio devices.
- Reset the VM, request a shutdown, and inspect QEMU events from the session log.
- Check the Android version, reported CPU architectures, and graphics renderer over ADB.

The interface currently uses Brazilian Portuguese. The instructions below include the labels you will see on screen.

## Requirements

| Component | Requirements |
| --- | --- |
| Host | x86-64 Linux, hardware virtualization enabled, read/write access to `/dev/kvm` |
| Desktop | X11 or XWayland for embedding. Native Wayland uses a separate window. |
| Build tools | C++20 compiler, CMake 3.22+, Ninja, pkg-config, XCB development files |
| Qt | Qt 6.8+ with Quick, Quick Controls, Quick Dialogs, Network, Concurrent, and Test |
| Virtualization | QEMU 9.2+ with KVM, SDL, OpenGL, `virtio-gpu-gl-pci`, user networking, and virglrenderer |
| Image and Android tools | `bsdtar` from libarchive to read the ISO and `adb` from Android Platform Tools for guest diagnostics |
| Graphics diagnostics | `eglinfo` and `vulkaninfo`. The Venus option requires both QEMU Venus support and a Vulkan device detected on the host. |

### Arch Linux and CachyOS

On an up-to-date system, install the build and runtime packages with the following command.

```sh
sudo pacman -S --needed git base-devel cmake ninja qt6-base qt6-declarative \
  libxcb libarchive qemu-desktop virglrenderer mesa-utils vulkan-tools
```

If the Android SDK already provides `adb` on your `PATH`, keep using it. Otherwise, install the distribution package.

```sh
sudo pacman -S --needed android-tools
```

On other distributions, use the requirements table to find equivalent packages. Check the Qt and QEMU versions before building.

## Build and run

### 1. Get the prototype

The F0 implementation is on the `feature/f0-bliss-live` branch. Skip the clone step if you already have this branch checked out.

```sh
git clone --branch feature/f0-bliss-live https://github.com/randomuser005/droid4linux.git
cd droid4linux
```

Run the remaining commands from the repository root.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
```

### 2. Choose a Bliss OS image

The reference image is [Bliss OS 16.9.7 FOSS for x86-64](https://sourceforge.net/projects/blissos-x86/files/Official/BlissOS16/FOSS/Generic/Bliss-v16.9.7-x86_64-OFFICIAL-foss-20241011.iso/download), based on Android 13. The [Bliss OS archive](https://blissos.org/download.html) identifies these older images as unsupported snapshots that no longer receive updates.

Download the ISO separately. This repository does not bundle Android images, Google apps, or proprietary ARM translation libraries. Keep the ISO outside the build directory if you plan to clean your build frequently.

For the exact reference image, set `iso` to its location and verify the SHA-256 checksum. The example assumes the file is in your Downloads directory.

```sh
iso="$HOME/Downloads/Bliss-v16.9.7-x86_64-OFFICIAL-foss-20241011.iso"
printf '%s  %s\n' '735cb962ec6bd92b62eb82a812831a38d79a0dfdf12b7973d2d0f7ab001ba68e' "$iso" | sha256sum --check
```

Continue only if the check reports `OK`. Other releases have different checksums and may use a different boot layout.

### 3. Start Android

```sh
./build/droid4linux
```

1. Wait for the host diagnostics to finish.
2. Click **Selecionar ISO…** (Select ISO) and open the verified file.
3. Start with **VirGL**, **4 GiB** of RAM, and **4 vCPUs**.
4. Click **Iniciar sessão Live** (Start Live session). Watch **Registro da sessão** (Session log) for the Android version, supported ABIs, and GLES renderer.

To start the same image directly from the terminal, use the `iso` variable from step 2.

```sh
./build/droid4linux --iso "$iso"
```

## Controls

| Interface label | Behavior |
| --- | --- |
| **Gráficos** (Graphics) | Selects VirGL by default or experimental Venus when available. |
| **RAM (GiB)** / **vCPU** | Assigns 2–16 GiB of RAM and 2–16 virtual CPUs before launch. Leave resources available for the Linux desktop. |
| **Reiniciar** (Restart) | Issues a hardware reset. A fresh Live session starts. |
| **Desligar** (Shut down) | Sends an ACPI power request. Android may ask you to confirm shutdown. |
| **Encerrar** (End session) | Ends the QEMU process. Use this if Android stops responding. |

### Command-line options

| Option | Behavior |
| --- | --- |
| `--iso <file>` | Boots a local ISO with 4 GiB of RAM and 4 vCPUs. |
| `--venus` | Requests Venus and the Android virtio Vulkan driver. |
| `--separate` | Leaves the SDL display in its own window. |
| `--verify` | Requires `--iso`. Checks boot time, QMP, display integration, ADB, and graphics, then exits. |
| `--smoke-test` | Loads the Qt interface and exits without launching Android. |
| `--help` | Prints the available options. |

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| **Host incompatível** (Incompatible host) or disabled start button | Check `ls -l /dev/kvm`, the QEMU version, SDL support, and the selected ISO. See the [host checks](docs/F0.md#host-checks). |
| **ISO incompatível** (Incompatible ISO) | Verify the checksum and confirm the image contains `kernel` and `initrd.img` at its root. |
| The display is blank or appears outside the Qt window | Try `./build/droid4linux --iso "$iso" --separate`. For native Wayland, prefix the command with `QT_QPA_PLATFORM=wayland`. |
| The Android home screen chooser is black | The prototype tries to open Launcher3 over ADB. Check that `adb` is available and the VM appears in `adb devices -l`. |
| **Sem confirmação do Android** (Android boot unconfirmed) | QEMU is still running, but the app could not confirm Android boot. Follow the [ADB checks](docs/F0.md#inspect-the-guest-over-adb). |
| **Vulkan sem dispositivo confirmado** (No Vulkan device confirmed) | Android did not report a Vulkan device. Use VirGL for the current reference setup. |
| Android has no internet access | F0 deliberately restricts guest networking. The local ADB connection remains available. |

## How it works

The application extracts the kernel and initial RAM disk into a private temporary directory, attaches the ISO as a virtual CD, and starts QEMU. Each session uses separate UNIX sockets for machine control and Android diagnostics.

| Source | Responsibility |
| --- | --- |
| [Main.qml](src/ui/Main.qml) | Qt Quick controls, embedded display, host diagnostics, and session log |
| [HardwareProbe](src/core/HardwareProbe.cpp) | KVM, QEMU, graphics, and ADB capability checks |
| [VmManager](src/core/VmManager.cpp) | Session lifecycle, process supervision, boot timing, and guest queries |
| [QemuLauncher](src/core/QemuLauncher.cpp) | Image preparation and QEMU arguments |
| [QmpClient](src/core/QmpClient.cpp) | QEMU Machine Protocol handshake, commands, and events |
| [SdlWindow](src/core/SdlWindow.cpp) | X11 window discovery by QEMU process ID |
| [CoreTests](tests/CoreTests.cpp) | Launch arguments, invalid input, and QMP integration tests |

## Tests and contributions

Run the automated tests after building. They do not require a Bliss OS image.

```sh
ctest --test-dir build --output-on-failure
```

For a real boot test, run the following command from a graphical session.

```sh
./build/droid4linux --iso "$iso" --verify
```

See the [F0 test guide](docs/F0.md) for the pass criteria, reference hardware, and known graphics issues. Reports from Intel and AMD systems are especially useful. Include your distribution, GPU and driver, desktop session, Qt and QEMU versions, ISO filename, selected graphics mode, and relevant log lines. Remove private paths and device identifiers before sharing logs.

## Roadmap

| Phase | Scope |
| --- | --- |
| **F0 · In progress** | Validate Live boot, embedded display, ADB, and GPU acceleration across NVIDIA, Intel, and AMD. |
| **F1 · MVP** | Add persistent QCOW2 disks, guided installation, VM profiles, basic snapshots, APK drag and drop, and keyboard-to-touch mapping. |
| **F2 · Compatibility** | Inspect ARM translation support, warn about incompatible APKs, and add hardware profiles and telemetry. |
| **F3 · Input** | Add a guest input service, gamepad support, and a visual mapping editor. |
| **F4 · Integration** | Improve native Wayland support, multi-instance management, device sharing, and Linux packaging. |

Features beyond F0 are planned. Android reporting an ARM ABI alone does not establish that a specific ARM app or game will run.
