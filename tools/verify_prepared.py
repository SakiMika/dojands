#!/usr/bin/env python3
import argparse, json, struct, zipfile, re
from pathlib import Path

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--project', default='.')
    project = Path(ap.parse_args().project).resolve()

    marker_path = project / 'build_doja/prepared_v169.ok'
    if not marker_path.is_file():
        print('[ERROR] missing prepared_v169.ok')
        return 1
    marker = json.loads(marker_path.read_text(encoding='utf-8'))
    if marker.get('port_version') != 169:
        print('[ERROR] marker port version is not 169')
        return 1
    if marker.get('edition') != 'monster-hunter':
        print('[ERROR] marker edition is not monster-hunter')
        return 1

    vh = (project / 'include/doja_port_version.h').read_text(encoding='utf-8')
    sh = (project / 'include/standalone_game.h').read_text(encoding='utf-8')
    mk = (project / 'standalone_game.mk').read_text(encoding='utf-8')
    prep = (project / 'tools/prepare_doja.py').read_text(encoding='utf-8')

    checks = [
        ('source version', '#define DOJA_SOURCE_PORT_VERSION 169' in vh),
        ('source tag', '#define DOJA_SOURCE_PORT_TAG "v169"' in vh),
        ('build version', '#define DOJA_PORT_BUILD_VERSION 169' in sh),
        ('version text', 'v169 Monster Hunter' in sh),
        ('header edition', 'DoJa-Source-Edition: MonsterHunter' in sh),
        ('ROM banner', 'TEXT2 := DoJa v169 Monster Hunter' in mk),
        ('prepare version', re.search(r'^PORT_VERSION\s*=\s*169\s*$', prep, re.M) is not None),
        ('prepare edition', "'edition': 'monster-hunter'" in prep),
    ]
    for name, ok in checks:
        if not ok:
            print('[ERROR] failed:', name)
            return 1

    with zipfile.ZipFile(project / 'embedded/game.jar') as z:
        manifest = z.read('META-INF/MANIFEST.MF')
        graphics = z.read('com/nttdocomo/ui/Graphics.class')
        audio = z.read('com/nttdocomo/ui/AudioPresenter.class')
        inner = z.read('com/nttdocomo/ui/AudioPresenter$1.class')

        if b'DoJa-Port-Version: 169' not in manifest:
            print('[ERROR] game.jar manifest is not v169')
            return 1
        if b'DoJa-Source-Edition: MonsterHunter' not in manifest:
            print('[ERROR] game.jar manifest is not MonsterHunter')
            return 1
        if (b'PLAY169 TARGET ' not in graphics or b'IMAGE-GAME' not in graphics or
            b'PLAY169 FIGBUF#' not in graphics or b'PLAY169 MAPBEST faces=' not in graphics or b'PLAY169 MAPJOIN slot=' not in graphics or b'PLAY169 MAPSNAP#' not in graphics):
            print('[ERROR] Graphics.class is not the v169 positive-map actor-join build')
            return 1
        if struct.unpack('>HH', graphics[4:8]) != (3, 45):
            print('[ERROR] Graphics.class is not Java 45.3')
            return 1
        if b'getCurrentTime' not in audio:
            print('[ERROR] v169 AudioPresenter fix missing')
            return 1
        if any(i.compress_type != zipfile.ZIP_STORED for i in z.infolist()):
            print('[ERROR] game.jar is not fully STORED')
            return 1

    j3d = (project / 'kvm/VmSkel/src/Java_nds_doja_NativeJ3D.c').read_text(encoding='utf-8')
    native_c = (project / 'kvm/VmCommon/src/native.c').read_text(encoding='utf-8')
    if 'xstrcmp(methodSignature, "(I[I[I[I[IIIII)I") == 0' not in native_c:
        print('[ERROR] v169 NativeJ3D.primitives late-native descriptor is not int-returning')
        return 1
    graphics_src = (project / 'doja_port/doja_src/com/nttdocomo/ui/Graphics.java').read_text(encoding='utf-8')
    if 'PLAY169 FIGBUF#' not in graphics_src or 'PLAY169 MAPBEST faces=' not in graphics_src or 'PLAY169 MAPJOIN slot=' not in graphics_src or 'PLAY169 MAPSNAP#' not in graphics_src or 'legacyBestMapFaces' not in graphics_src:
        print('[ERROR] v169 positive-map actor-join logic missing')
        return 1
    if 'PLAY169 FIGCTX#' not in j3d or 'PLAY169 FIGALT#' not in j3d or 'PLAY169 EMPTY' not in j3d:
        print('[ERROR] v169 Figure context diagnostics missing')
        return 1
    if 'J3D BMP169 INDEXED' not in j3d:
        print('[ERROR] v169 indexed texture diagnostic tag missing')
        return 1
    if 'PLAY169 FIGOFF#' not in j3d:
        print('[ERROR] v169 non-drawing Figure diagnostic missing')
        return 1
    if 'PLAY169 FIGMOVE#' not in j3d or 'PLAY169 FIGSTAT d=' not in j3d:
        print('[ERROR] v169 conservative Figure placement recovery/summary missing')
        return 1
    if 'if(0 && drawn==0 && texHandle>=0 && m->verts>0 && centerY==200)' not in j3d:
        print('[ERROR] v169 synthetic Figure rescue is not disabled')
        return 1
    if 'int safe=play134_draw_figure_local_probe' in j3d:
        print('[ERROR] v169 synthetic Figure local probe is still active')
        return 1
    if ('show90_glyph3x5(x,y,ONE,sc);x+=8;' not in j3d or
        'show90_glyph3x5(x,y,SIX,sc);x+=8;' not in j3d or
        'show90_glyph3x5(x,y,NINE,sc);' not in j3d):
        print('[ERROR] v169 badge is not V169')
        return 1

    if 'PLAY169 JSTAT fl=' not in graphics_src or 'PLAY169 COMPOSE3D#' not in graphics_src:
        print('[ERROR] v169 persistent Figure/compose diagnostics missing')
        return 1

    required_fig_state = [
        'static unsigned long play142FigMoveCount;',
        'play142LastFigMoveX,play142LastFigMoveY,play142LastFigMoveFaces',
        'play142LastFigDraw,play142LastFigProj,play142LastFigValid,play142LastFigActive',
        'play142LastFigBoxL,play142LastFigBoxR,play142LastFigBoxT,play142LastFigBoxB',
    ]
    if not all(token in j3d for token in required_fig_state):
        print('[ERROR] v169 Figure diagnostic state declarations missing')
        return 1


    if 'PLAY169 FIGDEPTH#' not in j3d or 'PLAY169 FIGZTRY#' not in j3d or 'play144LastTryReason' not in j3d:
        print('[ERROR] v169 adaptive Figure depth recovery/diagnostics missing')
        return 1
    if 'PLAY169 FIGSTAT d=' not in j3d or 'zr=%d' not in j3d or 'zs=%ld,%ld,%ld' not in j3d:
        print('[ERROR] v169 persistent Figure depth-attempt summary missing')
        return 1


    if 'PLAY169 FIGCAMFIX#' not in j3d or 'PLAY169 FIGCAMTRY#' not in j3d or 'PLAY169 CAMSTAT' not in j3d:
        print('[ERROR] v169 actor-gated camera-space Figure recovery missing')
        return 1
    if ('PLAY169 MAPREADY age=' not in graphics_src or 'PLAY169 MAPWAIT ' not in graphics_src or
        'LEGACY_MAP_READY_PRESENT_DELAY = 90' not in graphics_src or 'legacyGameplayComposeSeen' not in graphics_src or
        'legacyKnownActorFigures' not in graphics_src):
        print('[ERROR] v169 present-age map-ready/known-actor Figure gating missing')
        return 1
    if '(stateFlags & 8)' not in j3d or 'm->faces>=128' not in j3d or 'activeVerts>=384' not in j3d:
        print('[ERROR] v169 actor-only recovery complexity gate missing')
        return 1
    if 'PLAY169 FIGNOREC#' not in j3d:
        print('[ERROR] v169 non-actor recovery suppression diagnostic missing')
        return 1

    if 'PLAY169 FIGAFILTER#' not in j3d or '(stateFlags & 16)' not in j3d or 'patternMatches < 24 || activeVerts < 96' not in j3d:
        print('[ERROR] v169 active-pattern tiny-Figure filter missing')
        return 1
    if 'PLAY169 FIGVFILTER#' not in j3d or 'preVisibleFaces<64' not in j3d:
        print('[ERROR] v169 visible-face actor filter missing')
        return 1

    if '| 8 | 16' not in graphics_src and '|8|16' not in graphics_src:
        print('[ERROR] v169 strict queued-actor flag missing in Graphics')
        return 1

    starts = j3d.count('KNI_StartHandles')
    ends = j3d.count('KNI_EndHandles')
    if starts <= 0 or starts != ends:
        print('[ERROR] NativeJ3D KNI scope imbalance:', starts, ends)
        return 1


    native_j3d = (project / 'doja_port/doja_src/nds/doja/NativeJ3D.java').read_text(encoding='utf-8')
    if ('public static native int primitives' not in native_j3d or 'lastPrimitiveFaces' in native_j3d or
        'KNI_RETURNTYPE_INT Java_nds_doja_NativeJ3D_primitives' not in j3d or 'PLAY169 MAPBEST faces=' not in graphics_src or 'PLAY169 MAPJOIN slot=' not in graphics_src):
        print('[ERROR] v169 primitive return-value/positive-map actor join logic missing')
        return 1
    if 'PLAY169 FIGRFILTER stage=depth' not in j3d or 'PLAY169 FIGRFILTER stage=cam' not in j3d:
        print('[ERROR] v169 recovery visible-face filters missing')
        return 1
    if 'v169: actor must stay opaque' not in j3d:
        print('[ERROR] v169 opaque actor poly format missing')
        return 1
    print('[OK] DoJa v169 Monster Hunter FULL SOURCE: not Empty; primitive return-value + live positive-map actor join + opaque actor + post-recovery visible-face filtering retained; KNI scopes balanced')
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
