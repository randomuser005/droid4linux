// A per-VM app_process helper. Its only transport is the owning adb shell's stdin/stdout.
import android.content.ClipData;
import android.content.ComponentName;
import android.graphics.Point;
import android.os.IBinder;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Base64;
import android.view.Display;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.MotionEvent;
import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.lang.reflect.Method;
import java.util.ArrayList;

public final class TouchBridge {
    private static final ArrayList<Integer> contacts = new ArrayList<>();
    private static final MotionEvent.PointerProperties[] props = new MotionEvent.PointerProperties[10];
    private static final MotionEvent.PointerCoords[] coords = new MotionEvent.PointerCoords[10];
    private static final Point size = new Point();
    private static long start;
    private static Object input, clipboard;
    private static Class<?> clipInterface;
    private static Method inject;
    private static Display display;
    private static Object tasks;
    private static Method focusedTask;

    // Only report the package on top. No task history or activity arguments.
    private static String foreground() throws Exception {
        if (tasks == null) {
            tasks = Class.forName("android.app.ActivityTaskManager").getMethod("getService").invoke(null);
            focusedTask = Class.forName("android.app.IActivityTaskManager").getMethod("getFocusedRootTaskInfo");
        }
        Object task = focusedTask.invoke(tasks);
        ComponentName top = task == null ? null : (ComponentName)task.getClass().getField("topActivity").get(task);
        return top == null ? "-" : top.getPackageName();
    }

    private static void touch(String op, int id, float x, float y) throws Exception {
        int index = contacts.indexOf(id), action;
        if (op.equals("up")) {
            if (index < 0) return;
            action = contacts.size() == 1 ? MotionEvent.ACTION_UP : MotionEvent.ACTION_POINTER_UP | index << 8;
        } else {
            if (index < 0) {
                if (contacts.size() == 10) return;
                index = contacts.size();
                if (index == 0) start = SystemClock.uptimeMillis();
                action = index == 0 ? MotionEvent.ACTION_DOWN : MotionEvent.ACTION_POINTER_DOWN | index << 8;
                contacts.add(id);
                props[index] = new MotionEvent.PointerProperties();
                int slot = 0;
                for (int i=0; i<index; ++i) if (props[i].id == slot) { slot++; i=-1; }
                props[index].id = slot;
                props[index].toolType = MotionEvent.TOOL_TYPE_FINGER;
                coords[index] = new MotionEvent.PointerCoords();
                coords[index].pressure = 1;
                coords[index].size = 0.03f;
                Display.class.getMethod("getRealSize",Point.class).invoke(display,size);
            } else action = MotionEvent.ACTION_MOVE;
            coords[index].x = x * (size.x - 1);
            coords[index].y = y * (size.y - 1);
        }
        MotionEvent e = MotionEvent.obtain(start, SystemClock.uptimeMillis(), action, contacts.size(),
            props, coords, 0, 0, 1, 1, 0, 0, InputDevice.SOURCE_TOUCHSCREEN, 0);
        try { inject.invoke(input, e, 0); } finally { e.recycle(); }
        if (op.equals("up")) {
            contacts.remove(index);
            System.arraycopy(props, index+1, props, index, contacts.size()-index);
            System.arraycopy(coords, index+1, coords, index, contacts.size()-index);
        }
    }

    // Android has added attribution, user and device arguments across releases.
    private static Object clip(String name, ClipData data) throws Exception {
        if (clipboard == null) {
            Object service = Class.forName("android.os.ServiceManager").getMethod("getService",String.class).invoke(null,"clipboard");
            clipInterface = Class.forName("android.content.IClipboard");
            clipboard = Class.forName("android.content.IClipboard$Stub").getMethod("asInterface",IBinder.class).invoke(null,service);
        }
        for (Method m: clipInterface.getMethods()) {
            if (!m.getName().equals(name)) continue;
            Class<?>[] types = m.getParameterTypes();
            Object[] args = new Object[types.length];
            boolean pkg = true;
            for (int i=0; i<args.length; ++i) {
                if (types[i] == ClipData.class) args[i] = data;
                if (types[i] == int.class) args[i] = 0;
                if (types[i] == String.class && pkg) { pkg = false; args[i] = "com.android.shell"; }
            }
            return m.invoke(clipboard,args);
        }
        throw new NoSuchMethodException(name);
    }
    public static void main(String[] args) throws Exception {
        Looper.prepareMainLooper();
        Class<?> manager;
        try { manager = Class.forName("android.hardware.input.InputManagerGlobal"); }
        catch (ClassNotFoundException e) { manager = Class.forName("android.hardware.input.InputManager"); }
        input = manager.getMethod("getInstance").invoke(null);
        inject = manager.getMethod("injectInputEvent",InputEvent.class,int.class);
        Class<?> dm = Class.forName("android.hardware.display.DisplayManagerGlobal");
        display = (Display)dm.getMethod("getRealDisplay",int.class).invoke(dm.getMethod("getInstance").invoke(null),0);
        BufferedReader reader = new BufferedReader(new InputStreamReader(System.in,"UTF-8"));
        System.out.println("ready");
        String line;
        String last = null;
        while ((line = reader.readLine()) != null) {
            String[] a = line.split(" ");
            try {
                if (a[0].equals("app")) {
                    System.out.println("app " + foreground());
                } else if (a[0].equals("clear")) {
                    while (!contacts.isEmpty()) touch("up",contacts.get(0),0,0);
                } else if (a[0].equals("set")) {
                    String value = new String(Base64.decode(a[1],Base64.DEFAULT),"UTF-8");
                    clip("setPrimaryClip",ClipData.newPlainText("droid4linux",value));
                    last = value;
                } else if (a[0].equals("get")) {
                    ClipData c = (ClipData)clip("getPrimaryClip",null);
                    if (c == null || c.getItemCount()==0 || c.getItemAt(0).getText()==null) continue;
                    String text = c.getItemAt(0).getText().toString();
                    if (text.length() > 0 && text.length() <= 16384 && !text.equals(last))
                        System.out.println("clip " + Base64.encodeToString(text.getBytes("UTF-8"),Base64.NO_WRAP));
                    last = text;
                } else touch(a[0],Integer.parseInt(a[1]),Float.parseFloat(a[2]),Float.parseFloat(a[3]));
            } catch (Exception e) { System.out.println("error " + a[0] + " " + e.getClass().getSimpleName()); }
        }
    }
}
