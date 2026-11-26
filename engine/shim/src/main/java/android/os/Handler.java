// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.os;

import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;

public class Handler {
    private static final ScheduledExecutorService EXEC = Executors.newSingleThreadScheduledExecutor(r -> {
        Thread t = new Thread(r, "main-looper");
        t.setDaemon(true);
        return t;
    });
    public Handler() {}
    public Handler(Looper l) {}
    public final boolean post(Runnable r) { EXEC.execute(r); return true; }
    public final boolean postDelayed(Runnable r, long ms) { EXEC.schedule(r, ms, TimeUnit.MILLISECONDS); return true; }
    public final void removeCallbacks(Runnable r) {}
    public final void removeCallbacksAndMessages(Object o) {}
}
