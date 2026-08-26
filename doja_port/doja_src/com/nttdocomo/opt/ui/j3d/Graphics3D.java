package com.nttdocomo.opt.ui.j3d;

public interface Graphics3D {
    void enableLight(boolean enabled);
    void enableSemiTransparent(boolean enabled);
    void enableSphereMap(boolean enabled);
    void flush();
    void renderFigure(Figure figure);
    void renderPrimitives(PrimitiveArray array,int count);
    void renderPrimitives(PrimitiveArray array,int start,int count,int mode);
    void setAmbientLight(int value);
    void setClipRect3D(int x,int y,int width,int height);
    void setDirectionLight(Vector3D direction,int intensity);
    void setPerspective(int near,int far,int angle);
    void setPrimitiveTexture(int index);
    void setPrimitiveTextureArray(Texture texture);
    void setPrimitiveTextureArray(Texture[] textures);
    void setScreenCenter(int x,int y);
    void setViewTrans(AffineTrans transform);
}
