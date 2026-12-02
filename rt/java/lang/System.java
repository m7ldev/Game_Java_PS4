package java.lang;
import java.io.PrintStream;
public final class System {
    public static final PrintStream out = new PrintStream(1);
    public static final PrintStream err = new PrintStream(2);
    private System() {}
    public static native long currentTimeMillis();
    public static native void arraycopy(Object src, int sp, Object dst, int dp, int len);
    public static native int identityHashCode(Object o);
    public static native void gc();
    public static void exit(int code) { Runtime.getRuntime().exit(code); }
    private static native String getProperty0(String key);
    public static String getProperty(String key) { return getProperty0(key); }
}
