package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
public class Sprite extends Layer {
    public static final int TRANS_NONE = 0, TRANS_ROT90 = 5, TRANS_ROT180 = 3, TRANS_ROT270 = 6,
        TRANS_MIRROR = 2, TRANS_MIRROR_ROT90 = 7, TRANS_MIRROR_ROT180 = 1, TRANS_MIRROR_ROT270 = 4;
    private Image image;
    private int frameW, frameH, cols, rawFrames;
    private int[] seq;
    private int seqIndex;
    private int refX, refY;
    private int transform;
    private int colX, colY, colW, colH;
    public Sprite(Image img) { this(img, img.getWidth(), img.getHeight()); }
    public Sprite(Image img, int fw, int fh) { super(fw, fh); setImage(img, fw, fh); }
    public Sprite(Sprite s) {
        super(s.width, s.height);
        setImage(s.image, s.frameW, s.frameH);
        seq = s.seq; seqIndex = s.seqIndex; refX = s.refX; refY = s.refY; transform = s.transform;
        x = s.x; y = s.y; visible = s.visible;
        colX = s.colX; colY = s.colY; colW = s.colW; colH = s.colH;
    }
    public void setImage(Image img, int fw, int fh) {
        image = img; frameW = fw; frameH = fh;
        cols = img.getWidth() / fw;
        rawFrames = cols * (img.getHeight() / fh);
        if (seq == null || seq.length > rawFrames) { seq = new int[rawFrames]; for (int i = 0; i < rawFrames; i++) seq[i] = i; seqIndex = 0; }
        width = fw; height = fh;
        colX = 0; colY = 0; colW = fw; colH = fh;
        applyTransformSize();
    }
    private void applyTransformSize() {
        if ((transform & 4) != 0) { width = frameH; height = frameW; } else { width = frameW; height = frameH; }
    }
    public void defineReferencePixel(int rx, int ry) { refX = rx; refY = ry; }
    public void setRefPixelPosition(int rx, int ry) {
        int[] p = tr(refX, refY);
        x = rx - p[0]; y = ry - p[1];
    }
    public int getRefPixelX() { return x + tr(refX, refY)[0]; }
    public int getRefPixelY() { return y + tr(refX, refY)[1]; }
    private int[] tr(int px, int py) {
        int w = frameW, h = frameH, ox, oy;
        switch (transform) {
        case TRANS_MIRROR: ox = w - px; oy = py; break;
        case TRANS_MIRROR_ROT180: ox = px; oy = h - py; break;
        case TRANS_ROT180: ox = w - px; oy = h - py; break;
        case TRANS_ROT90: ox = h - py; oy = px; break;
        case TRANS_ROT270: ox = py; oy = w - px; break;
        case TRANS_MIRROR_ROT90: ox = h - py; oy = w - px; break;
        case TRANS_MIRROR_ROT270: ox = py; oy = px; break;
        default: ox = px; oy = py;
        }
        return new int[] { ox, oy };
    }
    public void setFrame(int i) { if (i < 0 || i >= seq.length) throw new IndexOutOfBoundsException(); seqIndex = i; }
    public final int getFrame() { return seqIndex; }
    public int getRawFrameCount() { return rawFrames; }
    public int getFrameSequenceLength() { return seq.length; }
    public void nextFrame() { seqIndex = (seqIndex + 1) % seq.length; }
    public void prevFrame() { seqIndex = (seqIndex + seq.length - 1) % seq.length; }
    public void setFrameSequence(int[] s) {
        if (s == null) { seq = new int[rawFrames]; for (int i = 0; i < rawFrames; i++) seq[i] = i; }
        else { seq = new int[s.length]; System.arraycopy(s, 0, seq, 0, s.length); }
        seqIndex = 0;
    }
    public void setTransform(int t) {
        int rx = getRefPixelX(), ry = getRefPixelY();
        transform = t;
        applyTransformSize();
        setRefPixelPosition(rx, ry);
    }
    public void defineCollisionRectangle(int cx, int cy, int cw, int ch) { colX = cx; colY = cy; colW = cw; colH = ch; }
    public final void paint(Graphics g) {
        if (!visible) return;
        int f = seq[seqIndex];
        int sx = (f % cols) * frameW, sy = (f / cols) * frameH;
        g.drawRegion(image, sx, sy, frameW, frameH, transform, x, y, Graphics.TOP | Graphics.LEFT);
    }
    private int[] crect() {
        int[] a = tr(colX, colY), b = tr(colX + colW, colY + colH);
        int x1 = Math.min(a[0], b[0]), y1 = Math.min(a[1], b[1]), x2 = Math.max(a[0], b[0]), y2 = Math.max(a[1], b[1]);
        return new int[] { x + x1, y + y1, x + x2, y + y2 };
    }
    private static boolean overlap(int[] a, int[] b) { return a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]; }
    public final boolean collidesWith(Sprite s, boolean pixelLevel) {
        if (!visible || !s.visible) return false;
        return overlap(crect(), s.crect());
    }
    public final boolean collidesWith(TiledLayer t, boolean pixelLevel) {
        if (!visible || !t.visible) return false;
        int[] r = crect();
        int cw = t.getCellWidth(), ch = t.getCellHeight();
        int c1 = Math.max(0, (r[0] - t.x) / cw), c2 = Math.min(t.getColumns() - 1, (r[2] - 1 - t.x) / cw);
        int r1 = Math.max(0, (r[1] - t.y) / ch), r2 = Math.min(t.getRows() - 1, (r[3] - 1 - t.y) / ch);
        if (r[2] <= t.x || r[3] <= t.y) return false;
        for (int row = r1; row <= r2; row++) for (int col = c1; col <= c2; col++) if (t.getCell(col, row) != 0) return true;
        return false;
    }
    public final boolean collidesWith(Image img, int ix, int iy, boolean pixelLevel) {
        if (!visible) return false;
        return overlap(crect(), new int[] { ix, iy, ix + img.getWidth(), iy + img.getHeight() });
    }
}
