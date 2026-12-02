package com.nokia.mid.ui;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;
public class DirectUtils {
    private DirectUtils() {}
    public static DirectGraphics getDirectGraphics(Graphics g) { return javax.microedition.lcdui.M7LDirect.wrap(g); }
    public static Image createImage(byte[] d, int off, int len) { return Image.createImage(d, off, len); }
    public static Image createImage(int w, int h, int argb) { return Image.m7lCreate(w, h, argb); }
}
