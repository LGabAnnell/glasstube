// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.content.res;

public class Resources {
    public static class NotFoundException extends RuntimeException { public NotFoundException(String m) { super(m); } }
    private static final Resources SYSTEM = new Resources();
    private final Configuration c = new Configuration();
    public static Resources getSystem() { return SYSTEM; }
    public Configuration getConfiguration() { return c; }
    public AssetManager getAssets() { return new AssetManager(); }
    public String getString(int id) { throw new NotFoundException("string " + id); }
}
