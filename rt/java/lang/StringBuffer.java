package java.lang;
public final class StringBuffer {
    private char[] value;
    private int count;
    public StringBuffer() { value = new char[16]; }
    public StringBuffer(int cap) { value = new char[cap]; }
    public StringBuffer(String s) { value = new char[s.length() + 16]; append(s); }
    char[] getValue() { return value; }
    public int length() { return count; }
    public int capacity() { return value.length; }
    public void ensureCapacity(int min) {
        if (min > value.length) {
            int n = value.length * 2 + 2;
            if (n < min) n = min;
            char[] v = new char[n];
            System.arraycopy(value, 0, v, 0, count);
            value = v;
        }
    }
    public void setLength(int n) {
        ensureCapacity(n);
        for (int i = count; i < n; i++) value[i] = 0;
        count = n;
    }
    public char charAt(int i) { if (i < 0 || i >= count) throw new StringIndexOutOfBoundsException(i); return value[i]; }
    public void getChars(int sb, int se, char[] dst, int db) { System.arraycopy(value, sb, dst, db, se - sb); }
    public void setCharAt(int i, char c) { if (i < 0 || i >= count) throw new StringIndexOutOfBoundsException(i); value[i] = c; }
    public StringBuffer append(Object o) { return append(String.valueOf(o)); }
    public StringBuffer append(String s) {
        if (s == null) s = "null";
        int n = s.length();
        ensureCapacity(count + n);
        s.getChars(0, n, value, count);
        count += n;
        return this;
    }
    public StringBuffer append(StringBuffer sb) { return append(sb == null ? "null" : sb.toString()); }
    public StringBuffer append(char[] s) { return append(s, 0, s.length); }
    public StringBuffer append(char[] s, int off, int len) {
        ensureCapacity(count + len);
        System.arraycopy(s, off, value, count, len);
        count += len;
        return this;
    }
    public StringBuffer append(boolean b) { return append(b ? "true" : "false"); }
    public StringBuffer append(char c) { ensureCapacity(count + 1); value[count++] = c; return this; }
    public StringBuffer append(int i) { return append(Integer.toString(i)); }
    public StringBuffer append(long l) { return append(Long.toString(l)); }
    public StringBuffer append(float f) { return append(Float.toString(f)); }
    public StringBuffer append(double d) { return append(Double.toString(d)); }
    public StringBuffer delete(int s, int e) {
        if (e > count) e = count;
        if (s < 0 || s > e) throw new StringIndexOutOfBoundsException(s);
        System.arraycopy(value, e, value, s, count - e);
        count -= e - s;
        return this;
    }
    public StringBuffer deleteCharAt(int i) { return delete(i, i + 1); }
    public StringBuffer insert(int off, String s) {
        if (s == null) s = "null";
        int n = s.length();
        ensureCapacity(count + n);
        System.arraycopy(value, off, value, off + n, count - off);
        s.getChars(0, n, value, off);
        count += n;
        return this;
    }
    public StringBuffer insert(int off, char[] s) { return insert(off, new String(s)); }
    public StringBuffer insert(int off, Object o) { return insert(off, String.valueOf(o)); }
    public StringBuffer insert(int off, boolean b) { return insert(off, String.valueOf(b)); }
    public StringBuffer insert(int off, char c) { return insert(off, String.valueOf(c)); }
    public StringBuffer insert(int off, int i) { return insert(off, String.valueOf(i)); }
    public StringBuffer insert(int off, long l) { return insert(off, String.valueOf(l)); }
    public StringBuffer insert(int off, float f) { return insert(off, String.valueOf(f)); }
    public StringBuffer insert(int off, double d) { return insert(off, String.valueOf(d)); }
    public StringBuffer reverse() {
        for (int i = 0, j = count - 1; i < j; i++, j--) { char c = value[i]; value[i] = value[j]; value[j] = c; }
        return this;
    }
    public StringBuffer replace(int s, int e, String str) { delete(s, e); return insert(s, str); }
    public int indexOf(String s) { return toString().indexOf(s); }
    public String substring(int b) { return toString().substring(b); }
    public String substring(int b, int e) { return toString().substring(b, e); }
    public String toString() { return new String(value, 0, count); }
}
