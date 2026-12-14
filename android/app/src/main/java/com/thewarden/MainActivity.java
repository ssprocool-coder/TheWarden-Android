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
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.atomic.AtomicReference;

public class MainActivity extends Activity implements SurfaceHolder.Callback {

    private GameSurfaceView mSurfaceView;
    private RenderThread     mRenderThread;
    private volatile boolean mNativeReady = false;
    private boolean          mActivityResumed = false;
    private Surface          mSurface;
    private int              mSurfaceWidth;
    private int              mSurfaceHeight;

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
        mActivityResumed = true;
        if (mNativeReady && mRenderThread != null) {
            mRenderThread.runAndWait(() -> nativeResume());
            if (mSurface != null) {
                final Surface surface = mSurface;
                final int width = mSurfaceWidth;
                final int height = mSurfaceHeight;
                mRenderThread.runAndWait(() -> nativeSurfaceChanged(surface, width, height));
                mRenderThread.setRendering(true);
            }
        }
    }

    @Override protected void onPause() {
        mActivityResumed = false;
        if (mNativeReady && mRenderThread != null) mRenderThread.pauseEngine();
        super.onPause();
    }

    @Override protected void onDestroy() {
        if (mRenderThread != null) {
            if (mNativeReady) {
                mRenderThread.setRendering(false);
                mRenderThread.runAndWait(() -> nativeDestroy());
                mNativeReady = false;
            }
            mRenderThread.stopThread();
            try {
                mRenderThread.join();
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                throw new IllegalStateException("Interrupted while stopping native render thread", e);
            }
            mRenderThread = null;
        }
        super.onDestroy();
    }

    // ── SurfaceHolder.Callback ────────────────────────────────────────────────
    @Override
    public void surfaceCreated(SurfaceHolder holder) {}

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        mSurface = holder.getSurface();
        mSurfaceWidth = width;
        mSurfaceHeight = height;
        if (mRenderThread == null) {
            mRenderThread = new RenderThread();
            mRenderThread.start();
        }

        if (!mNativeReady) {
            final Surface surface = mSurface;
            mRenderThread.runAndWait(() -> nativeInit(surface, getAssets(), width, height));
            mNativeReady = true;
        } else {
            final Surface surface = mSurface;
            mRenderThread.setRendering(false);
            mRenderThread.runAndWait(() -> nativeSurfaceChanged(surface, width, height));
        }
        if (mActivityResumed) {
            mRenderThread.setRendering(true);
        }
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        mSurface = null;
        if (mNativeReady && mRenderThread != null) mRenderThread.pauseEngine();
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
                    mRenderThread.post(() -> nativeTouchDown(pId, px, py));
                    break;
                case MotionEvent.ACTION_MOVE:
                    for (int i = 0; i < e.getPointerCount(); i++) {
                        final int moveId = e.getPointerId(i);
                        final float moveX = e.getX(i);
                        final float moveY = e.getY(i);
                        mRenderThread.post(() -> nativeTouchMove(moveId, moveX, moveY));
                    }
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_POINTER_UP:
                case MotionEvent.ACTION_CANCEL:
                    mRenderThread.post(() -> nativeTouchUp(pId, px, py));
                    break;
            }
            return true;
        }
    }

    // ── Inner: RenderThread ───────────────────────────────────────────────────
    private static class RenderThread extends Thread {
        private final BlockingQueue<Runnable> mCommands = new LinkedBlockingQueue<>();
        private volatile boolean mRendering = false;
        private volatile boolean mStopping = false;

        void setRendering(boolean rendering) {
            mRendering = rendering;
            if (rendering) mCommands.offer(() -> {});
        }

        void post(Runnable command) {
            if (!mStopping) mCommands.offer(command);
        }

        void runAndWait(Runnable command) {
            if (mStopping) throw new IllegalStateException("Native render thread is stopping");
            CountDownLatch completed = new CountDownLatch(1);
            AtomicReference<Throwable> failure = new AtomicReference<>();
            mCommands.offer(() -> {
                try {
                    command.run();
                } catch (Throwable t) {
                    failure.set(t);
                } finally {
                    completed.countDown();
                }
            });

            boolean interrupted = false;
            while (true) {
                try {
                    completed.await();
                    break;
                } catch (InterruptedException e) {
                    interrupted = true;
                }
            }
            if (interrupted) Thread.currentThread().interrupt();
            Throwable error = failure.get();
            if (error != null) throw new IllegalStateException("Native render-thread command failed", error);
        }

        void pauseEngine() {
            setRendering(false);
            runAndWait(() -> nativePause());
        }

        void stopThread() {
            mRendering = false;
            mStopping = true;
            mCommands.offer(() -> {});
        }

        @Override
        public void run() {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_DISPLAY);
            while (!mStopping) {
                if (!mRendering) {
                    try {
                        mCommands.take().run();
                    } catch (InterruptedException e) {
                        Thread.currentThread().interrupt();
                        return;
                    }
                    continue;
                }

                Runnable command;
                while ((command = mCommands.poll()) != null) command.run();
                if (mRendering && !mStopping) nativeStep();
            }
        }
    }
}
