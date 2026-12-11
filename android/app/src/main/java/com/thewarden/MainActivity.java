package com.thewarden;

import android.app.Activity;
import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.PixelFormat;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;

public class MainActivity extends Activity implements SurfaceHolder.Callback {

    private GameSurfaceView mSurfaceView;
    private RenderThread     mRenderThread;
    private boolean          mNativeReady = false;

    static {
        System.loadLibrary("thewarden");
    }

    // ── Native methods ────────────────────────────────────────────────────────
    public static native void nativeInit          (Surface surface, AssetManager am, int w, int h);
    // Called whenever Android delivers a new Surface (first init or after resume).
    public static native void nativeSurfaceChanged(Surface surface, int w, int h);
    public static native void nativeStep          ();
    public static native void nativePause         ();
    public static native void nativeResume        ();
    public static native void nativeDestroy       ();
    public static native void nativeTouchDown     (int id, float x, float y);
    public static native void nativeTouchMove     (int id, float x, float y);
    public static native void nativeTouchUp       (int id, float x, float y);

    // ── Activity lifecycle ────────────────────────────────────────────────────
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        // Keep screen on, full-screen
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setFlags(
                WindowManager.LayoutParams.FLAG_FULLSCREEN,
                WindowManager.LayoutParams.FLAG_FULLSCREEN);

        mSurfaceView = new GameSurfaceView(this);
        setContentView(mSurfaceView);

        View decorView = getWindow().getDecorView();
        decorView.setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
                View.SYSTEM_UI_FLAG_FULLSCREEN       |
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION);
    }

    @Override protected void onResume() {
        super.onResume();
        if (mNativeReady) nativeResume();
        if (mRenderThread != null) mRenderThread.setRunning(true);
    }

    @Override protected void onPause() {
        if (mNativeReady) nativePause();
        if (mRenderThread != null) mRenderThread.setRunning(false);
        super.onPause();
    }

    @Override protected void onDestroy() {
        if (mNativeReady) { nativeDestroy(); mNativeReady = false; }
        super.onDestroy();
    }

    // ── SurfaceHolder.Callback ────────────────────────────────────────────────
    @Override
    public void surfaceCreated(SurfaceHolder holder) {}

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        if (!mNativeReady) {
            // First-time initialisation: build EGL display + context + surface.
            nativeInit(holder.getSurface(), getAssets(), width, height);
            mNativeReady = true;
        } else {
            // Surface was recreated after a pause/resume cycle (or orientation
            // change).  Recreate only the EGL window surface; the context and all
            // GPU resources remain intact.
            nativeSurfaceChanged(holder.getSurface(), width, height);
        }
        if (mRenderThread == null) {
            mRenderThread = new RenderThread();
            mRenderThread.start();
        }
        mRenderThread.setRunning(true);
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        // Stop rendering first, then let the Surface be destroyed.
        // Engine.pause() detaches EGL from the surface so Android can safely
        // release the native window.
        if (mRenderThread != null) {
            mRenderThread.setRunning(false);
            try { mRenderThread.join(2000); } catch (InterruptedException ignored) {}
            mRenderThread = null;
        }
    }

    // ── Inner: SurfaceView ────────────────────────────────────────────────────
    private class GameSurfaceView extends SurfaceView {
        GameSurfaceView(Context ctx) {
            super(ctx);
            getHolder().addCallback(MainActivity.this);
            getHolder().setFormat(PixelFormat.RGBA_8888);
            setFocusable(true);
        }

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (!mNativeReady) return true;
            int action = e.getActionMasked();
            int pIdx   = e.getActionIndex();
            int pId    = e.getPointerId(pIdx);
            float px   = e.getX(pIdx);
            float py   = e.getY(pIdx);

            switch (action) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_POINTER_DOWN:
                    nativeTouchDown(pId, px, py);
                    break;
                case MotionEvent.ACTION_MOVE:
                    for (int i = 0; i < e.getPointerCount(); i++)
                        nativeTouchMove(e.getPointerId(i), e.getX(i), e.getY(i));
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_POINTER_UP:
                case MotionEvent.ACTION_CANCEL:
                    nativeTouchUp(pId, px, py);
                    break;
            }
            return true;
        }
    }

    // ── Inner: RenderThread ───────────────────────────────────────────────────
    private static class RenderThread extends Thread {
        private volatile boolean mRunning = false;

        void setRunning(boolean r) { mRunning = r; }

        @Override
        public void run() {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_DISPLAY);
            while (mRunning) {
                nativeStep();
            }
        }
    }
}
