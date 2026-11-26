package android.content.pm;

public class PackageManager {
    public static class NameNotFoundException extends Exception {}
    public PackageInfo getPackageInfo(String name, int flags) { return new PackageInfo(); }
    public boolean hasSystemFeature(String name) { return false; }
}
