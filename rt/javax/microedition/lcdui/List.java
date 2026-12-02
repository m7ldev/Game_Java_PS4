package javax.microedition.lcdui;
import java.util.Vector;
public class List extends Screen implements Choice {
    public static final Command SELECT_COMMAND = new Command("Select", Command.SCREEN, 0);
    private Vector items = new Vector();
    private int sel, type;
    private Command selCmd = SELECT_COMMAND;
    public List(String t, int ty) { title = t; type = ty; }
    public List(String t, int ty, String[] s, Image[] im) { this(t, ty); if (s != null) for (int i = 0; i < s.length; i++) append(s[i], null); }
    public int size() { return items.size(); }
    public String getString(int i) { return (String) items.elementAt(i); }
    public Image getImage(int i) { return null; }
    public int append(String s, Image i) { items.addElement(s); repaint0(); return items.size() - 1; }
    public void insert(int at, String s, Image i) { items.insertElementAt(s, at); repaint0(); }
    public void delete(int i) { items.removeElementAt(i); if (sel >= items.size()) sel = items.size() - 1; if (sel < 0) sel = 0; repaint0(); }
    public void deleteAll() { items.removeAllElements(); sel = 0; repaint0(); }
    public void set(int i, String s, Image img) { items.setElementAt(s, i); repaint0(); }
    public boolean isSelected(int i) { return i == sel; }
    public int getSelectedIndex() { return items.size() > 0 ? sel : -1; }
    public int getSelectedFlags(boolean[] f) { for (int i = 0; i < f.length; i++) f[i] = i == sel; return 1; }
    public void setSelectedIndex(int i, boolean s) { if (s) sel = i; repaint0(); }
    public void setSelectedFlags(boolean[] f) { for (int i = 0; i < f.length; i++) if (f[i]) sel = i; }
    public void setFitPolicy(int p) {}
    public int getFitPolicy() { return 0; }
    public void setFont(int i, Font f) {}
    public Font getFont(int i) { return Font.getDefaultFont(); }
    public void setSelectCommand(Command c) { selCmd = c; }
    void key(int type, int code) {
        if (type != 1 && type != 3) return;
        if (code == -1 || code == 50) { if (sel > 0) sel--; repaint0(); }
        else if (code == -2 || code == 56) { if (sel < items.size() - 1) sel++; repaint0(); }
        else if (code == -5 || code == 53) { if (listener != null && this.type == IMPLICIT && selCmd != null) listener.commandAction(selCmd, this); }
        else super.key(type, code);
    }
    void paintBody(Graphics g, int y) {
        Font f = g.getFont();
        for (int i = 0; i < items.size(); i++) {
            if (i == sel) { g.setColor(0x3D7BFF); g.fillRect(0, y, Display.W, f.getHeight() + 2); g.setColor(0xFFFFFF); }
            else g.setColor(0);
            g.drawString(getString(i), 6, y + 1, Graphics.TOP | Graphics.LEFT);
            y += f.getHeight() + 3;
        }
    }
}
