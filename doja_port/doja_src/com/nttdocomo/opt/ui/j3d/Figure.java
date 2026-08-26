package com.nttdocomo.opt.ui.j3d;

/** MBAC model holder. v64 exposes the original model bytes to the native backend. */
public class Figure {
    private final byte[] data; private Texture[] textures; private int pattern; private ActionTable action; private int actionIndex,frame;
    public Figure(byte[] bytes){if(bytes==null)throw new NullPointerException();data=bytes;}
    public void setTexture(Texture t){textures=t==null?null:new Texture[]{t};}
    public void setTexture(Texture[] t){textures=t;}
    public void setPattern(int p){pattern=p;}
    public void setPosture(ActionTable a,int act,int f){action=a;actionIndex=act;frame=f;}
    public byte[] _data(){return data;} public Texture[] _textures(){return textures;} public int _pattern(){return pattern;} public ActionTable _action(){return action;} public int _actionIndex(){return actionIndex;} public int _frame(){return frame;}
}
