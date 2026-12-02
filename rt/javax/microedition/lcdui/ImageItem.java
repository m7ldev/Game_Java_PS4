package javax.microedition.lcdui;
public class ImageItem extends Item {
    private Image img;
    private String alt;
    public ImageItem(String l, Image i, int layout, String alt) { label = l; img = i; this.alt = alt; }
    public ImageItem(String l, Image i, int layout, String alt, int app) { this(l, i, layout, alt); }
    public Image getImage() { return img; }
    public void setImage(Image i) { img = i; }
    public String getAltText() { return alt; }
    public void setAltText(String s) { alt = s; }
    int paint(Graphics g, int y) {
        if (label != null) y = Displayable.wrap(g, label, 4, y, Display.W - 8);
        if (img != null) { g.drawImage(img, Display.W / 2, y, Graphics.TOP | Graphics.HCENTER); y += img.getHeight(); }
        return y + 2;
    }
}
