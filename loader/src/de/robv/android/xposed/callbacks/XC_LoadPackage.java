package de.robv.android.xposed.callbacks;

import android.content.pm.ApplicationInfo;

// Заглушка для компиляции
public final class XC_LoadPackage {
    public static final class LoadPackageParam {
        public String packageName;
        public ApplicationInfo appInfo;
        public ClassLoader classLoader;
        public boolean isFirstApplication;
    }
}
