package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
public class TiledLayer extends Layer {
    private int rows, cols, cellW, cellH;
    private int[] cells;
    private Image image;
    private int tileCols, numTiles;
    private int[] anim = new int[4];
    private int nanim;
    public TiledLayer(int c, int r, Image img, int tw, int th) {
        super(c * tw, r * th);
        cols = c; rows = r; cells = new int[c * r];
        setStaticTileSet(img, tw, th);
    }
    public int createAnimatedTile(int st) {
        if (nanim == anim.length) { int[] a = new int[anim.length * 2]; System.arraycopy(anim, 0, a, 0, nanim); anim = a; }
        anim[nanim++] = st;
        return -nanim;
    }
    public void setAnimatedTile(int idx, int st) { anim[-idx - 1] = st; }
    public int getAnimatedTile(int idx) { return anim[-idx - 1]; }
    public void setCell(int c, int r, int t) { cells[r * cols + c] = t; }
    public int getCell(int c, int r) { return cells[r * cols + c]; }
    public void fillCells(int c, int r, int nc, int nr, int t) {
        for (int y = r; y < r + nr; y++) for (int x = c; x < c + nc; x++) cells[y * cols + x] = t;
    }
    public final int getCellWidth() { return cellW; }
    public final int getCellHeight() { return cellH; }
    public final int getColumns() { return cols; }
    public final int getRows() { return rows; }
    public void setStaticTileSet(Image img, int tw, int th) {
        image = img; cellW = tw; cellH = th;
        tileCols = img.getWidth() / tw;
        int nt = tileCols * (img.getHeight() / th);
        if (nt < numTiles) { for (int i = 0; i < cells.length; i++) cells[i] = 0; nanim = 0; }
        numTiles = nt;
        width = cols * tw; height = rows * th;
    }
    public final void paint(Graphics g) {
        if (!visible) return;
        int clx = g.getClipX(), cly = g.getClipY(), clw = g.getClipWidth(), clh = g.getClipHeight();
        int c1 = Math.max(0, (clx - x) / cellW), c2 = Math.min(cols - 1, (clx + clw - x) / cellW);
        int r1 = Math.max(0, (cly - y) / cellH), r2 = Math.min(rows - 1, (cly + clh - y) / cellH);
        for (int r = r1; r <= r2; r++) {
            for (int c = c1; c <= c2; c++) {
                int t = cells[r * cols + c];
                if (t < 0) t = anim[-t - 1];
                if (t == 0) continue;
                t--;
                g.drawRegion(image, (t % tileCols) * cellW, (t / tileCols) * cellH, cellW, cellH, 0,
                             x + c * cellW, y + r * cellH, Graphics.TOP | Graphics.LEFT);
            }
        }
    }
}
