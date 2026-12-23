package io.github.mamesj.omeganx;

import android.app.NativeActivity;
import android.graphics.Bitmap;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.PixelCopy;
import android.view.SurfaceView;
import android.view.ViewGroup;
import android.widget.FrameLayout;

/** Base for the kit activity. Keep the kit's native input queue and surface callbacks. */
public class UltraSunActivity extends NativeActivity {
    private SurfaceView picture;
    private Bitmap sample;
    private final Panel panel = new Panel();
    private final int[] pixels = new int[Panel.W * Panel.H];
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Runnable poll = this::inspect;
    private boolean active, pending, expanded;
    private int generation;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        String game = getIntent().getStringExtra("game");
        if (game == null || !game.endsWith("/00040000001B5000") || Build.VERSION.SDK_INT < 30) return;

        // A separate layer lets SurfaceFlinger enlarge the picture without resizing
        // the renderer or feeding the enlarged image back into the detector.
        // Keep the edge-to-edge cutout layout when attaching the SurfaceView on Android 11+.
        getWindow().setDecorFitsSystemWindows(false);
        android.view.WindowManager.LayoutParams attributes = getWindow().getAttributes();
        attributes.layoutInDisplayCutoutMode =
                android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        getWindow().setAttributes(attributes);
        getWindow().takeSurface(null);
        picture = new SurfaceView(this);
        picture.getHolder().addCallback(this);
        addContentView(picture, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        sample = Bitmap.createBitmap(Panel.W, Panel.H, Bitmap.Config.ARGB_8888);
        picture.post(() -> getWindow().getDecorView().requestUnbufferedDispatch(InputDevice.SOURCE_JOYSTICK));
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
        // The native queue already read these axes. Android's fallback joystick
        // handler would also synthesize repeating DPAD keys from the same motion.
        if (picture != null && event.isFromSource(InputDevice.SOURCE_JOYSTICK)) return true;
        return super.dispatchGenericMotionEvent(event);
    }

    @Override protected void onResume() {
        super.onResume();
        active = true;
        if (picture != null && !pending) ui.post(poll);
    }

    @Override protected void onPause() {
        active = false;
        generation++;
        panel.reset();
        ui.removeCallbacks(poll);
        super.onPause();
    }

    private void inspect() {
        if (!active || pending) return;
        if (picture.getHolder().getSurface().isValid()
                && Math.abs(picture.getWidth() * 9 - picture.getHeight() * 16) < 16) {
            try {
                pending = true;
                int request = generation;
                PixelCopy.request(picture, sample, status -> read(request, status), ui);
                return;
            } catch (IllegalArgumentException e) {
                // The surface can go away between isValid and request.
                pending = false;
            }
        }
        scale(false);
        ui.postDelayed(poll, 100);
    }

    private void read(int request, int status) {
        pending = false;
        if (!active) return;
        if (request != generation) {
            ui.post(poll);
            return;
        }
        if (status == PixelCopy.SUCCESS) {
            sample.getPixels(pixels, 0, Panel.W, 0, 0, Panel.W, Panel.H);
            scale(panel.update(pixels));
        } else {
            scale(false);
        }
        ui.postDelayed(poll, expanded ? 100 : 250);
    }

    private void scale(boolean full) {
        if (expanded == full) return;
        expanded = full;
        float factor = full ? (float)Panel.W / Panel.TOP_WIDTH : 1f;
        picture.setPivotX(0);
        picture.setPivotY(picture.getHeight() / 2f);
        picture.setScaleX(factor);
        picture.setScaleY(factor);
        Log.i("UltraSun", full ? "Expanded top screen" : "Restored game layout");
    }
}
