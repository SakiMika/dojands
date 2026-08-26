# DoJa v169 Monster Hunter — generic JAR/JAM/SP builder.
# build-doja.bat converts the selected ScratchPad to embedded Nintendo LZ77
# and stores every game.jar entry uncompressed for fast class loading.

TARGET       := unprepared
BUILD        := build
SOURCES      := source
INCLUDES     := include \
                kvm/VmCommon/h \
                kvm/VmSkel/h \
                kvm/VmExtra/h \
                jam/h \
                kvm/VmCommon/src
EMBEDDED_JAR := embedded/game.jar
EMBEDDED_AUDIO := embedded/osnd_native.pcm
EMBEDDED_SCRATCHPAD := embedded/doja_scratchpad.lz7b
EMBEDDED_JPFONT := embedded/doja_jpfont.bin
EMBEDDED_CP932 := embedded/doja_cp932.tbl
TEXT1        := J2ME Game
TEXT2        := J2ME Standalone
TEXT3        := MIDlet
NDS_GAME_CODE := \#\#\#\#
NDS_MAKER_CODE := HB
NDS_INTERNAL_TITLE := J2MEGAME
NDS_ICON := assets/standalone_icon.bmp

-include standalone_game.mk

ifeq ($(strip $(DEVKITPRO)),)
  ifneq ($(wildcard /opt/devkitpro/devkitARM),)
    DEVKITPRO := /opt/devkitpro
  else ifneq ($(wildcard /d/devkitPro/devkitARM),)
    DEVKITPRO := /d/devkitPro
  else ifneq ($(wildcard /c/devkitPro/devkitARM),)
    DEVKITPRO := /c/devkitPro
  else
    $(error DEVKITPRO is not set and devkitPro was not found)
  endif
endif
DEVKITARM := $(DEVKITPRO)/devkitARM

ifneq ($(wildcard $(DEVKITARM)/bin/arm-eabi-gcc*),)
  PREFIX := $(DEVKITARM)/bin/arm-eabi-
else
  PREFIX := $(DEVKITARM)/bin/arm-none-eabi-
endif
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
NDSTOOL ?= ndstool

ARCH    := -march=armv5te -mtune=arm946e-s -mthumb -mthumb-interwork
CALICO  := $(DEVKITPRO)/calico
SPECS   := -specs=$(CALICO)/share/ds9.specs

DEFS := -D__NDS__ -DARM9 -DNDS -DUNIX -DLINUX -D__arm__ \
        -DUSE_KNI=1 -DENABLE_JAVA_DEBUGGER=0 -DPADTABLE=1 \
        -DDISABLE_VERIFIER -DPRINT_BACKTRACE=1 -DCONSOLE_MD \
        -DENABLE_HEAP_COMPACTION=0 -DCHUNKY_HEAP=0 \
        -DPLATFORMNAME='"j2me"' -DDOJA_NATIVE_SCRATCHPAD=1

LIBNDS_INC := $(DEVKITPRO)/libnds/include
LIBNDS_LIB := $(DEVKITPRO)/libnds/lib
CALICO_INC := $(CALICO)/include
CALICO_LIB := $(CALICO)/lib
FAT_INC := $(firstword $(foreach d,$(LIBNDS_INC) $(DEVKITPRO)/libfat/include,$(if $(wildcard $(d)/fat.h),$(d))))
FAT_LIB := $(firstword $(foreach d,$(LIBNDS_LIB) $(DEVKITPRO)/libfat/lib,$(if $(wildcard $(d)/libfat.a),$(d))))
ARM7_ELF := $(CALICO)/bin/ds7_maine.elf

CFLAGS  := $(ARCH) -std=gnu99 -O2 -g -ffunction-sections -fdata-sections -fcommon \
           -Wall -Wno-unused-function -Wno-unused-variable -Wno-missing-braces \
           -Wno-pointer-sign -Wno-implicit-function-declaration \
           -Wno-incompatible-pointer-types -Wno-builtin-declaration-mismatch \
           -Wno-strict-aliasing -Wno-dangling-pointer -Wno-misleading-indentation \
           $(DEFS) $(addprefix -I,$(INCLUDES)) -I$(CALICO_INC) -I$(LIBNDS_INC) \
           $(if $(FAT_INC),-I$(FAT_INC)) -include include/kvm_stdio_redirect.h
LDFLAGS := $(ARCH) $(SPECS) -Wl,-Map,$(BUILD)/$(TARGET).map -Wl,--gc-sections
LIBS    := -L$(LIBNDS_LIB) -L$(DEVKITPRO)/libfat/lib -L$(CALICO_LIB) \
           -lfat -lnds9 -lcalico_ds9 -lm -lgcc

CFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
OFILES := $(CFILES:.c=.o)
OBJS   := $(addprefix $(BUILD)/,$(OFILES)) \
          $(BUILD)/embedded_game_jar.o \
          $(BUILD)/embedded_doja_scratchpad_lz7b.o \
          $(BUILD)/embedded_osnd_native_pcm.o \
          $(BUILD)/embedded_doja_jpfont_bin.o \
          $(BUILD)/embedded_doja_cp932_tbl.o

vpath %.c $(SOURCES)

.PHONY: all clean check env
all: check $(TARGET).nds

check:
	@echo "DEVKITPRO=$(DEVKITPRO)"
	@echo "DEVKITARM=$(DEVKITARM)"
	@echo "FAT header=$(if $(FAT_INC),$(FAT_INC)/fat.h,NOT FOUND)"
	@echo "FAT library=$(if $(FAT_LIB),$(FAT_LIB)/libfat.a,NOT FOUND)"
	@echo "[CHECK] DoJa port version: v169"
	@test -x "$(CC)" || (echo "Missing devkitARM compiler: $(CC)"; exit 1)
	@test -f "$(CALICO_INC)/calico.h" || (echo "Missing Calico headers"; exit 1)
	@test -n "$(FAT_INC)" || (echo "Missing fat.h"; exit 1)
	@test -n "$(FAT_LIB)" || (echo "Missing libfat.a"; exit 1)
	@test -f "$(CALICO)/share/ds9.specs" || (echo "Missing Calico ARM9 specs"; exit 1)
	@test -f "$(ARM7_ELF)" || (echo "Missing ARM7 binary"; exit 1)
	@test -f "build_doja/prepared_v169.ok" || (echo "Missing v168 preparation marker"; exit 1)
	@grep -Eq '^TARGET := [a-z0-9_]+$$' standalone_game.mk || (echo "Wrong standalone_game.mk"; exit 1)
	@grep -q '^#define DOJA_SOURCE_PORT_VERSION 169$$' include/doja_port_version.h || (echo "Wrong source version"; exit 1)
	@grep -Fq 'xstrcmp(methodSignature, "(I[I[I[I[IIIII)I") == 0' kvm/VmCommon/src/native.c || (echo "Missing v168 int-return NativeJ3D.primitives late binding"; exit 1)
	@grep -q '^#define DOJA_PORT_BUILD_VERSION 169$$' include/standalone_game.h || (echo "Wrong generated version"; exit 1)
	@test -f doja_port/doja_src/nds/doja/image/IndexedBmpDecoder.java || (echo "Missing v168 indexed BMP decoder"; exit 1)
	@test "$$(grep -c 'KNI_StartHandles' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c)" -gt 0 -a "$$(grep -c 'KNI_StartHandles' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c)" -eq "$$(grep -c 'KNI_EndHandles' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c)" || (echo "Unbalanced NativeJ3D KNI handle scopes"; exit 1)
	@grep -q '0x7C1F' kvm/VmSkel/src/Java_nds_Video.c || (echo "Missing Pstros magenta transparency fix"; exit 1)
	@test -f "$(EMBEDDED_JAR)" || (echo "Missing $(EMBEDDED_JAR)"; exit 1)
	@test -f "$(EMBEDDED_AUDIO)" || (echo "Missing $(EMBEDDED_AUDIO)"; exit 1)
	@test -f "$(EMBEDDED_SCRATCHPAD)" || (echo "Missing $(EMBEDDED_SCRATCHPAD)"; exit 1)
	@test -f "$(EMBEDDED_JPFONT)" || (echo "Missing $(EMBEDDED_JPFONT)"; exit 1)
	@test -f "$(EMBEDDED_CP932)" || (echo "Missing $(EMBEDDED_CP932)"; exit 1)
	@grep -q '_binary_embedded_doja_jpfont_bin_start' kvm/VmExtra/src/loaderFile.c || (echo "Missing v168 zero-copy JP font bridge"; exit 1)
	@grep -q '_binary_embedded_doja_cp932_tbl_start' kvm/VmExtra/src/loaderFile.c || (echo "Missing v168 zero-copy CP932 bridge"; exit 1)
	@grep -q 'OFFLINE HTTP JAR: mons.dat' doja_port/doja_src/com/sun/cldc/io/j2me/http/Protocol.java || (echo "Missing v169 Monster Hunter mons.dat offline bridge"; exit 1)
	@grep -q 'GFX DIRECT: unlock(false) present' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 direct Graphics present fix"; exit 1)
	@grep -q 'J3D FIG113 len=' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 Figure gameplay renderer"; exit 1)
	@grep -q 'PLAY169 PRIM#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 PrimitiveArray gameplay renderer/diagnostics"; exit 1)
	@grep -q 'public static native int primitives' doja_port/doja_src/nds/doja/NativeJ3D.java || (echo "Missing v168 primitives return-value bridge"; exit 1)
	@grep -q 'KNI_RETURNTYPE_INT Java_nds_doja_NativeJ3D_primitives' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 primitive return implementation"; exit 1)
	@! grep -q 'lastPrimitiveFaces' doja_port/doja_src/nds/doja/NativeJ3D.java || (echo "Obsolete v165 lastPrimitiveFaces native declaration remains"; exit 1)
	@! grep -q 'lastPrimitiveFaces' kvm/VmSkel/src/nativeFunctionTableGBA.c || (echo "Obsolete v165 lastPrimitiveFaces native table entry remains"; exit 1)
	@grep -q 'bind-pose animation pending' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 Figure bind-pose gameplay marker"; exit 1)
	@grep -q 'if(!play96FrameDirty)' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 empty-flush guard"; exit 1)
	@grep -q 'MODE_5_3D | DISPLAY_BG3_ACTIVE' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 2D+3D gameplay composition"; exit 1)
	@grep -q 'J3D BMP169 INDEXED id=' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v169 full-resolution indexed BMP upload"; exit 1)
	@grep -q 'GL_RGB256' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 RGB256 texture path"; exit 1)
	@grep -q 'glColorTableEXT(0,0,256' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 texture palette upload"; exit 1)
	@! grep -q 'swizzle_direct_texture' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Obsolete manual texture swizzle still present"; exit 1)
	@grep -q 'glEnable(GL_TEXTURE_2D); /\* v133 stability fix retained through swap \*/' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 global texture-enable stability fix"; exit 1)
	@grep -q 'static const unsigned char ZERO\[5\]' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing V169 screen badge"; exit 1)
	@grep -q 'PLAY169 TICK: global present-driven gameplay active' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 global present flush fallback"; exit 1)
	@grep -q 'restoreLegacy3DContext' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 per-Graphics J3D context restore"; exit 1)
	@grep -q 'PLAY169 TARGET ' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 J3D target routing"; exit 1)
	@grep -q 'PLAY169 SCENEIMG latch 240x320' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 persistent gameplay Image latch"; exit 1)
	@grep -q 'PLAY169 FIGUNKNOWN drop' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 unknown Figure suppression"; exit 1)
	@grep -q 'PLAY169 FIGBUF#' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 pre-latch Figure buffer"; exit 1)
	@grep -q 'PLAY169 FIGREPLAY#' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 post-latch Figure replay"; exit 1)
	@grep -q 'legacyPendingReplayRequested' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 Figure replay latch trigger"; exit 1)
	@grep -q 'IMAGE-SKIP' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 off-screen suppression"; exit 1)
	@grep -q 'play134_draw_figure_local_probe' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 bounded Figure fallback"; exit 1)
	@grep -q 'PLAY169 FIGCAM#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 Figure camera-space diagnostics"; exit 1)
	@grep -q 'PLAY169 FIGMOVE#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 conservative Figure screen-offset recovery"; exit 1)
	@grep -q 'PLAY169 FIGSTAT d=' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 persistent Figure summary"; exit 1)
	@grep -q 'PLAY169 FIGZTRY#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 adaptive Figure depth preflight"; exit 1)
	@grep -q 'PLAY169 FIGCAMFIX#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 actor-gated camera-space Figure recovery"; exit 1)
	@grep -q 'PLAY169 MAPREADY age=' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 present-age map-ready gate"; exit 1)
	@grep -q 'PLAY169 MAPBEST faces=' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 strongest drawn-map capture"; exit 1)
	@grep -q 'PLAY169 MAPJOIN slot=' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v169 positive-map actor join"; exit 1)
	@grep -q 'v169: actor must stay opaque' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v169 opaque actor poly format"; exit 1)
	@grep -q 'restoreLegacy3DContext(true,true)' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 live Figure context restore"; exit 1)
	@grep -q 'PLAY169 MAPSNAP#' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 gameplay PrimitiveArray snapshot"; exit 1)
	@grep -q 'LEGACY_MAP_READY_PRESENT_DELAY = 90' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 90-present stability gate"; exit 1)
	@grep -q 'PLAY169 MAPLATCH present=' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 gameplay-present latch"; exit 1)
	@grep -q 'if (!legacyGameplayComposeSeen) return false;' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 pre-map Figure hard gate"; exit 1)
	@grep -q 'PLAY169 FIGVFILTER#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 visible-face actor filter"; exit 1)
	@grep -q 'PLAY169 FIGAFILTER#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 active-pattern tiny-Figure filter"; exit 1)
	@grep -q 'stateFlags & 16' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 strict queued-actor bit"; exit 1)
	@grep -q 'legacyKnownActorFigures' doja_port/doja_src/com/nttdocomo/ui/Graphics.java || (echo "Missing v168 known-actor Figure route"; exit 1)
	@grep -q '(stateFlags & 8)' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 actor-only recovery flag"; exit 1)
	@grep -q 'PLAY169 FIGNOREC#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 non-actor recovery suppression diagnostic"; exit 1)
	@grep -q 'static unsigned long play142FigMoveCount;' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 Figure move counter declaration"; exit 1)
	@grep -q 'play142LastFigDraw,play142LastFigProj,play142LastFigValid,play142LastFigActive' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 Figure summary state declarations"; exit 1)
	@grep -q 'patternMask' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 Figure pattern-mask renderer"; exit 1)
	@grep -q 'PLAY169 FIGRESCUE#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 Figure rescue transform"; exit 1)
	@grep -q 'if(0 && drawn==0 && texHandle>=0 && m->verts>0 && centerY==200)' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 disabled synthetic Figure rescue guard"; exit 1)
	@grep -q 'PLAY169 REJS#' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 primitive side-reject diagnostics"; exit 1)
	@grep -q 'PLAY169 PRIMSKIP' kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c || (echo "Missing v168 primitive rescue/skip diagnostics"; exit 1)
	@grep -q 'J3D LOOKAT TARGET v69' doja_port/doja_src/com/nttdocomo/opt/ui/j3d/AffineTrans.java || (echo "Missing v168 3D lookAt target fix"; exit 1)
	@test "$$(wc -c < "$(EMBEDDED_SCRATCHPAD)")" -eq "$$(awk '/DOJA_SCRATCHPAD_WRAPPER_SIZE/{print $$3; exit}' include/standalone_game.h)" || (echo "ScratchPad wrapper size mismatch"; exit 1)
	@grep -q '_binary_embedded_doja_scratchpad_lz7b_start' kvm/VmExtra/src/resource.c || (echo "Missing embedded LZ77 ScratchPad backend"; exit 1)
	@grep -q 'dojaSpLz77Decode' kvm/VmExtra/src/resource.c || (echo "Missing native LZ77 decoder"; exit 1)
	@! grep -q 'nitroFSInit' kvm/VmSkel/src/nds_main.c || (echo "Blocking NitroFS boot path still present"; exit 1)
	@command -v $(NDSTOOL) >/dev/null 2>&1 || (echo "Missing ndstool in PATH"; exit 1)

$(TARGET).nds: $(BUILD)/$(TARGET).elf
	$(NDSTOOL) -c $@ -9 $< -7 $(ARM7_ELF) -b $(NDS_ICON) \
		"$(TEXT1);$(TEXT2);$(TEXT3)" \
		-g "$(NDS_GAME_CODE)" $(NDS_MAKER_CODE) $(NDS_INTERNAL_TITLE) 0

$(BUILD)/embedded_game_jar.o: $(EMBEDDED_JAR) | $(BUILD)
	cp $< $(BUILD)/embedded_game.jar
	cd $(BUILD) && $(OBJCOPY) -I binary -O elf32-littlearm -B arm \
		--rename-section .data=.rodata,alloc,load,readonly,data,contents \
		embedded_game.jar embedded_game_jar.o

$(BUILD)/embedded_doja_scratchpad_lz7b.o: $(EMBEDDED_SCRATCHPAD) | $(BUILD)
	cp $< $(BUILD)/embedded_doja_scratchpad.lz7b
	cd $(BUILD) && $(OBJCOPY) -I binary -O elf32-littlearm -B arm \
		--rename-section .data=.rodata,alloc,load,readonly,data,contents \
		embedded_doja_scratchpad.lz7b embedded_doja_scratchpad_lz7b.o

$(BUILD)/embedded_osnd_native_pcm.o: $(EMBEDDED_AUDIO) | $(BUILD)
	cp $< $(BUILD)/embedded_osnd_native.pcm
	cd $(BUILD) && $(OBJCOPY) -I binary -O elf32-littlearm -B arm \
		--rename-section .data=.rodata,alloc,load,readonly,data,contents \
		embedded_osnd_native.pcm embedded_osnd_native_pcm.o

$(BUILD)/embedded_doja_jpfont_bin.o: $(EMBEDDED_JPFONT) | $(BUILD)
	cp $< $(BUILD)/embedded_doja_jpfont.bin
	cd $(BUILD) && $(OBJCOPY) -I binary -O elf32-littlearm -B arm \
		--rename-section .data=.rodata,alloc,load,readonly,data,contents \
		embedded_doja_jpfont.bin embedded_doja_jpfont_bin.o

$(BUILD)/embedded_doja_cp932_tbl.o: $(EMBEDDED_CP932) | $(BUILD)
	cp $< $(BUILD)/embedded_doja_cp932.tbl
	cd $(BUILD) && $(OBJCOPY) -I binary -O elf32-littlearm -B arm \
		--rename-section .data=.rodata,alloc,load,readonly,data,contents \
		embedded_doja_cp932.tbl embedded_doja_cp932_tbl.o

$(BUILD)/$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

HOT_ARM_OBJECTS := $(BUILD)/vmcommon_08_interpret.o $(BUILD)/vmcommon_09_execute.o \
                   $(BUILD)/vmcommon_01_cache.o $(BUILD)/vmcommon_10_loader.o \
                   $(BUILD)/vmcommon_17_stackmap.o \
                   $(BUILD)/vmextra_01_jar.o $(BUILD)/vmextra_02_inflate.o \
                   $(BUILD)/vmextra_03_resource.o $(BUILD)/vmskel_17_Java_nds_Video.o
$(HOT_ARM_OBJECTS): CFLAGS := $(filter-out -mthumb -O2,$(CFLAGS)) -marm -O3 -fomit-frame-pointer

$(BUILD)/vmskel_05_printf.o: CFLAGS += -DKVM_STDIO_IMPLEMENTATION=1

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD) $(TARGET).nds unprepared.nds

env:
	@echo "TARGET=$(TARGET)"
	@echo "EMBEDDED_SCRATCHPAD=$(EMBEDDED_SCRATCHPAD)"
	@echo "CC=$(CC)"
