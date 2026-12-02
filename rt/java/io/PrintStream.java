package java.io;
public class PrintStream extends OutputStream {
    private int fd;
    private OutputStream out;
    public PrintStream(int fd) { this.fd = fd; }
    public PrintStream(OutputStream o) { out = o; }
    private static native void write0(int fd, String s);
    public void write(int b) { if (out != null) { try { out.write(b); } catch (IOException e) {} } else write0(fd, String.valueOf((char) b)); }
    public void print(String s) { if (s == null) s = "null"; if (out != null) { for (int i = 0; i < s.length(); i++) write(s.charAt(i)); } else write0(fd, s); }
    public void print(Object o) { print(String.valueOf(o)); }
    public void print(char c) { print(String.valueOf(c)); }
    public void print(char[] c) { print(new String(c)); }
    public void print(int i) { print(String.valueOf(i)); }
    public void print(long l) { print(String.valueOf(l)); }
    public void print(float f) { print(String.valueOf(f)); }
    public void print(double d) { print(String.valueOf(d)); }
    public void print(boolean b) { print(String.valueOf(b)); }
    public void println() { print("\n"); }
    public void println(String s) { print(s); println(); }
    public void println(Object o) { print(o); println(); }
    public void println(char c) { print(c); println(); }
    public void println(char[] c) { print(c); println(); }
    public void println(int i) { print(i); println(); }
    public void println(long l) { print(l); println(); }
    public void println(float f) { print(f); println(); }
    public void println(double d) { print(d); println(); }
    public void println(boolean b) { print(b); println(); }
    public void flush() {}
    public void close() {}
    public boolean checkError() { return false; }
}
