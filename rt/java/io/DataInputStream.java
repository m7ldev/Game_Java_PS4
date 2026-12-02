package java.io;
public class DataInputStream extends InputStream implements DataInput {
    protected InputStream in;
    public DataInputStream(InputStream i) { in = i; }
    public int read() throws IOException { return in.read(); }
    public final int read(byte[] b) throws IOException { return in.read(b, 0, b.length); }
    public final int read(byte[] b, int off, int len) throws IOException { return in.read(b, off, len); }
    public final void readFully(byte[] b) throws IOException { readFully(b, 0, b.length); }
    public final void readFully(byte[] b, int off, int len) throws IOException {
        int n = 0;
        while (n < len) {
            int c = in.read(b, off + n, len - n);
            if (c < 0) throw new EOFException();
            n += c;
        }
    }
    public final int skipBytes(int n) throws IOException {
        int t = 0;
        while (t < n) { long c = in.skip(n - t); if (c <= 0) break; t += (int) c; }
        return t;
    }
    private int r() throws IOException { int c = in.read(); if (c < 0) throw new EOFException(); return c; }
    public final boolean readBoolean() throws IOException { return r() != 0; }
    public final byte readByte() throws IOException { return (byte) r(); }
    public final int readUnsignedByte() throws IOException { return r(); }
    public final short readShort() throws IOException { int a = r(), b = r(); return (short) ((a << 8) | b); }
    public final int readUnsignedShort() throws IOException { int a = r(), b = r(); return (a << 8) | b; }
    public final char readChar() throws IOException { int a = r(), b = r(); return (char) ((a << 8) | b); }
    public final int readInt() throws IOException { int a = r(), b = r(), c = r(), d = r(); return (a << 24) | (b << 16) | (c << 8) | d; }
    public final long readLong() throws IOException { return ((long) readInt() << 32) | (readInt() & 0xFFFFFFFFL); }
    public final float readFloat() throws IOException { return Float.intBitsToFloat(readInt()); }
    public final double readDouble() throws IOException { return Double.longBitsToDouble(readLong()); }
    public final String readUTF() throws IOException { return readUTF(this); }
    public static final String readUTF(DataInput in) throws IOException {
        int len = in.readUnsignedShort();
        byte[] b = new byte[len];
        in.readFully(b);
        return new String(b, 0, len, "UTF-8");
    }
    public long skip(long n) throws IOException { return in.skip(n); }
    public int available() throws IOException { return in.available(); }
    public void close() throws IOException { in.close(); }
    public synchronized void mark(int l) { in.mark(l); }
    public synchronized void reset() throws IOException { in.reset(); }
    public boolean markSupported() { return in.markSupported(); }
}
