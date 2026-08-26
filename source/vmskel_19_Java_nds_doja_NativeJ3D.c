#include <nds.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <kni.h>
#include "standalone_game.h"

/* v129: route NativeJ3D diagnostics through the hidden LOG buffer instead of
 * writing directly to the sub-screen console. */
extern void dojaLogBufferAppend(const char *text, int len);
static void dojaDiagPrintf(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n >= (int)sizeof(buf)) n = (int)sizeof(buf) - 1;
    dojaLogBufferAppend(buf, n);
}
#define iprintf dojaDiagPrintf

/* v82: sampled by Java_nds_Key_scan() on the dedicated input-pump thread. */
extern volatile unsigned int dojaCachedHeldKeys;

#ifndef KNI_UNHAND
#define KNI_UNHAND(handle) (*(handle))
#endif

/* v64: NativeJ3D is a separate translation unit, so it needs its own local
 * raw-array helper.  The Video.c helper is static and cannot satisfy a link. */
static void* j3dRawArrayPtr(jarray arrayHandle, jsize offset) {
    BYTEARRAY barray = (BYTEARRAY)KNI_UNHAND(arrayHandle);
    if (barray == NULL) return NULL;
    return &barray->bdata[offset];
}

/* v64: native geometry bridge for legacy com.nttdocomo.opt.ui.j3d.
 * World-space vertices are transformed in ARM C and submitted to the DS geometry
 * engine. Figure/MBAC decoding is intentionally diagnostic in this first hardware build. */
static int j3dInit;
static int centerX=120,centerY=160,clipX=0,clipY=0,clipW=240,clipH=320;
static int zNear=1,zFar=4096,focal=512,ambient=4096,stateFlags;
static int viewM[12]={4096,0,0,0,0,4096,0,0,0,0,4096,0};
static int currentTexture=-1;
static unsigned int frameNo, primitiveCalls, primitiveCount, figureCalls;
static int play165LastPrimitiveFaces;
static unsigned int textureCalls;
static int figureWarned, textureWarned, primitiveZeroWarned, xyDiagWarned, probeWarned;
static int isolateWarned, modeRepairWarned;
static int lastScrMinX, lastScrMaxX, lastScrMinY, lastScrMaxY, lastDepMin, lastDepMax;
static int lastOffReject, lastCross, lastHuge, lastDegenerate, lastPrimType, lastPrimCount, lastPrimVlen;
static int lastSafeDraw, lastVertexMarks, lastP0[9], lastP0Valid;
static int lastFigureLen, lastFigurePattern, lastFigureAction, lastFigureFrame;
static int lastTextureLen, lastTextureTransparent;
static int lastTexBound=-1,lastTexCoords,lastTexturedGiant,lastTexW,lastTexH;
static int lastUV[8],lastUVN,lastUvFallback,lastUvDegenerate;
#define J3D_TEX_META 64
static unsigned short texWidthById[J3D_TEX_META],texHeightById[J3D_TEX_META];
/* Actual GX dimensions can differ from the logical/source texture dimensions
 * after the 256->128 low-VRAM fallback. Keep both so UVs can be rescaled. */
static unsigned short texSourceWidthById[J3D_TEX_META],texSourceHeightById[J3D_TEX_META];
static unsigned short texPixelMinById[J3D_TEX_META],texPixelMaxById[J3D_TEX_META];
/* v129: diagnostic showroom uses direct-color textures.  v88/v89 proved the
 * indexed BMP decode and UVs are basically correct, but the live palette path
 * can blink between valid color and white.  Expand each 8-bit BMP through its
 * palette once at upload time and store it as 16-bit RGBA texture data.  The
 * showroom then has no palette dependency at draw time. */
static unsigned char texDirectById[J3D_TEX_META];
static unsigned long tex90StableBinds,tex90DirectUploads,tex90DirectMisses;
static int tex90LastStableHandle=-999;
static u16 bmpDirectScratch[256*256];

/* v129 diagnostic texture lockdown.
 * v88-v92 proved geometry + UV decoding, direct RGBA upload, cache flushing,
 * palette removal and Figure-handle pinning independently.  The remaining
 * white/color blink therefore has to be caused by live game texture traffic
 * mutating the GX texture allocator/state after the showroom captured a
 * Figure.  Keep a RAM copy of the last successfully uploaded direct texture,
 * clone it into one dedicated showroom texture when a textured Figure is
 * captured, then suppress subsequent game glTexImage2D/glBindTexture calls.
 * This is intentionally a diagnostic showroom mode, not the final scene path. */
static int tex_size_enum(int n);
static u16 show93LastUploadPixels[256*256];
static int show93LastUploadHandle=-1,show93LastUploadW,show93LastUploadH;
static int show93SnapshotHandle=-1;
static int show93TextureLock;
static int show93FakeHandle=1000;
static unsigned long show93SuppressedUploads,show93SuppressedBinds,show93Snapshots;
/* v129: prove whether the white blink originates in the captured texture bytes
 * or later in GX sampling/UV state. Keep a CPU fingerprint of the decoded RGBA
 * upload and draw the exact same snapshot texture as a small full-UV probe quad. */
static unsigned long show94RamHash;
static unsigned int show94RamNonWhite,show94RamNonZero,show94RamPixels;
static u16 show94RamFirst,show94RamMid,show94RamLast;
static int show94ProbeLogged;
static int show95WhiteHandle=-1;
static u16 show95WhitePixels[8*8];

/* v129: small rolling cache for full-resolution indexed BMP uploads. */
#define PLAY156_TEX_CACHE 3
static unsigned long play120TexHash[PLAY156_TEX_CACHE];
static unsigned short play120TexW[PLAY156_TEX_CACHE],play120TexH[PLAY156_TEX_CACHE];
static unsigned short play120TexFirst[PLAY156_TEX_CACHE],play120TexMid[PLAY156_TEX_CACHE],play120TexLast[PLAY156_TEX_CACHE];
static unsigned char play120TexTransparent[PLAY156_TEX_CACHE];
static int play120TexHandle[PLAY156_TEX_CACHE]={-1,-1,-1};
static int play120TexClock;
static int play120_find_cached_texture(unsigned long hh,int tw,int th,int transparent,u16 first,u16 mid,u16 last){
    int i;
    for(i=0;i<PLAY156_TEX_CACHE;i++){
        int h=play120TexHandle[i];
        if(h<0)continue;
        if(play120TexHash[i]==hh && play120TexW[i]==(unsigned short)tw && play120TexH[i]==(unsigned short)th &&
           play120TexTransparent[i]==(unsigned char)(transparent?1:0) &&
           play120TexFirst[i]==first && play120TexMid[i]==mid && play120TexLast[i]==last)return h;
    }
    return -1;
}
static void play120_store_cached_texture(unsigned long hh,int tw,int th,int transparent,u16 first,u16 mid,u16 last,int handle){
    int i,slot=-1;
    for(i=0;i<PLAY156_TEX_CACHE;i++)if(play120TexHandle[i]<0){slot=i;break;}
    if(slot<0){
        int oldHandle;
        slot=(play120TexClock++)%PLAY156_TEX_CACHE;
        oldHandle=play120TexHandle[slot];
        /* v129 hotfix: the old cache entry used to be overwritten without
         * releasing its GX allocation.  That leaked texture VRAM until the
         * next 256x256 upload failed even though the Java texture was gone. */
        if(oldHandle>=0 && oldHandle!=handle){
            glDeleteTextures(1,&oldHandle);
            if(oldHandle<J3D_TEX_META){
                texWidthById[oldHandle]=texHeightById[oldHandle]=0;
                texSourceWidthById[oldHandle]=texSourceHeightById[oldHandle]=0;
                texPixelMinById[oldHandle]=texPixelMaxById[oldHandle]=0;
                texDirectById[oldHandle]=0;
            }
        }
    }
    play120TexHash[slot]=hh;play120TexW[slot]=(unsigned short)tw;play120TexH[slot]=(unsigned short)th;
    play120TexTransparent[slot]=(unsigned char)(transparent?1:0);
    play120TexFirst[slot]=first;play120TexMid[slot]=mid;play120TexLast[slot]=last;
    play120TexHandle[slot]=handle;
}
static void play121_purge_texture_cache(void){
    int i;
    for(i=0;i<PLAY156_TEX_CACHE;i++){
        if(play120TexHandle[i]>=0){
            int h=play120TexHandle[i];
            glDeleteTextures(1,&h);
            if(h<J3D_TEX_META){
                texWidthById[h]=texHeightById[h]=0;
                texSourceWidthById[h]=texSourceHeightById[h]=0;
                texPixelMinById[h]=texPixelMaxById[h]=0;
                texDirectById[h]=0;
            }
        }
        play120TexHandle[i]=-1;
        play120TexHash[i]=0;
        play120TexW[i]=play120TexH[i]=0;
        play120TexFirst[i]=play120TexMid[i]=play120TexLast[i]=0;
        play120TexTransparent[i]=0;
    }
    currentTexture=-1;
    lastTexBound=-1;
}
static int play121_scale_tex_u(int h,int u){
    if(h>=0 && h<J3D_TEX_META && texWidthById[h] && texSourceWidthById[h] &&
       texWidthById[h]!=texSourceWidthById[h])
        return (int)(((long)u*(long)texWidthById[h])/(long)texSourceWidthById[h]);
    return u;
}
static int play121_scale_tex_v(int h,int v){
    if(h>=0 && h<J3D_TEX_META && texHeightById[h] && texSourceHeightById[h] &&
       texHeightById[h]!=texSourceHeightById[h])
        return (int)(((long)v*(long)texHeightById[h])/(long)texSourceHeightById[h]);
    return v;
}

/* v129 gameplay renderer: showroom diagnostics remain in source for reference,
 * but the active path renders game PrimitiveArray/Figure calls in the game camera. */
static int play96FrameDirty;
static unsigned int play96FramePrimCalls,play96FramePrimFaces,play96FrameFigCalls,play96FrameFigFaces;
/* v129: NativeJ3D is process-global but DoJa Graphics3D state is per Graphics.
 * Trace state/view restores and rejection reasons so gameplay context leakage is
 * visible immediately instead of masquerading as bad MBAC geometry. */
static unsigned int play98StateCalls,play98ViewCalls,play98PrimDiagCalls,play98FigDiagCalls;
static unsigned int play126SideRejectDiag;
/* v142: persistent Figure placement diagnostics.  v141 referenced these
 * counters/state values but never declared them, causing the ARM9 build to
 * fail before ROM generation. Keep them file-global because both the Figure
 * renderer and flush summary use the same state. */
static unsigned long play142FigMoveCount;
static int play142LastFigMoveX,play142LastFigMoveY,play142LastFigMoveFaces;
static int play142LastFigDraw,play142LastFigProj,play142LastFigValid,play142LastFigActive;
static int play142LastFigBoxL,play142LastFigBoxR,play142LastFigBoxT,play142LastFigBoxB;
/* v143: routing is solved; Figure vertices currently report valid=0/proj=0.
 * Persist camera-Z and depth-recovery state so flush can show the actual failure. */
static long play143LastFigCamMinZ,play143LastFigCamMaxZ,play143LastFigCamCX,play143LastFigCamCY,play143LastFigCamCZ;
static int play143LastFigDepthShift,play143LastFigDepthFaces,play143LastFigDepthProj;
static unsigned long play143FigDepthCount;
/* v144: persist every camera-Z recovery attempt, including rejected ones.
 * v143 never entered the draw path because its preflight span guard rejected the
 * real Figure (camZ ~36k while near/far is 128..10240). */
static long play144LastSpanX,play144LastSpanY,play144LastSpanZ,play144LastTargetDepth,play144LastDepthShift;
static int play144LastTryProj,play144LastTryBoxL,play144LastTryBoxR,play144LastTryBoxT,play144LastTryBoxB,play144LastTryReason;
static unsigned long play144DepthTryCount;
static unsigned long play145CamFixCount;
static int play145LastCamFixReason,play145LastCamFixProj;
static int play145LastCamFixBoxL,play145LastCamFixBoxR,play145LastCamFixBoxT,play145LastCamFixBoxB;
static long play145LastCamFixX,play145LastCamFixY,play145LastCamFixZ;
static int play98LastCX=-9999,play98LastCY=-9999,play98LastNear=-9999,play98LastFar=-9999;
static int show95_ensure_white_texture(void);
static void show95_bind_white_texture(void);

static int show93_make_snapshot(int sourceHandle){
    int snap=-1,total,param=TEXGEN_OFF|GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T;
    if(show93TextureLock && show93SnapshotHandle>=0)return show93SnapshotHandle;
    if(sourceHandle<0 || sourceHandle!=show93LastUploadHandle ||
       show93LastUploadW<=0 || show93LastUploadH<=0)return -1;
    total=show93LastUploadW*show93LastUploadH;
    if(!glGenTextures(1,&snap))return -1;
    glBindTexture(0,snap);
    DC_FlushRange(show93LastUploadPixels,total*sizeof(u16));
    if(!glTexImage2D(0,0,GL_RGBA,tex_size_enum(show93LastUploadW),tex_size_enum(show93LastUploadH),0,param,show93LastUploadPixels)){
        glDeleteTextures(1,&snap);return -1;
    }
    glEnable(GL_TEXTURE_2D);
    show93SnapshotHandle=snap;show93TextureLock=1;show93Snapshots++;
    if(snap>=0 && snap<J3D_TEX_META){
        texWidthById[snap]=(unsigned short)show93LastUploadW;
        texHeightById[snap]=(unsigned short)show93LastUploadH;
        texSourceWidthById[snap]=(unsigned short)show93LastUploadW;
        texSourceHeightById[snap]=(unsigned short)show93LastUploadH;
        texDirectById[snap]=1;
    }
    iprintf("PLAY169 SNAP src=%d -> snap=%d %dx%d LOCK=1\n",sourceHandle,snap,show93LastUploadW,show93LastUploadH);
    return snap;
}


/* v129 SHOWROOM MODE ---------------------------------------------------------
 * Before attempting the full scene renderer, capture PrimitiveArray fallback meshes and, more importantly, decode Figure/MBAC
 * payloads into a standalone rotating model browser.
 * This deliberately ignores the game's camera, texture coordinates and scene
 * composition.  Its only job is to answer one question: did we decode the raw
 * model vertices / face grouping correctly?  Figure data is rendered in bind pose first; animation and textures stay disabled
 * until geometry decoding is confirmed. */
#define SHOW90_MAX_FACES 1536
#define SHOW90_MAX_VERTS (SHOW90_MAX_FACES * 4)
#define SHOW90_MAX_MODELS 8

typedef struct {
    int valid;
    int type, faces, rawFaces, verts, mode, solid;
    int minX,maxX,minY,maxY,minZ,maxZ;
    unsigned int signature;
    unsigned int captureAt;
    int triTotal;
    int textureHandle;
    int texturedFaces;
    s16 xyz[SHOW90_MAX_VERTS * 3];
    s16 uv[SHOW90_MAX_FACES * 3 * 2];
    unsigned char texFace[SHOW90_MAX_FACES];
    unsigned int patternMask[SHOW90_MAX_FACES]; /* v129: Figure.setPattern 32-bit appearance mask */
} Show90Model;

static Show90Model show90Models[SHOW90_MAX_MODELS];
static int show90ModelCount;
static int show90ModelIndex;
static int show90CandidateXYZ[SHOW90_MAX_VERTS * 3];
static int show90CandidateUV[SHOW90_MAX_FACES * 3 * 2];
static unsigned char show90CandidateTexFace[SHOW90_MAX_FACES];
static unsigned int show90CandidatePattern[SHOW90_MAX_FACES];
static unsigned int show90CallDiagCount;
static unsigned int show90Dropped;
static int show90Warned;
static double show90Yaw=0.20;
static double show90Pitch=0.48;
static int show90ControlWarned;
static int show90LastHeld=-1;
static unsigned int show90PrevHeld;
static unsigned int show90NavEvents;
/* v129: pin the first valid Figure texture handle to a captured model.
 * v91 rewrote textureHandle every time the same MBAC Figure was rendered.
 * Monster Hunter changes currentTexture between repeated Figure calls, so the
 * showroom could alternate between the correct texture and a white/other one. */
static int show93StoreWasNew;
static unsigned long show93TexturePins,show93TextureHoldIgnores,show93TextureLateAdopts;

static Show90Model* show90_current(void){
    if(show90ModelCount<=0)return NULL;
    if(show90ModelIndex<0)show90ModelIndex=0;
    if(show90ModelIndex>=show90ModelCount)show90ModelIndex=show90ModelCount-1;
    return &show90Models[show90ModelIndex];
}

static unsigned int show90_signature(const int *xyz,int verts,int type,int rawFaces,
    int minx,int maxx,int miny,int maxy,int minz,int maxz){
    unsigned int h=2166136261u;
    int i,n=verts*3;
#define SHOW90_HASH(v) do{ h^=(unsigned int)(v); h*=16777619u; }while(0)
    SHOW90_HASH(type); SHOW90_HASH(rawFaces);
    SHOW90_HASH(minx);SHOW90_HASH(maxx);SHOW90_HASH(miny);SHOW90_HASH(maxy);SHOW90_HASH(minz);SHOW90_HASH(maxz);
    for(i=0;i<n && i<96;i+=3){ SHOW90_HASH(xyz[i]);SHOW90_HASH(xyz[i+1]);SHOW90_HASH(xyz[i+2]); }
    if(n>96){
        int b=n-48; if(b<0)b=0;
        for(i=b;i<n;i+=3){ SHOW90_HASH(xyz[i]);SHOW90_HASH(xyz[i+1]);SHOW90_HASH(xyz[i+2]); }
    }
#undef SHOW90_HASH
    return h;
}

static int show90_find_duplicate(unsigned int sig,int type,int rawFaces,
    int minx,int maxx,int miny,int maxy,int minz,int maxz){
    int i;
    for(i=0;i<show90ModelCount;i++){
        Show90Model *m=&show90Models[i];
        if(m->valid && m->signature==sig && m->type==type && m->rawFaces==rawFaces &&
           m->minX==minx && m->maxX==maxx && m->minY==miny && m->maxY==maxy &&
           m->minZ==minz && m->maxZ==maxz)return i;
    }
    return -1;
}

static int show90_store_model(const int *xyz,int type,int faces,int rawFaces,int mode,
    int minx,int maxx,int miny,int maxy,int minz,int maxz,unsigned int callNo){
    int spanx=maxx-minx,spany=maxy-miny,spanz=maxz-minz,maxspan=spanx,minspan=spanx;
    int solid,verts=faces*type,i,slot;
    unsigned int sig;
    if(spany>maxspan)maxspan=spany;if(spanz>maxspan)maxspan=spanz;
    if(spany<minspan)minspan=spany;if(spanz<minspan)minspan=spanz;
    if(minspan<0)minspan=0;
    solid=(maxspan>0 && (long)minspan*32L >= (long)maxspan);
    sig=show90_signature(xyz,verts,type,rawFaces,minx,maxx,miny,maxy,minz,maxz);
    {
        int dup=show90_find_duplicate(sig,type,rawFaces,minx,maxx,miny,maxy,minz,maxz);
        if(dup>=0){show93StoreWasNew=0;return dup;}
    }
    show93StoreWasNew=1;

    if(show90ModelCount<SHOW90_MAX_MODELS){
        slot=show90ModelCount++;
    }else{
        /* Keep the browser useful when the scene emits many tiny planes: replace
         * the weakest stored candidate only when a richer/solid batch arrives. */
        int weakest=0;
        long weakScore=(show90Models[0].solid?100000000L:0L)+(long)show90Models[0].rawFaces*1000L;
        long newScore=(solid?100000000L:0L)+(long)rawFaces*1000L;
        for(i=1;i<SHOW90_MAX_MODELS;i++){
            long sc=(show90Models[i].solid?100000000L:0L)+(long)show90Models[i].rawFaces*1000L;
            if(sc<weakScore){weakScore=sc;weakest=i;}
        }
        if(newScore<=weakScore){show90Dropped++;show93StoreWasNew=0;return -1;}
        slot=weakest;
    }

    {
        Show90Model *m=&show90Models[slot];
        memset(m,0,sizeof(*m));
        m->valid=1;m->type=type;m->faces=faces;m->rawFaces=rawFaces;m->verts=verts;m->mode=mode;m->solid=solid;
        m->minX=minx;m->maxX=maxx;m->minY=miny;m->maxY=maxy;m->minZ=minz;m->maxZ=maxz;
        m->signature=sig;m->captureAt=callNo;
        for(i=0;i<verts*3;i++){int q=xyz[i];if(q<-32768)q=-32768;if(q>32767)q=32767;m->xyz[i]=(s16)q;}
        iprintf("PLAY169 ADD idx=%d/%d raw=%d kept=%d t=%d solid=%d mode=%d call=%lu\n",
            slot+1,show90ModelCount,rawFaces,faces,type,solid,mode,(unsigned long)callNo);
        iprintf("PLAY169 BBOX idx=%d x=%d..%d y=%d..%d z=%d..%d span=%d,%d,%d\n",
            slot+1,minx,maxx,miny,maxy,minz,maxz,spanx,spany,spanz);
    }
    return slot;
}

static void show90_update_controls(void){
    unsigned int held,pressed,rawHeld;
    u16 raw;
    const double step=0.055;
    held=dojaCachedHeldKeys & (KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT|KEY_START|KEY_L|KEY_R);
    pressed=held & ~show90PrevHeld;
    show90PrevHeld=held;
    raw=REG_KEYINPUT;
    rawHeld=((unsigned int)(~raw)) & (KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT|KEY_START|KEY_L|KEY_R);

    if(held & KEY_LEFT)  show90Yaw -= step;
    if(held & KEY_RIGHT) show90Yaw += step;
    if(held & KEY_UP)    show90Pitch -= step;
    if(held & KEY_DOWN)  show90Pitch += step;
    if(show90Pitch < -1.45) show90Pitch=-1.45;
    if(show90Pitch >  1.45) show90Pitch= 1.45;
    if(show90Yaw >  6.28318530717958647692) show90Yaw -= 6.28318530717958647692;
    if(show90Yaw < -6.28318530717958647692) show90Yaw += 6.28318530717958647692;
    if(pressed & KEY_START){ show90Yaw=0.20; show90Pitch=0.48; }

    if(show90ModelCount>0){
        if(pressed & KEY_R){
            show90ModelIndex=(show90ModelIndex+1)%show90ModelCount;show90NavEvents++;
            iprintf("PLAY169 NAV R -> %d/%d raw=%d solid=%d\n",show90ModelIndex+1,show90ModelCount,
                show90Models[show90ModelIndex].rawFaces,show90Models[show90ModelIndex].solid);
        }
        if(pressed & KEY_L){
            show90ModelIndex=(show90ModelIndex+show90ModelCount-1)%show90ModelCount;show90NavEvents++;
            iprintf("PLAY169 NAV L -> %d/%d raw=%d solid=%d\n",show90ModelIndex+1,show90ModelCount,
                show90Models[show90ModelIndex].rawFaces,show90Models[show90ModelIndex].solid);
        }
    }

    if(!show90ControlWarned){
        show90ControlWarned=1;
        iprintf("PLAY169 CTRL: L/R Figure browser, D-PAD rotate, START reset\n");
    }
    if((int)held != show90LastHeld){
        show90LastHeld=(int)held;
        iprintf("PLAY169 KEY held=%03X raw=%03X reg=%04X idx=%d/%d yaw=%d pitch=%d\n",
            held,rawHeld,(unsigned int)raw,show90ModelCount?show90ModelIndex+1:0,show90ModelCount,
            (int)(show90Yaw*1000.0),(int)(show90Pitch*1000.0));
    }
}

/* v129: legacy Mascot Capsule textures used by Monster Hunter are ordinary
 * uncompressed 8-bit BMP payloads (for example 256x256 map sheets and
 * 256x240 effect sheets).  Decode one payload at a time into reusable ARM9
 * scratch memory, then let libnds copy it into texture VRAM. */
static unsigned char bmpTexScratch[256*256];
static u16 bmpPalScratch[256];

static unsigned int rd16le(const unsigned char *p){return (unsigned int)p[0]|((unsigned int)p[1]<<8);}
static unsigned int rd32le(const unsigned char *p){return rd16le(p)|(rd16le(p+2)<<16);}
static int rd32sle(const unsigned char *p){return (int)rd32le(p);}
static int tex_pow2(int n){int v=8;while(v<n && v<256)v<<=1;return v;}
static int tex_size_enum(int n){
    switch(n){
        case 8:return TEXTURE_SIZE_8; case 16:return TEXTURE_SIZE_16;
        case 32:return TEXTURE_SIZE_32; case 64:return TEXTURE_SIZE_64;
        case 128:return TEXTURE_SIZE_128; default:return TEXTURE_SIZE_256;
    }
}

/* v129: Monster Hunter supplies uncompressed 8-bit indexed BMPs. Keep them
 * indexed on the DS instead of expanding them to 16-bit RGBA. A 256x256
 * GL_RGB256 texture is 64 KiB (plus a 512-byte palette), so the original
 * resolution fits comfortably in the B+D texture banks and no 128x128
 * emergency rescale is needed. libnds copies the linear texture buffer to
 * VRAM; do not pre-swizzle it. */
static int play125_upload_indexed_texture(int tw,int th,int transparent){
    int texName=-1,palWidth=-1;
    int param=TEXGEN_OFF|GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T;
    if(transparent)param|=GL_TEXTURE_COLOR0_TRANSPARENT;
    if(!glGenTextures(1,&texName))return -1;
    glBindTexture(0,texName);
    DC_FlushRange(bmpTexScratch,(unsigned int)(tw*th));
    if(!glTexImage2D(0,0,GL_RGB256,tex_size_enum(tw),tex_size_enum(th),0,param,bmpTexScratch)){
        glDeleteTextures(1,&texName);
        return -1;
    }
    DC_FlushRange(bmpPalScratch,sizeof(bmpPalScratch));
    glColorTableEXT(0,0,256,0,0,bmpPalScratch);
    glGetColorTableParameterEXT(0,GL_COLOR_TABLE_WIDTH_EXT,&palWidth);
    if(palWidth<256){
        glDeleteTextures(1,&texName);
        return -1;
    }
    glEnable(GL_TEXTURE_2D);
    return texName;
}

static int cropY(void){ int h=DOJA_LOGICAL_HEIGHT; return h>192 ? (h-192)/2 : 0; }
static int cropX(void){ int w=DOJA_LOGICAL_WIDTH; return w>256 ? (w-256)/2 : 0; }
static int clampi(int v,int a,int b){return v<a?a:(v>b?b:v);}

static void j3d_setup_hw(void){
    if(j3dInit)return;
    /* v129: keep BG3 visible under the hardware 3D layer. Transparent clear pixels
     * display.  Keep the legacy BG3 framebuffer available until the first
     * PrimitiveArray arrives; the debug isolation pass then disables BG3. */
    videoSetMode(MODE_5_3D | DISPLAY_BG3_ACTIVE);
    vramSetBankB(VRAM_B_TEXTURE);
    vramSetBankD(VRAM_D_TEXTURE);
    vramSetBankE(VRAM_E_TEX_PALETTE);
    glInit();
    glEnable(GL_BLEND);
    glEnable(GL_ANTIALIAS);
    glClearColor(0,0,4,0); /* v129: transparent clear; show gameplay BG3 where no 3D polygon */
    glClearDepth(GL_MAX_DEPTH);
    glViewport(0,0,255,191);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(1));
    REG_BG0CNT = (REG_BG0CNT & ~3) | 0;
    REG_BG3CNT = (REG_BG3CNT & ~3) | 3;
    j3dInit=1;
    iprintf("J3D HW99: disp=%08lX bg0=%04X bg3=%04X crop=%d,%d\n",
        (unsigned long)REG_DISPCNT,(unsigned int)REG_BG0CNT,(unsigned int)REG_BG3CNT,
        cropX(),cropY());
}

/* v72 diagnostic isolation.  Once Monster Hunter starts submitting the 3D
 * map, remove BG3 from the main display entirely.  The libnds console already
 * lives on the sub display, so the top/main LCD becomes a pure 3D target.
 * Reassert MODE_5_3D at every J3D frame because legacy Video.initVideo() used
 * to overwrite REG_DISPCNT with MODE_5_2D. */
static void j3d_isolate_main_3d(void){
    unsigned long before=(unsigned long)REG_DISPCNT;
    videoSetMode(MODE_5_3D | DISPLAY_BG3_ACTIVE);
    REG_BG0CNT = (REG_BG0CNT & ~3) | 0;
    REG_BG3CNT = (REG_BG3CNT & ~3) | 3;
    if(!isolateWarned){
        isolateWarned=1;
        iprintf("J3D SCENE99: main=3D only sub=console old=%08lX new=%08lX\n",
            before,(unsigned long)REG_DISPCNT);
    } else if(before != (unsigned long)REG_DISPCNT && !modeRepairWarned){
        modeRepairWarned=1;
        iprintf("J3D REPAIR99: disp %08lX -> %08lX\n",
            before,(unsigned long)REG_DISPCNT);
    }
}

KNIEXPORT KNI_RETURNTYPE_VOID Java_nds_doja_NativeJ3D_init(){j3d_setup_hw();KNI_ReturnVoid();}

KNIEXPORT KNI_RETURNTYPE_VOID Java_nds_doja_NativeJ3D_state(){
    centerX=KNI_GetParameterAsInt(1); centerY=KNI_GetParameterAsInt(2);
    clipX=KNI_GetParameterAsInt(3); clipY=KNI_GetParameterAsInt(4);
    clipW=KNI_GetParameterAsInt(5); clipH=KNI_GetParameterAsInt(6);
    zNear=KNI_GetParameterAsInt(7); zFar=KNI_GetParameterAsInt(8); focal=KNI_GetParameterAsInt(9);
    ambient=KNI_GetParameterAsInt(10); stateFlags=KNI_GetParameterAsInt(11);
    play98StateCalls++;
    if(play98StateCalls<=12 || centerX!=play98LastCX || centerY!=play98LastCY || zNear!=play98LastNear || zFar!=play98LastFar){
        iprintf("PLAY169 STATE#%lu c=%d,%d clip=%d,%d,%d,%d z=%d..%d f=%d flags=%d\n",
            (unsigned long)play98StateCalls,centerX,centerY,clipX,clipY,clipW,clipH,zNear,zFar,focal,stateFlags);
        play98LastCX=centerX;play98LastCY=centerY;play98LastNear=zNear;play98LastFar=zFar;
    }
    j3d_setup_hw(); KNI_ReturnVoid();
}

KNIEXPORT KNI_RETURNTYPE_VOID Java_nds_doja_NativeJ3D_view(){
    KNI_StartHandles(1); KNI_DeclareHandle(a); KNI_GetParameterAsObject(1,a);
    if(!KNI_IsNullHandle(a) && KNI_GetArrayLength(a)>=12){
        int *p=(int*)j3dRawArrayPtr(a,0); memcpy(viewM,p,48);play98ViewCalls++;
        if(play98ViewCalls<=12)iprintf("PLAY169 VIEW#%lu T=%d,%d,%d R0=%d,%d,%d R2=%d,%d,%d\n",
            (unsigned long)play98ViewCalls,viewM[3],viewM[7],viewM[11],viewM[0],viewM[1],viewM[2],viewM[8],viewM[9],viewM[10]);
    }
    KNI_EndHandles(); KNI_ReturnVoid();
}

KNIEXPORT KNI_RETURNTYPE_VOID Java_nds_doja_NativeJ3D_light(){
    int x=KNI_GetParameterAsInt(1),y=KNI_GetParameterAsInt(2),z=KNI_GetParameterAsInt(3),i=KNI_GetParameterAsInt(4);
    j3d_setup_hw();
    glLight(0,RGB15(clampi(i>>7,0,31),clampi(i>>7,0,31),clampi(i>>7,0,31)),clampi(x>>3,-512,511),clampi(y>>3,-512,511),clampi(z>>3,-512,511));
    KNI_ReturnVoid();
}

KNIEXPORT KNI_RETURNTYPE_INT Java_nds_doja_NativeJ3D_uploadTexture(){
    int transparent = KNI_GetParameterAsBoolean(2) ? 1 : 0;
    int result=-1;
    KNI_StartHandles(1);
    KNI_DeclareHandle(data);
    KNI_GetParameterAsObject(1, data);
    j3d_setup_hw();
    if(0 && show93TextureLock){
        show93SuppressedUploads++;
        result=show93FakeHandle++;
        if(show93SuppressedUploads<=4 || (show93SuppressedUploads&255)==0)
            iprintf("PLAY169 TEXLOCK suppress upload n=%lu fake=%d snap=%d\n",
                (unsigned long)show93SuppressedUploads,result,show93SnapshotHandle);
        goto uploadTexture_done;
    }
    if(!KNI_IsNullHandle(data)){
        int len=KNI_GetArrayLength(data);
        unsigned char *b=(unsigned char*)j3dRawArrayPtr(data,0);
        textureCalls++; lastTextureLen=len; lastTextureTransparent=transparent;
        if(!textureWarned){
            textureWarned=1;
            iprintf("J3D TEX113 len=%d tr=%d\n",len,transparent);
            if(b && len>=8) iprintf("TEX HDR %02X %02X %02X %02X %02X %02X %02X %02X\n",
                b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7]);
        }
        if(b && len>=54 && b[0]=='B' && b[1]=='M'){
            unsigned int pixelOff=rd32le(b+10), dib=rd32le(b+14);
            int w=rd32sle(b+18), hs=rd32sle(b+22), h=hs<0?-hs:hs;
            unsigned int planes=rd16le(b+26), bits=rd16le(b+28), comp=rd32le(b+30);
            unsigned int colorsUsed=(len>=50)?rd32le(b+46):0;
            int tw=tex_pow2(w),th=tex_pow2(h),rowStride=((w+3)&~3);
            unsigned int palStart=14+dib, inferredPal=0, palCount, i;
            if(pixelOff>palStart)inferredPal=(pixelOff-palStart)/4;
            palCount=colorsUsed?colorsUsed:inferredPal; if(palCount>256)palCount=256;
            if(w>0 && h>0 && w<=256 && h<=256 && tw>=w && th>=h &&
               planes==1 && bits==8 && comp==0 && pixelOff<(unsigned int)len &&
               pixelOff+(unsigned int)(rowStride*h)<=(unsigned int)len &&
               palStart+(palCount*4)<=(unsigned int)len){
                int y,texName=-1,param=TEXGEN_OFF|GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T;
                unsigned int pi,pixMin=255,pixMax=0,total=(unsigned int)(tw*th),nw=0,nz=0;
                unsigned long hh=2166136261UL;
                memset(bmpTexScratch,0,(unsigned int)(tw*th));
                memset(bmpPalScratch,0,sizeof(bmpPalScratch));
                memset(bmpDirectScratch,0,total*sizeof(u16));
                for(i=0;i<palCount;i++){
                    unsigned char bb=b[palStart+i*4+0],gg=b[palStart+i*4+1],rr=b[palStart+i*4+2];
                    bmpPalScratch[i]=RGB15(rr>>3,gg>>3,bb>>3);
                }
                for(y=0;y<h;y++){
                    int srcY=hs>0?(h-1-y):y;
                    memcpy(bmpTexScratch+y*tw,b+pixelOff+srcY*rowStride,w);
                }
                for(pi=0;pi<total;pi++){
                    unsigned int idx=bmpTexScratch[pi];
                    u16 c=(idx<256)?bmpPalScratch[idx]:0;
                    if(idx<pixMin)pixMin=idx;if(idx>pixMax)pixMax=idx;
                    /* Direct 16-bit RGBA eliminates palette VRAM from the
                     * showroom path.  bit15 is the per-texel alpha bit. */
                    bmpDirectScratch[pi]=(transparent && idx==0)?0:(u16)(c|BIT(15));
                }
                {
                    hh=2166136261UL;nw=0;nz=0;
                    for(pi=0;pi<total;pi++){
                        u16 cc=bmpDirectScratch[pi];
                        hh ^= (unsigned long)cc; hh *= 16777619UL;
                        if(cc)nz++;
                        if((cc & 0x7FFFu) != 0x7FFFu)nw++;
                    }
                    show94RamHash=hh;show94RamNonWhite=nw;show94RamNonZero=nz;show94RamPixels=total;
                    show94RamFirst=total?bmpDirectScratch[0]:0;
                    show94RamMid=total?bmpDirectScratch[total/2]:0;
                    show94RamLast=total?bmpDirectScratch[total-1]:0;
                    iprintf("PLAY169 RAM hash=%08lX px=%u nonwhite=%u nonzero=%u s=%04X/%04X/%04X\n",
                        hh,total,nw,nz,(unsigned)show94RamFirst,(unsigned)show94RamMid,(unsigned)show94RamLast);
                }
                    texName=play120_find_cached_texture(hh,tw,th,transparent,show94RamFirst,show94RamMid,show94RamLast);
                    if(texName>=0){
                        result=texName; lastTexW=tw; lastTexH=th;
                        if(texName>=0 && texName<J3D_TEX_META){
                            texWidthById[texName]=(unsigned short)tw;texHeightById[texName]=(unsigned short)th;
                            texSourceWidthById[texName]=(unsigned short)tw;texSourceHeightById[texName]=(unsigned short)th;
                            texPixelMinById[texName]=(unsigned short)pixMin;texPixelMaxById[texName]=(unsigned short)pixMax;
                            texDirectById[texName]=0;
                        }
                        iprintf("PLAY169 TEXCACHE hit h=%d indexed src=%dx%d gx=%dx%d hash=%08lX\n",
                            texName,tw,th,lastTexW,lastTexH,hh);
                        goto uploadTexture_done;
                    }

                texName=play125_upload_indexed_texture(tw,th,transparent);
                if(texName<0){
                    /* If earlier scene textures fragmented B+D, release the small
                     * rolling cache and retry the full-resolution indexed upload
                     * once. This replaces the v121-v129 256->128 RGBA fallback. */
                    iprintf("PLAY169 INDEXED VRAM retry src=%dx%d cache-purge=1\n",tw,th);
                    play121_purge_texture_cache();
                    texName=play125_upload_indexed_texture(tw,th,transparent);
                }
                if(texName>=0){
                    result=texName; lastTexW=tw; lastTexH=th;
                    if(texName<J3D_TEX_META){
                        texWidthById[texName]=(unsigned short)tw;texHeightById[texName]=(unsigned short)th;
                        texSourceWidthById[texName]=(unsigned short)tw;texSourceHeightById[texName]=(unsigned short)th;
                        texPixelMinById[texName]=(unsigned short)pixMin;texPixelMaxById[texName]=(unsigned short)pixMax;
                        texDirectById[texName]=0;
                    }
                    play120_store_cached_texture(hh,tw,th,transparent,show94RamFirst,show94RamMid,show94RamLast,texName);
                    iprintf("J3D BMP169 INDEXED id=%d %dx%d -> %dx%d fmt=RGB256 pal=256 tr=%d pix=%u..%u p0=%04X p1=%04X\n",
                        texName,w,h,tw,th,transparent,pixMin,pixMax,
                        (unsigned int)bmpPalScratch[0],(unsigned int)bmpPalScratch[1]);
                }else{
                    iprintf("J3D BMP126: indexed VRAM upload failed %dx%d after purge\n",tw,th);
                }
            }else{
                iprintf("J3D BMP113 unsupported w=%d h=%d bits=%u comp=%lu off=%lu len=%d\n",
                    w,h,bits,(unsigned long)comp,(unsigned long)pixelOff,len);
            }
        }else if(b){
            iprintf("J3D TEX113: non-BMP payload len=%d\n",len);
        }
    }
uploadTexture_done:
    KNI_EndHandles();
    KNI_ReturnInt(result);
}
KNIEXPORT KNI_RETURNTYPE_VOID Java_nds_doja_NativeJ3D_bindTexture(){
    int h=KNI_GetParameterAsInt(1);
    j3d_setup_hw();
    if(0 && show93TextureLock){
        show93SuppressedBinds++;
        if(show93SuppressedBinds<=4 || (show93SuppressedBinds&255)==0)
            iprintf("PLAY169 TEXLOCK suppress bind n=%lu h=%d snap=%d\n",
                (unsigned long)show93SuppressedBinds,h,show93SnapshotHandle);
        KNI_ReturnVoid();
    }
    currentTexture=h; lastTexBound=h;
    if(h>=0){glBindTexture(0,h);glEnable(GL_TEXTURE_2D);}
    else glDisable(GL_TEXTURE_2D);
    KNI_ReturnVoid();
}

/* v129 gameplay viewport adapter.
 * Mascot Capsule projects into the handset's native 240x320 portrait canvas.
 * v96 cropped that portrait result to 256x192 (centerY 160 -> cropY 64), so a
 * normal near wall could occupy almost the whole DS screen.  Keep the game's
 * focal length / near / far / view matrix untouched, then aspect-fit the final
 * 240x320 logical coordinates into the 256x192 DS viewport.  For Monster
 * Hunter this is a 3/5 scale: 144x192 centered at x=56. */
static int play98_fit_w(void){
    long w=DOJA_LOGICAL_WIDTH,h=DOJA_LOGICAL_HEIGHT;
    if(w<=0||h<=0)return 256;
    if(256L*h <= 192L*w)return 256;
    return (int)((w*192L + h/2)/h);
}
static int play98_fit_h(void){
    long w=DOJA_LOGICAL_WIDTH,h=DOJA_LOGICAL_HEIGHT;
    if(w<=0||h<=0)return 192;
    if(256L*h <= 192L*w)return (int)((h*256L + w/2)/w);
    return 192;
}
static int play98_fit_x(void){return (256-play98_fit_w())/2;}
static int play98_fit_y(void){return (192-play98_fit_h())/2;}
static int play98_map_x(long logicalX){
    /* v129: gameplay c=120,200 is already authored for a 240-pixel-wide
     * handset surface. Do not shrink it to 144x192. Center the 240 logical
     * pixels 1:1 inside the 256-pixel DS LCD. */
    if(centerX==120 && centerY==200 && clipX==0 && clipY==64 && clipW==240)
        return 8 + (int)logicalX;
    return play98_fit_x() + (int)((logicalX*(long)play98_fit_w())/DOJA_LOGICAL_WIDTH);
}
static int play98_map_y(long logicalY){
    /* v129: the original game exposes the gameplay window at logical y=64.
     * Crop that window 1:1 to the 192-line DS LCD instead of aspect-fitting
     * the entire 240x320 portrait canvas. */
    if(centerX==120 && centerY==200 && clipX==0 && clipY==64 && clipW==240)
        return (int)logicalY - 64;
    return play98_fit_y() + (int)((logicalY*(long)play98_fit_h())/DOJA_LOGICAL_HEIGHT);
}
static long play98_camera_depth(int x,int y,int z){
    return ((long)x*viewM[8]+(long)y*viewM[9]+(long)z*viewM[10]+2048)/4096 + viewM[11];
}
static void play99_camera_point(int x,int y,int z,long *tx,long *ty,long *tz){
    *tx=((long)x*viewM[0]+(long)y*viewM[1]+(long)z*viewM[2]+2048)/4096 + viewM[3];
    *ty=((long)x*viewM[4]+(long)y*viewM[5]+(long)z*viewM[6]+2048)/4096 + viewM[7];
    *tz=((long)x*viewM[8]+(long)y*viewM[9]+(long)z*viewM[10]+2048)/4096 + viewM[11];
}
static int play99_project_camera(long tx,long ty,long tz,int *sx,int *sy,int *sz){
    long lx,ly;
    if(tz<zNear || tz>zFar)return 0;
    if(tz==0)tz=1;
    lx=(long)centerX + tx*(long)focal/tz;
    ly=(long)centerY - ty*(long)focal/tz;
    *sx=play98_map_x(lx);*sy=play98_map_y(ly);*sz=(int)tz;
    return 1;
}
static int transform_project(int x,int y,int z,int *sx,int *sy,int *sz){
    long tx=((long)x*viewM[0]+(long)y*viewM[1]+(long)z*viewM[2]+2048)/4096 + viewM[3];
    long ty=((long)x*viewM[4]+(long)y*viewM[5]+(long)z*viewM[6]+2048)/4096 + viewM[7];
    long tz=((long)x*viewM[8]+(long)y*viewM[9]+(long)z*viewM[10]+2048)/4096 + viewM[11];
    long lx,ly;
    if(tz==0)tz=1;
    if(tz<zNear || tz>zFar)return 0;
    lx=(long)centerX + tx*(long)focal/tz;
    ly=(long)centerY - ty*(long)focal/tz;
    *sx=play98_map_x(lx);
    *sy=play98_map_y(ly);
    *sz=(int)tz;
    return 1;
}
static v16 screen_v16(long v){
    /* v82: DO NOT clamp projected points to the visible screen edge. v74 proved edge saturation was not the only cause of the cyan slab. Keep
     * the full signed v16 range; v82 additionally refuses to fill implausibly
     * huge projected faces and preserves per-vertex depth. */
    if(v < -32768L) v = -32768L;
    if(v >  32767L) v =  32767L;
    return (v16)v;
}
static v16 screen_vx(int x){return screen_v16(((long)x-128L)*32L);}
static v16 screen_vy(int y){return screen_v16((96L-(long)y)*42L);}
static v16 depth_vz(int z){int span=zFar-zNear;if(span<=0)span=1;int v=((z-zNear)*7000/span)-3500;return (v16)clampi(v,-4096,4095);}

static int primitive_trivial_reject(const int *px,const int *py,int n){
    int k,allL=1,allR=1,allT=1,allB=1;
    for(k=0;k<n;k++){
        if(px[k]>=0) allL=0;
        if(px[k]<=255) allR=0;
        if(py[k]>=0) allT=0;
        if(py[k]<=191) allB=0;
    }
    return allL||allR||allT||allB;
}
static long area2_2d(int ax,int ay,int bx,int by,int cx,int cy){
    return ((long)bx-ax)*((long)cy-ay)-((long)by-ay)*((long)cx-ax);
}
static void debug_poly_color(int i){
    switch(i%6){
        case 0: glColor3b(0,255,255); break;      /* cyan */
        case 1: glColor3b(255,255,0); break;      /* yellow */
        case 2: glColor3b(255,0,255); break;      /* magenta */
        case 3: glColor3b(0,255,64); break;       /* green */
        case 4: glColor3b(255,255,255); break;    /* white */
        default: glColor3b(255,128,0); break;     /* orange */
    }
}

/* v82: retain the v75 giant-face heuristic only as a fallback for faces that
 * do not have a valid bound BMP texture. Textured map background planes are
 * intentionally allowed to cross and cover the viewport. */
static int primitive_safe_bbox(const int *px,const int *py,int n){
    int k,minx=0x7fffffff,maxx=(-0x7fffffff-1),miny=0x7fffffff,maxy=(-0x7fffffff-1);
    for(k=0;k<n;k++){
        if(px[k]<minx)minx=px[k]; if(px[k]>maxx)maxx=px[k];
        if(py[k]<miny)miny=py[k]; if(py[k]>maxy)maxy=py[k];
    }
    /* Allow some off-screen margin for genuine clip-crossing faces, but never
     * a face thousands of pixels wide/high. */
    return (maxx-minx)<=384 && (maxy-miny)<=288;
}

static int draw_vertex_marker(int x,int y,int colorIndex){
    const int r=2;
    if(x<0||x>255||y<0||y>191)return 0;
    debug_poly_color(colorIndex);
    glBegin(GL_QUADS);
    glVertex3v16(screen_vx(x-r),screen_vy(y-r),(v16)-3800);
    glVertex3v16(screen_vx(x+r),screen_vy(y-r),(v16)-3800);
    glVertex3v16(screen_vx(x+r),screen_vy(y+r),(v16)-3800);
    glVertex3v16(screen_vx(x-r),screen_vy(y+r),(v16)-3800);
    glEnd();
    return 1;
}

/* v74 visibility marker.  v72 proved that the DS geometry/display path is
 * alive.  Keep only a tiny marker in the top-left so it cannot hide the map. */
static void j3d_draw_probe(void){
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(63));
    glColor3b(255,0,255);
    glBegin(GL_TRIANGLES);
    glVertex3v16(screen_vx(8), screen_vy(8),  (v16)-512);
    glVertex3v16(screen_vx(28),screen_vy(8),  (v16)-512);
    glVertex3v16(screen_vx(8), screen_vy(28), (v16)-512);
    glEnd();
}


/* v129 Figure / MBAC decoder -------------------------------------------------
 * The Figure payload used by Mascot Capsule is MBAC.  v129 implements the
 * documented v5 packed geometry subset (vertexformat=2, normalformat=0/2,
 * polygonformat=3, boneformat=1).  Textures/animation are intentionally not
 * applied in the showroom: the goal is to prove that Figure geometry itself
 * decodes correctly before enabling the real scene renderer. */
#define MBAC90_MAX_VERTICES 2048
#define MBAC90_MAX_FACES    1024
#define MBAC90_MAX_BONES    64

static int mbac90Verts[MBAC90_MAX_VERTICES*3];
static unsigned short mbac90FaceIdx[MBAC90_MAX_FACES*4];
static unsigned char mbac90FaceType[MBAC90_MAX_FACES];
static unsigned short mbac90FaceUV[MBAC90_MAX_FACES*8];
static unsigned char mbac90FaceTextured[MBAC90_MAX_FACES];
static unsigned int mbac90FacePattern[MBAC90_MAX_FACES];
static int mbac90Global[MBAC90_MAX_BONES][12];
static unsigned int mbac90SeenHash[SHOW90_MAX_MODELS];
static int mbac90SeenLen[SHOW90_MAX_MODELS];
static int mbac90SeenModel[SHOW90_MAX_MODELS];
static int mbac90ResolvedSlot=-1;
static unsigned int mbac90FigureDiag;
static int mbac90LastResult,mbac90LastVersion,mbac90LastVertices,mbac90LastFaces,mbac90LastBones;

static int mbac90_s16(const unsigned char *p){
    unsigned int v=(unsigned int)p[0]|((unsigned int)p[1]<<8);
    return (v&0x8000u)?(int)(v-0x10000u):(int)v;
}

typedef struct {
    const unsigned char *d;
    int len,pos,have,fail;
    unsigned long bits;
} Mbac87Bits;

static void mbac90_br_init(Mbac87Bits *b,const unsigned char *d,int len,int pos){
    b->d=d;b->len=len;b->pos=pos;b->have=0;b->fail=0;b->bits=0;
}
static unsigned int mbac90_bits(Mbac87Bits *b,int n){
    unsigned long mask;
    if(n<=0)return 0;
    if(n>24){b->fail=1;return 0;}
    while(b->have<n){
        if(b->pos>=b->len){b->fail=1;return 0;}
        b->bits|=((unsigned long)b->d[b->pos++])<<b->have;
        b->have+=8;
    }
    mask=(1UL<<n)-1UL;
    {
        unsigned int v=(unsigned int)(b->bits&mask);
        b->bits>>=n;b->have-=n;return v;
    }
}
static int mbac90_sbits(Mbac87Bits *b,int n){
    unsigned int v=mbac90_bits(b,n),sign;
    if(b->fail||n<=0)return 0;
    sign=1u<<(n-1);
    if(v&sign)return (int)(v-(1u<<n));
    return (int)v;
}
static unsigned int mbac90_hash_bytes(const unsigned char *p,int len){
    unsigned int h=2166136261u;int i,step=len>1024?(len/256):1;
    for(i=0;i<len;i+=step){h^=p[i];h*=16777619u;}
    h^=(unsigned int)len;h*=16777619u;return h;
}
static int mbac90_find_known(unsigned int h,int len){
    int i;for(i=0;i<SHOW90_MAX_MODELS;i++)if(mbac90SeenLen[i]==len&&mbac90SeenHash[i]==h)return mbac90SeenModel[i];return -1;
}
static void mbac90_remember(unsigned int h,int len,int modelSlot){
    int i;for(i=0;i<SHOW90_MAX_MODELS;i++)if(mbac90SeenLen[i]==0){mbac90SeenLen[i]=len;mbac90SeenHash[i]=h;mbac90SeenModel[i]=modelSlot;return;}
}

static void mbac90_mul(const int *a,const int *b,int *r){
    int row,col;
    for(row=0;row<3;row++){
        for(col=0;col<3;col++){
            long long q=(long long)a[row*4+0]*b[col+0]+(long long)a[row*4+1]*b[col+4]+(long long)a[row*4+2]*b[col+8];
            r[row*4+col]=(int)(q/4096LL);
        }
        {
            long long q=(long long)a[row*4+0]*b[3]+(long long)a[row*4+1]*b[7]+(long long)a[row*4+2]*b[11];
            r[row*4+3]=(int)(q/4096LL)+a[row*4+3];
        }
    }
}

static int mbac90_parse_and_store(const unsigned char *data,int len,unsigned int callNo){
    int base=-1,scan,version,vf=1,nf=0,pf=1,bf=1,pos;
    int nv,nt3,nt4,nb,nf3=0,nf4=0,matcnt=0,unk21=0,ncolor=0;
    int i,j,have=0,faceCount=0,rawFaces,triOut=0,triTotal=0,storeSlot=-1;
    int minx=0x7fffffff,maxx=(-0x7fffffff-1),miny=0x7fffffff,maxy=(-0x7fffffff-1),minz=0x7fffffff,maxz=(-0x7fffffff-1);
    Mbac87Bits br;
    unsigned int h;
    if(!data||len<16)return -1;
    h=mbac90_hash_bytes(data,len);
    {int known=mbac90_find_known(h,len);if(known>=0){mbac90ResolvedSlot=known;return 1;}}
    /* Normally MB starts at byte 0. Scan a small prefix as a safety net for
     * vendor wrappers without risking false positives deep in compressed data. */
    for(scan=0;scan<64 && scan+4<=len;scan++){
        int v;
        if(data[scan]!='M'||data[scan+1]!='B')continue;
        v=(int)rd16le(data+scan+2);
        if(v>=3&&v<=5){base=scan;break;}
    }
    if(base<0)return -2;
    pos=base+4;version=(int)rd16le(data+base+2);
    if(version>3){
        if(pos+4>len)return -3;
        vf=data[pos++];nf=data[pos++];pf=data[pos++];bf=data[pos++];
    }
    if(pos+8>len)return -4;
    nv=(int)rd16le(data+pos);nt3=(int)rd16le(data+pos+2);nt4=(int)rd16le(data+pos+4);nb=(int)rd16le(data+pos+6);pos+=8;
    /* Publish header metadata immediately so FAIL diagnostics still tell us
     * which MBAC packing mode Monster Hunter actually supplied. */
    mbac90LastVersion=version;
    mbac90LastVertices=nv;
    mbac90LastFaces=nt3+nt4;
    mbac90LastBones=nb;
    if(nv<=0||nv>MBAC90_MAX_VERTICES||nb<0||nb>MBAC90_MAX_BONES)return -5;
    if(pf>=3){
        if(pos+10>len)return -6;
        nf3=(int)rd16le(data+pos);nf4=(int)rd16le(data+pos+2);matcnt=(int)rd16le(data+pos+4);unk21=(int)rd16le(data+pos+6);ncolor=(int)rd16le(data+pos+8);pos+=10;
        mbac90LastFaces=nf3+nf4+nt3+nt4;
        if(matcnt<0||matcnt>128||unk21<0||unk21>128||ncolor<0||ncolor>1024)return -7;
        for(i=0;i<unk21;i++){
            long skip=4L+(long)matcnt*4L;
            if((long)pos+skip>len)return -8;
            pos+=(int)skip;
        }
    }
    /* This is the format implemented by the public reverse-engineered parser.
     * If Monster Hunter uses an older packing mode, report it verbosely rather
     * than drawing garbage. */
    if(version<4||vf!=2||(nf!=0&&nf!=2)||pf!=3||bf!=1)return -9;

    mbac90_br_init(&br,data,len,pos);
    while(have<nv&&!br.fail){
        unsigned int head=mbac90_bits(&br,8);int mag=(int)(head>>6),cnt=(int)(head&63)+1,bitsPer;
        if(br.fail)return -10;
        bitsPer=(mag==0)?8:(mag==1)?10:(mag==2)?13:16;
        if(have+cnt>nv)return -11;
        for(i=0;i<cnt;i++){
            mbac90Verts[(have+i)*3+0]=mbac90_sbits(&br,bitsPer);
            mbac90Verts[(have+i)*3+1]=mbac90_sbits(&br,bitsPer);
            mbac90Verts[(have+i)*3+2]=mbac90_sbits(&br,bitsPer);
            if(br.fail)return -12;
        }
        have+=cnt;
    }
    if(have!=nv)return -13;
    pos=br.pos; /* byte-align exactly like the reference Unpacker */

    if(nf==2){
        mbac90_br_init(&br,data,len,pos);
        for(i=0;i<nv;i++){
            int x=mbac90_sbits(&br,7);
            if(br.fail)return -14;
            if(x==-64){(void)mbac90_bits(&br,3);}else{(void)mbac90_sbits(&br,7);(void)mbac90_bits(&br,1);}
            if(br.fail)return -15;
        }
        pos=br.pos;
    }

    rawFaces=nf3+nf4+nt3+nt4;
    mbac90_br_init(&br,data,len,pos);
    if(nf3+nf4>0){
        int unknownBits=(int)mbac90_bits(&br,8),indexBits=(int)mbac90_bits(&br,8),colorBits=(int)mbac90_bits(&br,8),colorIdBits=(int)mbac90_bits(&br,8);
        (void)mbac90_bits(&br,8);
        if(br.fail||unknownBits>16||indexBits<=0||indexBits>16||colorBits>16||colorIdBits>16)return -16;
        for(i=0;i<ncolor;i++){(void)mbac90_bits(&br,colorBits);(void)mbac90_bits(&br,colorBits);(void)mbac90_bits(&br,colorBits);if(br.fail)return -17;}
        for(i=0;i<nf3;i++){
            unsigned int a,b,c,pat=mbac90_bits(&br,unknownBits);a=mbac90_bits(&br,indexBits);b=mbac90_bits(&br,indexBits);c=mbac90_bits(&br,indexBits);(void)mbac90_bits(&br,colorIdBits);
            if(br.fail)return -18;
            if(faceCount<MBAC90_MAX_FACES){mbac90FaceType[faceCount]=3;mbac90FaceIdx[faceCount*4]=a;mbac90FaceIdx[faceCount*4+1]=b;mbac90FaceIdx[faceCount*4+2]=c;mbac90FaceIdx[faceCount*4+3]=0;mbac90FaceTextured[faceCount]=0;mbac90FacePattern[faceCount]=pat;memset(&mbac90FaceUV[faceCount*8],0,8*sizeof(unsigned short));faceCount++;}
        }
        for(i=0;i<nf4;i++){
            unsigned int a,b,c,d,pat=mbac90_bits(&br,unknownBits);a=mbac90_bits(&br,indexBits);b=mbac90_bits(&br,indexBits);c=mbac90_bits(&br,indexBits);d=mbac90_bits(&br,indexBits);(void)mbac90_bits(&br,colorIdBits);
            if(br.fail)return -19;
            if(faceCount<MBAC90_MAX_FACES){mbac90FaceType[faceCount]=4;mbac90FaceIdx[faceCount*4]=a;mbac90FaceIdx[faceCount*4+1]=b;mbac90FaceIdx[faceCount*4+2]=c;mbac90FaceIdx[faceCount*4+3]=d;mbac90FaceTextured[faceCount]=0;mbac90FacePattern[faceCount]=pat;memset(&mbac90FaceUV[faceCount*8],0,8*sizeof(unsigned short));faceCount++;}
        }
    }
    if(nt3+nt4>0){
        int unknownBits=(int)mbac90_bits(&br,8),indexBits=(int)mbac90_bits(&br,8),uvBits=(int)mbac90_bits(&br,8);
        (void)mbac90_bits(&br,8);
        if(br.fail||unknownBits>16||indexBits<=0||indexBits>16||uvBits>16)return -20;
        for(i=0;i<nt3;i++){
            unsigned int a,b,c,uv[6],pat=mbac90_bits(&br,unknownBits);a=mbac90_bits(&br,indexBits);b=mbac90_bits(&br,indexBits);c=mbac90_bits(&br,indexBits);
            for(j=0;j<6;j++)uv[j]=mbac90_bits(&br,uvBits);
            if(br.fail)return -21;
            if(faceCount<MBAC90_MAX_FACES){int q;mbac90FaceType[faceCount]=3;mbac90FaceIdx[faceCount*4]=a;mbac90FaceIdx[faceCount*4+1]=b;mbac90FaceIdx[faceCount*4+2]=c;mbac90FaceIdx[faceCount*4+3]=0;mbac90FaceTextured[faceCount]=1;mbac90FacePattern[faceCount]=pat;for(q=0;q<6;q++)mbac90FaceUV[faceCount*8+q]=(unsigned short)uv[q];mbac90FaceUV[faceCount*8+6]=mbac90FaceUV[faceCount*8+7]=0;faceCount++;}
        }
        for(i=0;i<nt4;i++){
            unsigned int a,b,c,d,uv[8],pat=mbac90_bits(&br,unknownBits);a=mbac90_bits(&br,indexBits);b=mbac90_bits(&br,indexBits);c=mbac90_bits(&br,indexBits);d=mbac90_bits(&br,indexBits);
            for(j=0;j<8;j++)uv[j]=mbac90_bits(&br,uvBits);
            if(br.fail)return -22;
            if(faceCount<MBAC90_MAX_FACES){int q;mbac90FaceType[faceCount]=4;mbac90FaceIdx[faceCount*4]=a;mbac90FaceIdx[faceCount*4+1]=b;mbac90FaceIdx[faceCount*4+2]=c;mbac90FaceIdx[faceCount*4+3]=d;mbac90FaceTextured[faceCount]=1;mbac90FacePattern[faceCount]=pat;for(q=0;q<8;q++)mbac90FaceUV[faceCount*8+q]=(unsigned short)uv[q];faceCount++;}
        }
    }
    pos=br.pos;

    /* Decode bind-pose bone matrices and apply them to their vertex ranges. */
    {
        int vstart=0;
        for(i=0;i<nb;i++){
            int seg,parent,local[12],global[12];
            if(pos+28>len)return -23;
            seg=(int)rd16le(data+pos);parent=mbac90_s16(data+pos+2);pos+=4;
            for(j=0;j<12;j++){local[j]=mbac90_s16(data+pos);pos+=2;}
            if(parent>=i||parent<-1)return -24;
            if(parent<0){for(j=0;j<12;j++)global[j]=local[j];}
            else mbac90_mul(mbac90Global[parent],local,global);
            for(j=0;j<12;j++)mbac90Global[i][j]=global[j];
            if(seg<0||vstart+seg>nv)return -25;
            for(j=vstart;j<vstart+seg;j++){
                int x=mbac90Verts[j*3],y=mbac90Verts[j*3+1],z=mbac90Verts[j*3+2];
                long long qx=(long long)global[0]*x+(long long)global[1]*y+(long long)global[2]*z;
                long long qy=(long long)global[4]*x+(long long)global[5]*y+(long long)global[6]*z;
                long long qz=(long long)global[8]*x+(long long)global[9]*y+(long long)global[10]*z;
                mbac90Verts[j*3]=(int)(qx/4096LL)+global[3];
                mbac90Verts[j*3+1]=(int)(qy/4096LL)+global[7];
                mbac90Verts[j*3+2]=(int)(qz/4096LL)+global[11];
            }
            vstart+=seg;
        }
        if(nb>0&&vstart!=nv)return -26;
    }

    /* Expand all faces to triangles and preserve T-polygon UVs. MBAC UVs are
     * integer texel coordinates; libnds glTexCoord2t16 consumes 12.4 texels. */
    triTotal=nf3+nt3+2*(nf4+nt4);
    memset(show90CandidateTexFace,0,sizeof(show90CandidateTexFace));
    memset(show90CandidatePattern,0,sizeof(show90CandidatePattern));
    memset(show90CandidateUV,0,sizeof(show90CandidateUV));
    for(i=0;i<faceCount&&triOut<SHOW90_MAX_FACES;i++){
        int t=mbac90FaceType[i];unsigned int a=mbac90FaceIdx[i*4],b=mbac90FaceIdx[i*4+1],c=mbac90FaceIdx[i*4+2],d=mbac90FaceIdx[i*4+3];
        unsigned int tri[6];int uvmap[6]={0,1,2,0,2,3};int nt=3,k;
        if(a>=(unsigned)nv||b>=(unsigned)nv||c>=(unsigned)nv||(t==4&&d>=(unsigned)nv))continue;
        if(t==4){
            /* Reference MBAC->OBJ swaps the last two quad vertices and UVs:
             * a/uv1, b/uv2, d/uv4, c/uv3. */
            tri[0]=a;tri[1]=b;tri[2]=d;tri[3]=a;tri[4]=d;tri[5]=c;
            uvmap[0]=0;uvmap[1]=1;uvmap[2]=3;uvmap[3]=0;uvmap[4]=3;uvmap[5]=2;nt=6;
        }else{tri[0]=a;tri[1]=b;tri[2]=c;uvmap[0]=0;uvmap[1]=1;uvmap[2]=2;}
        for(k=0;k<nt&&triOut<SHOW90_MAX_FACES;k+=3){
            int u;
            show90CandidateTexFace[triOut]=mbac90FaceTextured[i];
            show90CandidatePattern[triOut]=mbac90FacePattern[i];
            for(u=0;u<3;u++){
                int vi=(int)tri[k+u],x=mbac90Verts[vi*3],y=mbac90Verts[vi*3+1],z=mbac90Verts[vi*3+2];
                int o=triOut*9+u*3,uvo=triOut*6+u*2,srcuv=i*8+uvmap[k+u]*2;show90CandidateXYZ[o]=x;show90CandidateXYZ[o+1]=y;show90CandidateXYZ[o+2]=z;
                if(mbac90FaceTextured[i]){show90CandidateUV[uvo]=mbac90FaceUV[srcuv];show90CandidateUV[uvo+1]=mbac90FaceUV[srcuv+1];}
                if(x<minx)minx=x;if(x>maxx)maxx=x;if(y<miny)miny=y;if(y>maxy)maxy=y;if(z<minz)minz=z;if(z>maxz)maxz=z;
            }
            triOut++;
        }
    }
    if(triOut<=0)return -27;

    storeSlot=show90_store_model(show90CandidateXYZ,3,triOut,rawFaces,90,minx,maxx,miny,maxy,minz,maxz,callNo);
    if(storeSlot>=0 && storeSlot<SHOW90_MAX_MODELS){
        Show90Model *sm=&show90Models[storeSlot];int q,tf=0;
        /* v129 texture-state fix: initialize geometry/UV/material only on the
         * first capture. A duplicate Figure call must NOT retarget the stored
         * showroom model to whatever texture happens to be bound that frame. */
        if(show93StoreWasNew){
            int pinned=currentTexture;
            sm->triTotal=triTotal;
            /* v129 gameplay: never clone/lock the game texture. Each renderFigure
             * uses the texture currently selected by the game. */
            sm->textureHandle=pinned;
            if(pinned>=0)show93TexturePins++;
            for(q=0;q<triOut;q++){
                int u;sm->texFace[q]=show90CandidateTexFace[q];sm->patternMask[q]=show90CandidatePattern[q];if(sm->texFace[q])tf++;
                for(u=0;u<6;u++){int vv=show90CandidateUV[q*6+u];if(vv>32767)vv=32767;sm->uv[q*6+u]=(s16)vv;}
            }
            sm->texturedFaces=tf;
            iprintf("PLAY169 TEX PIN idx=%d src=%d h=%d direct=%d lock=%d\n",storeSlot+1,currentTexture,sm->textureHandle,
                (sm->textureHandle>=0&&sm->textureHandle<J3D_TEX_META)?texDirectById[sm->textureHandle]:0,show93TextureLock);
        }else{
            /* If the very first capture happened before its texture was bound,
             * allow exactly one late adoption. After that the handle is frozen. */
            if(!show93TextureLock && sm->textureHandle<0 && currentTexture>=0){
                sm->textureHandle=currentTexture;show93TextureLateAdopts++;
                iprintf("PLAY169 TEX LATE idx=%d h=%d\n",storeSlot+1,currentTexture);
            }else if(currentTexture>=0 && currentTexture!=sm->textureHandle){
                show93TextureHoldIgnores++;
                if(show93TextureHoldIgnores<=8 || (show93TextureHoldIgnores&127)==0)
                    iprintf("PLAY169 TEX HOLD idx=%d keep=%d ignore=%d n=%lu\n",
                        storeSlot+1,sm->textureHandle,currentTexture,(unsigned long)show93TextureHoldIgnores);
            }
        }
        tf=sm->texturedFaces;
        iprintf("PLAY169 POLY raw=%d tri=%d kept=%d texfaces=%d tex=%d new=%d pat0=%08lX\n",
            rawFaces,triTotal,triOut,tf,sm->textureHandle,show93StoreWasNew,(unsigned long)(triOut>0?sm->patternMask[0]:0));
    }
    if(storeSlot>=0){mbac90_remember(h,len,storeSlot);mbac90ResolvedSlot=storeSlot;}
    /* Figure is the target of the parser; showroom selection is retained only
     * as a fallback/debug aid. */
    if(storeSlot>=0)show90ModelIndex=storeSlot;
    mbac90LastVersion=version;mbac90LastVertices=nv;mbac90LastFaces=rawFaces;mbac90LastBones=nb;
    return 0;
}

KNIEXPORT KNI_RETURNTYPE_INT Java_nds_doja_NativeJ3D_primitives(){
    int type=KNI_GetParameterAsInt(1),start=KNI_GetParameterAsInt(6),count=KNI_GetParameterAsInt(7),mode=KNI_GetParameterAsInt(8),flags=KNI_GetParameterAsInt(9);
    KNI_StartHandles(4);
    KNI_DeclareHandle(vh);KNI_DeclareHandle(nh);KNI_DeclareHandle(ch);KNI_DeclareHandle(th);
    KNI_GetParameterAsObject(2,vh);KNI_GetParameterAsObject(3,nh);KNI_GetParameterAsObject(4,ch);KNI_GetParameterAsObject(5,th);
    (void)mode;(void)flags;(void)nh;(void)ch;

    j3d_setup_hw();
    play165LastPrimitiveFaces=0;
    primitiveCalls++; play96FramePrimCalls++;
    if(!KNI_IsNullHandle(vh) && count>0 && (type==3 || type==4)){
        int *v=(int*)j3dRawArrayPtr(vh,0);
        int *t=KNI_IsNullHandle(th)?NULL:(int*)j3dRawArrayPtr(th,0);
        int vlen=KNI_GetArrayLength(vh),tlen=KNI_IsNullHandle(th)?0:KNI_GetArrayLength(th);
        int p,k,drawn=0,nearF=0,farF=0,sideF=0,degF=0;
        int play130BatchRescue=0,play130ShiftX=0,play130ShiftY=0,play130SkipReason=0;
        int play130MinX=0x7fffffff,play130MaxX=(-0x7fffffff-1),play130MinY=0x7fffffff,play130MaxY=(-0x7fffffff-1);
        int play130Proj=0,play130DepthReject=0;
        /* v130: the v129 PrimitiveArray rescue was too permissive and could drag
         * a large off-screen textured batch into the viewport as a giant magenta/black
         * block. Keep the diagnostic preflight, but only allow rescue for very small,
         * tightly bounded batches. Large/off-screen batches are logged and left rejected. */
        if(mode==80 && count>0 && count<=16 && centerX==120 && centerY==200 &&
           clipX==0 && clipY==64 && clipW==240 && clipH==236 && v){
            int qp,qk,preOK=1;
            for(qp=0;qp<count && preOK;qp++){
                int qpi=start+qp,qbase=qpi*type*3;
                if(qbase<0 || qbase+type*3>vlen){preOK=0;break;}
                for(qk=0;qk<type;qk++){
                    int qsx,qsy,qsz;
                    int qx=v[qbase+qk*3],qy=v[qbase+qk*3+1],qz=v[qbase+qk*3+2];
                    if(!transform_project(qx,qy,qz,&qsx,&qsy,&qsz)){play130DepthReject++;preOK=0;break;}
                    if(qsx<play130MinX)play130MinX=qsx;if(qsx>play130MaxX)play130MaxX=qsx;
                    if(qsy<play130MinY)play130MinY=qsy;if(qsy>play130MaxY)play130MaxY=qsy;
                    play130Proj++;
                }
            }
            if(preOK && play130Proj>0){
                int spanX=play130MaxX-play130MinX,spanY=play130MaxY-play130MinY;
                int whollyOff=(play130MaxX<0 || play130MinX>255 || play130MaxY<0 || play130MinY>191);
                if(whollyOff && spanX>=1 && spanY>=1){
                    if(spanX>128 || spanY>128) play130SkipReason=1;
                    else if(count>8) play130SkipReason=2;
                    else {
                        int targetX=play98_map_x(centerX);
                        int targetY=play98_map_y(centerY);
                        play130ShiftX=targetX-(play130MinX+play130MaxX)/2;
                        play130ShiftY=targetY-(play130MinY+play130MaxY)/2;
                        if(play130ShiftX>=-384 && play130ShiftX<=384 && play130ShiftY>=-384 && play130ShiftY<=384)
                            play130BatchRescue=1;
                        else
                            play130SkipReason=3;
                    }
                }
            }
            if(play130BatchRescue){
                iprintf("PLAY169 PRIMRESCUE mode=%d start=%d count=%d box=%d..%d,%d..%d shift=%d,%d target=%d,%d\n",
                    mode,start,count,play130MinX,play130MaxX,play130MinY,play130MaxY,play130ShiftX,play130ShiftY,
                    play98_map_x(centerX),play98_map_y(centerY));
            }else if(play130SkipReason){
                iprintf("PLAY169 PRIMSKIP mode=%d start=%d count=%d reason=%d proj=%d box=%d..%d,%d..%d\n",
                    mode,start,count,play130SkipReason,play130Proj,
                    play130Proj?play130MinX:0,play130Proj?play130MaxX:0,play130Proj?play130MinY:0,play130Proj?play130MaxY:0);
            }else if(play98PrimDiagCalls<12){
                iprintf("PLAY169 PRIMPRE mode=%d start=%d count=%d proj=%d depthrej=%d box=%d..%d,%d..%d\n",
                    mode,start,count,play130Proj,play130DepthReject,
                    play130Proj?play130MinX:0,play130Proj?play130MaxX:0,play130Proj?play130MinY:0,play130Proj?play130MaxY:0);
            }
        }
        glMatrixMode(GL_PROJECTION);glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        glPolyFmt(POLY_ALPHA((stateFlags&2)?20:31)|POLY_CULL_NONE|POLY_ID((primitiveCalls&31)+1)|POLY_MODULATION);
        glEnable(GL_TEXTURE_2D);

        for(p=0;p<count;p++){
            int pi=start+p,base=pi*type*3,tbase=pi*type*2;
            int px[4],py[4],pz[4],rw[4],ry[4],rz[4],ok=1,isDeg=0,texOK=0,uvFlat=0,uvFallback=0,faceNear=0,faceFar=0;
            int tw=lastTexW,thh=lastTexH,bx0=0x7fffffff,bx1=(-0x7fffffff-1),by0=0x7fffffff,by1=(-0x7fffffff-1);
            int umin=0x7fffffff,umax=(-0x7fffffff-1),vmin=0x7fffffff,vmax=(-0x7fffffff-1);
            if(!v || base<0 || base+type*3>vlen)break;
            for(k=0;k<type;k++){
                int wx=v[base+k*3],wy=v[base+k*3+1],wz=v[base+k*3+2];
                rw[k]=wx;ry[k]=wy;rz[k]=wz;
                long dz=play98_camera_depth(wx,wy,wz);
                if(!transform_project(wx,wy,wz,&px[k],&py[k],&pz[k])){
                    ok=0;if(dz<zNear)faceNear=1;else if(dz>zFar)faceFar=1;break;
                }
            }
            if(!ok){if(faceNear)nearF++;else if(faceFar)farF++;continue;}
            if(play130BatchRescue){for(k=0;k<type;k++){px[k]+=play130ShiftX;py[k]+=play130ShiftY;}}
            if(primitive_trivial_reject(px,py,type)){
                int q,minpx=0x7fffffff,maxpx=(-0x7fffffff-1),minpy=0x7fffffff,maxpy=(-0x7fffffff-1);
                sideF++;
                for(q=0;q<type;q++){if(px[q]<minpx)minpx=px[q];if(px[q]>maxpx)maxpx=px[q];if(py[q]<minpy)minpy=py[q];if(py[q]>maxpy)maxpy=py[q];}
                if(play126SideRejectDiag<12){
                    play126SideRejectDiag++;
                    iprintf("PLAY169 REJS#%lu type=%d tex=%d raw0=%d,%d,%d proj0=%d,%d,%d box=%d..%d,%d..%d c=%d,%d clip=%d,%d,%d,%d vT=%d,%d,%d\n",
                        (unsigned long)play126SideRejectDiag,type,currentTexture,rw[0],ry[0],rz[0],px[0],py[0],pz[0],minpx,maxpx,minpy,maxpy,
                        centerX,centerY,clipX,clipY,clipW,clipH,viewM[3],viewM[7],viewM[11]);
                }
                continue;
            }
            if(type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
            else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
            if(isDeg){degF++;continue;}

            texOK=(currentTexture>=0 && t && tbase>=0 && tbase+type*2<=tlen);
            if(currentTexture>=0 && currentTexture<J3D_TEX_META && texWidthById[currentTexture]){
                tw=texWidthById[currentTexture];thh=texHeightById[currentTexture];
            }
            if(texOK){
                for(k=0;k<type;k++){
                    int uu=t[tbase+k*2],vv=t[tbase+k*2+1];
                    if(uu<umin)umin=uu;if(uu>umax)umax=uu;if(vv<vmin)vmin=vv;if(vv>vmax)vmax=vv;
                    if(px[k]<bx0)bx0=px[k];if(px[k]>bx1)bx1=px[k];if(py[k]<by0)by0=py[k];if(py[k]>by1)by1=py[k];
                }
                uvFlat=(umin==umax && vmin==vmax);
                if(uvFlat && type==4 && bx1>bx0 && by1>by0 && tw>1 && thh>1)uvFallback=1;
            }

            if(texOK && (!uvFlat || uvFallback)){
                glBindTexture(0,currentTexture);glEnable(GL_TEXTURE_2D);glColor3b(255,255,255);
            }else{
                show95_bind_white_texture();glColor3b(220,220,220);
            }
            glBegin(type==4?GL_QUADS:GL_TRIANGLES);
            for(k=0;k<type;k++){
                if(texOK && !uvFlat){
                    int tu=play121_scale_tex_u(currentTexture,t[tbase+k*2]);
                    int tv=play121_scale_tex_v(currentTexture,t[tbase+k*2+1]);
                    glTexCoord2t16(inttot16(tu),inttot16(tv));
                }else if(texOK && uvFallback){
                    int fu=(int)(((long)(px[k]-bx0)*(tw-1))/(bx1-bx0));
                    int fv=(int)(((long)(py[k]-by0)*(thh-1))/(by1-by0));
                    glTexCoord2t16(inttot16(fu),inttot16(fv));
                }else{
                    glTexCoord2t16(0,0);
                }
                glVertex3v16(screen_vx(px[k]),screen_vy(py[k]),depth_vz(pz[k]));
            }
            glEnd(); drawn++;
        }
        primitiveCount+=drawn;play96FramePrimFaces+=drawn;
        play165LastPrimitiveFaces=drawn;
        if(drawn>0)play96FrameDirty=1;
        play98PrimDiagCalls++;
        if(play98PrimDiagCalls<=8 || ((play98PrimDiagCalls%120)==0 && count>=16 && drawn*4<count)){
            iprintf("PLAY169 PRIM#%lu type=%d start=%d count=%d draw=%d rejN=%d rejF=%d rejS=%d deg=%d mode=%d tex=%d c=%d,%d vT=%d,%d,%d fit=%d,%d %dx%d\n",
                (unsigned long)play98PrimDiagCalls,type,start,count,drawn,nearF,farF,sideF,degF,mode,currentTexture,centerX,centerY,viewM[3],viewM[7],viewM[11],
                play98_fit_x(),play98_fit_y(),play98_fit_w(),play98_fit_h());
        }
    }
    KNI_EndHandles();
    KNI_ReturnInt(play165LastPrimitiveFaces);
}

static void show90_pixel(int x,int y,int scale){
    int x2=x+scale,y2=y+scale;
    glBegin(GL_QUADS);
    glVertex3v16(screen_vx(x), screen_vy(y),  (v16)-3900);
    glVertex3v16(screen_vx(x2),screen_vy(y),  (v16)-3900);
    glVertex3v16(screen_vx(x2),screen_vy(y2), (v16)-3900);
    glVertex3v16(screen_vx(x), screen_vy(y2), (v16)-3900);
    glEnd();
}

static void show90_glyph3x5(int x,int y,const unsigned char rows[5],int scale){
    int r,c;
    for(r=0;r<5;r++)for(c=0;c<3;c++)if(rows[r]&(1<<(2-c)))show90_pixel(x+c*scale,y+r*scale,scale);
}

static int show95_ensure_white_texture(void){
    int i,h=-1,param=TEXGEN_OFF|GL_TEXTURE_WRAP_S|GL_TEXTURE_WRAP_T;
    if(show95WhiteHandle>=0)return show95WhiteHandle;
    for(i=0;i<64;i++)show95WhitePixels[i]=0xFFFF;
    if(!glGenTextures(1,&h))return -1;
    glBindTexture(0,h);
    DC_FlushRange(show95WhitePixels,sizeof(show95WhitePixels));
    if(!glTexImage2D(0,0,GL_RGBA,TEXTURE_SIZE_8,TEXTURE_SIZE_8,0,param,show95WhitePixels)){
        glDeleteTextures(1,&h);return -1;
    }
    show95WhiteHandle=h;
    glEnable(GL_TEXTURE_2D);
    iprintf("PLAY169 WHITE h=%d global-texture-enable anchor\n",h);
    return h;
}

static void show95_bind_white_texture(void){
    int h=show95_ensure_white_texture();
    if(h>=0){glBindTexture(0,h);glEnable(GL_TEXTURE_2D);}
}

static void show90_draw_version_badge(void){
    static const unsigned char V[5]={5,5,5,5,2};
    static const unsigned char ONE[5]={2,6,2,2,7};
    static const unsigned char TWO[5]={7,1,7,4,7};
    static const unsigned char THREE[5]={7,1,7,1,7};
    static const unsigned char FOUR[5]={5,5,7,1,1};
    static const unsigned char FIVE[5]={7,4,7,1,7};
    static const unsigned char SIX[5]={7,4,7,5,7};
    static const unsigned char SEVEN[5]={7,1,2,2,2};
    static const unsigned char EIGHT[5]={7,5,7,5,7};
    static const unsigned char NINE[5]={7,5,7,1,7};
    static const unsigned char ZERO[5]={7,5,5,5,7};
    int sc=2,x=5,y=5;
    show95_bind_white_texture();
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(63)|POLY_MODULATION);
    glColor3b(255,255,0);
    show90_glyph3x5(x,y,V,sc);x+=8;
    show90_glyph3x5(x,y,ONE,sc);x+=8;
    show90_glyph3x5(x,y,SIX,sc);x+=8;
    show90_glyph3x5(x,y,FIVE,sc);
}

static void show90_bind_stable_texture(int h){
    if(h<0){
        show95_bind_white_texture();
        tex90LastStableHandle=show95WhiteHandle;
        return;
    }
    glBindTexture(0,h);
    glEnable(GL_TEXTURE_2D);
    tex90StableBinds++;
    if(h>=J3D_TEX_META || !texDirectById[h])tex90DirectMisses++;
    tex90LastStableHandle=h;
}

static void show94_draw_texture_probe(Show90Model *m){
    int h,w=0,hh=0,x0=184,y0=8,x1=248,y1=72;
    if(!m || m->textureHandle<0)return;
    h=m->textureHandle;
    if(h>=0 && h<J3D_TEX_META){w=texWidthById[h];hh=texHeightById[h];}
    if((w<=0||hh<=0) && h==show93SnapshotHandle){w=show93LastUploadW;hh=show93LastUploadH;}
    if(w<=0||hh<=0)return;
    show90_bind_stable_texture(h);
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(62)|POLY_MODULATION);
    glColor3b(255,255,255);
    glBegin(GL_QUADS);
    glTexCoord2t16(inttot16(0),inttot16(0));       glVertex3v16(screen_vx(x0),screen_vy(y0),(v16)-3850);
    glTexCoord2t16(inttot16(w-1),inttot16(0));     glVertex3v16(screen_vx(x1),screen_vy(y0),(v16)-3850);
    glTexCoord2t16(inttot16(w-1),inttot16(hh-1));  glVertex3v16(screen_vx(x1),screen_vy(y1),(v16)-3850);
    glTexCoord2t16(inttot16(0),inttot16(hh-1));    glVertex3v16(screen_vx(x0),screen_vy(y1),(v16)-3850);
    glEnd();
    /* v129: GL_TEXTURE_2D is the global DISP3DCNT texture-enable bit.  Leave
     * it ON through glFlush(); turning it off after submitting polygons makes
     * both the model and the probe rasterize white depending on timing. */
    if(!show94ProbeLogged){
        show94ProbeLogged=1;
        iprintf("PLAY169 PROBE h=%d %dx%d fullUV RAM=%08lX nonwhite=%u/%u\n",
            h,w,hh,show94RamHash,show94RamNonWhite,show94RamPixels);
    }
}

static void show90_draw_model(void){
    int p,k;
    double cx,cy,cz,ex,ey,ez,extent;
    double a,b,ca,sa,cb,sb;
    Show90Model *m;

    show90_update_controls();
    /* v129 showroom owns B/D while active. Reasserting the texture mappings is
     * cheap and rules out intermittent texture fetches caused by a legacy VRAM
     * bank remap elsewhere in the port. */
    vramSetBankB(VRAM_B_TEXTURE);
    vramSetBankD(VRAM_D_TEXTURE);
    m=show90_current();
    if(!m){show90_draw_version_badge();return;}

    cx=((double)m->minX+(double)m->maxX)*0.5;
    cy=((double)m->minY+(double)m->maxY)*0.5;
    cz=((double)m->minZ+(double)m->maxZ)*0.5;
    ex=(double)(m->maxX-m->minX);ey=(double)(m->maxY-m->minY);ez=(double)(m->maxZ-m->minZ);
    extent=ex;if(ey>extent)extent=ey;if(ez>extent)extent=ez;if(extent<1.0)extent=1.0;

    a=show90Yaw;b=show90Pitch;ca=cos(a);sa=sin(a);cb=cos(b);sb=sin(b);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    show95_bind_white_texture();
    glEnable(GL_TEXTURE_2D);
    glPolyFmt(POLY_ALPHA(31)|POLY_CULL_NONE|POLY_ID(24)|POLY_MODULATION);

    {
    int drawTexState=-999;
    for(p=0;p<m->faces;p++){
        int base=p*m->type*3;
        int textured=(m->mode==90 && m->textureHandle>=0 && m->texFace[p]);
        if(textured){
            if(drawTexState!=m->textureHandle){
                show90_bind_stable_texture(m->textureHandle);
                drawTexState=m->textureHandle;
            }
            glColor3b(255,255,255);
        }else{
            if(drawTexState!=show95WhiteHandle){show95_bind_white_texture();drawTexState=show95WhiteHandle;}
            debug_poly_color(p);
        }
        glBegin(m->type==4?GL_QUADS:GL_TRIANGLES);
        for(k=0;k<m->type;k++){
            double x=((double)m->xyz[base+k*3]-cx)/extent;
            double y=((double)m->xyz[base+k*3+1]-cy)/extent;
            double z=((double)m->xyz[base+k*3+2]-cz)/extent;
            double xr=x*ca+z*sa;
            double zr=-x*sa+z*ca;
            double yr=y*cb-zr*sb;
            double zz=y*sb+zr*cb;
            double den=2.8+zz;
            double persp=(den>0.35)?(2.2/den):1.0;
            int sx=128+(int)(xr*150.0*persp);
            int sy=96-(int)(yr*150.0*persp);
            int zv=clampi((int)(zz*2100.0),-3500,3500);
            if(textured){int u=play121_scale_tex_u(m->textureHandle,m->uv[p*6+k*2]),v=play121_scale_tex_v(m->textureHandle,m->uv[p*6+k*2+1]);glTexCoord2t16((t16)inttot16(u),(t16)inttot16(v));}
            glVertex3v16(screen_vx(sx),screen_vy(sy),(v16)zv);
        }
        glEnd();
    }
    }
    /* v129: never clear the global texture-enable bit before glFlush().
     * Untextured/debug polygons use a tiny all-white texture instead. */
    show90_draw_version_badge();
    show94_draw_texture_probe(m);
    glEnable(GL_TEXTURE_2D);

    if(!show90Warned){
        show90Warned=1;
        iprintf("PLAY169 RUN: global-texture-enable fix + snapshot Figure + full-UV probe; L/R prev-next; D-PAD rotate; START reset\n");
        iprintf("PLAY169 VERSION: V169 badge; deferred single actor after map compose\n");
    }
}


static int play134_draw_figure_local_probe(Show90Model *m,int texHandle,int pattern,int patternFilter){
    int p,k,faces=0,active=0;
    long minX=0x7fffffffL,maxX=(-0x7fffffffL-1),minY=0x7fffffffL,maxY=(-0x7fffffffL-1),minZ=0x7fffffffL,maxZ=(-0x7fffffffL-1);
    long cx,cy,cz,spanX,spanY,spanZ,maxSpan;
    if(!m||!m->valid||texHandle<0)return 0;
    for(p=0;p<m->faces;p++){
        int base=p*m->type*3;
        if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
        active++;
        for(k=0;k<m->type;k++){
            long x=m->xyz[base+k*3],y=m->xyz[base+k*3+1],z=m->xyz[base+k*3+2];
            if(x<minX)minX=x;if(x>maxX)maxX=x;if(y<minY)minY=y;if(y>maxY)maxY=y;if(z<minZ)minZ=z;if(z>maxZ)maxZ=z;
        }
    }
    if(active<=0)return 0;
    spanX=maxX-minX;spanY=maxY-minY;spanZ=maxZ-minZ;maxSpan=spanX;
    if(spanY>maxSpan)maxSpan=spanY;if(spanZ>maxSpan)maxSpan=spanZ;if(maxSpan<1)maxSpan=1;
    cx=(minX+maxX)/2;cy=(minY+maxY)/2;cz=(minZ+maxZ)/2;
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glPolyFmt(POLY_ALPHA((stateFlags&2)?20:31)|POLY_CULL_NONE|POLY_ID(41)|POLY_MODULATION);
    glEnable(GL_TEXTURE_2D);
    for(p=0;p<m->faces;p++){
        int base=p*m->type*3,textured=(texHandle>=0 && m->texFace[p]);
        if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
        if(textured){glBindTexture(0,texHandle);glEnable(GL_TEXTURE_2D);glColor3b(255,255,255);}
        else{show95_bind_white_texture();glColor3b(200,200,200);}
        glBegin(m->type==4?GL_QUADS:GL_TRIANGLES);
        for(k=0;k<m->type;k++){
            long x=m->xyz[base+k*3]-cx;
            long y=m->xyz[base+k*3+1]-cy;
            long z=m->xyz[base+k*3+2]-cz;
            /* Small, bounded bind-pose probe: rotate X/Z slightly so depth is visible,
             * but never use the broken world translation that caused the v126/v129 slabs. */
            long xr=(x*14 + z*5)/16;
            long yr=(y*15 - z*3)/16;
            int sx=128 + (int)(xr*42/maxSpan);
            int sy=122 - (int)(yr*58/maxSpan);
            int zv=clampi((int)(z*1800/maxSpan),-2200,2200);
            if(textured){int u=play121_scale_tex_u(texHandle,m->uv[p*6+k*2]),v=play121_scale_tex_v(texHandle,m->uv[p*6+k*2+1]);glTexCoord2t16(inttot16(u),inttot16(v));}
            else glTexCoord2t16(0,0);
            glVertex3v16(screen_vx(sx),screen_vy(sy),(v16)zv);
        }
        glEnd();faces++;
    }
    iprintf("PLAY169 FIGSAFE faces=%d active=%d pat=%08X pf=%d local=%ld,%ld,%ld span=%ld,%ld,%ld tex=%d\n",
        faces,active,(unsigned int)pattern,patternFilter,cx,cy,cz,spanX,spanY,spanZ,texHandle);
    return faces;
}

static int play96_draw_figure_model(Show90Model *m,int texHandle,int pattern){
    int p,k,drawn=0,nearF=0,farF=0,sideF=0,degF=0;
    int sideL=0,sideR=0,sideT=0,sideB=0;
    int validDepthVerts=0,projVerts=0,rescueDrawn=0;
    int patternFaces=0,patternMatches=0,patternFilter=0,activeVerts=0,preVisibleFaces=0;
    long camMinX=0x7fffffffL,camMaxX=(-0x7fffffffL-1),camMinY=0x7fffffffL,camMaxY=(-0x7fffffffL-1);
    long camMinZ=0x7fffffffL,camMaxZ=(-0x7fffffffL-1);
    int prMinX=0x7fffffff,prMaxX=(-0x7fffffff-1),prMinY=0x7fffffff,prMaxY=(-0x7fffffff-1);
    long camCX,camCY,camCZ,spanX,spanY,maxSpan,targetZ,shiftZ,prSpanX=0,prSpanY=0;
    int rescueAllow=0,rescueReason=0;
    if(!m||!m->valid)return 0;
    /* v129: do not render giant white/yellow placeholders when gameplay has
     * not produced a valid texture yet. Wait for a real texture upload. */
    if(texHandle<0)return 0;

    /* v129: Figure.setPattern() is a 32-bit appearance mask. MBAC polygonformat=3
     * carries an otherwise-undocumented per-polygon bitfield. Treat it as the
     * appearance mask only when it actually discriminates faces for the current
     * nonzero pattern; otherwise fall back to the complete model. */
    if(pattern!=0){
        for(p=0;p<m->faces;p++){
            unsigned int pm=m->patternMask[p];
            if(pm!=0)patternFaces++;
            if(pm==0 || (pm & (unsigned int)pattern)!=0)patternMatches++;
        }
        if(patternFaces>0 && patternMatches>0 && patternMatches<m->faces)patternFilter=1;
    }
    /* Inspect only the active pattern faces. Using all bind-pose vertices made
     * hidden appearance variants/equipment dominate the rescue bbox in v126. */
    for(p=0;p<m->faces;p++){
        int base=p*m->type*3;
        if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
        for(k=0;k<m->type;k++){
            long tx,ty,tz;int sx,sy,sz,vo=base+k*3;
            play99_camera_point(m->xyz[vo],m->xyz[vo+1],m->xyz[vo+2],&tx,&ty,&tz);activeVerts++;
            if(tx<camMinX)camMinX=tx;if(tx>camMaxX)camMaxX=tx;
            if(ty<camMinY)camMinY=ty;if(ty>camMaxY)camMaxY=ty;
            if(tz<camMinZ)camMinZ=tz;if(tz>camMaxZ)camMaxZ=tz;
            if(tz>=zNear&&tz<=zFar)validDepthVerts++;
            if(play99_project_camera(tx,ty,tz,&sx,&sy,&sz)){
                projVerts++;
                if(sx<prMinX)prMinX=sx;if(sx>prMaxX)prMaxX=sx;
                if(sy<prMinY)prMinY=sy;if(sy>prMaxY)prMaxY=sy;
            }
        }
    }
    /* v151: v150/v147 proved the corrupt white/magenta slab is not a separate
     * tiny mesh at parse time; it is a tiny active-pattern subset of the main
     * Figure (for example 12 faces / 36 active vertices) that slips past the
     * global face-count filter and draws over the map. The verified hunter path
     * has thousands of active vertices. Drop these tiny active-pattern passes
     * before any draw/recovery logic. */
    if((stateFlags & 16) && patternFilter && (patternMatches < 24 || activeVerts < 96)){
        static unsigned long play153ActiveFilterCount;
        play153ActiveFilterCount++;
        if(play153ActiveFilterCount<=32 || (play153ActiveFilterCount%120)==0)
            iprintf("PLAY169 FIGAFILTER#%lu faces=%d activeFaces=%d activeVerts=%d pat=%08X tex=%d c=%d,%d\n",
                play153ActiveFilterCount,m->faces,patternMatches,activeVerts,(unsigned int)pattern,texHandle,centerX,centerY);
        return 0;
    }
    camCX=(camMinX+camMaxX)/2;camCY=(camMinY+camMaxY)/2;camCZ=(camMinZ+camMaxZ)/2;
    if(projVerts>0){prSpanX=prMaxX-prMinX;prSpanY=prMaxY-prMinY;}
    /* v157: a 1029-face MBAC can still produce the recurring white/magenta
     * overlay when only a tiny visible subset survives the current transform.
     * Count actually visible faces before emitting any polygon.  Strict actor
     * passes with a nonzero projection but fewer than 64 visible faces are
     * rejected; full hunter passes observed in testing draw hundreds of faces. */
    if((stateFlags & 16) && projVerts>0){
        for(p=0;p<m->faces;p++){
            int base=p*m->type*3,px[4],py[4],pz[4],ok=1,isDeg=0;
            if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
            for(k=0;k<m->type;k++){
                int wx=m->xyz[base+k*3],wy=m->xyz[base+k*3+1],wz=m->xyz[base+k*3+2];
                if(!transform_project(wx,wy,wz,&px[k],&py[k],&pz[k])){ok=0;break;}
            }
            if(!ok || primitive_trivial_reject(px,py,m->type))continue;
            if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
            else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
            if(!isDeg)preVisibleFaces++;
        }
        if(preVisibleFaces>0 && preVisibleFaces<64){
            static unsigned long play157VisibleFilterCount;
            play157VisibleFilterCount++;
            if(play157VisibleFilterCount<=32 || (play157VisibleFilterCount%120)==0)
                iprintf("PLAY169 FIGVFILTER#%lu faces=%d visible=%d proj=%d pat=%08X tex=%d c=%d,%d\n",
                    play157VisibleFilterCount,m->faces,preVisibleFaces,projVerts,(unsigned int)pattern,texHandle,centerX,centerY);
            return 0;
        }
    }

    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glPolyFmt(POLY_ALPHA((stateFlags&8)?31:((stateFlags&2)?20:31))|POLY_CULL_NONE|POLY_ID(40)|POLY_MODULATION); /* v169: actor must stay opaque */
    glEnable(GL_TEXTURE_2D);
    for(p=0;p<m->faces;p++){
        int base=p*m->type*3,px[4],py[4],pz[4],ok=1,textured=(texHandle>=0 && m->texFace[p]),faceNear=0,faceFar=0,isDeg=0;
        if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
        for(k=0;k<m->type;k++){
            int wx=m->xyz[base+k*3],wy=m->xyz[base+k*3+1],wz=m->xyz[base+k*3+2];
            long dz=play98_camera_depth(wx,wy,wz);
            if(!transform_project(wx,wy,wz,&px[k],&py[k],&pz[k])){ok=0;if(dz<zNear)faceNear=1;else if(dz>zFar)faceFar=1;break;}
        }
        if(!ok){if(faceNear)nearF++;else if(faceFar)farF++;continue;}
        if(primitive_trivial_reject(px,py,m->type)){
            int allL=1,allR=1,allT=1,allB=1;
            for(k=0;k<m->type;k++){if(px[k]>=0)allL=0;if(px[k]<=255)allR=0;if(py[k]>=0)allT=0;if(py[k]<=191)allB=0;}
            sideF++;if(allL)sideL++;else if(allR)sideR++;else if(allT)sideT++;else if(allB)sideB++;
            continue;
        }
        if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
        else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
        if(isDeg){degF++;continue;}
        if(textured){glBindTexture(0,texHandle);glEnable(GL_TEXTURE_2D);glColor3b(255,255,255);}
        else{show95_bind_white_texture();glColor3b(220,220,220);}
        glBegin(m->type==4?GL_QUADS:GL_TRIANGLES);
        for(k=0;k<m->type;k++){
            if(textured){int u=play121_scale_tex_u(texHandle,m->uv[p*6+k*2]),vv=play121_scale_tex_v(texHandle,m->uv[p*6+k*2+1]);glTexCoord2t16(inttot16(u),inttot16(vv));}
            else glTexCoord2t16(0,0);
            glVertex3v16(screen_vx(px[k]),screen_vy(py[k]),depth_vz(pz[k]));
        }
        glEnd();drawn++;
    }

    /* v144: v143 proved the Figure is entirely behind the far plane:
     * camZ=36028..36271 while near/far=128..10240.  The old recovery was
     * silently rejected when camera-space X/Y span exceeded 4096.  Remove that
     * arbitrary preflight gate.  Instead, shift only camera-space Z, project the
     * complete active Figure, then decide from the *projected* bbox whether it is
     * safe to draw.  No local-pose normalization or mesh rescale is used. */
    if((stateFlags & 8) && m->faces>=128 && activeVerts>=384 &&
       drawn==0 && projVerts==0 && validDepthVerts==0 && activeVerts>0){
        long spanCamX=camMaxX-camMinX,spanCamY=camMaxY-camMinY,spanCamZ=camMaxZ-camMinZ;
        long spanXY=spanCamX>spanCamY?spanCamX:spanCamY;
        long targetDepth,depthShift;
        int depthProj=0,dminX=0x7fffffff,dmaxX=(-0x7fffffff-1),dminY=0x7fffffff,dmaxY=(-0x7fffffff-1);
        int activeFaces=patternFilter?patternMatches:m->faces;
        int tryReason=0;
        if(spanXY<1)spanXY=1;
        /* Aim for about 112 pixels across.  If the model-space span is large,
         * move it toward the far plane to minimize projection before rejecting. */
        targetDepth=(spanXY*(long)(focal>0?focal:512))/112L;
        if(targetDepth<zNear+128)targetDepth=zNear+128;
        if(targetDepth>zFar-256)targetDepth=zFar-256;
        if(targetDepth<=zNear)targetDepth=zNear+1;
        depthShift=targetDepth-camCZ;
        play144DepthTryCount++;
        play144LastSpanX=spanCamX;play144LastSpanY=spanCamY;play144LastSpanZ=spanCamZ;
        play144LastTargetDepth=targetDepth;play144LastDepthShift=depthShift;
        play144LastTryProj=0;play144LastTryBoxL=play144LastTryBoxR=play144LastTryBoxT=play144LastTryBoxB=0;
        play144LastTryReason=0;
        if(activeFaces<=0)tryReason=1;
        else if(spanCamX<0 || spanCamY<0 || spanCamZ<0)tryReason=2;
        else if(depthShift < -131072L || depthShift > 131072L)tryReason=3;
        if(!tryReason){
            for(p=0;p<m->faces;p++){
                int base=p*m->type*3;
                if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
                for(k=0;k<m->type;k++){
                    long tx,ty,tz;int sx,sy,sz,vo=base+k*3;
                    play99_camera_point(m->xyz[vo],m->xyz[vo+1],m->xyz[vo+2],&tx,&ty,&tz);
                    tz+=depthShift;
                    if(play99_project_camera(tx,ty,tz,&sx,&sy,&sz)){
                        depthProj++;
                        if(sx<dminX)dminX=sx;if(sx>dmaxX)dmaxX=sx;
                        if(sy<dminY)dminY=sy;if(sy>dmaxY)dmaxY=sy;
                    }
                }
            }
            if(depthProj<=0)tryReason=4;
        }
        if(depthProj>0){
            int boxW=dmaxX-dminX,boxH=dmaxY-dminY;
            int shiftX=0,shiftY=0,depthDrawn=0;
            int whollyOff=(dmaxX<0 || dminX>255 || dmaxY<0 || dminY>191);
            play144LastTryProj=depthProj;play144LastTryBoxL=dminX;play144LastTryBoxR=dmaxX;
            play144LastTryBoxT=dminY;play144LastTryBoxB=dmaxY;
            /* A real actor Figure may be larger than the v143 160x184 gate, but
             * must still be bounded.  Reject anything capable of becoming a
             * full-screen slab before any polygon is submitted. */
            if(boxW<1 || boxH<1)tryReason=5;
            else if(boxW>224 || boxH>224)tryReason=6;
            else {
                if(whollyOff){
                    shiftX=128-(dminX+dmaxX)/2;
                    shiftY=104-(dminY+dmaxY)/2;
                    if(shiftX<-512||shiftX>512||shiftY<-512||shiftY>512)tryReason=7;
                }
                if(!tryReason){
                    int recoverVisible=0;
                    for(p=0;p<m->faces;p++){
                        int base=p*m->type*3,px[4],py[4],pz[4],ok=1,isDeg=0;
                        if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
                        for(k=0;k<m->type;k++){
                            long tx,ty,tz;int vo=base+k*3;
                            play99_camera_point(m->xyz[vo],m->xyz[vo+1],m->xyz[vo+2],&tx,&ty,&tz);
                            tz+=depthShift;
                            if(!play99_project_camera(tx,ty,tz,&px[k],&py[k],&pz[k])){ok=0;break;}
                            px[k]+=shiftX;py[k]+=shiftY;
                        }
                        if(!ok||primitive_trivial_reject(px,py,m->type))continue;
                        if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
                        else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
                        if(!isDeg)recoverVisible++;
                    }
                    if((stateFlags & 16) && recoverVisible>0 && recoverVisible<64){
                        tryReason=9;
                        iprintf("PLAY169 FIGRFILTER stage=depth visible=%d faces=%d pat=%08X\n",recoverVisible,m->faces,(unsigned int)pattern);
                    }
                    for(p=0;!tryReason && p<m->faces;p++){
                        int base=p*m->type*3,px[4],py[4],pz[4],ok=1,isDeg=0,textured=(texHandle>=0 && m->texFace[p]);
                        if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
                        for(k=0;k<m->type;k++){
                            long tx,ty,tz;int vo=base+k*3;
                            play99_camera_point(m->xyz[vo],m->xyz[vo+1],m->xyz[vo+2],&tx,&ty,&tz);
                            tz+=depthShift;
                            if(!play99_project_camera(tx,ty,tz,&px[k],&py[k],&pz[k])){ok=0;break;}
                            px[k]+=shiftX;py[k]+=shiftY;
                        }
                        if(!ok||primitive_trivial_reject(px,py,m->type))continue;
                        if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
                        else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
                        if(isDeg)continue;
                        if(textured){glBindTexture(0,texHandle);glEnable(GL_TEXTURE_2D);glColor3b(255,255,255);}
                        else{show95_bind_white_texture();glColor3b(220,220,220);}
                        glBegin(m->type==4?GL_QUADS:GL_TRIANGLES);
                        for(k=0;k<m->type;k++){
                            if(textured){int u=play121_scale_tex_u(texHandle,m->uv[p*6+k*2]),vv=play121_scale_tex_v(texHandle,m->uv[p*6+k*2+1]);glTexCoord2t16(inttot16(u),inttot16(vv));}
                            else glTexCoord2t16(0,0);
                            glVertex3v16(screen_vx(px[k]),screen_vy(py[k]),depth_vz(pz[k]));
                        }
                        glEnd();depthDrawn++;
                    }
                    if(depthDrawn>0){
                        drawn=depthDrawn;
                        play143FigDepthCount++;
                        play143LastFigDepthShift=(int)depthShift;
                        play143LastFigDepthFaces=depthDrawn;
                        play143LastFigDepthProj=depthProj;
                        iprintf("PLAY169 FIGDEPTH#%lu draw=%d dz=%ld target=%ld camZ=%ld..%ld box=%d..%d,%d..%d xy=%d,%d\n",
                            play143FigDepthCount,depthDrawn,depthShift,targetDepth,camMinZ,camMaxZ,dminX,dmaxX,dminY,dmaxY,shiftX,shiftY);
                    }else tryReason=8;
                }
            }
        }
        play144LastTryReason=tryReason;
        if(play144DepthTryCount<=16 || tryReason!=0){
            iprintf("PLAY169 FIGZTRY#%lu r=%d span=%ld,%ld,%ld z=%ld..%ld target=%ld dz=%ld proj=%d box=%d..%d,%d..%d\n",
                play144DepthTryCount,tryReason,spanCamX,spanCamY,spanCamZ,camMinZ,camMaxZ,targetDepth,depthShift,
                depthProj,depthProj?dminX:0,depthProj?dmaxX:0,depthProj?dminY:0,depthProj?dmaxY:0);
        }
    }

    /* v145: v144 proved that Z recovery itself works: all active vertices can
     * be projected after the depth shift, but the recovered bbox is roughly
     * x=72..183 and y=16693..19445.  That means model scale/rotation are sane
     * while the camera-space translation is wildly wrong on Y.  For a compact
     * actor-sized model only, retry the exact game rotation/scale and Z recovery
     * while removing the model's camera-space center translation (tx-=camCX,
     * ty-=camCY).  This is not the old bind-pose normalization: vertex spacing,
     * UVs, pattern, rotation and depth scale are preserved.  It only corrects
     * a clearly invalid replay translation after gameplay has latched. */
    if((stateFlags & 8) && m->faces>=128 && activeVerts>=384 && play144LastTryProj>=384 &&
       drawn==0 && projVerts==0 && validDepthVerts==0 && play144LastTryProj>0 && activeVerts>0 &&
       play144LastSpanX==(camMaxX-camMinX) && play144LastSpanY==(camMaxY-camMinY) && play144LastSpanZ==(camMaxZ-camMinZ) &&
       play144LastSpanX>0 && play144LastSpanY>0 && play144LastSpanZ>=0 &&
       play144LastSpanX<=1024 && play144LastSpanY<=1024 && play144LastSpanZ<=1024){
        int cproj=0,cminX=0x7fffffff,cmaxX=(-0x7fffffff-1),cminY=0x7fffffff,cmaxY=(-0x7fffffff-1);
        int camFixReason=0,camDrawn=0;
        long depthShift=play144LastDepthShift;
        long shiftCamX=-camCX,shiftCamY=-camCY;
        play145CamFixCount++;
        play145LastCamFixProj=0;play145LastCamFixBoxL=play145LastCamFixBoxR=play145LastCamFixBoxT=play145LastCamFixBoxB=0;
        play145LastCamFixX=shiftCamX;play145LastCamFixY=shiftCamY;play145LastCamFixZ=depthShift;
        for(p=0;p<m->faces;p++){
            int base=p*m->type*3;
            if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
            for(k=0;k<m->type;k++){
                long tx,ty,tz;int sx,sy,sz,vo=base+k*3;
                play99_camera_point(m->xyz[vo],m->xyz[vo+1],m->xyz[vo+2],&tx,&ty,&tz);
                tx+=shiftCamX;ty+=shiftCamY;tz+=depthShift;
                if(play99_project_camera(tx,ty,tz,&sx,&sy,&sz)){
                    cproj++;
                    if(sx<cminX)cminX=sx;if(sx>cmaxX)cmaxX=sx;
                    if(sy<cminY)cminY=sy;if(sy>cmaxY)cmaxY=sy;
                }
            }
        }
        play145LastCamFixProj=cproj;
        if(cproj<=0)camFixReason=1;
        if(cproj>0){
            int bw=cmaxX-cminX,bh=cmaxY-cminY;
            play145LastCamFixBoxL=cminX;play145LastCamFixBoxR=cmaxX;play145LastCamFixBoxT=cminY;play145LastCamFixBoxB=cmaxY;
            if(bw<1||bh<1)camFixReason=2;
            else if(bw>192||bh>192)camFixReason=3;
            else if(cmaxX<-64||cminX>319||cmaxY<-64||cminY>255)camFixReason=4;
            else {
                int recoverVisible=0;
                for(p=0;p<m->faces;p++){
                    int base=p*m->type*3,px[4],py[4],pz[4],ok=1,isDeg=0;
                    if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
                    for(k=0;k<m->type;k++){
                        long tx,ty,tz;int vo=base+k*3;
                        play99_camera_point(m->xyz[vo],m->xyz[vo+1],m->xyz[vo+2],&tx,&ty,&tz);
                        tx+=shiftCamX;ty+=shiftCamY;tz+=depthShift;
                        if(!play99_project_camera(tx,ty,tz,&px[k],&py[k],&pz[k])){ok=0;break;}
                    }
                    if(!ok||primitive_trivial_reject(px,py,m->type))continue;
                    if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
                    else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
                    if(!isDeg)recoverVisible++;
                }
                if((stateFlags & 16) && recoverVisible>0 && recoverVisible<64){
                    camFixReason=6;
                    iprintf("PLAY169 FIGRFILTER stage=cam visible=%d faces=%d pat=%08X\n",recoverVisible,m->faces,(unsigned int)pattern);
                }
                for(p=0;camFixReason==0 && p<m->faces;p++){
                    int base=p*m->type*3,px[4],py[4],pz[4],ok=1,isDeg=0,textured=(texHandle>=0 && m->texFace[p]);
                    if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
                    for(k=0;k<m->type;k++){
                        long tx,ty,tz;int vo=base+k*3;
                        play99_camera_point(m->xyz[vo],m->xyz[vo+1],m->xyz[vo+2],&tx,&ty,&tz);
                        tx+=shiftCamX;ty+=shiftCamY;tz+=depthShift;
                        if(!play99_project_camera(tx,ty,tz,&px[k],&py[k],&pz[k])){ok=0;break;}
                    }
                    if(!ok||primitive_trivial_reject(px,py,m->type))continue;
                    if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
                    else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
                    if(isDeg)continue;
                    if(textured){glBindTexture(0,texHandle);glEnable(GL_TEXTURE_2D);glColor3b(255,255,255);}
                    else{show95_bind_white_texture();glColor3b(220,220,220);}
                    glBegin(m->type==4?GL_QUADS:GL_TRIANGLES);
                    for(k=0;k<m->type;k++){
                        if(textured){int u=play121_scale_tex_u(texHandle,m->uv[p*6+k*2]),vv=play121_scale_tex_v(texHandle,m->uv[p*6+k*2+1]);glTexCoord2t16(inttot16(u),inttot16(vv));}
                        else glTexCoord2t16(0,0);
                        glVertex3v16(screen_vx(px[k]),screen_vy(py[k]),depth_vz(pz[k]));
                    }
                    glEnd();camDrawn++;
                }
                if(camDrawn>0){
                    drawn=camDrawn;
                    iprintf("PLAY169 FIGCAMFIX#%lu draw=%d camShift=%ld,%ld dz=%ld proj=%d box=%d..%d,%d..%d\n",
                        play145CamFixCount,camDrawn,shiftCamX,shiftCamY,depthShift,cproj,cminX,cmaxX,cminY,cmaxY);
                }else camFixReason=5;
            }
        }
        play145LastCamFixReason=camFixReason;
        if(play145CamFixCount<=16 || camFixReason!=0){
            iprintf("PLAY169 FIGCAMTRY#%lu r=%d shift=%ld,%ld,%ld proj=%d box=%d..%d,%d..%d\n",
                play145CamFixCount,camFixReason,shiftCamX,shiftCamY,depthShift,cproj,
                cproj?cminX:0,cproj?cmaxX:0,cproj?cminY:0,cproj?cmaxY:0);
        }
    }

    /* v142: routing is now proven (fc=4/fr=4), so the remaining failure is
     * Figure placement. Try one conservative correction only when the real
     * game transform produced a compact Figure entirely outside the LCD.
     * This preserves rotation, scale, depth, UV and pattern; it changes only
     * the final screen X/Y offset. Unlike the old rescue/local probe it never
     * normalizes or rescales the model. */
    if((stateFlags & 8) && m->faces>=128 && activeVerts>=384 && drawn==0 && projVerts>0 && activeVerts>0){
        int activeFaces=patternFilter?patternMatches:m->faces;
        int whollyOff=(prMaxX<0 || prMinX>255 || prMaxY<0 || prMinY>191);
        int boxW=prMaxX-prMinX,boxH=prMaxY-prMinY;
        int enoughDepth=(validDepthVerts*2 >= activeVerts);
        if(whollyOff && enoughDepth && activeFaces>0 && boxW>1 && boxH>1 && boxW<=128 && boxH<=176){
            int shiftX=128-(prMinX+prMaxX)/2;
            int shiftY=104-(prMinY+prMaxY)/2;
            int moved=0;
            if(shiftX>=-384 && shiftX<=384 && shiftY>=-384 && shiftY<=384){
                for(p=0;p<m->faces;p++){
                    int base=p*m->type*3,px[4],py[4],pz[4],ok=1,isDeg=0,textured=(texHandle>=0 && m->texFace[p]);
                    if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
                    for(k=0;k<m->type;k++){
                        int wx=m->xyz[base+k*3],wy=m->xyz[base+k*3+1],wz=m->xyz[base+k*3+2];
                        if(!transform_project(wx,wy,wz,&px[k],&py[k],&pz[k])){ok=0;break;}
                        px[k]+=shiftX;py[k]+=shiftY;
                    }
                    if(!ok||primitive_trivial_reject(px,py,m->type))continue;
                    if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
                    else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
                    if(isDeg)continue;
                    if(textured){glBindTexture(0,texHandle);glEnable(GL_TEXTURE_2D);glColor3b(255,255,255);}
                    else{show95_bind_white_texture();glColor3b(220,220,220);}
                    glBegin(m->type==4?GL_QUADS:GL_TRIANGLES);
                    for(k=0;k<m->type;k++){
                        if(textured){int u=play121_scale_tex_u(texHandle,m->uv[p*6+k*2]),vv=play121_scale_tex_v(texHandle,m->uv[p*6+k*2+1]);glTexCoord2t16(inttot16(u),inttot16(vv));}
                        else glTexCoord2t16(0,0);
                        glVertex3v16(screen_vx(px[k]),screen_vy(py[k]),depth_vz(pz[k]));
                    }
                    glEnd();moved++;
                }
                if(moved>0){
                    drawn=moved;play142FigMoveCount++;
                    play142LastFigMoveX=shiftX;play142LastFigMoveY=shiftY;play142LastFigMoveFaces=moved;
                    iprintf("PLAY169 FIGMOVE#%lu draw=%d shift=%d,%d box=%d..%d,%d..%d pat=%08X tex=%d\n",
                        play142FigMoveCount,moved,shiftX,shiftY,prMinX,prMaxX,prMinY,prMaxY,(unsigned int)pattern,texHandle);
                }
            }
        }
    }

    /* v135: synthetic Figure rescue/local-probe fallbacks are now disabled
     * for tightly bounded, plausibly on-screen models. Large/pre-map figures are
     * logged and skipped instead of being forcibly recentered into view. */
    if(0 && drawn==0 && texHandle>=0 && m->verts>0 && centerY==200){
        spanX=camMaxX-camMinX;spanY=camMaxY-camMinY;maxSpan=spanX>spanY?spanX:spanY;
        if(maxSpan<1)maxSpan=1;
        if(validDepthVerts < (activeVerts>=8 ? (activeVerts/8) : 1)) rescueReason=1;
        else if(projVerts < (activeVerts>=16 ? (activeVerts/16) : 1)) rescueReason=2;
        else if(maxSpan > 1536) rescueReason=3;
        else if(projVerts>0 && (prSpanX > 320 || prSpanY > 320)) rescueReason=4;
        else rescueAllow=1;
        if(rescueAllow){
            targetZ=(maxSpan*(long)(focal>0?focal:512))/180L;
            if(targetZ<zNear+96)targetZ=zNear+96;
            if(targetZ>zFar-96)targetZ=zFar-96;
            if(targetZ<=zNear)targetZ=zNear+1;
            shiftZ=camCZ-targetZ;
            for(p=0;p<m->faces;p++){
                int base=p*m->type*3,px[4],py[4],pz[4],ok=1,isDeg=0,textured=(texHandle>=0 && m->texFace[p]);
                if(patternFilter && m->patternMask[p]!=0 && (m->patternMask[p] & (unsigned int)pattern)==0)continue;
                for(k=0;k<m->type;k++){
                    long tx,ty,tz;int wx=m->xyz[base+k*3],wy=m->xyz[base+k*3+1],wz=m->xyz[base+k*3+2];
                    play99_camera_point(wx,wy,wz,&tx,&ty,&tz);
                    tx-=camCX;ty-=camCY;tz-=shiftZ;
                    if(!play99_project_camera(tx,ty,tz,&px[k],&py[k],&pz[k])){ok=0;break;}
                }
                if(!ok||primitive_trivial_reject(px,py,m->type))continue;
                if(m->type==3)isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0);
                else isDeg=(area2_2d(px[0],py[0],px[1],py[1],px[2],py[2])==0 && area2_2d(px[0],py[0],px[2],py[2],px[3],py[3])==0);
                if(isDeg)continue;
                if(textured){glBindTexture(0,texHandle);glEnable(GL_TEXTURE_2D);glColor3b(255,255,255);}
                else{show95_bind_white_texture();glColor3b(255,220,64);}
                glBegin(m->type==4?GL_QUADS:GL_TRIANGLES);
                for(k=0;k<m->type;k++){
                    if(textured){int u=play121_scale_tex_u(texHandle,m->uv[p*6+k*2]),vv=play121_scale_tex_v(texHandle,m->uv[p*6+k*2+1]);glTexCoord2t16(inttot16(u),inttot16(vv));}
                    else glTexCoord2t16(0,0);
                    glVertex3v16(screen_vx(px[k]),screen_vy(py[k]),depth_vz(pz[k]));
                }
                glEnd();rescueDrawn++;
            }
            if(rescueDrawn>0){
                iprintf("PLAY169 FIGRESCUE#%lu draw=%d pat=%08X pf=%d shift=%ld,%ld,%ld targetZ=%ld span=%ld,%ld\n",
                    (unsigned long)(play98FigDiagCalls+1),rescueDrawn,(unsigned int)pattern,patternFilter,camCX,camCY,shiftZ,targetZ,spanX,spanY);
                drawn=rescueDrawn;
            }
        }else{
            iprintf("PLAY169 FIGSKIP#%lu reason=%d pat=%08X pf=%d active=%d/%d proj=%d span=%ld,%ld pspan=%ld,%ld tex=%d c=%d,%d vT=%d,%d,%d\n",
                (unsigned long)(play98FigDiagCalls+1),rescueReason,(unsigned int)pattern,patternFilter,patternMatches,m->faces,projVerts,spanX,spanY,prSpanX,prSpanY,texHandle,centerX,centerY,viewM[3],viewM[7],viewM[11]);
        }
    }
    if(drawn==0 && centerY!=200 && play98FigDiagCalls<24){
        iprintf("PLAY169 FIGALT#%lu pat=%08X pf=%d active=%d proj=%d box=%d..%d,%d..%d tex=%d vT=%d,%d,%d\n",
            (unsigned long)(play98FigDiagCalls+1),(unsigned int)pattern,patternFilter,patternMatches,projVerts,
            projVerts?prMinX:0,projVerts?prMaxX:0,projVerts?prMinY:0,projVerts?prMaxY:0,
            texHandle,viewM[3],viewM[7],viewM[11]);
    }
    /* v135: do not auto-draw any synthetic bind-pose/local probe anymore.
     * v134 proved the model data exists, but those synthetic draws also caused
     * a pre-map actor on black background and corrupted in-map overlays. Keep
     * the frame clean and rely only on the game's true transform path. */
    if(drawn==0 && texHandle>=0 && activeVerts>0 && play98FigDiagCalls<24){
        iprintf("PLAY169 FIGOFF#%lu pat=%08X pf=%d active=%d proj=%d tex=%d c=%d,%d\n",
            (unsigned long)(play98FigDiagCalls+1),(unsigned int)pattern,patternFilter,patternMatches,projVerts,texHandle,centerX,centerY);
    }
    play143LastFigCamMinZ=camMinZ;play143LastFigCamMaxZ=camMaxZ;
    play143LastFigCamCX=camCX;play143LastFigCamCY=camCY;play143LastFigCamCZ=camCZ;
    if(drawn==0 && !(stateFlags & 8) && play98FigDiagCalls<24){
        iprintf("PLAY169 FIGNOREC#%lu faces=%d active=%d proj=%d valid=%d c=%d,%d flags=%d\n",
            (unsigned long)(play98FigDiagCalls+1),m->faces,activeVerts,projVerts,validDepthVerts,centerX,centerY,stateFlags);
    }
    play142LastFigDraw=drawn;play142LastFigProj=projVerts;play142LastFigValid=validDepthVerts;play142LastFigActive=activeVerts;
    play142LastFigBoxL=projVerts?prMinX:0;play142LastFigBoxR=projVerts?prMaxX:0;
    play142LastFigBoxT=projVerts?prMinY:0;play142LastFigBoxB=projVerts?prMaxY:0;
    if(drawn>0){play96FrameFigFaces+=drawn;play96FrameDirty=1;}
    play98FigDiagCalls++;
    if(play98FigDiagCalls<=16 || (drawn==0 && play98FigDiagCalls<=48)){
        iprintf("PLAY169 FIGCAM#%lu faces=%d draw=%d pat=%08X pf=%d active=%d camX=%ld..%ld camY=%ld..%ld camZ=%ld..%ld validZ=%d/%d proj=%d box=%d..%d,%d..%d rejN=%d rejF=%d LRTB=%d,%d,%d,%d deg=%d tex=%d c=%d,%d vT=%d,%d,%d\n",
            (unsigned long)play98FigDiagCalls,m->faces,drawn,(unsigned int)pattern,patternFilter,patternMatches,camMinX,camMaxX,camMinY,camMaxY,camMinZ,camMaxZ,
            validDepthVerts,m->verts,projVerts,(projVerts?prMinX:0),(projVerts?prMaxX:0),(projVerts?prMinY:0),(projVerts?prMaxY:0),
            nearF,farF,sideL,sideR,sideT,sideB,degF,texHandle,centerX,centerY,viewM[3],viewM[7],viewM[11]);
    }
    return drawn;
}

KNIEXPORT KNI_RETURNTYPE_VOID Java_nds_doja_NativeJ3D_figure(){
    int pattern=KNI_GetParameterAsInt(2),action=KNI_GetParameterAsInt(3),frame=KNI_GetParameterAsInt(4);
    KNI_StartHandles(1);
    KNI_DeclareHandle(data);KNI_GetParameterAsObject(1,data);
    j3d_setup_hw();figureCalls++;
    /* v139: Java now gates every broad Figure route behind the verified
     * gameplay latch. Do not apply a second center-range filter here; actor
     * sibling Graphics contexts can legitimately use different center/clip. */
    if(zNear<=0 || zFar<=zNear)
        goto figure_done;
    if(figureCalls<=16) iprintf("PLAY169 FIGCTX#%u c=%d,%d clip=%d,%d,%d,%d tex=%d\n",
        figureCalls,centerX,centerY,clipX,clipY,clipW,clipH,currentTexture);
    play96FrameFigCalls++;
    lastFigurePattern=pattern;lastFigureAction=action;lastFigureFrame=frame;
    if(!KNI_IsNullHandle(data)){
        int len=KNI_GetArrayLength(data);unsigned char *p=(unsigned char*)j3dRawArrayPtr(data,0);int r,slot=-1,drawn=0;
        lastFigureLen=len;mbac90ResolvedSlot=-1;
        r=mbac90_parse_and_store(p,len,figureCalls);mbac90LastResult=r;slot=mbac90ResolvedSlot;
        /* v129: current gameplay frame only; do not fall back to an older
         * showroom capture when parse/store misses. */
        if(slot>=0 && slot<show90ModelCount){
            Show90Model *fm=&show90Models[slot];
            /* v148: queued/known actor replay carries state bit 16.  v146 proved
             * that small scratch Figures can share the same Java routing path
             * and draw white/magenta overlays over the map.  Never submit those
             * polygons at all; the real hunter model observed here is hundreds
             * of faces, while the corrupt scratch pass is only a few faces. */
            /* v148: v148 proved the corrupt white/magenta overlay is a tiny
             * 12-face Figure that sometimes arrives without the strict-actor bit.
             * Drop tiny Figure meshes globally at the NativeJ3D boundary. Terrain
             * uses PrimitiveArray; the verified hunter Figure is ~1029 faces. */
            if(fm->faces<128){
                static unsigned long play148FigFilterCount;
                play148FigFilterCount++;
                if(play148FigFilterCount<=24 || (play148FigFilterCount%120)==0)
                    iprintf("PLAY169 FIGFILTER#%lu faces=%d verts=%d strict=%d pat=%08X tex=%d c=%d,%d\n",
                        play148FigFilterCount,fm->faces,fm->verts,(stateFlags & 16)?1:0,(unsigned int)pattern,currentTexture,centerX,centerY);
            }else{
                drawn=play96_draw_figure_model(fm,currentTexture,pattern);
            }
        }
        if(!figureWarned){
            figureWarned=1;
            iprintf("J3D FIG113 len=%d parse=%d slot=%d faces=%d tex=%d p=%d a=%d f=%d\n",len,r,slot,drawn,currentTexture,pattern,action,frame);
            if(p&&len>=8)iprintf("FIG113 HDR %02X %02X %02X %02X %02X %02X %02X %02X\n",p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7]);
        }
    }
figure_done:
    KNI_EndHandles();KNI_ReturnVoid();
}

KNIEXPORT KNI_RETURNTYPE_VOID Java_nds_doja_NativeJ3D_flush(){
    j3d_setup_hw();
    /* Graphics.presentOwner() may call flush after the game's own J3D flush.
     * Do not swap an empty 3D buffer: that would alternate gameplay with a
     * blank frame. */
    if(!play96FrameDirty){
        if(play96FrameFigCalls || play96FramePrimCalls){
            iprintf("PLAY169 EMPTY prim=%u/%u fig=%u/%u totalFig=%u c=%d,%d tex=%d\n",
                play96FramePrimCalls,play96FramePrimFaces,play96FrameFigCalls,play96FrameFigFaces,
                figureCalls,centerX,centerY,currentTexture);
            iprintf("PLAY169 FIGSTAT d=%d proj=%d valid=%d/%d box=%d..%d,%d..%d z=%ld..%ld cz=%ld vT=%d,%d,%d mv=%d,%d/%d n=%lu dz=%d/%d dp=%d dn=%lu zr=%d zs=%ld,%ld,%ld zt=%ld zd=%ld zp=%d zb=%d..%d,%d..%d zn=%lu\n",
                play142LastFigDraw,play142LastFigProj,play142LastFigValid,play142LastFigActive,
                play142LastFigBoxL,play142LastFigBoxR,play142LastFigBoxT,play142LastFigBoxB,
                play143LastFigCamMinZ,play143LastFigCamMaxZ,play143LastFigCamCZ,viewM[3],viewM[7],viewM[11],
                play142LastFigMoveX,play142LastFigMoveY,play142LastFigMoveFaces,play142FigMoveCount,
                play143LastFigDepthShift,play143LastFigDepthFaces,play143LastFigDepthProj,play143FigDepthCount,
                play144LastTryReason,play144LastSpanX,play144LastSpanY,play144LastSpanZ,play144LastTargetDepth,play144LastDepthShift,
                play144LastTryProj,play144LastTryBoxL,play144LastTryBoxR,play144LastTryBoxT,play144LastTryBoxB,play144DepthTryCount);
            iprintf("PLAY169 CAMSTAT r=%d proj=%d box=%d..%d,%d..%d sh=%ld,%ld,%ld n=%lu\n",
                play145LastCamFixReason,play145LastCamFixProj,play145LastCamFixBoxL,play145LastCamFixBoxR,
                play145LastCamFixBoxT,play145LastCamFixBoxB,play145LastCamFixX,play145LastCamFixY,play145LastCamFixZ,play145CamFixCount);
            play96FramePrimCalls=play96FramePrimFaces=play96FrameFigCalls=play96FrameFigFaces=0;
        }
        KNI_ReturnVoid();
    }
    j3d_isolate_main_3d();
    show90_draw_version_badge();
    glEnable(GL_TEXTURE_2D); /* v133 stability fix retained through swap */
    glFlush(0);frameNo++;
    if((frameNo%120)==1){
        iprintf("PLAY169 F%lu prim=%u/%u fig=%u/%u tex=%d view=%d,%d near=%d far=%d fit=%d,%d,%dx%d\n",
            (unsigned long)frameNo,play96FramePrimCalls,play96FramePrimFaces,play96FrameFigCalls,play96FrameFigFaces,
            currentTexture,centerX,centerY,zNear,zFar,play98_fit_x(),play98_fit_y(),play98_fit_w(),play98_fit_h());
        if(lastFigureLen>0)iprintf("PLAY169 FIG last len=%d p=%d a=%d f=%d (bind-pose animation pending)\n",lastFigureLen,lastFigurePattern,lastFigureAction,lastFigureFrame);
    }
    play96FrameDirty=0;play96FramePrimCalls=play96FramePrimFaces=play96FrameFigCalls=play96FrameFigFaces=0;
    KNI_ReturnVoid();
}
