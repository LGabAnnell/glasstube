// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.os;

import java.util.Locale;
public final class LocaleList {
    private final Locale l;
    public LocaleList(Locale... l) { this.l = l[0]; }
    public Locale get(int i) { return l; }
    public int size() { return 1; }
    public static LocaleList getDefault() { return new LocaleList(Locale.getDefault()); }
}
