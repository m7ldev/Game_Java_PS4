package javax.microedition.lcdui;
public class TextBox extends Screen {
    private TextField tf;
    public TextBox(String t, String text, int max, int c) { title = t; tf = new TextField(null, text, max, c); }
    public String getString() { return tf.getString(); }
    public void setString(String s) { tf.setString(s); }
    public int getChars(char[] d) { return tf.getChars(d); }
    public void setChars(char[] d, int o, int l) { tf.setChars(d, o, l); }
    public void insert(String s, int p) { tf.insert(s, p); }
    public void delete(int o, int l) { tf.delete(o, l); }
    public int getMaxSize() { return tf.getMaxSize(); }
    public int setMaxSize(int m) { return tf.setMaxSize(m); }
    public int size() { return tf.size(); }
    public int getCaretPosition() { return tf.getCaretPosition(); }
    public void setConstraints(int c) { tf.setConstraints(c); }
    public int getConstraints() { return tf.getConstraints(); }
    public void setInitialInputMode(String m) {}
    void paintBody(Graphics g, int y) { tf.paint(g, y); }
}
