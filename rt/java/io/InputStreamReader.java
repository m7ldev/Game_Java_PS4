package java.io;
public class InputStreamReader extends Reader {
    private InputStream in;
    private boolean utf8;
    public InputStreamReader(InputStream i) { in = i; }
    public InputStreamReader(InputStream i, String enc) throws UnsupportedEncodingException {
        in = i;
        utf8 = enc != null && (enc.equalsIgnoreCase("UTF-8") || enc.equalsIgnoreCase("UTF8"));
    }
    private int one() throws IOException {
        int c = in.read();
        if (c < 0 || !utf8 || c < 0x80) return c;
        if ((c & 0xE0) == 0xC0) return ((c & 0x1F) << 6) | (in.read() & 0x3F);
        int c2 = in.read(), c3 = in.read();
        return ((c & 0x0F) << 12) | ((c2 & 0x3F) << 6) | (c3 & 0x3F);
    }
    public int read() throws IOException { return one(); }
    public int read(char[] b, int off, int len) throws IOException {
        int n = 0;
        while (n < len) { int c = one(); if (c < 0) break; b[off + n++] = (char) c; }
        return n == 0 && len > 0 ? -1 : n;
    }
    public boolean ready() throws IOException { return in.available() > 0; }
    public void close() throws IOException { in.close(); }
}
