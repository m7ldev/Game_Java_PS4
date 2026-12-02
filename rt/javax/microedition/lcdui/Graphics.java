package javax.microedition.lcdui;
public class Graphics {
    public static final int HCENTER = 1, VCENTER = 2, LEFT = 4, RIGHT = 8, TOP = 16, BOTTOM = 32, BASELINE = 64;
    public static final int SOLID = 0, DOTTED = 1;
    Image img;
    int tx, ty;
    int cx, cy, cw, ch;       /* clip, image coordinates */
    int color;                /* ARGB */
    int stroke;
    Font font;
    Graphics(Image i) { img = i; reset(); }
    void reset() {
        tx = ty = 0;
        cx = cy = 0;
        cw = img.width; ch = img.height;
        color = 0xFF000000;
        stroke = SOLID;
        font = Font.getDefaultFont();
    }
    public void translate(int x, int y) { tx += x; ty += y; }
    public int getTranslateX() { return tx; }
    public int getTranslateY() { return ty; }
    public int getColor() { return color & 0xFFFFFF; }
    public int getRedComponent() { return (color >> 16) & 0xFF; }
    public int getGreenComponent() { return (color >> 8) & 0xFF; }
    public int getBlueComponent() { return color & 0xFF; }
    public int getGrayScale() { return (getRedComponent() + getGreenComponent() + getBlueComponent()) / 3; }
    public void setColor(int r, int g, int b) {
        if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) throw new IllegalArgumentException();
        color = 0xFF000000 | (r << 16) | (g << 8) | b;
    }
    public void setColor(int rgb) { color = 0xFF000000 | (rgb & 0xFFFFFF); }
    void setARGB(int argb) { color = argb; }
    public void setGrayScale(int v) { setColor(v, v, v); }
    public Font getFont() { return font; }
    public void setStrokeStyle(int s) { stroke = s; }
    public int getStrokeStyle() { return stroke; }
    public void setFont(Font f) { font = f == null ? Font.getDefaultFont() : f; }
    public int getClipX() { return cx - tx; }
    public int getClipY() { return cy - ty; }
    public int getClipWidth() { return cw; }
    public int getClipHeight() { return ch; }
    public void clipRect(int x, int y, int w, int h) {
        x += tx; y += ty;
        int x2 = Math.min(cx + cw, x + w), y2 = Math.min(cy + ch, y + h);
        cx = Math.max(cx, x); cy = Math.max(cy, y);
        cw = Math.max(0, x2 - cx); ch = Math.max(0, y2 - cy);
    }
    public void setClip(int x, int y, int w, int h) {
        x += tx; y += ty;
        int x2 = Math.min(img.width, x + w), y2 = Math.min(img.height, y + h);
        cx = Math.max(0, x); cy = Math.max(0, y);
        cw = Math.max(0, x2 - cx); ch = Math.max(0, y2 - cy);
    }
    public native void drawLine(int x1, int y1, int x2, int y2);
    public native void fillRect(int x, int y, int w, int h);
    public void drawRect(int x, int y, int w, int h) {
        if (w < 0 || h < 0) return;
        if (w == 0 || h == 0) { drawLine(x, y, x + w, y + h); return; }
        fillRect(x, y, w, 1);
        fillRect(x, y + h, w + 1, 1);
        fillRect(x, y, 1, h);
        fillRect(x + w, y, 1, h);
    }
    public void drawRoundRect(int x, int y, int w, int h, int aw, int ah) { drawRect(x, y, w, h); }
    public void fillRoundRect(int x, int y, int w, int h, int aw, int ah) { fillRect(x, y, w, h); }
    public native void fillArc(int x, int y, int w, int h, int sa, int aa);
    public native void drawArc(int x, int y, int w, int h, int sa, int aa);
    public native void drawString(String s, int x, int y, int anchor);
    public void drawSubstring(String s, int off, int len, int x, int y, int anchor) { drawString(s.substring(off, off + len), x, y, anchor); }
    public void drawChar(char c, int x, int y, int anchor) { drawString(String.valueOf(c), x, y, anchor); }
    public void drawChars(char[] d, int off, int len, int x, int y, int anchor) { drawString(new String(d, off, len), x, y, anchor); }
    public void drawImage(Image i, int x, int y, int anchor) {
        if (i == null) throw new NullPointerException();
        drawRegion(i, 0, 0, i.width, i.height, 0, x, y, anchor);
    }
    public native void drawRegion(Image src, int xs, int ys, int w, int h, int transform, int xd, int yd, int anchor);
    public native void copyArea(int xs, int ys, int w, int h, int xd, int yd, int anchor);
    public native void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3);
    public native void drawRGB(int[] rgb, int off, int scan, int x, int y, int w, int h, boolean alpha);
    public int getDisplayColor(int c) { return c & 0xFFFFFF; }
    native void fillPolygon(int[] xs, int xo, int[] ys, int yo, int n);
}
