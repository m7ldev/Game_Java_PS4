package javax.microedition.lcdui;
import java.util.Vector;
import javax.microedition.midlet.MIDlet;
public class Display {
    public static final int LIST_ELEMENT = 1, CHOICE_GROUP_ELEMENT = 2, ALERT = 3;
    public static final int COLOR_BACKGROUND = 0, COLOR_FOREGROUND = 1, COLOR_HIGHLIGHTED_BACKGROUND = 2,
        COLOR_HIGHLIGHTED_FOREGROUND = 3, COLOR_BORDER = 4, COLOR_HIGHLIGHTED_BORDER = 5;
    private static Display instance;
    Displayable current;
    static final Object paintLock = new Object();
    static volatile boolean repaintPending;
    static Image screen;
    static Graphics screenG;
    static int W = 240, H = 320;
    private static final Vector serial = new Vector();
    static int gameKeys;
    public static int latchedKeys;
    public static int m7lKeyStates() { int k = gameKeys | latchedKeys; latchedKeys = 0; return k; }

    private Display() {}
    public static Display getDisplay(MIDlet m) {
        if (instance == null) instance = new Display();
        return instance;
    }
    static Display get() { if (instance == null) instance = new Display(); return instance; }

    public void setCurrent(Displayable d) {
        if (d == current) { requestRepaint(); return; }
        Displayable old = current;
        current = d;
        if (old != null) old.hideNotify0();
        if (d != null) d.showNotify0();
        requestRepaint();
    }
    public void setCurrent(Alert a, Displayable next) { a.next = next != null ? next : current; setCurrent(a); }
    public void setCurrentItem(Item i) {}
    public Displayable getCurrent() { return current; }
    public boolean isColor() { return true; }
    public int numColors() { return 65536; }
    public int numAlphaLevels() { return 256; }
    public int getColor(int which) { return which == COLOR_BACKGROUND ? 0xFFFFFF : 0; }
    public int getBestImageWidth(int t) { return 0; }
    public int getBestImageHeight(int t) { return 0; }
    public boolean vibrate(int ms) { return true; }
    public boolean flashBacklight(int ms) { return true; }
    public void callSerially(Runnable r) {
        synchronized (serial) { serial.addElement(r); }
        wake();
    }

    static native int waitEvent();
    static native void wake();
    static native void flush(int[] px, int w, int h);
    static native int screenW();
    static native int screenH();
    static native boolean touchOn();

    static void requestRepaint() { repaintPending = true; wake(); }

    public static void m7lInit() {
        W = screenW();
        H = screenH();
        screen = Image.m7lCreate(W, H, 0xFF000000);
        screenG = new Graphics(screen);
        get();
    }

    static void doPaint() {
        synchronized (paintLock) {
            repaintPending = false;
            Displayable d = instance != null ? instance.current : null;
            screenG.reset();
            try {
                if (d instanceof Canvas) ((Canvas) d).paint(screenG);
                else if (d != null) d.paintScreen(screenG);
                else { screenG.setColor(0); screenG.fillRect(0, 0, W, H); }
            } catch (Throwable t) {
                t.printStackTrace();
            }
            flush(screen.pixels, W, H);
        }
    }

    static void flushImage(Image img) {
        synchronized (paintLock) {
            flush(img.pixels, img.width, img.height);
        }
    }

    public static void m7lEventLoop() {
        for (;;) {
            int ev = waitEvent();
            int type = ev >>> 24;
            int code = (short) (ev & 0xFFFF);
            Displayable d = instance != null ? instance.current : null;
            if (type == 5) {
                MIDlet.m7lDestroy();
                continue;
            }
            if (type >= 6 && type <= 8) {
                try {
                    if (d != null) d.pointer(type, (ev >> 12) & 0xFFF, ev & 0xFFF);
                } catch (Throwable t) {
                    t.printStackTrace();
                }
            }
            if (type >= 1 && type <= 3) {
                int ga = 0;
                if (d instanceof Canvas) ga = ((Canvas) d).getGameAction(code);
                int bit = 0;
                switch (ga) {
                case Canvas.UP: bit = 1 << Canvas.UP; break;
                case Canvas.DOWN: bit = 1 << Canvas.DOWN; break;
                case Canvas.LEFT: bit = 1 << Canvas.LEFT; break;
                case Canvas.RIGHT: bit = 1 << Canvas.RIGHT; break;
                case Canvas.FIRE: bit = 1 << Canvas.FIRE; break;
                case Canvas.GAME_A: bit = 1 << Canvas.GAME_A; break;
                case Canvas.GAME_B: bit = 1 << Canvas.GAME_B; break;
                case Canvas.GAME_C: bit = 1 << Canvas.GAME_C; break;
                case Canvas.GAME_D: bit = 1 << Canvas.GAME_D; break;
                }
                if (type == 1) { gameKeys |= bit; latchedKeys |= bit; }
                else if (type == 2) gameKeys &= ~bit;
                try {
                    if (d != null) d.key(type, code);
                } catch (Throwable t) {
                    t.printStackTrace();
                }
            }
            for (;;) {
                Runnable r = null;
                synchronized (serial) {
                    if (serial.size() > 0) { r = (Runnable) serial.elementAt(0); serial.removeElementAt(0); }
                }
                if (r == null) break;
                try { r.run(); } catch (Throwable t) { t.printStackTrace(); }
            }
            if (repaintPending) doPaint();
        }
    }
}
