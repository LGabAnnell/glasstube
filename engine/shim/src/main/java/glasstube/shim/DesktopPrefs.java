// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package glasstube.shim;

import android.content.SharedPreferences;
import com.google.gson.Gson;
import com.google.gson.reflect.TypeToken;
import java.io.File;
import java.io.IOException;
import java.nio.file.*;
import java.nio.file.attribute.PosixFilePermissions;
import java.util.*;

/** SharedPreferences in one JSON file, readable only by the user (it holds the sign-in token). */
final class DesktopPrefs implements SharedPreferences {
    private static final Gson GSON = new Gson();
    private final Path file;
    private final Map<String, String[]> map = new LinkedHashMap<>(); // key -> {type, value}
    DesktopPrefs(File f) {
        file = f.toPath();
        try {
            if (Files.exists(file)) {
                Map<String, String[]> m = GSON.fromJson(Files.readString(file), new TypeToken<Map<String, String[]>>() {}.getType());
                if (m != null) map.putAll(m);
            }
        } catch (Exception e) { System.err.println("prefs: cannot read " + file.getFileName()); }
    }
    private synchronized boolean save() {
        try {
            Path tmp = file.resolveSibling(file.getFileName() + ".tmp");
            Files.deleteIfExists(tmp);
            Files.createFile(tmp, PosixFilePermissions.asFileAttribute(PosixFilePermissions.fromString("rw-------")));
            Files.writeString(tmp, GSON.toJson(map));
            Files.move(tmp, file, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE);
            return true;
        } catch (IOException e) { System.err.println("prefs: cannot write " + file.getFileName()); return false; }
    }
    private synchronized String get(String k) { String[] v = map.get(k); return v == null ? null : v[1]; }
    public synchronized Map<String, ?> getAll() { Map<String, Object> m = new HashMap<>(); map.forEach((k, v) -> m.put(k, v[1])); return m; }
    public String getString(String k, String d) { String v = get(k); return v == null ? d : v; }
    public Set<String> getStringSet(String k, Set<String> d) { String v = get(k); return v == null ? d : GSON.fromJson(v, new TypeToken<Set<String>>() {}.getType()); }
    public int getInt(String k, int d) { String v = get(k); return v == null ? d : Integer.parseInt(v); }
    public long getLong(String k, long d) { String v = get(k); return v == null ? d : Long.parseLong(v); }
    public float getFloat(String k, float d) { String v = get(k); return v == null ? d : Float.parseFloat(v); }
    public boolean getBoolean(String k, boolean d) { String v = get(k); return v == null ? d : Boolean.parseBoolean(v); }
    public synchronized boolean contains(String k) { return map.containsKey(k); }
    public void registerOnSharedPreferenceChangeListener(OnSharedPreferenceChangeListener l) {}
    public void unregisterOnSharedPreferenceChangeListener(OnSharedPreferenceChangeListener l) {}
    public Editor edit() {
        return new Editor() {
            private final Map<String, String[]> changes = new LinkedHashMap<>();
            private boolean clear;
            private Editor put(String k, String t, Object v) { changes.put(k, v == null ? null : new String[]{t, v.toString()}); return this; }
            public Editor putString(String k, String v) { return put(k, "s", v); }
            public Editor putStringSet(String k, Set<String> v) { return put(k, "ss", v == null ? null : GSON.toJson(v)); }
            public Editor putInt(String k, int v) { return put(k, "i", v); }
            public Editor putLong(String k, long v) { return put(k, "l", v); }
            public Editor putFloat(String k, float v) { return put(k, "f", v); }
            public Editor putBoolean(String k, boolean v) { return put(k, "b", v); }
            public Editor remove(String k) { changes.put(k, null); return this; }
            public Editor clear() { clear = true; return this; }
            public boolean commit() {
                synchronized (DesktopPrefs.this) {
                    if (clear) map.clear();
                    changes.forEach((k, v) -> { if (v == null) map.remove(k); else map.put(k, v); });
                    return save();
                }
            }
            public void apply() { commit(); }
        };
    }
}
