package javax.microedition.lcdui;
public final class Font {
    public static final int FACE_SYSTEM = 0, FACE_MONOSPACE = 32, FACE_PROPORTIONAL = 64;
    public static final int STYLE_PLAIN = 0, STYLE_BOLD = 1, STYLE_ITALIC = 2, STYLE_UNDERLINED = 4;
    public static final int SIZE_SMALL = 8, SIZE_MEDIUM = 0, SIZE_LARGE = 16;
    public static final int FONT_STATIC_TEXT = 0, FONT_INPUT_TEXT = 1;
    private final int face, style, size;
    final int id;
    private static Font[] cache = new Font[64];
    private static Font def;
    private Font(int f, int st, int sz) {
        face = f; style = st; size = sz;
        int s = sz == SIZE_SMALL ? 0 : sz == SIZE_LARGE ? 2 : 1;
        id = s * 2 + ((st & STYLE_BOLD) != 0 ? 1 : 0);
    }
    public static Font getDefaultFont() { if (def == null) def = getFont(FACE_SYSTEM, STYLE_PLAIN, SIZE_MEDIUM); return def; }
    public static Font getFont(int spec) { return getDefaultFont(); }
    public static Font getFont(int face, int style, int size) {
        int k = ((face >> 5) & 3) * 16 + (style & 7) * 2 + (size == SIZE_SMALL ? 0 : size == SIZE_LARGE ? 1 : 0);
        k = k % 64;
        Font f = cache[k];
        if (f == null || f.face != face || f.style != style || f.size != size) { f = new Font(face, style, size); cache[k] = f; }
        return f;
    }
    public int getFace() { return face; }
    public int getStyle() { return style; }
    public int getSize() { return size; }
    public boolean isPlain() { return style == 0; }
    public boolean isBold() { return (style & STYLE_BOLD) != 0; }
    public boolean isItalic() { return (style & STYLE_ITALIC) != 0; }
    public boolean isUnderlined() { return (style & STYLE_UNDERLINED) != 0; }
    private static native int height0(int id);
    private static native int baseline0(int id);
    private static native int width0(int id, String s);
    private static native int charW0(int id, char c);
    public int getHeight() { return height0(id); }
    public int getBaselinePosition() { return baseline0(id); }
    public int charWidth(char c) { return charW0(id, c); }
    public int charsWidth(char[] c, int off, int len) { return width0(id, new String(c, off, len)); }
    public int stringWidth(String s) { return width0(id, s); }
    public int substringWidth(String s, int off, int len) { return width0(id, s.substring(off, off + len)); }
}
