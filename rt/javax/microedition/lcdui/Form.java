package javax.microedition.lcdui;
import java.util.Vector;
public class Form extends Screen {
    private Vector items = new Vector();
    private ItemStateListener isl;
    public Form(String t) { title = t; }
    public Form(String t, Item[] it) { this(t); if (it != null) for (int i = 0; i < it.length; i++) append(it[i]); }
    public int append(Item i) { items.addElement(i); repaint0(); return items.size() - 1; }
    public int append(String s) { return append(new StringItem(null, s)); }
    public int append(Image img) { return append(new ImageItem(null, img, 0, null)); }
    public void insert(int n, Item i) { items.insertElementAt(i, n); repaint0(); }
    public void delete(int n) { items.removeElementAt(n); repaint0(); }
    public void deleteAll() { items.removeAllElements(); repaint0(); }
    public void set(int n, Item i) { items.setElementAt(i, n); repaint0(); }
    public Item get(int n) { return (Item) items.elementAt(n); }
    public int size() { return items.size(); }
    public void setItemStateListener(ItemStateListener l) { isl = l; }
    void paintBody(Graphics g, int y) {
        for (int i = 0; i < items.size(); i++) y = ((Item) items.elementAt(i)).paint(g, y);
    }
}
