package java.lang;
public class Throwable {
    private String detailMessage;
    private String vmTrace;
    public Throwable() { fillInStackTrace(); }
    public Throwable(String m) { detailMessage = m; fillInStackTrace(); }
    public Throwable(String m, Throwable cause) { this(m); }
    public Throwable(Throwable cause) { this(cause == null ? null : cause.toString()); }
    public String getMessage() { return detailMessage; }
    public String getLocalizedMessage() { return detailMessage; }
    public Throwable getCause() { return null; }
    public native Throwable fillInStackTrace();
    public String toString() {
        String n = getClass().getName();
        return detailMessage == null ? n : n + ": " + detailMessage;
    }
    public void printStackTrace() {
        System.err.println(toString());
        if (vmTrace != null) System.err.print(vmTrace);
    }
}
