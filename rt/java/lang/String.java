package java.lang;
import java.io.UnsupportedEncodingException;
public final class String {
    char[] value;
    int offset;
    int count;
    private int hash;

    public String() { value = new char[0]; }
    public String(char[] v) { this(v, 0, v.length); }
    public String(char[] v, int off, int len) {
        if (off < 0 || len < 0 || off + len > v.length) throw new StringIndexOutOfBoundsException();
        value = new char[len];
        System.arraycopy(v, off, value, 0, len);
        count = len;
    }
    String(int off, int len, char[] v) { value = v; offset = off; count = len; }
    public String(String s) { value = s.value; offset = s.offset; count = s.count; }
    public String(StringBuffer sb) { this(sb.getValue(), 0, sb.length()); }
    public String(StringBuilder sb) { this(sb.getValue(), 0, sb.length()); }
    public String(byte[] b) { this(b, 0, b.length); }
    public String(byte[] b, int off, int len) { this(b, off, len, defaultEnc()); }
    public String(byte[] b, String enc) throws UnsupportedEncodingException { this(b, 0, b.length, enc); }
    public String(byte[] b, int off, int len, String enc) {
        if (enc != null && (enc.equalsIgnoreCase("UTF-8") || enc.equalsIgnoreCase("UTF8"))) {
            char[] out = new char[len];
            int n = 0, i = off, end = off + len;
            while (i < end) {
                int c = b[i++] & 0xff;
                if (c < 0x80) out[n++] = (char) c;
                else if ((c & 0xE0) == 0xC0 && i < end) out[n++] = (char) (((c & 0x1F) << 6) | (b[i++] & 0x3F));
                else if ((c & 0xF0) == 0xE0 && i + 1 < end) { out[n++] = (char) (((c & 0x0F) << 12) | ((b[i] & 0x3F) << 6) | (b[i + 1] & 0x3F)); i += 2; }
                else out[n++] = (char) c;
            }
            value = out; count = n;
        } else {
            value = new char[len];
            for (int i = 0; i < len; i++) value[i] = (char) (b[off + i] & 0xff);
            count = len;
        }
    }
    private static String defaultEnc() { return "ISO-8859-1"; }

    public int length() { return count; }
    public boolean isEmpty() { return count == 0; }
    public char charAt(int i) {
        if (i < 0 || i >= count) throw new StringIndexOutOfBoundsException(i);
        return value[offset + i];
    }
    public void getChars(int sb, int se, char[] dst, int db) {
        if (sb < 0 || se > count || sb > se) throw new StringIndexOutOfBoundsException();
        System.arraycopy(value, offset + sb, dst, db, se - sb);
    }
    public byte[] getBytes() {
        byte[] b = new byte[count];
        for (int i = 0; i < count; i++) b[i] = (byte) value[offset + i];
        return b;
    }
    public byte[] getBytes(String enc) throws UnsupportedEncodingException {
        if (enc != null && (enc.equalsIgnoreCase("UTF-8") || enc.equalsIgnoreCase("UTF8"))) {
            int n = 0;
            for (int i = 0; i < count; i++) { char c = value[offset + i]; n += c < 0x80 ? 1 : c < 0x800 ? 2 : 3; }
            byte[] b = new byte[n];
            int k = 0;
            for (int i = 0; i < count; i++) {
                char c = value[offset + i];
                if (c < 0x80) b[k++] = (byte) c;
                else if (c < 0x800) { b[k++] = (byte) (0xC0 | (c >> 6)); b[k++] = (byte) (0x80 | (c & 0x3F)); }
                else { b[k++] = (byte) (0xE0 | (c >> 12)); b[k++] = (byte) (0x80 | ((c >> 6) & 0x3F)); b[k++] = (byte) (0x80 | (c & 0x3F)); }
            }
            return b;
        }
        return getBytes();
    }
    public native boolean equals(Object o);
    public boolean equalsIgnoreCase(String s) {
        if (s == null || s.count != count) return false;
        return regionMatches(true, 0, s, 0, count);
    }
    public native int compareTo(String s);
    public boolean regionMatches(boolean ic, int to, String other, int oo, int len) {
        if (to < 0 || oo < 0 || to + len > count || oo + len > other.count) return false;
        for (int i = 0; i < len; i++) {
            char a = value[offset + to + i], b = other.value[other.offset + oo + i];
            if (a == b) continue;
            if (ic && (Character.toUpperCase(a) == Character.toUpperCase(b) || Character.toLowerCase(a) == Character.toLowerCase(b))) continue;
            return false;
        }
        return true;
    }
    public boolean regionMatches(int to, String other, int oo, int len) { return regionMatches(false, to, other, oo, len); }
    public boolean startsWith(String p, int off) { return regionMatches(false, off, p, 0, p.count); }
    public boolean startsWith(String p) { return startsWith(p, 0); }
    public boolean endsWith(String s) { return startsWith(s, count - s.count); }
    public native int hashCode();
    public int indexOf(int ch) { return indexOf(ch, 0); }
    public native int indexOf(int ch, int from);
    public int lastIndexOf(int ch) { return lastIndexOf(ch, count - 1); }
    public native int lastIndexOf(int ch, int from);
    public int indexOf(String s) { return indexOf(s, 0); }
    public native int indexOf(String s, int from);
    public int lastIndexOf(String s) { return lastIndexOf(s, count); }
    public int lastIndexOf(String s, int from) {
        if (from + s.count > count) from = count - s.count;
        for (int i = from; i >= 0; i--) if (regionMatches(false, i, s, 0, s.count)) return i;
        return -1;
    }
    public boolean contains(String s) { return indexOf(s) >= 0; }
    public String substring(int b) { return substring(b, count); }
    public String substring(int b, int e) {
        if (b < 0 || e > count || b > e) throw new StringIndexOutOfBoundsException(b);
        if (b == 0 && e == count) return this;
        return new String(offset + b, e - b, value);
    }
    public String concat(String s) {
        if (s.count == 0) return this;
        char[] v = new char[count + s.count];
        getChars(0, count, v, 0);
        s.getChars(0, s.count, v, count);
        return new String(0, v.length, v);
    }
    public String replace(char a, char b) {
        if (indexOf(a) < 0) return this;
        char[] v = toCharArray();
        for (int i = 0; i < v.length; i++) if (v[i] == a) v[i] = b;
        return new String(0, v.length, v);
    }
    public String toLowerCase() {
        char[] v = toCharArray();
        for (int i = 0; i < v.length; i++) v[i] = Character.toLowerCase(v[i]);
        return new String(0, v.length, v);
    }
    public String toUpperCase() {
        char[] v = toCharArray();
        for (int i = 0; i < v.length; i++) v[i] = Character.toUpperCase(v[i]);
        return new String(0, v.length, v);
    }
    public String trim() {
        int b = 0, e = count;
        while (b < e && value[offset + b] <= ' ') b++;
        while (e > b && value[offset + e - 1] <= ' ') e--;
        return substring(b, e);
    }
    public String toString() { return this; }
    public char[] toCharArray() {
        char[] v = new char[count];
        System.arraycopy(value, offset, v, 0, count);
        return v;
    }
    public native String intern();
    public static String valueOf(Object o) { return o == null ? "null" : o.toString(); }
    public static String valueOf(char[] v) { return new String(v); }
    public static String valueOf(char[] v, int o, int n) { return new String(v, o, n); }
    public static String copyValueOf(char[] v) { return new String(v); }
    public static String valueOf(boolean b) { return b ? "true" : "false"; }
    public static String valueOf(char c) { char[] v = { c }; return new String(0, 1, v); }
    public static String valueOf(int i) { return Integer.toString(i); }
    public static String valueOf(long l) { return Long.toString(l); }
    public static String valueOf(float f) { return Float.toString(f); }
    public static String valueOf(double d) { return Double.toString(d); }
}
