package javax.microedition.lcdui;
import com.nokia.mid.ui.DirectGraphics;
/* Nokia DirectGraphics on top of Graphics (same package for field access) */
public class M7LDirect implements DirectGraphics {
    private final Graphics g;
    private M7LDirect(Graphics gr) { g = gr; }
    public static DirectGraphics wrap(Graphics g) { return new M7LDirect(g); }
    public void setARGBColor(int argb) { g.setARGB(argb); }
    public int getAlphaComponent() { return (g.color >>> 24) & 0xFF; }
    public int getNativePixelFormat() { return TYPE_INT_8888_ARGB; }
    /* Nokia manipulation -> MIDP 2 transform */
    static int transform(int m) {
        boolean fh = (m & FLIP_HORIZONTAL) != 0, fv = (m & FLIP_VERTICAL) != 0;
        int rot = (m & 0x1FF) % 360;
        int t;
        /* Nokia rotations are counter-clockwise */
        switch (rot) {
        case 90: t = 6; break;     /* TRANS_ROT270 */
        case 180: t = 3; break;    /* TRANS_ROT180 */
        case 270: t = 5; break;    /* TRANS_ROT90 */
        default: t = 0;
        }
        if (fh && fv) { fh = fv = false; t = combine(t, 3); }
        if (fh) t = combine(2, t);
        if (fv) t = combine(1, t);
        return t;
    }
    /* apply b after a, using the dihedral group table */
    private static final int[][] MUL = buildTable();
    private static int[][] buildTable() {
        /* represent transforms as 2x2 matrices on (x,y): index = MIDP constant */
        int[][] m = { {1,0,0,1}, {1,0,0,-1}, {-1,0,0,1}, {-1,0,0,-1}, {0,1,1,0}, {0,-1,1,0}, {0,1,-1,0}, {0,-1,-1,0} };
        int[][] tab = new int[8][8];
        for (int a = 0; a < 8; a++) for (int b = 0; b < 8; b++) {
            int[] A = m[a], B = m[b];
            int[] C = { B[0]*A[0] + B[1]*A[2], B[0]*A[1] + B[1]*A[3], B[2]*A[0] + B[3]*A[2], B[2]*A[1] + B[3]*A[3] };
            for (int k = 0; k < 8; k++) if (m[k][0] == C[0] && m[k][1] == C[1] && m[k][2] == C[2] && m[k][3] == C[3]) tab[a][b] = k;
        }
        return tab;
    }
    private static int combine(int a, int b) { return MUL[a][b]; }
    public void drawImage(Image img, int x, int y, int anchor, int manip) {
        if (img == null) throw new NullPointerException();
        g.drawRegion(img, 0, 0, img.width, img.height, transform(manip), x, y, anchor);
    }
    public void drawTriangle(int x1, int y1, int x2, int y2, int x3, int y3, int argb) {
        int c = g.color; g.color = argb;
        g.drawLine(x1, y1, x2, y2); g.drawLine(x2, y2, x3, y3); g.drawLine(x3, y3, x1, y1);
        g.color = c;
    }
    public void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3, int argb) {
        int c = g.color; g.color = argb; g.fillTriangle(x1, y1, x2, y2, x3, y3); g.color = c;
    }
    public void drawPolygon(int[] xs, int xo, int[] ys, int yo, int n, int argb) {
        int c = g.color; g.color = argb;
        for (int i = 0; i < n; i++) g.drawLine(xs[xo + i], ys[yo + i], xs[xo + (i + 1) % n], ys[yo + (i + 1) % n]);
        g.color = c;
    }
    public void fillPolygon(int[] xs, int xo, int[] ys, int yo, int n, int argb) {
        int c = g.color; g.color = argb; g.fillPolygon(xs, xo, ys, yo, n); g.color = c;
    }
    public void drawPixels(int[] p, boolean tr, int off, int scan, int x, int y, int w, int h, int manip, int format) {
        if (manip == 0) { g.drawRGB(p, off, scan, x, y, w, h, tr || format == TYPE_INT_8888_ARGB); return; }
        int[] tmp = new int[w * h];
        for (int r = 0; r < h; r++) System.arraycopy(p, off + r * scan, tmp, r * w, w);
        Image img = Image.createRGBImage(tmp, w, h, tr || format == TYPE_INT_8888_ARGB);
        drawImage(img, x, y, Graphics.TOP | Graphics.LEFT, manip);
    }
    public void drawPixels(short[] p, boolean tr, int off, int scan, int x, int y, int w, int h, int manip, int format) {
        int[] tmp = new int[w * h];
        for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) {
            int v = p[off + r * scan + c] & 0xFFFF, a, rr, gg, bb;
            if (format == TYPE_USHORT_4444_ARGB) { a = (v >> 12) * 17; rr = ((v >> 8) & 15) * 17; gg = ((v >> 4) & 15) * 17; bb = (v & 15) * 17; }
            else if (format == TYPE_USHORT_565_RGB) { a = 255; rr = (v >> 11) << 3; gg = ((v >> 5) & 63) << 2; bb = (v & 31) << 3; }
            else if (format == TYPE_USHORT_1555_ARGB) { a = (v >> 15) != 0 ? 255 : 0; rr = ((v >> 10) & 31) << 3; gg = ((v >> 5) & 31) << 3; bb = (v & 31) << 3; }
            else { a = 255; rr = ((v >> 8) & 15) * 17; gg = ((v >> 4) & 15) * 17; bb = (v & 15) * 17; }
            if (!tr) a = 255;
            tmp[r * w + c] = (a << 24) | (rr << 16) | (gg << 8) | bb;
        }
        Image img = Image.createRGBImage(tmp, w, h, true);
        drawImage(img, x, y, Graphics.TOP | Graphics.LEFT, manip);
    }
    public void drawPixels(byte[] p, byte[] mask, int off, int scan, int x, int y, int w, int h, int manip, int format) {
        int[] tmp = new int[w * h];
        for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) {
            int bit = off * 8 + r * scan + c;
            int v = (p[bit >> 3] >> (7 - (bit & 7))) & 1;
            int a = mask == null ? 255 : (((mask[bit >> 3] >> (7 - (bit & 7))) & 1) != 0 ? 255 : 0);
            tmp[r * w + c] = (a << 24) | (v != 0 ? 0 : 0xFFFFFF);
        }
        Image img = Image.createRGBImage(tmp, w, h, true);
        drawImage(img, x, y, Graphics.TOP | Graphics.LEFT, manip);
    }
    public void getPixels(int[] p, int off, int scan, int x, int y, int w, int h, int format) { g.img.getRGB(p, off, scan, x, y, w, h); }
    public void getPixels(short[] p, int off, int scan, int x, int y, int w, int h, int format) {
        int[] t = new int[w * h];
        g.img.getRGB(t, 0, w, x, y, w, h);
        for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) {
            int v = t[r * w + c];
            p[off + r * scan + c] = (short) (((v >>> 28) << 12) | (((v >> 20) & 15) << 8) | (((v >> 12) & 15) << 4) | ((v >> 4) & 15));
        }
    }
    public void getPixels(byte[] p, byte[] mask, int off, int scan, int x, int y, int w, int h, int format) {}
}
