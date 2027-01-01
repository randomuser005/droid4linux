package org.example.armcheck;

import android.app.Activity;
import android.os.Bundle;
import android.util.Log;
import android.widget.TextView;

public final class Probe extends Activity {
    static { System.loadLibrary("probe"); }
    private static native int check(int mode);

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        int mode = getIntent().getIntExtra("mode", 0);
        TextView status = new TextView(this);
        setContentView(status);
        new Thread(() -> {
            Log.i("BridgeCheck", "Starting mode " + mode);
            int result = check(mode);
            String message = "mode " + mode + " result " + result;
            Log.i("BridgeCheck", message);
            runOnUiThread(() -> status.setText(message));
        }, "BridgeCheck").start();
    }
}
