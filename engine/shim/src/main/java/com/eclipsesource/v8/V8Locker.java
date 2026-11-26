// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.eclipsesource.v8;

/** Javet locks around every call itself. */
public class V8Locker {
    public void acquire() {}
    public void release() {}
}
