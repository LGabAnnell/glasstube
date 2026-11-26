// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package android.os;

public class Build {
    // Must be above 24: on older versions SmartTube switches TLS certificate checks off.
    public static final String MODEL = "Desktop", MANUFACTURER = "Linux", BRAND = "Linux", DEVICE = "desktop", PRODUCT = "desktop", HARDWARE = "x86_64",
        BOARD = "desktop", FINGERPRINT = "desktop", ID = "desktop", DISPLAY = "desktop", TYPE = "user", TAGS = "", USER = "user", HOST = "localhost", CPU_ABI = "x86_64", SERIAL = "";
    public static final String[] SUPPORTED_ABIS = {"x86_64"};
    public static class VERSION {
        public static final int SDK_INT = 33;
        public static final String RELEASE = "13", CODENAME = "REL", INCREMENTAL = "1", SDK = "33";
    }
    public static class VERSION_CODES {}
}
