package java.lang;
import java.io.InputStream;
import java.io.ByteArrayInputStream;
public final class Class {
    private long vmref;
    private Class() {}
    public native String getName();
    public static native Class forName(String name) throws ClassNotFoundException;
    public native Object newInstance() throws InstantiationException, IllegalAccessException;
    public native boolean isInstance(Object o);
    public native boolean isAssignableFrom(Class c);
    public native boolean isInterface();
    public native boolean isArray();
    private static native byte[] getResourceBytes(String name);
    public InputStream getResourceAsStream(String name) {
        if (name == null) return null;
        if (!name.startsWith("/")) {
            String n = getName();
            int i = n.lastIndexOf('.');
            if (i >= 0) name = n.substring(0, i + 1).replace('.', '/') + name;
        } else name = name.substring(1);
        byte[] b = getResourceBytes(name);
        return b == null ? null : new ByteArrayInputStream(b);
    }
    public String toString() { return (isInterface() ? "interface " : "class ") + getName(); }
}
