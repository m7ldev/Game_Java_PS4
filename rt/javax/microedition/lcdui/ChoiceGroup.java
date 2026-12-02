package javax.microedition.lcdui;
import java.util.Vector;
public class ChoiceGroup extends Item implements Choice {
    Vector items = new Vector();
    int sel = 0, type;
    public ChoiceGroup(String l, int t) { label = l; type = t; }
    public ChoiceGroup(String l, int t, String[] s, Image[] im) { this(l, t); if (s != null) for (int i = 0; i < s.length; i++) append(s[i], null); }
    public int size() { return items.size(); }
    public String getString(int i) { return (String) items.elementAt(i); }
    public Image getImage(int i) { return null; }
    public int append(String s, Image i) { items.addElement(s); return items.size() - 1; }
    public void insert(int at, String s, Image i) { items.insertElementAt(s, at); }
    public void delete(int i) { items.removeElementAt(i); }
    public void deleteAll() { items.removeAllElements(); }
    public void set(int i, String s, Image img) { items.setElementAt(s, i); }
    public boolean isSelected(int i) { return i == sel; }
    public int getSelectedIndex() { return items.size() > 0 ? sel : -1; }
    public int getSelectedFlags(boolean[] f) { for (int i = 0; i < f.length; i++) f[i] = i == sel; return 1; }
    public void setSelectedIndex(int i, boolean s) { if (s) sel = i; }
    public void setSelectedFlags(boolean[] f) { for (int i = 0; i < f.length; i++) if (f[i]) sel = i; }
    public void setFitPolicy(int p) {}
    public int getFitPolicy() { return 0; }
    public void setFont(int i, Font f) {}
    public Font getFont(int i) { return Font.getDefaultFont(); }
}
