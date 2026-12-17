# SDL and libarchive look up Java classes and callbacks by name from native code.
-keep class org.libsdl.app.** { *; }
-keep class me.zhanghai.android.libarchive.** { *; }

# JNI exports and GetMethodID calls use the activity's original names.
-keep class com.p4z8n1vr.nfsmw.MostWantedActivity {
    native <methods>;
    public java.lang.String[] cardFolderPaths();
    public void checkForUpdates();
    public void showCredits();
    public void openDonation();
    public int batteryTemperature();
}
