package java.lang;
public final class Byte {
    public static final byte MIN_VALUE = -128, MAX_VALUE = 127;
    private final byte value;
    public Byte(byte v) { value = v; }
    public static byte parseByte(String s) { return (byte) Integer.parseInt(s); }
    public static byte parseByte(String s, int r) { return (byte) Integer.parseInt(s, r); }
    public byte byteValue() { return value; }
    public String toString() { return Integer.toString(value); }
    public int hashCode() { return value; }
    public boolean equals(Object o) { return o instanceof Byte && ((Byte) o).value == value; }
}
