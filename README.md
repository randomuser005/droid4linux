# droid4linux

Run Android on an x86-64 Linux desktop with QEMU and KVM. The instance manager keeps each Android environment's hardware settings, virtual disk and key mappings together. The player embeds Android and its quick controls in one window.

[Download the installer for Linux x86-64](https://github.com/randomuser005/droid4linux/releases/latest/download/droid4linux-installer-x86_64.AppImage) · [Release files and checksums](https://github.com/randomuser005/droid4linux/releases/latest) · [Installer source and CLI](https://github.com/randomuser005/droid4linux-installer)

> [!IMPORTANT]
> **Choose Install Android to keep your apps and files.** Live mode discards changes when you restart or shut down. Installing the Linux application only prepares the emulator and the Android image.

## What's new in [0.3.6](https://github.com/randomuser005/droid4linux/releases/tag/v0.3.6)

- Press **Ctrl+K** to [edit controls for the foreground Android app](docs/Controls.md). Each instance keeps its own set of app maps. Use **Import previous controls** to bring older bindings into an app.
- Enable **Dynamic resolution** in **Hardware** to resize Android with the player.
- Choose the [ARM translator](#arm64-apps-on-bliss-os-1697) per instance. The experimental Intel Houdini option includes a setup guide and requires an authorized local ZIP.
- Open [Linux folders](#access-linux-folders-from-android) directly in Android Files. The player no longer has a separate copy-to-Downloads button.

**Upgrading from 0.2.2 or earlier?** Close the manager and all players, back up your [data directory](#storage-and-snapshots), then run the new installer AppImage once. Select your existing Android edition or ISO. The installer keeps your instances and virtual disks. Automatic updates cover the emulator only. Running the AppImage also updates the installer helper and bundled Qt runtime.

![Instance manager with an Android 13 preview and hardware details](docs/manager.png)

## Get started

1. Check the [requirements](#requirements). Download the installer AppImage and `SHA256SUMS` from the [same release](https://github.com/randomuser005/droid4linux/releases/latest). In the download directory, run the commands below as your desktop user.
2. Review the system checks. Select Bliss OS 16.9.7 **FOSS** without Google Play Services, **GApps** with Google Play Services, or a trusted local ISO. Click **Install**.
3. Click **Open manager**. Select the first instance or create one. Use **Edit hardware** to adjust memory, CPU cores, screen size, graphics and network access.
4. From **Overview**, select **Install Android** and choose a disk size. Wait for installation to finish, then click **Start Android**. To try the image temporarily, select **Start in Live mode**.
5. Select **Set as default** on the instance you want to open from your desktop shortcut. A star marks the current default.

```sh
grep '  droid4linux-installer-x86_64.AppImage$' SHA256SUMS | sha256sum --check - &&
  chmod +x droid4linux-installer-x86_64.AppImage &&
  ./droid4linux-installer-x86_64.AppImage
```

If FUSE is unavailable, append `--appimage-extract-and-run`. The installer is the only AppImage. It installs regular Linux executables for the emulator and update helper. The manager and player share one executable.

![Graphical installer with image options and system checks](docs/installer.png)

The release also includes `droid4linux-linux-x86_64` for the automatic updater and `droid4linux-integration.apk` for Android Files. The installer already includes both. The APK is optional and can be installed from the player sidebar.

The installer, manager and player follow the system's preferred UI language. Portuguese locales use Portuguese. English and all other locales use English. Under **Settings → Application settings**, choose a language and a system, light or dark theme for the manager and player. Pick **Português**, **English** or **System language**. Open **About** for the project links and version. Android has its own language setting.

### Desktop menu

| Entry | What it opens |
| --- | --- |
| droid4linux Installer & Updates | System checks, installation, image selection and emulator updates |
| droid4linux Manager | Instances, hardware settings, snapshots and logs |
| droid4linux Default Instance | The starred instance directly, including Live mode if it has no disk |

The first launch imports the image and initial settings from the installer. The manager can run multiple instances if the host has enough free resources. Closing the player while the manager is visible can leave Android running. Use **Show screen** to return to it.

## Set up an instance

Click **New instance** or **Settings**. The four tabs keep the settings for this instance together. Right-click an instance for common actions. Existing profiles keep their own image when the installer changes edition.

- **Android image** offers two verified Bliss OS 16.9.7 downloads, FOSS and Google Play. Downloads reuse the installer helper and its SHA-256 verified cache. Downloading an image leaves the other instances alone. Use the latest installer once to enable this feature. You can also choose a local x86-64 ISO. Older Android-x86 releases may need compatibility mode. Try Live mode first.
- **Hardware** configures cores, memory, networking, display size, preferred refresh rate and graphics. The default is VirGL. [Venus](https://www.qemu.org/docs/master/system/devices/virtio/virtio-gpu.html) requests Vulkan for compatible images. OpenGL continues to use VirGL. Check the player log for Android's actual GLES renderer and Vulkan device. Software mode uses a non-GL virtual GPU and requests CPU rendering in Android. Linux can still use the GPU to display the window. Graphics memory is a virtual resource limit. Adapter selection uses Mesa PRIME or NVIDIA offload hints, which some drivers may ignore.
- **Devices** selects the microphone, USB camera and multiple USB devices. Check the type, model, port and vendor/product ID before passing a device to Android.
- **Sharing** controls access to individual Linux folders and text clipboard synchronization per instance.

![Hardware settings for an instance, including graphics, refresh rate and DPI](docs/hardware.png)

### ARM64 apps on Bliss OS 16.9.7

Stop Android and open **Settings → Android image → ARM translator** for the instance. Existing profiles keep their previous preference. Restart Android to apply a change. Compatibility mode for older images disables the selector.

| Option | Behavior |
| --- | --- |
| Image default + ARM64 fix | The default for new instances. Addresses a startup crash when an ARM64 thread reconnects to Java during cleanup. The fix requires the reference boot image and matching 64-bit translator. |
| Image default | Uses the original translator provided by the Android image. |
| Intel Houdini (experimental) | Loads the verified local package for this session on Bliss OS 16.9.7. Compatibility depends on the app and CPU. |

The player log shows the active native bridge. `ARM64: droid4linux JNI` confirms the temporary compatibility copy is mounted. The fix works with VirGL and Venus. The Android system image and installed APKs stay unchanged.

If an app closes and the log mentions `PR_SET_SECCOMP`, the translator could not process a system call filter. See [ARM64 verification](docs/F0.md#034-arm64-verification) for a standalone diagnostic.

#### Setting up Intel Houdini

Houdini is proprietary. Select **Guide** next to **Choose ZIP…** to see the tested revision, verification details and steps for switching back. Supply your own authorized ZIP using **Choose ZIP…** and keep it at the selected path. The manager checks the archive at every boot. It accepts only the tested [14.0.0 com1.3 revision](https://github.com/supremegamers/vendor_intel_proprietary_houdini/tree/2f8f088671182e17e67321e098e8411a3972a628) with SHA-256 `2e82cdc88ddc4d418f7fb861aeebb7c49c83a91b97f57da10510b5e1146a4ed5`. The installer does not include or download this package.

![Houdini setup guide in the instance manager](docs/houdini.png)

Save and start Android. Check the log for `NativeBridge: libhoudini.so`. The libraries are mounted temporarily, without the NDK-specific startup fix. To revert, select either image option and restart Android. A missing or changed ZIP blocks startup until you choose a valid package or switch back.

### Connect devices and install apps

- If Android lists a USB gaming mouse as a physical keyboard or only its wheel works, shut down the instance and choose **Devices → Mouse only**. Select the device by name and USB port. This removes it from whole-device USB passthrough. The focused player grabs only the selected Linux pointer interface, draws its cursor and forwards motion, primary buttons and the wheel through the virtual tablet. Mouse-specific macros and extra HID functions stay outside this mode. It needs read access to that particular Linux input device. Press **Right Ctrl + Right Shift** or switch away to release it. Refocus the player to reconnect. Keep another input device available if the receiver also serves a keyboard.

- Select a microphone exposed by PulseAudio or the PipeWire PulseAudio service. The guest receives a duplex HDA sound card when a microphone is selected. Grant recording permissions inside Android as needed.
- A USB camera or peripheral is passed through as a whole device. Android needs a compatible driver. Composite webcams can include microphones. A USB receiver can take your keyboard and mouse together. Keep another way to control Linux. Hubs and storage devices are excluded. If prompted, **Allow until unplugged** grants your Linux user temporary access to that one device through Polkit and setfacl. Reconnecting can require authorization again.
- Clipboard sync exchanges plain text only while the player has focus. Avoid sharing sensitive data with untrusted images and apps.
- Use **Install APK from computer** in the player sidebar after Android finishes starting. Select a trusted single APK compatible with the guest. Updates keep app data when the signature matches. Apps installed during Live mode disappear at shutdown.

### Access Linux folders from Android

1. Shut down Android, edit the instance and open **Sharing → Share folder…**. Add separate folders and choose the permission for each. Existing single-folder profiles migrate to **Read only**.
2. Start Android and select **Install droid4linux Integration** in the player sidebar. The button appears after the player confirms the package is missing. The [companion APK](https://github.com/randomuser005/droid4linux-integration/releases/latest) is embedded in the player and included in the distribution. **Designed for Bliss OS 16.9.7. Other builds may not work.**
3. In Android **Files**, open **Linux folders** from the navigation drawer. Android apps can use the system document picker. The folders are available while the player and ADB connection are running.
4. To revoke access, shut down Android, change the permission or remove the folder, then restart.

| Permission | Effect on Linux files |
| --- | --- |
| Read only | Android can browse, open and copy files. Changes to the originals are denied. |
| Full access | Android can create, change, rename and delete files as your Linux user. Use a dedicated directory and keep backups. |

To keep an independent copy, use Android Files to copy individual files into Downloads. Revoking access leaves any copies you already made intact. The live provider skips symbolic links and limits each directory listing to 4,096 entries. Use trusted guest software. The player checks the APK digest and the Android service checks the client UID. For a custom APK, replace `guest/droid4linux-integration.apk` and rebuild the player.

![Shared folders in the Android Files picker](docs/linux-folders.png)

## Player

The rotation control cycles through forced portrait, forced landscape and automatic app orientation. Automatic mode starts with the configured display size and follows Android activity orientation requests. The **FPS** overlay uses the Android DRM hardware composer's cumulative frame count. It measures the full display, including overlays. A static screen can show zero FPS. A dash means that the counter is unavailable or warming up.

**Hardware → Refresh rate** sets the video mode at boot on Bliss OS 16.9.7. Automatic follows the player screen's refresh rate. Older builds and compatibility mode may ignore the requested mode. The overlay shows the observed Android Hz. A game or physical monitor can still limit the frame rate.

**Hardware → Dynamic resolution** is optional and off by default. When the player stops resizing, it adjusts the Android logical display to the available window area in physical pixels, excluding the pinned sidebar. F11 uses the full screen. The boot resolution stays fixed. App orientation requests and manual rotation take priority. Android may restart an activity when its size changes. Disable this option for apps that need a fixed layout.

For a sharp picture at a fixed size, set **Screen size** to your monitor resolution and use F11. In full screen the sidebar floats over the display at the right edge. **Interface size (DPI)** changes the size of text and app controls. Start with Automatic and try 240 DPI for larger controls at 1080p. Restart Android to apply hardware changes.

If QEMU crashes, the manager selects the affected instance and opens its **Log** tab. For temporary sessions the manager keeps a copy of the failure log. Closing the player while the manager is open pauses the VM and its audio. Choose **Show screen** to continue. A manual pause stays in effect until you resume.

![Android 13 in the player with its quick controls on the right](docs/player.png)

| Control | Action |
| --- | --- |
| F11 | Toggle full screen |
| Ctrl+K | Map a physical key to a touch location after Android has started |
| Assigned mouse joystick key | Capture and steer the on-screen joystick |
| Right Ctrl + Right Shift | Release the captured mouse |
| Ctrl+Shift+S | Save a screenshot in the Pictures directory |
| Esc | Release the mouse, cancel a placement, exit full screen or go back in Android |
| Sidebar | Pause or resume, change Android volume, go home, view recent apps, open logs or return to the manager |

Click inside the player to type with your keyboard. For the embedded display the player sends key presses and releases through QEMU's control connection. Choose a matching physical keyboard layout in Android settings.

Open an Android app and press **Ctrl+K**. Check the active package in the header. Drag a control from the right panel onto the preview and press a key when prompted. Click a marker to edit it, drag to move it, or right-click to delete it. **Ctrl+Z** undoes a change. Select **Done** to resume. See the [control guide](docs/Controls.md) for D-pads, mouse aiming, multi-touch gestures and importing earlier maps.

![App-specific keyboard controls in the player](docs/mapping.png)

### Mouse and sidebar

In **Ctrl+K → Mouse joystick**, place the stick and assign a key. Press that key to capture the pointer. Move the mouse to steer. Press **Right Ctrl + Right Shift** together to release it. Escape and switching away from the player also release capture.

Use the arrow at the top of the sidebar to switch to a floating toolbar. Move the pointer to the right edge of the player to reveal it. Click the pin to keep it visible again. The choice is saved. Release mouse capture before using the floating toolbar.

### Shut down Android

Click the power button once to open Android's power menu. Choose **Power off** there for a normal shutdown. If Android stops responding, click the player power button again and confirm **Force stop**. A forced stop can lose unsaved changes.

![Android power menu with the optional force-stop confirmation after a second click](docs/power.png)

## Storage and snapshots

**Live mode** boots directly from an ISO. **Install Android** extracts the boot files and `system.efs`, `system.sfs` or `system.img` from a compatible ISO with `kernel` and `initrd.img` at its root, builds a private ext4 filesystem, converts it to QCOW2 and verifies it before activation. No host partition is formatted. The disk grows on demand up to the selected limit of 8–128 GiB. Installation starts with a clean Android data directory. It cannot recover changes made in a Live session.

To add space, shut down Android and right-click the instance. Select **Expand virtual disk…**, enter the new total in GiB and confirm. The same action is available under **Hardware**. Back up important data first. The operation expands both the QCOW2 disk and its ext4 filesystem up to 512 GiB. It requires qemu-img, e2fsprogs and space for two temporary copies of the allocated data plus working space. The original is kept in place until the copy passes filesystem and disk checks. Shrinking, backing chains and disks containing internal snapshots are unsupported.

Shut down the instance before saving or restoring a snapshot. An installed instance saves the disk, hardware and key mappings. A Live instance saves only the settings and key mappings. Restoring a disk snapshot discards later changes. Restoring settings keeps current folder, USB, camera, microphone and clipboard permissions so that revoked access stays revoked. **Deleting an instance permanently removes its disk and snapshots.** Keep independent backups.

The default data directory is `~/.local/share/droid4linux`, or `$XDG_DATA_HOME/droid4linux` if set.

| Path | Contents |
| --- | --- |
| `installation.json`, `bin/`, `images/` | Installer preferences, versioned executables and cached ISOs |
| `machines.json` | Instance profiles, default selection, key maps and snapshot metadata |
| `vms/<id>/` | Virtual disk and boot files for an installed instance |

Back up the whole directory with all instances stopped. The original ISO remains necessary for Live sessions. Installed instances boot from their own disk and boot files.

## Requirements

- Linux x86-64 with Intel VT-x or AMD-V enabled and read/write access to `/dev/kvm`.
- The installer includes the Qt libraries, platform plugins and QML imports. GTK desktops can use the installed native programs without installing Qt separately. Building from source still requires Qt.
- QEMU 9.2 or newer with SDL display and audio, OpenGL, VirGL, user networking, Intel HDA and KVM. Install virglrenderer and a working graphics driver. X11 or XWayland is required for the embedded display.
- `bsdtar` for ISO access, `qemu-img` and `mke2fs` for persistent disks, `adb` for boot detection, preview, screenshots and Android controls, and `curl` for downloads. The graphics checks use `eglinfo` and `vulkaninfo`.
- Allow around 3 GiB per ISO and 8 GiB of free working space for the reference disk installation. Start with 4 GiB RAM and four CPU cores per guest if the host has enough resources. The minimum allocation is 2 GiB and one core. CPU and memory limits follow the host up to 16 logical CPUs and 16 GiB.

See [Linux setup](docs/Linux.md) for Debian, Ubuntu, Fedora, Arch, CachyOS, NixOS and derivatives. Use **Install Linux components** in the installer or preview the package action with `./droid4linux-installer-x86_64.AppImage plan`.

## Uninstall

Close the manager and player. Open **droid4linux Installer & Updates → Uninstall**. The default keeps Android images, profiles, disks and snapshots for a later reinstall. Clear the checkbox only if you want to permanently remove that data. The original ISO outside the managed data directory is left alone.

The terminal equivalent that keeps data is `./droid4linux-installer-x86_64.AppImage uninstall --keep-data`. See the [installer guide](https://github.com/randomuser005/droid4linux-installer#files-and-removal) for details. Run the newest installer once if your installed updater predates the uninstall option.

## Network, sound and updates

New instances and direct Live sessions have network access by default. QEMU provides a private virtual Ethernet connection with outbound access through the host. To restrict it, stop the instance, open **Edit hardware** and clear **Allow access to the internet and local network**. Previously saved choices are respected. ADB and QMP use per-session local sockets.

The reference images are archived Android 13 builds. Use trusted images and avoid sensitive accounts. Updating droid4linux does not patch Android. The installer checks GitHub at installation and once per day on launch when automatic updates are enabled. It verifies the release asset digest and tests the new executable before switching versions. You can also check manually in **Installer & Updates**.

Audio playback uses an emulated Intel HDA output through SDL. Check Android media volume, the Linux mixer and the output assigned to QEMU. Run `qemu-system-x86_64 -audiodev help` to confirm SDL audio support. Microphone capture defaults to off and uses the QEMU PulseAudio backend when enabled.

## Command line

```sh
installer=./droid4linux-installer-x86_64.AppImage
"$installer" diagnose
"$installer" install --variant foss
"$installer" launch --manager
"$installer" update
```

For manual ISO import, offline use and update policy, see the [installer documentation](https://github.com/randomuser005/droid4linux-installer#command-line).

## Build and run

For NVIDIA Venus support, first run `bash packaging/venus/build.sh` from the source root. This builds a private copy of virglrenderer 1.3.0 and its render server. It needs a C compiler, Meson, Ninja, Python with PyYAML and Mako, curl, tar, patch, pkg-config and development files for Vulkan, EGL, GBM, libepoxy, libdrm and X11. The release script runs this step automatically. A regular build without the helper still supports VirGL.

Install a C++20 compiler, CMake 3.22+, Ninja, pkg-config, XCB and XCB Shape development headers, Qt Widgets, Qt Test and Qt Linguist Tools in addition to the runtime dependencies.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/droid4linux --manager
./build/droid4linux --default
```

Without the installer, create an instance and select a local ISO. You can also start a temporary session directly.

```sh
iso="$HOME/Downloads/Bliss-v16.9.7-x86_64-OFFICIAL-foss-20241011.iso"
./build/droid4linux --iso "$iso" --memory 4 --cores 4
./build/droid4linux --iso "$iso" --verify
DROID4LINUX_TEST_ISO="$iso" ctest --test-dir build --output-on-failure
```

The optional ISO test creates and checks a temporary 8 GiB virtual disk and exercises snapshot restore. It needs free working space in the build directory. To exercise the verified Houdini path as well, set `DROID4LINUX_TEST_HOUDINI` to the absolute path of your ZIP alongside `DROID4LINUX_TEST_ISO`. The boot verification command requires a graphical session, KVM and ADB. See [validation and troubleshooting](docs/F0.md) for the boot checks, GPU limitations and ADB commands.

The bundled Android touch helper and its build instructions are described in [Controls](docs/Controls.md). To package a portable build, check out the installer alongside this project. Set `QT_ROOT`, `APPIMAGETOOL` and `RUNTIME` as described in the installer guide. Run `bash packaging/release.sh`. The installer’s `dist/` directory receives the AppImage, the native update binary, the Android integration APK and `SHA256SUMS`.

## Current scope

The reference system used QEMU 11.2 and an NVIDIA GeForce RTX 4060 Ti. Both Bliss OS 16.9.7 FOSS and GApps reported Vulkan 1.3 through Venus. Tests covered 32-bit and 64-bit Vulkan image readback and presentation. See [graphics test results](docs/F0.md#033-local-verification) and [ARM64 compatibility](#arm64-apps-on-bliss-os-1697). Other GPU vendors, physical cameras and microphones, and other Android images still need validation.
