// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.util;

public class Base64 {
    public static final int DEFAULT = 0, NO_PADDING = 1, NO_WRAP = 2, CRLF = 4, URL_SAFE = 8;
    public static byte[] decode(String s, int flags) { return decode(s.getBytes(java.nio.charset.StandardCharsets.US_ASCII), flags); }
    public static byte[] decode(byte[] b, int flags) {
        String s = new String(b, java.nio.charset.StandardCharsets.US_ASCII).replaceAll("\\s", "");
        if ((flags & URL_SAFE) != 0) s = s.replace('-', '+').replace('_', '/');
        return java.util.Base64.getMimeDecoder().decode(s);
    }
    public static byte[] encode(byte[] b, int flags) {
        java.util.Base64.Encoder e = (flags & URL_SAFE) != 0 ? java.util.Base64.getUrlEncoder() : java.util.Base64.getEncoder();
        return ((flags & NO_PADDING) != 0 ? e.withoutPadding() : e).encode(b);
    }
    public static String encodeToString(byte[] b, int flags) { return new String(encode(b, flags), java.nio.charset.StandardCharsets.US_ASCII); }
}
