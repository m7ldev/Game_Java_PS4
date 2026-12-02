package java.util;
public class Calendar {
    public static final int YEAR = 1, MONTH = 2, DATE = 5, DAY_OF_MONTH = 5, DAY_OF_WEEK = 7, AM_PM = 9,
        HOUR = 10, HOUR_OF_DAY = 11, MINUTE = 12, SECOND = 13, MILLISECOND = 14;
    public static final int JANUARY = 0, SUNDAY = 1, AM = 0, PM = 1;
    private long time;
    private int[] f = new int[15];
    protected Calendar() { setTime(new Date()); }
    public static Calendar getInstance() { return new Calendar(); }
    public static Calendar getInstance(TimeZone z) { return new Calendar(); }
    public final Date getTime() { return new Date(time); }
    public final void setTime(Date d) { time = d.getTime(); compute(); }
    public long getTimeInMillis() { return time; }
    public void setTimeInMillis(long t) { time = t; compute(); }
    public final int get(int field) { return f[field]; }
    public final void set(int field, int v) { f[field] = v; }
    public void setTimeZone(TimeZone z) {}
    public TimeZone getTimeZone() { return TimeZone.getDefault(); }
    private void compute() {
        long days = time / 86400000L;
        long ms = time % 86400000L;
        f[MILLISECOND] = (int) (ms % 1000);
        f[SECOND] = (int) (ms / 1000 % 60);
        f[MINUTE] = (int) (ms / 60000 % 60);
        f[HOUR_OF_DAY] = (int) (ms / 3600000);
        f[HOUR] = f[HOUR_OF_DAY] % 12;
        f[AM_PM] = f[HOUR_OF_DAY] >= 12 ? PM : AM;
        f[DAY_OF_WEEK] = (int) ((days + 4) % 7) + 1;
        long z = days + 719468, era = z / 146097, doe = z - era * 146097;
        long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        long y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
        long d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
        f[YEAR] = (int) (m <= 2 ? y + 1 : y);
        f[MONTH] = (int) m - 1;
        f[DATE] = (int) d;
    }
}
