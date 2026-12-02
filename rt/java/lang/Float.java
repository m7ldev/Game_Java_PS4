package java.lang;
public final class Float {
    public static final float POSITIVE_INFINITY = 1.0f / 0.0f, NEGATIVE_INFINITY = -1.0f / 0.0f, NaN = 0.0f / 0.0f;
    public static final float MAX_VALUE = 3.4028235e+38f, MIN_VALUE = 1.4e-45f;
    private final float value;
    public Float(float v) { value = v; }
    public Float(double v) { value = (float) v; }
    public static native int floatToIntBits(float f);
    public static native float intBitsToFloat(int i);
    public static native String toString(float f);
    public static native float parseFloat(String s) throws NumberFormatException;
    public static Float valueOf(String s) { return new Float(parseFloat(s)); }
    public static boolean isNaN(float f) { return f != f; }
    public static boolean isInfinite(float f) { return f == POSITIVE_INFINITY || f == NEGATIVE_INFINITY; }
    public boolean isNaN() { return value != value; }
    public float floatValue() { return value; }
    public double doubleValue() { return value; }
    public int intValue() { return (int) value; }
    public long longValue() { return (long) value; }
    public String toString() { return toString(value); }
    public int hashCode() { return floatToIntBits(value); }
    public boolean equals(Object o) { return o instanceof Float && floatToIntBits(((Float) o).value) == floatToIntBits(value); }
}
