# droid4linux

Run Android on an x86-64 Linux desktop with QEMU and KVM. The instance manager keeps each Android environment's hardware settings, virtual disk and key mappings together. The player gives you a separate window with quick controls while Android is running.

[Download the installer for Linux x86-64](https://github.com/randomuser005/droid4linux/releases/latest/download/droid4linux-installer-x86_64.AppImage) · [Release files and checksums](https://github.com/randomuser005/droid4linux/releases/latest) · [Installer source and CLI](https://github.com/randomuser005/droid4linux-installer)

![Instance manager with an Android 13 preview and hardware details](docs/manager.png)

> [!IMPORTANT]
> **Choose Install Android to keep your apps and files.** Live mode discards changes when you restart or shut down. Installing the Linux application only prepares the emulator and the Android image.

## Get started

1. Check the [requirements](#requirements). Download the installer, make it executable and run it as your desktop user.
2. Review the system checks. Select Bliss OS 16.9.7 **FOSS** without Google Play Services, **GApps** with Google Play Services, or a trusted local ISO. Click **Install**.
3. Click **Open manager**. Select the first instance or create one. Use **Edit hardware** to adjust memory, CPU cores, screen size, graphics and network access.
4. From **Overview**, select **Install Android** and choose a disk size. Wait for installation to finish, then click **Start Android**. To try the image temporarily, select **Start in Live mode**.
5. Select **Set as default** on the instance you want to open from your desktop shortcut. A star marks the current default.

```sh
chmod +x droid4linux-installer-x86_64.AppImage
./droid4linux-installer-x86_64.AppImage
```

If FUSE is unavailable, append `--appimage-extract-and-run`. The installer is the only AppImage. It installs regular Linux executables for the emulator and update helper. The manager and player share one executable.

![Graphical installer with image options and system checks](docs/installer.png)

**Upgrading from the AppImage-based emulator** requires running the new installer once. Select the existing edition or ISO, then reinstall. Existing instance settings and virtual disks remain in the data directory. Close running sessions before upgrading. Older launchers look for a different release asset.

The installer, manager and player follow the system's preferred UI language. Portuguese locales use Portuguese. English and all other locales use English. Restart the applications after changing your desktop language. Android has its own language setting.

### Desktop menu

| Entry | What it opens |
| --- | --- |
| droid4linux Installer & Updates | System checks, installation, image selection and emulator updates |
| droid4linux Manager | Instances, hardware settings, snapshots and logs |
| droid4linux Default Instance | The starred instance directly, including Live mode if it has no disk |

The first launch imports the image and initial settings from the installer. The manager can run multiple instances if the host has enough free resources. Closing the player while the manager is visible can leave Android running. Use **Show screen** to return to it.

## Player

![Android 13 in the player with its quick controls on the right](docs/player.png)

| Control | Action |
| --- | --- |
| F11 | Toggle full screen |
| Ctrl+K | Map a physical key to a touch location after Android has started |
| Ctrl+Shift+M | Capture the mouse for relative movement in the embedded player |
| Right Ctrl + Right Shift | Release the captured mouse |
| Ctrl+Shift+S | Save a screenshot in the Pictures directory |
| Esc | Release the mouse, cancel a placement, exit full screen or go back in Android |
| Sidebar | Pause or resume, change Android volume, go home, view recent apps, open logs or return to the manager |

Click inside the player to type with your keyboard. For the embedded display the player sends key presses and releases through QEMU's control connection. Choose a matching physical keyboard layout in Android settings. In separate-window mode, focus the SDL window to type directly.

To map a key, press Ctrl+K, click a location on the frozen preview, then press a letter, digit, arrow or Space. Click a marker to remove it. Select **Done** to resume normal input. A mapped key presses the selected point until you release the key. The embedded player uses one virtual pointer, so only one mapped point can be held at a time. Remove a mapping to type that character again. Key mappings belong to the instance. Direct ISO sessions keep mappings only until you close them.

![A saved H key mapping on the Android search field](docs/mapping.png)

### Mouse and sidebar

Click the mouse icon or press **Ctrl+Shift+M** to capture the pointer for games. The cursor disappears and movement is sent to Android as relative motion. Press **Right Ctrl + Right Shift** together to release it. Escape and switching away from the player also release capture. Game support depends on how the Android app handles a mouse.

Use the arrow at the top of the sidebar to switch to a floating toolbar. Move the pointer to the right edge of the player to reveal it. Click the pin to keep it visible again. The choice is saved. Release mouse capture before using the floating toolbar.

### Shut down Android

Click the power button once to open Android's power menu. Choose **Power off** there for a normal shutdown. If Android stops responding, click the player power button again and confirm **Force stop**. A forced stop can lose unsaved changes.

![Android power menu with the optional force-stop confirmation after a second click](docs/power.png)

## Storage and snapshots

**Live mode** boots directly from an ISO. **Install Android** extracts the boot files and `system.efs` from a compatible Bliss OS image, builds a private ext4 filesystem, converts it to QCOW2 and verifies it before activation. No host partition is formatted. The disk grows on demand up to the selected limit of 8–128 GiB. Installation starts with a clean Android data directory. It cannot recover changes made in a Live session.

Shut down the instance before saving or restoring a snapshot. An installed instance saves the disk, hardware and key mappings. A Live instance saves only the settings and key mappings. Restoring a disk snapshot discards later changes. **Deleting an instance permanently removes its disk and snapshots.** Keep independent backups.

The default data directory is `~/.local/share/droid4linux`, or `$XDG_DATA_HOME/droid4linux` if set.

| Path | Contents |
| --- | --- |
| `installation.json`, `bin/`, `images/` | Installer preferences, versioned executables and cached ISOs |
| `machines.json` | Instance profiles, default selection, key maps and snapshot metadata |
| `vms/<id>/` | Virtual disk and boot files for an installed instance |

Back up the whole directory with all instances stopped. The original ISO remains necessary for Live sessions. Installed instances boot from their own disk and boot files.

## Requirements

- Linux x86-64 with Intel VT-x or AMD-V enabled and read/write access to `/dev/kvm`.
- Qt 6.8 or newer with Widgets, Quick, Quick Controls, Quick Dialogs, Concurrent, Network and an appropriate platform plugin. Release files use system Qt.
- QEMU 9.2 or newer with SDL display and audio, OpenGL, VirGL, user networking, Intel HDA and KVM. Install virglrenderer and a working graphics driver. X11 or XWayland enables embedding. Native Wayland uses a separate SDL window.
- `bsdtar` for ISO access, `qemu-img` and `mke2fs` for persistent disks, `adb` for boot detection, preview, screenshots and Android controls, and `curl` for downloads. The graphics checks use `eglinfo` and `vulkaninfo`.
- Allow around 3 GiB per ISO and 8 GiB of free working space for the reference disk installation. Start with 4 GiB RAM and four CPU cores per guest if the host has enough resources. The minimum allocation is 2 GiB and two cores.

On Arch Linux or CachyOS, install the runtime dependencies with the following command.

```sh
sudo pacman -S --needed qt6-base qt6-declarative libxcb qemu-desktop virglrenderer \
  e2fsprogs libarchive android-tools curl mesa-utils vulkan-tools
```

## Uninstall

Close the manager and player. Open **droid4linux Installer & Updates → Uninstall**. The default keeps Android images, profiles, disks and snapshots for a later reinstall. Clear the checkbox only if you want to permanently remove that data. The original ISO outside the managed data directory is left alone.

The terminal equivalent that keeps data is `./droid4linux-installer-x86_64.AppImage uninstall --keep-data`. See the [installer guide](https://github.com/randomuser005/droid4linux-installer#files-and-removal) for details. Run the newest installer once if your installed updater predates the uninstall option.

## Network, sound and updates

New instances and direct Live sessions have network access by default. QEMU provides a private virtual Ethernet connection with outbound access through the host. To restrict it, stop the instance, open **Edit hardware** and clear **Allow access to the internet and local network**. Previously saved choices are respected. ADB and QMP use per-session local sockets.

The reference images are archived Android 13 builds. Use trusted images and avoid sensitive accounts. Updating droid4linux does not patch Android. The installer checks GitHub at installation and once per day on launch when automatic updates are enabled. It verifies the release asset digest and tests the new executable before switching versions. You can also check manually in **Installer & Updates**.

Audio playback uses an emulated Intel HDA output through SDL. Check Android media volume, the Linux mixer and the output assigned to QEMU. Run `qemu-system-x86_64 -audiodev help` to confirm SDL audio support. Microphone capture is not enabled.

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

Install a C++20 compiler, CMake 3.22+, Ninja, pkg-config, XCB and XCB Shape development headers, Qt Test and Qt Linguist Tools in addition to the runtime dependencies.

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

The optional ISO test creates and checks a temporary 8 GiB virtual disk and exercises snapshot restore. It needs free working space in the build directory. The boot verification command requires a graphical session, KVM and ADB. See [validation and troubleshooting](docs/F0.md) for the boot checks, GPU limitations and ADB commands.

## Current scope

Tested with Bliss OS 16.9.7 FOSS, QEMU 11.2 and VirGL on one NVIDIA RTX 4060 Ti system. Venus is experimental. The guest did not confirm accelerated Vulkan on this configuration. Other GPU vendors and the GApps guest still need validation. Compatibility with arbitrary Android ISOs is not guaranteed.
