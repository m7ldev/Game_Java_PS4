package javax.microedition.lcdui;
public class Gauge extends Item {
    public static final int INDEFINITE = -1, CONTINUOUS_IDLE = 0, INCREMENTAL_IDLE = 1, CONTINUOUS_RUNNING = 2, INCREMENTAL_UPDATING = 3;
    private int value, max;
    public Gauge(String l, boolean interactive, int m, int v) { label = l; max = m; value = v; }
    public void setValue(int v) { value = v; }
    public int getValue() { return value; }
    public void setMaxValue(int m) { max = m; }
    public int getMaxValue() { return max; }
    public boolean isInteractive() { return false; }
    int paint(Graphics g, int y) {
        y = super.paint(g, y);
        int w = Display.W - 8;
        g.drawRect(4, y, w, 8);
        if (max > 0) g.fillRect(4, y, w * value / max, 8);
        return y + 12;
    }
}
