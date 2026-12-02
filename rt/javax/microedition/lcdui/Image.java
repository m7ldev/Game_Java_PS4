package javax.microedition.lcdui;
import java.io.IOException;
import java.io.InputStream;
public class Image {
    int width, height;
    int[] pixels;
    boolean mutable;
    boolean alpha;
    Image() {}
    Image(int w, int h, int fill) {
        width = w; height = h;
        pixels = new int[w * h];
        if (fill != 0) for (int i = 0; i < pixels.length; i++) pixels[i] = fill;
        alpha = (fill >>> 24) != 0xFF;
    }
    public static Image createImage(int w, int h) {
        if (w <= 0 || h <= 0) throw new IllegalArgumentException();
        Image i = new Image(w, h, 0xFFFFFFFF);
        i.mutable = true;
        i.alpha = false;
        return i;
    }
    public static Image m7lCreate(int w, int h, int argb) {
        Image i = new Image(w, h, argb);
        i.mutable = true;
        return i;
    }
    private static native boolean decode0(Image i, byte[] d, int off, int len);
    public static Image createImage(byte[] d, int off, int len) {
        Image i = new Image();
        if (d == null || !decode0(i, d, off, len)) throw new IllegalArgumentException("bad image data");
        return i;
    }
    static byte[] readAll(InputStream in) throws IOException {
        byte[] b = new byte[4096];
        int n = 0;
        for (;;) {
            if (n == b.length) { byte[] nb = new byte[b.length * 2]; System.arraycopy(b, 0, nb, 0, n); b = nb; }
            int r = in.read(b, n, b.length - n);
            if (r < 0) break;
            n += r;
        }
        byte[] out = new byte[n];
        System.arraycopy(b, 0, out, 0, n);
        return out;
    }
    public static Image createImage(String name) throws IOException {
        InputStream in = Image.class.getResourceAsStream(name.startsWith("/") ? name : "/" + name);
        if (in == null) throw new IOException(name);
        byte[] b = readAll(in);
        Image i = new Image();
        if (!decode0(i, b, 0, b.length)) throw new IOException("bad image " + name);
        return i;
    }
    public static Image createImage(InputStream in) throws IOException {
        if (in == null) throw new NullPointerException();
        byte[] b = readAll(in);
        Image i = new Image();
        if (!decode0(i, b, 0, b.length)) throw new IOException("bad image");
        return i;
    }
    public static Image createImage(Image src) {
        if (!src.mutable) return src;
        Image i = new Image();
        i.width = src.width; i.height = src.height;
        i.pixels = new int[src.pixels.length];
        System.arraycopy(src.pixels, 0, i.pixels, 0, src.pixels.length);
        i.alpha = src.alpha;
        return i;
    }
    private static native void region0(Image dst, Image src, int x, int y, int w, int h, int t);
    public static Image createImage(Image src, int x, int y, int w, int h, int transform) {
        if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > src.width || y + h > src.height) throw new IllegalArgumentException();
        Image i = new Image();
        region0(i, src, x, y, w, h, transform);
        i.alpha = src.alpha;
        return i;
    }
    public static Image createRGBImage(int[] rgb, int w, int h, boolean processAlpha) {
        if (w <= 0 || h <= 0) throw new IllegalArgumentException();
        Image i = new Image();
        i.width = w; i.height = h;
        i.pixels = new int[w * h];
        if (processAlpha) { System.arraycopy(rgb, 0, i.pixels, 0, w * h); i.alpha = true; }
        else for (int k = 0; k < w * h; k++) i.pixels[k] = rgb[k] | 0xFF000000;
        return i;
    }
    public Graphics getGraphics() {
        if (!mutable) throw new IllegalStateException();
        return new Graphics(this);
    }
    public int getWidth() { return width; }
    public int getHeight() { return height; }
    public boolean isMutable() { return mutable; }
    public void getRGB(int[] out, int off, int scan, int x, int y, int w, int h) {
        if (x < 0 || y < 0 || x + w > width || y + h > height) throw new IllegalArgumentException();
        for (int r = 0; r < h; r++) System.arraycopy(pixels, (y + r) * width + x, out, off + r * scan, w);
    }
}
