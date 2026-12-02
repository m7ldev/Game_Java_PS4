package javax.microedition.lcdui;
public abstract class CustomItem extends Item {
    protected CustomItem(String l) { label = l; }
    protected abstract int getMinContentWidth();
    protected abstract int getMinContentHeight();
    protected abstract int getPrefContentWidth(int h);
    protected abstract int getPrefContentHeight(int w);
    protected abstract void paint(Graphics g, int w, int h);
    protected final void repaint() { Display.requestRepaint(); }
    protected final void invalidate() {}
}
