// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.text;

public class TextUtils {
    public static boolean isEmpty(CharSequence s) { return s == null || s.length() == 0; }
    public static boolean equals(CharSequence a, CharSequence b) { return a == b || (a != null && b != null && a.toString().contentEquals(b)); }
    public static String join(CharSequence sep, Object[] parts) { return join(sep, java.util.Arrays.asList(parts)); }
    public static String join(CharSequence sep, Iterable parts) {
        StringBuilder b = new StringBuilder();
        for (Object o : parts) { if (b.length() > 0) b.append(sep); b.append(o); }
        return b.toString();
    }
    public static boolean isDigitsOnly(CharSequence s) { return s.chars().allMatch(Character::isDigit); }
    public static int getLayoutDirectionFromLocale(java.util.Locale l) { return 0; }
    public static CharSequence concat(CharSequence... parts) { return String.join("", parts); }
}
