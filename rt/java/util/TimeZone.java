package java.util;
public class TimeZone {
    private static TimeZone def = new TimeZone();
    public static TimeZone getDefault() { return def; }
    public static TimeZone getTimeZone(String id) { return def; }
    public String getID() { return "GMT"; }
    public int getRawOffset() { return 0; }
    public boolean useDaylightTime() { return false; }
    public int getOffset(int era, int y, int m, int d, int dow, int ms) { return 0; }
    public static String[] getAvailableIDs() { return new String[] { "GMT" }; }
}
