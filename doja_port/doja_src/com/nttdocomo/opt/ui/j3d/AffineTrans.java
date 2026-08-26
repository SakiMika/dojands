package com.nttdocomo.opt.ui.j3d;

/** 3x4 affine matrix. Rotation uses 12.12 fixed point; translation uses world units. */
public class AffineTrans {
    public int m00,m01,m02,m03,m10,m11,m12,m13,m20,m21,m22,m23;
    public AffineTrans(){ setIdentity(); }
    public AffineTrans(int a00,int a01,int a02,int a03,int a10,int a11,int a12,int a13,int a20,int a21,int a22,int a23){ setElement(a00,a01,a02,a03,a10,a11,a12,a13,a20,a21,a22,a23); }
    public void setIdentity(){m00=4096;m01=m02=m03=0;m10=0;m11=4096;m12=m13=0;m20=m21=0;m22=4096;m23=0;}
    public void setElement(int a00,int a01,int a02,int a03,int a10,int a11,int a12,int a13,int a20,int a21,int a22,int a23){m00=a00;m01=a01;m02=a02;m03=a03;m10=a10;m11=a11;m12=a12;m13=a13;m20=a20;m21=a21;m22=a22;m23=a23;}
    public void setRotateX(int a){int c=Math.cos(a),s=Math.sin(a);setElement(4096,0,0,0,0,c,-s,0,0,s,c,0);}
    public void setRotateY(int a){int c=Math.cos(a),s=Math.sin(a);setElement(c,0,s,0,0,4096,0,0,-s,0,c,0);}
    public void mul(AffineTrans b){ if(b==null)throw new NullPointerException(); mul(this,b); }
    public void mul(AffineTrans a, AffineTrans b){
        if(a==null||b==null)throw new NullPointerException();
        int n00=(int)(((long)a.m00*b.m00+(long)a.m01*b.m10+(long)a.m02*b.m20+2048)>>12);
        int n01=(int)(((long)a.m00*b.m01+(long)a.m01*b.m11+(long)a.m02*b.m21+2048)>>12);
        int n02=(int)(((long)a.m00*b.m02+(long)a.m01*b.m12+(long)a.m02*b.m22+2048)>>12);
        int n03=(int)(((long)a.m00*b.m03+(long)a.m01*b.m13+(long)a.m02*b.m23+2048)>>12)+a.m03;
        int n10=(int)(((long)a.m10*b.m00+(long)a.m11*b.m10+(long)a.m12*b.m20+2048)>>12);
        int n11=(int)(((long)a.m10*b.m01+(long)a.m11*b.m11+(long)a.m12*b.m21+2048)>>12);
        int n12=(int)(((long)a.m10*b.m02+(long)a.m11*b.m12+(long)a.m12*b.m22+2048)>>12);
        int n13=(int)(((long)a.m10*b.m03+(long)a.m11*b.m13+(long)a.m12*b.m23+2048)>>12)+a.m13;
        int n20=(int)(((long)a.m20*b.m00+(long)a.m21*b.m10+(long)a.m22*b.m20+2048)>>12);
        int n21=(int)(((long)a.m20*b.m01+(long)a.m21*b.m11+(long)a.m22*b.m21+2048)>>12);
        int n22=(int)(((long)a.m20*b.m02+(long)a.m21*b.m12+(long)a.m22*b.m22+2048)>>12);
        int n23=(int)(((long)a.m20*b.m03+(long)a.m21*b.m13+(long)a.m22*b.m23+2048)>>12)+a.m23;
        setElement(n00,n01,n02,n03,n10,n11,n12,n13,n20,n21,n22,n23);
    }
    public void transform(Vector3D src, Vector3D dst){
        if(src==null||dst==null)throw new NullPointerException(); int x=src.x,y=src.y,z=src.z;
        dst.x=(int)(((long)x*m00+(long)y*m01+(long)z*m02+2048)>>12)+m03;
        dst.y=(int)(((long)x*m10+(long)y*m11+(long)z*m12+2048)>>12)+m13;
        dst.z=(int)(((long)x*m20+(long)y*m21+(long)z*m22+2048)>>12)+m23;
    }
    /* v69: Mascot Capsule lookAt receives camera position + target point.
     * v68 accidentally normalized the target itself.  Monster Hunter uses
     * pos=(0,0,1024), look=(0,0,0), so v68 produced an all-zero basis and
     * every map primitive failed the near/far test. */
    private static final String LOOKAT_FIX = "J3D LOOKAT TARGET v69";
    public void lookAt(Vector3D pos, Vector3D look, Vector3D up){
        if(pos==null||look==null||up==null)throw new NullPointerException();

        /* Camera forward in the native renderer is +view-Z.  Build it from
         * target - position so the target lands at a positive camera depth. */
        Vector3D f=new Vector3D(look.x-pos.x,look.y-pos.y,look.z-pos.z);
        if(f.x==0&&f.y==0&&f.z==0) f.z=4096; else f.normalize();

        /* right = forward x requested-up; corrected-up = right x forward. */
        Vector3D r=new Vector3D(); r.cross(f,up);
        if(r.x==0&&r.y==0&&r.z==0){
            Vector3D fallback=(java.lang.Math.abs(f.y)<3072)
                ? new Vector3D(0,4096,0) : new Vector3D(4096,0,0);
            r.cross(f,fallback);
        }
        r.normalize();
        Vector3D u=new Vector3D(); u.cross(r,f); u.normalize();

        m00=r.x;m01=r.y;m02=r.z;m03=-(int)(((long)pos.x*r.x+(long)pos.y*r.y+(long)pos.z*r.z+2048)>>12);
        m10=u.x;m11=u.y;m12=u.z;m13=-(int)(((long)pos.x*u.x+(long)pos.y*u.y+(long)pos.z*u.z+2048)>>12);
        m20=f.x;m21=f.y;m22=f.z;m23=-(int)(((long)pos.x*f.x+(long)pos.y*f.y+(long)pos.z*f.z+2048)>>12);
    }
    public int[] _array(){return new int[]{m00,m01,m02,m03,m10,m11,m12,m13,m20,m21,m22,m23};}
}
