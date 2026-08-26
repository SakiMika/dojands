package com.nttdocomo.opt.ui.j3d;

public class Texture {
    private final byte[] data; private final boolean transparent; private int handle=-1;
    public Texture(byte[] bytes, boolean transparency){if(bytes==null)throw new NullPointerException();data=bytes;transparent=transparency;}
    public byte[] _data(){return data;} public boolean _transparent(){return transparent;}
    public int _handle(){ if(handle<0) handle=nds.doja.NativeJ3D.uploadTexture(data,transparent); return handle; }
}
