// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.content;

import android.content.pm.ApplicationInfo;
import android.content.res.AssetManager;
import java.io.File;

/** The part of Context the engine calls; see glasstube.shim.DesktopContext. */
public abstract class Context {
    public static final int MODE_PRIVATE = 0;
    public static final String POWER_SERVICE = "power", USB_SERVICE = "usb", ACTIVITY_SERVICE = "activity";
    public android.content.res.Resources getResources() { return android.content.res.Resources.getSystem(); }
    public android.content.pm.PackageManager getPackageManager() { return new android.content.pm.PackageManager(); }
    public abstract Context getApplicationContext();
    public abstract SharedPreferences getSharedPreferences(String name, int mode);
    public abstract AssetManager getAssets();
    public abstract ApplicationInfo getApplicationInfo();
    public abstract String getPackageName();
    public abstract File getFilesDir();
    public abstract File getCacheDir();
    public abstract File getExternalCacheDir();
    public abstract File getExternalFilesDir(String type);
    public Object getSystemService(String name) { return null; }
}
