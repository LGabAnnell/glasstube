// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.os;

public final class SystemClock {
    public static long elapsedRealtime() { return System.nanoTime() / 1000000; }
    public static long uptimeMillis() { return System.nanoTime() / 1000000; }
    public static void sleep(long ms) { try { Thread.sleep(ms); } catch (InterruptedException e) { Thread.currentThread().interrupt(); } }
}
