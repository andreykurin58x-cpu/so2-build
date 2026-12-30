package de.robv.android.xposed;

import de.robv.android.xposed.callbacks.XC_LoadPackage;

// Заглушка для компиляции: в рантайме класс предоставляется самим LSPatch
public interface IXposedHookLoadPackage {
    void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) throws Throwable;
}
