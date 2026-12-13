// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.lightnds;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.DialogInterface;
import android.graphics.PixelFormat;
import android.os.Bundle;
import android.os.Environment;
import android.util.Log;
import android.view.*;
import android.widget.FrameLayout;
import android.widget.Toast;
import java.io.File;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public class MainActivity extends Activity implements SurfaceHolder.Callback {
    static { System.loadLibrary("ndscore"); }
    private static native boolean nativeLoadRom(String path);
    private static native void nativeSetSurface(Surface s);
    private static native void nativeSetRunning(boolean r);
    private static native void nativeSetFrameskip(int s);
    private static native void nativeSetInput(int packed);
    private static native void nativeStop();

    private static final int A = 1, B = 2, SELECT = 4, START = 8, RIGHT = 16, LEFT = 32,
            UP = 64, DOWN = 128, R = 256, L = 512, X = 1024, Y = 2048;
    private final boolean[] held = new boolean[256];
    private int touch, skip = 1;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        SurfaceView view = new SurfaceView(this) {
            @Override
            protected void onMeasure(int ws, int hs) { // 256:384 を維持
                int w = MeasureSpec.getSize(ws), h = MeasureSpec.getSize(hs);
                if (w * 3 > h * 2) w = h * 2 / 3; else h = w * 3 / 2;
                setMeasuredDimension(w, h);
            }
        };
        view.getHolder().setFormat(PixelFormat.RGB_565);
        view.getHolder().addCallback(this);
        view.setOnTouchListener(new View.OnTouchListener() {
            public boolean onTouch(View v, MotionEvent e) {
                int action = e.getAction() & MotionEvent.ACTION_MASK;
                int x = (int) (e.getX() * 256 / v.getWidth());
                int y = (int) (e.getY() * 384 / v.getHeight()) - 192;
                if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                    touch = 0;
                } else if (y >= 0 || touch != 0) { // 下画面で始まったタッチのみ
                    x = Math.max(0, Math.min(255, x));
                    y = Math.max(0, Math.min(191, y));
                    touch = (1 << 12) | (x << 13) | (y << 21);
                }
                sendInput();
                return true;
            }
        });
        FrameLayout root = new FrameLayout(this);
        root.addView(view, new FrameLayout.LayoutParams(-1, -1, Gravity.CENTER));
        setContentView(root);
        browse(Environment.getExternalStorageDirectory());
    }

    private void browse(final File dir) {
        File[] all = dir.listFiles();
        if (all != null) Arrays.sort(all);
        final List<File> files = new ArrayList<File>();
        final List<String> names = new ArrayList<String>();
        if (dir.getParentFile() != null) { files.add(dir.getParentFile()); names.add("../"); }
        if (all != null) for (File f : all) {
            if (f.isDirectory() || f.getName().toLowerCase(java.util.Locale.US).endsWith(".nds")) {
                files.add(f);
                names.add(f.getName() + (f.isDirectory() ? "/" : ""));
            }
        }
        new AlertDialog.Builder(this).setTitle(dir.getPath())
            .setItems(names.toArray(new String[names.size()]), new DialogInterface.OnClickListener() {
                public void onClick(DialogInterface d, int i) {
                    File f = files.get(i);
                    if (f.isDirectory()) browse(f);
                    else if (!nativeLoadRom(f.getPath()))
                        Toast.makeText(MainActivity.this, "ROMを読み込めません", Toast.LENGTH_LONG).show();
                }
            }).show();
    }

    private static int map(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_DPAD_UP: case KeyEvent.KEYCODE_2: return UP;
            case KeyEvent.KEYCODE_DPAD_DOWN: case KeyEvent.KEYCODE_8: return DOWN;
            case KeyEvent.KEYCODE_DPAD_LEFT: case KeyEvent.KEYCODE_4: return LEFT;
            case KeyEvent.KEYCODE_DPAD_RIGHT: case KeyEvent.KEYCODE_6: return RIGHT;
            case KeyEvent.KEYCODE_DPAD_CENTER: case KeyEvent.KEYCODE_ENTER:
            case KeyEvent.KEYCODE_5: return A;
            case KeyEvent.KEYCODE_0: case KeyEvent.KEYCODE_DEL: return B;
            case KeyEvent.KEYCODE_9: return X;
            case KeyEvent.KEYCODE_7: return Y;
            case KeyEvent.KEYCODE_1: return L;
            case KeyEvent.KEYCODE_3: return R;
            case KeyEvent.KEYCODE_STAR: return SELECT;
            case KeyEvent.KEYCODE_POUND: return START;
            default: return 0;
        }
    }

    private void sendInput() {
        int keys = 0;
        for (int i = 0; i < held.length; i++) if (held[i]) keys |= map(i);
        nativeSetInput(keys | touch);
    }

    private boolean key(int code, boolean down) {
        if (code < 0 || code >= held.length || map(code) == 0) return false;
        held[code] = down;
        sendInput();
        return true;
    }

    @Override
    public boolean onKeyDown(int code, KeyEvent e) {
        Log.d("LightNDS", "key=" + code + " scan=" + e.getScanCode()); // 実機のキー確認用
        return key(code, true) || super.onKeyDown(code, e);
    }

    @Override
    public boolean onKeyUp(int code, KeyEvent e) {
        return key(code, false) || super.onKeyUp(code, e);
    }

    @Override
    public boolean onCreateOptionsMenu(Menu m) {
        m.add(0, 1, 0, "ROMを開く");
        m.add(0, 2, 1, "フレームスキップ切替");
        return true;
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem item) {
        if (item.getItemId() == 1) browse(Environment.getExternalStorageDirectory());
        else {
            skip = (skip + 1) % 4;
            nativeSetFrameskip(skip);
            Toast.makeText(this, "Frameskip = " + skip, Toast.LENGTH_SHORT).show();
        }
        return true;
    }

    @Override
    public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (!focus) { Arrays.fill(held, false); touch = 0; sendInput(); }
        nativeSetRunning(focus);
    }

    @Override protected void onPause() { nativeSetRunning(false); super.onPause(); }
    @Override protected void onDestroy() { nativeStop(); super.onDestroy(); }
    public void surfaceCreated(SurfaceHolder h) { nativeSetSurface(h.getSurface()); }
    public void surfaceChanged(SurfaceHolder h, int f, int w, int ht) { }
    public void surfaceDestroyed(SurfaceHolder h) { nativeSetSurface(null); }
}
