package javax.microedition.lcdui;
public class TextField extends Item {
    public static final int ANY = 0, EMAILADDR = 1, NUMERIC = 2, PHONENUMBER = 3, URL = 4, DECIMAL = 5,
        PASSWORD = 0x10000, UNEDITABLE = 0x20000, SENSITIVE = 0x40000, NON_PREDICTIVE = 0x80000,
        INITIAL_CAPS_WORD = 0x100000, INITIAL_CAPS_SENTENCE = 0x200000, CONSTRAINT_MASK = 0xFFFF;
    private StringBuffer text = new StringBuffer();
    private int max, constraints;
    public TextField(String l, String t, int m, int c) { label = l; max = m; constraints = c; if (t != null) text.append(t); }
    public String getString() { return text.toString(); }
    public void setString(String s) { text.setLength(0); if (s != null) text.append(s); }
    public int getChars(char[] d) { String s = getString(); s.getChars(0, s.length(), d, 0); return s.length(); }
    public void setChars(char[] d, int o, int l) { setString(new String(d, o, l)); }
    public void insert(String s, int p) { text.insert(p, s); }
    public void insert(char[] d, int o, int l, int p) { insert(new String(d, o, l), p); }
    public void delete(int o, int l) { text.delete(o, o + l); }
    public int getMaxSize() { return max; }
    public int setMaxSize(int m) { max = m; return m; }
    public int size() { return text.length(); }
    public int getCaretPosition() { return text.length(); }
    public void setConstraints(int c) { constraints = c; }
    public int getConstraints() { return constraints; }
    public void setInitialInputMode(String m) {}
    String text() { return "[" + text + "]"; }
}
