// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.eclipsesource.v8;

public class V8Array extends V8Object {
    private final Object[] a;
    V8Array(Object[] a) { this.a = a; }
    public int length() { return a.length; }
    public Object get(int i) { return i < a.length ? a[i] : null; }
    public String getString(int i) { Object o = get(i); return o == null ? null : o.toString(); }
    public int getInteger(int i) { return (int) Double.parseDouble(getString(i)); }
}
