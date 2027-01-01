# Mapping keyboard and mouse controls

## Set up an app in 0.3.6

1. Open the Android app you want to control. Press **Ctrl+K** and check the package name in the editor header.
2. Drag a tile from the right panel onto the preview. Alternatively, select a tile, adjust its options and click a point. When prompted, press a letter, digit, arrow, Space or **Ctrl + digit**.
3. Drag a marker to move it. Click it to edit its settings or change the assigned key. Choose **Apply** after adjusting a gesture. Right-click a marker to delete it. **Ctrl+Z** undoes the last change while the editor is open.
4. Select **Done** to resume. Bindings are saved automatically for this Android package in this instance. Assigning a key again replaces its previous binding in this app. The D-pad takes priority for its movement keys.

Switching apps releases active inputs and closes the editor. Apps without a map use normal keyboard input. When Android cannot identify the active package, mappings are inactive. Temporary ISO sessions discard their maps when closed.

**Upgrading from an earlier version?** Open the intended app and select **Import previous controls** in the editor. The button appears when an instance has an older map and the active app has no bindings. This copies the old controls into the current app and preserves the original for other imports.

## Control types

| Control | How to use it |
| --- | --- |
| Tap spot | Hold the assigned key to press the chosen point. Release to lift. |
| Repeated tap | Choose 1–40 taps per press. |
| D-pad | Place the stick center. Use WASD, arrows or click direction fields to assign custom keys. Select the joystick to edit it. Click Apply after changing it. |
| Mouse joystick | Place the center and assign a key. Press the key to capture or release. The stick moves within the selected radius and recenters when the mouse stops. |
| Aim, pan and shoot | Mark the fire button. The key captures the mouse for camera movement. Left click fires with a second finger. |
| Free look | Place the camera control. The assigned key captures the mouse and pans from that point. |
| Script | Enter commands such as `tap 50 50, wait 350, tap 15 80`. Coordinates are percentages from the top left. Each wait is in milliseconds, up to 5000. Up to 24 commands are allowed. Only tap and wait are accepted. |
| Swipe | Pick a direction and distance. The marker sets the starting point. |
| Zoom | Place the center of a two-finger pinch and choose zoom in or out. Leave room on both sides. |
| Tilt | Choose a direction. The key drives the Android-x86 keyboard orientation sensor using Ctrl+Alt and an arrow. The guest needs the kbd sensor. It provides discrete directions. |
| MOBA D-pad | Hold the right mouse button to steer from the stick center toward the cursor. |
| MOBA skill pad | Hold the assigned key, point the mouse to aim and release to cast. |
| Rotate | Place the center, set the radius and select clockwise or counterclockwise. |
| Edge scroll | Move the pointer near a screen edge to pan with repeated swipes from the marker. |
| Scroll | Click the start and end points. Press a key or click the middle mouse button to bind the movement. The arrow previews its path. Older wheel mappings still work. |
| Mouse wheel | Choose scroll or pinch zoom. Hold Ctrl to invert the selected behavior. |

The D-pad radii are percentages of display height. Assign optional ×1 and ×2 keys to switch to the first and second alternate radius while held. Delete or Backspace clears a modifier during assignment. The dead zone sets the initial displacement. Start speed applies during the delay in milliseconds. Speed then controls movement toward the selected radius as a percentage of screen height per second. Enable **Show keys** for a transparent overlay during play.

Press **Right Ctrl + Right Shift** together or Escape to release capture. Losing focus releases active contacts and cancels scheduled actions. The touch service tracks up to ten pointers. Actual gesture support depends on the app and guest. When the service is unavailable the player falls back to the virtual mouse for clicks and single-point mappings.

## Technical notes

Each VM starts a small helper through its own ADB connection. It uses Android's event injection API as the shell user, with commands carried over standard input. Clipboard support uses Android's version-dependent clipboard interface only after explicit opt-in. The guest helper lives under `/data/local/tmp` and has no network listener. The player sends unmapped physical keyboard events through QMP. The touch bridge handles the mouse joystick and aim gestures.

To rebuild the bundled helper, install JDK 21, put Android's API stub jar at `build/tools/android.jar` and R8 with D8 at `build/tools/r8.jar`. The tested versions were the Android 4.1.1.4 stubs and D8 8.7.18. Run `bash guest/build.sh` and rebuild the native application. The checked-in DEX allows building the C++ project without a Java toolchain.
