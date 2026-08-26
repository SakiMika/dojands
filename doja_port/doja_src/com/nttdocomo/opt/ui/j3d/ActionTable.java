package com.nttdocomo.opt.ui.j3d;

/** MTRA holder. v64 keeps original bytes; model animation decoding is the next backend stage. */
public class ActionTable {
    private final byte[] data; private int actions=1;
    public ActionTable(byte[] bytes){if(bytes==null)throw new NullPointerException();data=bytes; if(bytes.length>=8&&bytes[0]=='M'&&bytes[1]=='T'){int be=((bytes[4]&255)<<8)|(bytes[5]&255);int le=(bytes[4]&255)|((bytes[5]&255)<<8);actions=(be>0&&be<1024)?be:((le>0&&le<1024)?le:1);}}
    public int getNumAction(){return actions;}
    public int getMaxFrame(int action){return 1;}
    byte[] _data(){return data;}
}
