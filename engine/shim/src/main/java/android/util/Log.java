// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.util;

/** Goes to stderr: stdout carries the protocol. */
public final class Log {
    private static final boolean ON = System.getenv("GLASSTUBE_ENGINE_LOG") != null;
    private static int p(String l, String t, String m) { if (ON) System.err.println(l + "/" + t + ": " + m); return 0; }
    public static int v(String t, String m) { return p("V", t, m); }
    public static int d(String t, String m) { return p("D", t, m); }
    public static int i(String t, String m) { return p("I", t, m); }
    public static int w(String t, String m) { return p("W", t, m); }
    public static int e(String t, String m) { return p("E", t, m); }
    public static int e(String t, String m, Throwable x) { return p("E", t, m + " " + x); }
    public static int w(String t, String m, Throwable x) { return p("W", t, m + " " + x); }
    public static boolean isLoggable(String t, int l) { return ON; }
}
