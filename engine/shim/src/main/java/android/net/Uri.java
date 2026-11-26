// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.net;

import java.net.URLDecoder;
import java.nio.charset.StandardCharsets;
import java.util.*;

public class Uri {
    private final String s;
    private final java.net.URI u;
    private Uri(String s) {
        this.s = s;
        java.net.URI p = null;
        try { p = java.net.URI.create(s.replace(" ", "%20").replace("|", "%7C")); } catch (IllegalArgumentException e) { }
        u = p;
    }
    public static Uri parse(String s) { return new Uri(s); }
    public static Uri fromFile(java.io.File f) { return new Uri(f.toURI().toString()); }
    public String getScheme() { return u == null ? null : u.getScheme(); }
    public String getHost() { return u == null ? null : u.getHost(); }
    public String getAuthority() { return u == null ? null : u.getAuthority(); }
    public String getPath() { return u == null ? null : u.getPath(); }
    public String getQuery() { return u == null ? null : u.getQuery(); }
    public String getFragment() { return u == null ? null : u.getFragment(); }
    public String getLastPathSegment() { List<String> l = getPathSegments(); return l.isEmpty() ? null : l.get(l.size() - 1); }
    public List<String> getPathSegments() {
        List<String> out = new ArrayList<>();
        if (getPath() != null) for (String p : getPath().split("/")) if (!p.isEmpty()) out.add(p);
        return out;
    }
    public String getQueryParameter(String key) {
        if (u == null || u.getRawQuery() == null) return null;
        for (String kv : u.getRawQuery().split("&")) {
            int eq = kv.indexOf('=');
            if (dec(eq < 0 ? kv : kv.substring(0, eq)).equals(key)) return eq < 0 ? "" : dec(kv.substring(eq + 1));
        }
        return null;
    }
    private static String dec(String v) { return URLDecoder.decode(v, StandardCharsets.UTF_8); }
    public static String encode(String v) { return java.net.URLEncoder.encode(v, StandardCharsets.UTF_8).replace("+", "%20"); }
    public static String decode(String v) { return dec(v.replace("+", "%2B")); }
    public String toString() { return s; }
    public boolean equals(Object o) { return o instanceof Uri && ((Uri) o).s.equals(s); }
    public int hashCode() { return s.hashCode(); }
}
