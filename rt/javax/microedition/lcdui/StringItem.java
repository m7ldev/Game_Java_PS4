package javax.microedition.lcdui;
public class StringItem extends Item {
    private String text;
    public StringItem(String l, String t) { label = l; text = t; }
    public StringItem(String l, String t, int app) { this(l, t); }
    public String getText() { return text; }
    public void setText(String t) { text = t; }
    public int getAppearanceMode() { return PLAIN; }
    public void setFont(Font f) {}
    public Font getFont() { return Font.getDefaultFont(); }
    String text() { return text; }
}
