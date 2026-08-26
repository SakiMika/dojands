package nds.doja;

public final class NativeJ3D {
    private NativeJ3D() {}
    public static native void init();
    public static native void state(int centerX,int centerY,int clipX,int clipY,int clipW,int clipH,int near,int far,int angle,int ambient,int flags);
    public static native void view(int[] matrix12);
    public static native void light(int x,int y,int z,int intensity);
    public static native int uploadTexture(byte[] data, boolean transparent);
    public static native void bindTexture(int handle);
    public static native int primitives(int primitiveType,int[] vertices,int[] normals,int[] colors,int[] texcoords,int start,int count,int mode,int flags);
    public static native void figure(byte[] model,int pattern,int action,int frame);
    public static native void flush();
}
