package com.thewarden;

import android.app.Activity;
import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.util.Log;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.TextView;

/**
 * Thin Android shell.  All EGL/GL work and the game loop live on a native
 * render thread (see Engine.h); this class only forwards lifecycle, surface and
 * touch events.  Nothing here touches OpenGL.
 */
public class MainActivity extends Activity implements SurfaceHolder.Callback {

    private static final String TAG = "TheWarden";

    private static boolean sNativeLoaded = false;
    private static String  sLoadError    = null;

    static {
        try {
            System.loadLibrary("thewarden");
            sNativeLoaded = true;
        } catch (UnsatisfiedLinkError e) {
            sLoadError = e.toString();
            Log.e(TAG, "Failed to load libthewarden.so", e);
        }
    }

    // ── Native methods (thread-safe; implemented in jni_bridge.cpp) ──────────
    public static native void   nativeStart(AssetManager am, String filesDir);
    public static native void   nativeSurfaceChanged(android.view.Surface surface, int w, int h);
    public static native void   nativeSurfaceDestroyed();   // blocks until window released
    public static native void   nativePause();
    public static native void   nativeResume();
    public static native void   nativeStop();
    public static native String nativeGetLastError();
    public static native boolean nativeConsumeQuit();
    public static native float   nativeGetRenderScale();   // graphics quality -> internal resolution   // main-menu QUIT pressed
    public static native void   nativeTouchDown(int id, float x, float y);
    public static native void   nativeTouchMove(int id, float x, float y);
    public static native void   nativeTouchUp  (int id, float x, float y);

    private boolean mStarted = false;
    private TextView mErrorView;
    private final Handler mHandler = new Handler();
    private int mErrorPolls = 0;
    private GameSurfaceView mView;
    private float mScale = 1.0f;          // current internal-resolution scale
    private int mSurfW = 0, mViewW = 0;   // for converting touch coordinates

    private final Runnable mErrorPoll = new Runnable() {
        @Override public void run() {
            if (!mStarted) return;
            if (nativeConsumeQuit()) { finish(); return; }
            // Graphics quality: render at a reduced resolution and let the compositor upscale.
            float sc = nativeGetRenderScale();
            if (mView != null && sc > 0.2f && Math.abs(sc - mScale) > 0.01f && mView.getWidth() > 0) {
                mScale = sc;
                if (sc >= 0.99f) mView.getHolder().setSizeFromLayout();
                else mView.getHolder().setFixedSize(Math.round(mView.getWidth() * sc), Math.round(mView.getHeight() * sc));
            }
            if (mErrorPolls < 10) {                       // report startup errors during the first seconds
                String err = nativeGetLastError();
                if (err != null) showError("Native error:\n" + err);
                else if (mErrorPolls < 3) { }
            }
            ++mErrorPolls;
            mHandler.postDelayed(this, mErrorPolls < 10 ? 500 : 400);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,
                             WindowManager.LayoutParams.FLAG_FULLSCREEN);
        if (Build.VERSION.SDK_INT >= 28) {
            getWindow().getAttributes().layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }

        GameSurfaceView view = new GameSurfaceView(this);
        mView = view;
        setContentView(view);
        applyImmersive();

        if (!sNativeLoaded) {
            showError("Could not load native library:\n" + sLoadError);
            return;
        }
        nativeStart(getAssets(), getFilesDir().getAbsolutePath());
        mStarted = true;
        mHandler.postDelayed(mErrorPoll, 500);
    }

    private void applyImmersive() {
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
                View.SYSTEM_UI_FLAG_FULLSCREEN |
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN |
                View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    @Override public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) applyImmersive();
    }

    @Override protected void onResume() {
        super.onResume();
        applyImmersive();
        if (mStarted) nativeResume();
    }

    @Override protected void onPause() {
        if (mStarted) nativePause();
        super.onPause();
    }

    @Override protected void onDestroy() {
        mHandler.removeCallbacks(mErrorPoll);
        if (mStarted) { mStarted = false; nativeStop(); }
        super.onDestroy();
    }

    private void showError(String msg) {
        Log.e(TAG, msg);
        if (mErrorView == null) {
            mErrorView = new TextView(this);
            mErrorView.setTextColor(Color.WHITE);
            mErrorView.setBackgroundColor(0xDD400000);
            mErrorView.setPadding(24, 48, 24, 24);
            addContentView(mErrorView, new FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT,
                    FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.TOP));
        }
        mErrorView.setText(msg);
    }

    // ── SurfaceHolder.Callback ────────────────────────────────────────────────
    @Override public void surfaceCreated(SurfaceHolder holder) { Log.i(TAG, "surfaceCreated"); }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        mSurfW = width;
        if (mView != null) mViewW = mView.getWidth();
        if (mStarted) nativeSurfaceChanged(holder.getSurface(), width, height);
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        // Returns only after the render thread has detached EGL from the window.
        if (mStarted) nativeSurfaceDestroyed();
    }

    // ── SurfaceView ───────────────────────────────────────────────────────────
    private class GameSurfaceView extends SurfaceView {
        GameSurfaceView(Context ctx) {
            super(ctx);
            getHolder().addCallback(MainActivity.this);
            getHolder().setFormat(PixelFormat.RGBA_8888);
            setFocusable(true);
        }

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (!mStarted) return true;
            final float k = (mViewW > 0 && mSurfW > 0) ? (float) mSurfW / (float) mViewW : 1.0f;   // surface px per view px
            int action = e.getActionMasked();
            int pIdx   = e.getActionIndex();
            switch (action) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_POINTER_DOWN:
                    nativeTouchDown(e.getPointerId(pIdx), e.getX(pIdx) * k, e.getY(pIdx) * k);
                    break;
                case MotionEvent.ACTION_MOVE:
                    for (int i = 0; i < e.getPointerCount(); i++)
                        nativeTouchMove(e.getPointerId(i), e.getX(i) * k, e.getY(i) * k);
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_POINTER_UP:
                    nativeTouchUp(e.getPointerId(pIdx), e.getX(pIdx) * k, e.getY(pIdx) * k);
                    break;
                case MotionEvent.ACTION_CANCEL:
                    for (int i = 0; i < e.getPointerCount(); i++)
                        nativeTouchUp(e.getPointerId(i), e.getX(i) * k, e.getY(i) * k);
                    break;
            }
            return true;
        }
    }
}
