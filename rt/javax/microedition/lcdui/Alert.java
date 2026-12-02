package javax.microedition.lcdui;
public class Alert extends Screen {
    public static final int FOREVER = -2;
    public static final Command DISMISS_COMMAND = new Command("Done", Command.OK, 0);
    private String text;
    private Image image;
    private int timeout = FOREVER;
    Displayable next;
    public Alert(String t) { this(t, null, null, null); }
    public Alert(String t, String txt, Image img, AlertType type) { title = t; text = txt; image = img; }
    public int getDefaultTimeout() { return FOREVER; }
    public int getTimeout() { return timeout; }
    public void setTimeout(int t) { timeout = t; }
    public AlertType getType() { return null; }
    public void setType(AlertType t) {}
    public String getString() { return text; }
    public void setString(String s) { text = s; repaint0(); }
    public Image getImage() { return image; }
    public void setImage(Image i) { image = i; }
    public void setIndicator(Gauge g) {}
    public Gauge getIndicator() { return null; }
    void paintBody(Graphics g, int y) {
        if (image != null) { g.drawImage(image, Display.W / 2, y, Graphics.TOP | Graphics.HCENTER); y += image.getHeight() + 4; }
        wrap(g, text, 4, y, Display.W - 8);
    }
    void showNotify0() {
        if (next == null) next = Display.get().current == this ? null : Display.get().current;
        if (timeout > 0) {
            final int t = timeout;
            new Thread() { public void run() {
                try { Thread.sleep(t); } catch (InterruptedException e) {}
                if (isShown()) dismiss();
            } }.start();
        }
    }
    void dismiss() { if (next != null) Display.get().setCurrent(next); }
    void key(int type, int code) {
        if (type != 1) return;
        if (listener != null && commands.size() > 0) { fireSoft(code); return; }
        if (code == -6 || code == -5 || code == -7) {
            if (listener != null) listener.commandAction(DISMISS_COMMAND, this); else dismiss();
        }
    }
    Command softCommand(int code) {
        if (commands.size() == 0) return code == -6 ? DISMISS_COMMAND : null;
        return super.softCommand(code);
    }
}
