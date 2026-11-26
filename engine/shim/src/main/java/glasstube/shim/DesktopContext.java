// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package glasstube.shim;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.ApplicationInfo;
import android.content.res.AssetManager;
import java.io.File;
import java.util.HashMap;
import java.util.Map;

public final class DesktopContext extends Context {
    private final File data, cache;
    private final Map<String, SharedPreferences> prefs = new HashMap<>();
    private final AssetManager assets = new AssetManager();
    public DesktopContext(File data, File cache) { this.data = data; this.cache = cache; data.mkdirs(); cache.mkdirs(); }
    public Context getApplicationContext() { return this; }
    public synchronized SharedPreferences getSharedPreferences(String name, int mode) {
        return prefs.computeIfAbsent(name, n -> new DesktopPrefs(new File(data, n.replaceAll("[^A-Za-z0-9._-]", "_") + ".json")));
    }
    public AssetManager getAssets() { return assets; }
    public ApplicationInfo getApplicationInfo() { ApplicationInfo i = new ApplicationInfo(); i.dataDir = data.getPath(); return i; }
    public String getPackageName() { return "glasstube.engine"; }
    public File getFilesDir() { return data; }
    public File getCacheDir() { return cache; }
    public File getExternalCacheDir() { return cache; }
    public File getExternalFilesDir(String type) { return data; }
}
