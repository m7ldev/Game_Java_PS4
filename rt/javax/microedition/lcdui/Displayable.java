package javax.microedition.lcdui;
import java.util.Vector;
public abstract class Displayable {
    String title;
    Ticker ticker;
    Vector commands = new Vector();
    CommandListener listener;
    Displayable() {}
    public String getTitle() { return title; }
    public void setTitle(String s) { title = s; repaint0(); }
    public Ticker getTicker() { return ticker; }
    public void setTicker(Ticker t) { ticker = t; }
    public boolean isShown() { Display d = Display.get(); return d.current == this; }
    public void addCommand(Command c) { if (c != null && !commands.contains(c)) { commands.addElement(c); repaint0(); } }
    public void removeCommand(Command c) { commands.removeElement(c); repaint0(); }
    public void setCommandListener(CommandListener l) { listener = l; }
    public int getWidth() { return Display.W; }
    public int getHeight() { return Display.H; }
    protected void sizeChanged(int w, int h) {}
    void showNotify0() {}
    void hideNotify0() {}
    void repaint0() { if (isShown()) Display.requestRepaint(); }

    /* soft keys: left = -6, right = -7 */
    Command softCommand(int code) {
        if (commands.size() == 0) return null;
        Command back = null, other = null;
        for (int i = 0; i < commands.size(); i++) {
            Command c = (Command) commands.elementAt(i);
            int t = c.getCommandType();
            if ((t == Command.BACK || t == Command.EXIT || t == Command.CANCEL || t == Command.STOP) && back == null) back = c;
            else if (other == null) other = c;
        }
        if (code == -6) return other != null ? other : back;
        if (code == -7) return other != null ? back : null;
        return null;
    }
    boolean fireSoft(int code) {
        Command c = softCommand(code);
        if (c != null && listener != null) { listener.commandAction(c, this); return true; }
        return false;
    }
    void key(int type, int code) {
        if (type == 1) fireSoft(code);
    }
    /* M7L: touch from the on-screen cursor: 6 pressed, 7 released, 8 dragged */
    void pointer(int type, int x, int y) {}
    void paintScreen(Graphics g) {
        g.setColor(0xFFFFFF);
        g.fillRect(0, 0, Display.W, Display.H);
        Font f = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD, Font.SIZE_MEDIUM);
        g.setFont(f);
        g.setColor(0x1A3F8F);
        g.fillRect(0, 0, Display.W, f.getHeight() + 6);
        g.setColor(0xFFFFFF);
        if (title != null) g.drawString(title, 4, 3, Graphics.TOP | Graphics.LEFT);
        int y = f.getHeight() + 10;
        g.setColor(0);
        g.setFont(Font.getDefaultFont());
        paintBody(g, y);
        paintSoftkeys(g);
    }
    void paintBody(Graphics g, int y) {}
    void paintSoftkeys(Graphics g) {
        Font f = Font.getDefaultFont();
        int h = f.getHeight() + 4;
        g.setColor(0x1A3F8F);
        g.fillRect(0, Display.H - h, Display.W, h);
        g.setColor(0xFFFFFF);
        g.setFont(f);
        Command l = softCommand(-6), r = softCommand(-7);
        if (l != null) g.drawString(l.getLabel(), 4, Display.H - 2, Graphics.BOTTOM | Graphics.LEFT);
        if (r != null) g.drawString(r.getLabel(), Display.W - 4, Display.H - 2, Graphics.BOTTOM | Graphics.RIGHT);
    }
    static int wrap(Graphics g, String s, int x, int y, int w) {
        if (s == null) return y;
        Font f = g.getFont();
        int start = 0, n = s.length();
        while (start < n) {
            int end = start, last = -1;
            while (end < n && s.charAt(end) != '\n' && f.substringWidth(s, start, end - start + 1) <= w) {
                if (s.charAt(end) == ' ') last = end;
                end++;
            }
            if (end < n && s.charAt(end) != '\n' && last > start) end = last;
            if (end == start) end++;
            g.drawSubstring(s, start, end - start, x, y, Graphics.TOP | Graphics.LEFT);
            y += f.getHeight();
            start = end;
            while (start < n && (s.charAt(start) == ' ' || s.charAt(start) == '\n')) start++;
        }
        return y;
    }
}
