package com.so2.loader;

import android.app.Application;
import android.content.Context;
import android.util.Log;
import android.view.MotionEvent;
import android.view.ViewGroup;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedHelpers;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

public class Loader implements IXposedHookLoadPackage {
    private static final String TAG = "SO2Loader";
    private static final String GAME_PKG = "com.axlebolt.standoff2";

    public static native void nativeTouch(int action, float x, float y);

    private static volatile boolean loaded = false;

    @Override
    public void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) {
        // Разрешаем работу и на официальном пакете, и на приватках (если пересобраны под тот же пакет)
        if (!GAME_PKG.equals(lpparam.packageName)) return;

        XposedHelpers.findAndHookMethod("android.app.Application", lpparam.classLoader, "onCreate",
            new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    Application app = (Application) param.thisObject;
                    loadNativeLibrary(app);
                }
            });

        // Перехват всех касаний экрана и передача их в ImGui (игра продолжает получать события тоже)
        XposedHelpers.findAndHookMethod("android.view.ViewGroup", lpparam.classLoader, "dispatchTouchEvent",
            MotionEvent.class,
            new XC_MethodHook() {
                @Override
                protected void beforeHookedMethod(MethodHookParam param) {
                    if (!loaded) return;
                    try {
                        MotionEvent ev = (MotionEvent) param.args[0];
                        nativeTouch(ev.getActionMasked(), ev.getX(), ev.getY());
                    } catch (Throwable ignored) {}
                }
            });
    }

    private static void loadNativeLibrary(Context ctx) {
        if (loaded) return;
        try {
            File moduleApk = findModuleApkPath();
            File outDir = ctx.getDir("so2_native", Context.MODE_PRIVATE);
            File soFile = new File(outDir, "libso2_menu.so");

            if (moduleApk != null && moduleApk.isFile()) {
                ZipFile zf = new ZipFile(moduleApk);
                ZipEntry entry = zf.getEntry("assets/libso2_menu.so");
                if (entry != null) {
                    InputStream in = zf.getInputStream(entry);
                    FileOutputStream out = new FileOutputStream(soFile);
                    byte[] buf = new byte[65536];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                    out.close();
                    in.close();
                    soFile.setExecutable(true, true);
                    soFile.setReadable(true, true);
                } else {
                    Log.e(TAG, "assets/libso2_menu.so not found inside module apk");
                }
                zf.close();
            }

            if (soFile.exists() && soFile.length() > 0) {
                System.load(soFile.getAbsolutePath());
                loaded = true;
                Log.i(TAG, "libso2_menu.so loaded successfully from " + soFile.getAbsolutePath());
            } else {
                Log.e(TAG, "Failed to extract libso2_menu.so (moduleApk=" + moduleApk + ")");
            }
        } catch (Throwable t) {
            Log.e(TAG, "Error loading native library: " + t);
        }
    }

    // Находим путь к base.apk самого модуля из его ClassLoader (DexPathList -> dexElements -> path)
    private static File findModuleApkPath() {
        try {
            ClassLoader cl = Loader.class.getClassLoader();
            Class<?> c = cl.getClass();
            Field pathListField = null;
            while (c != null) {
                try { pathListField = c.getDeclaredField("pathList"); break; }
                catch (NoSuchFieldException e) { c = c.getSuperclass(); }
            }
            if (pathListField == null) return null;
            pathListField.setAccessible(true);
            Object pathList = pathListField.get(cl);
            Field elementsField = pathList.getClass().getDeclaredField("dexElements");
            elementsField.setAccessible(true);
            Object[] elements = (Object[]) elementsField.get(pathList);
            for (Object el : elements) {
                for (String name : new String[]{"path", "file"}) {
                    try {
                        Field f = el.getClass().getDeclaredField(name);
                        f.setAccessible(true);
                        File candidate = (File) f.get(el);
                        if (candidate != null && candidate.getName().endsWith(".apk")) return candidate;
                    } catch (NoSuchFieldException ignored) {}
                }
            }
        } catch (Throwable t) {
            Log.e(TAG, "findModuleApkPath failed: " + t);
        }
        return null;
    }
}
