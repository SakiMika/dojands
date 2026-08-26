package com.nttdocomo.opt.ui.j3d;

/** Mutable primitive buffers used by the legacy DoJa J3D API. */
public class PrimitiveArray {
    private final int type, capacity, flags;
    private final int[] vertices, normals, colors, texcoords;
    public PrimitiveArray(int primitiveType, int arraySize, int formatFlags){
        if(arraySize<0)throw new IllegalArgumentException(); type=primitiveType;capacity=arraySize;flags=formatFlags;
        vertices=new int[arraySize]; normals=new int[arraySize]; colors=new int[arraySize]; texcoords=new int[arraySize];
    }
    public int[] getVertexArray(){return vertices;}
    public int[] getNormalArray(){return normals;}
    public int[] getColorArray(){return colors;}
    public int[] getTextureCoordArray(){return texcoords;}
    public int _type(){return type;} public int _capacity(){return capacity;} public int _flags(){return flags;}
}
