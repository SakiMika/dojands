package com.nttdocomo.opt.ui.j3d;

public class Vector3D {
    public int x, y, z;
    public Vector3D() {}
    public Vector3D(int x, int y, int z) { this.x=x; this.y=y; this.z=z; }
    public void set(Vector3D v) { if(v==null) throw new NullPointerException(); x=v.x; y=v.y; z=v.z; }
    public void cross(Vector3D v) {
        if(v==null) throw new NullPointerException();
        int nx=(int)(((long)y*v.z-(long)z*v.y+2048)>>12);
        int ny=(int)(((long)z*v.x-(long)x*v.z+2048)>>12);
        int nz=(int)(((long)x*v.y-(long)y*v.x+2048)>>12);
        x=nx;y=ny;z=nz;
    }
    public void cross(Vector3D a, Vector3D b) {
        if(a==null||b==null) throw new NullPointerException();
        x=(int)(((long)a.y*b.z-(long)a.z*b.y+2048)>>12);
        y=(int)(((long)a.z*b.x-(long)a.x*b.z+2048)>>12);
        z=(int)(((long)a.x*b.y-(long)a.y*b.x+2048)>>12);
    }
    public int dot(Vector3D v) {
        if(v==null) throw new NullPointerException();
        return (int)(((long)x*v.x+(long)y*v.y+(long)z*v.z+2048)>>12);
    }
    public void normalize() {
        long ss=(long)x*x+(long)y*y+(long)z*z;
        if(ss<=0){x=y=z=0;return;}
        int len=(int)java.lang.Math.sqrt((double)ss);
        if(len==0)return;
        x=(int)(((long)x*4096)/len); y=(int)(((long)y*4096)/len); z=(int)(((long)z*4096)/len);
    }
}
