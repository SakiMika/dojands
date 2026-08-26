# Monster Hunter DoJa/DSi changelog

## v169 — 2026-08-25
- Bumped the active Monster Hunter port build from v168 to v169.
- v168 proved the hunter can render with the recovered Figure transform, but its delayed `MAPCOMBINE` rebuilt only one terrain batch, producing an incomplete/incorrect scene and a translucent-looking actor.
- Removed the delayed strongest-map synthetic combine at `MAPREADY`.
- The queued pattern-0 hunter is now appended immediately after the first **real** `PrimitiveArray` call that returns `mapFaces > 0`, via `PLAY169 MAPJOIN ...`; the game then continues building/presenting its original frame normally.
- Queued actors still remaining at `MAPREADY` are treated as stale and dropped (`PLAY169 MAPDROP late=...`).
- Forced strict actor passes (`stateFlags & 8`) to use alpha 31 even if the original queued state carried the semi-transparent flag, preventing the hunter from being blended with the terrain.
- Kept depth/camera recovery plus `FIGAFILTER`, `FIGVFILTER`, and post-recovery `FIGRFILTER` guards.
- Updated the on-screen badge to `V169`.
- Package remains the **Monster Hunter/game edition** (not Empty); historical notes remain consolidated in this `changelog.md`.

## v168 — 2026-08-25
- Bumped the active Monster Hunter port build from v167 to v168.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header/banner/marker/manifest/runtime tags/filenames to v168.
- Historical notes remain consolidated in `changelog.md`; no scattered build-status logs were added.

### Strongest drawn-map snapshot + actor combine
- v167 reaches a clean stable map and ends with `MAPREADY ... queued=1` / `MAPDROP queued=1`; this proves the remaining actor is still only available in the pre-map queue.
- Previous combined-frame attempts cached the last arbitrary gameplay PrimitiveArray, which could be a six-face or zero-draw batch. v168 now keeps the **strongest map batch actually reported as drawn by NativeJ3D** (`MAPBEST faces=...`).
- Before the normal post-MAPREADY present, v168 redraws that strongest verified terrain batch, then appends exactly one pattern-0 hunter candidate to the same native command buffer (`MAPCOMBINE best=... redraw=...`). It deliberately does not flush from the combine function.
- Immediate pre-MAPREADY actor joining is disabled so the queue remains intact until a visible map has been confirmed.
- Existing post-recovery visible-face filters (`FIGRFILTER`) remain enabled to reject the historical white/magenta slab after depth/camera recovery.
- Updated the hardware badge to `V168`.

## v167 — 2026-08-24
- Bumped the active Monster Hunter port build from v166 to v167.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header/marker/manifest/runtime tags/filenames to v167.

### NativeJ3D.primitives late-binding fix
- Fixed the actual cause of the v166 fatal error `Native method: nds/doja/NativeJ3D::primitives not found`.
- `NativeJ3D.primitives(...)` was changed to return `int` in v166, but the ROMIZING late-native binder in `kvm/VmCommon/src/native.c` still matched the old `(... )V` descriptor.
- Updated the descriptor to `(I[I[I[I[IIIII)I`, matching the current Java declaration and native implementation.
- Added Makefile/verifier checks for this exact descriptor so future builds cannot silently regress to the old void signature.
- Gameplay/J3D logic is otherwise unchanged from v166.

## v166 — 2026-08-24
- Bumped the active Monster Hunter port build from v165 to v166 to avoid confusion with the crashing package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header/banner/marker/manifest/runtime tags/filenames to v166.
- Historical notes remain consolidated in `changelog.md`; old scattered build/status logs are not reintroduced.

### Fix native-method crash from `lastPrimitiveFaces()`
- v165 crashed with `Native method: nds/doja/NativeJ3D::lastPrimitiveFaces not found`.
- Removed that standalone native method entirely.
- Changed the already-established `NativeJ3D.primitives(...)` bridge from `void` to `int`; it now directly returns the number of faces emitted by the PrimitiveArray submission.
- `Graphics.renderPrimitives()` receives `mapFaces` from that existing native call, so no new native lookup is required.
- Removed `lastPrimitiveFaces` from the Java declaration and both KVM native function tables.
- Recompiled all DoJa compatibility classes from source and patched them to Java 45.3; `game.jar` remains fully STORED.
- Runtime map/actor logic is otherwise unchanged from v165.

## v165 — 2026-08-24
- Bumped the active Monster Hunter port build from v164 to v165.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and retained the single `changelog.md` history.

### Join actor only after a PrimitiveArray actually draws
- Added native `lastPrimitiveFaces()`. The buffered actor no longer joins the earlier zero-draw `PRIMSKIP` batch.
- Only after NativeJ3D reports `mapFaces > 0`, Java submits the last queued `pattern=0` actor into that same native command buffer. Log: `PLAY165 MAPJOIN slot=... mapFaces=...`.
- Zero-draw batches log `PLAY165 MAPDRAW faces=0 queued=...` and leave the actor queued.

### Block the recurring recovered 12-face overlay
- Added visible-face preflight after depth recovery and camera recovery.
- Strict recovery with fewer than 64 visible faces is rejected before polygons are emitted: `PLAY165 FIGRFILTER stage=depth|cam ...`.
- Known live actor calls with nonzero pattern are dropped as `PLAY165 FIGPATDROP`.
- Recompiled DoJa compatibility classes from source; class version remains Java 45.3.

## v164 — 2026-08-24
- Fixed boot-time `java/lang/ClassFormatError: Invalid constant pool entry` from v163.
- Root cause: prior packages modified UTF-8 strings directly inside `Graphics.class`; replacements with different byte lengths corrupted the class-file constant pool.
- Recompiled the complete DoJa compatibility layer from the current v164 Java source, then used the project helper to patch only the class-file version header to Java 45.3.
- Rebuilt `embedded/game.jar` with those freshly compiled classes; all JAR entries remain STORED. No raw string mutation is applied to `Graphics.class` in v164.
- Rendering behavior is otherwise retained from v163 (`MAPDROP`, `FIGLIVE`, `FIGUNLIVE`, active-pattern/visible-face filters).
- Corrected the on-screen badge source to `V164`.
- Package remains the **Monster Hunter/game edition**, not Empty.

## v163 — 2026-08-24
- Bumped the active Monster Hunter port build from v162 to v163 to avoid confusion with the failed build package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header/banner/marker/manifest/runtime tags/filename to v163.

### Build-fix: remove stale MAPDEFER validation
- Fixed `Makefile` line 149: v162 runtime had already removed `MAPDEFER`, but the build check still required `PLAY... MAPDEFER slot=` and therefore aborted before compilation.
- The check now requires the actual v163 runtime path: `PLAY163 MAPDROP queued=`.
- Normalized stale build-check error labels so future logs identify v163 instead of old v160/v161 generations.
- Runtime rendering behavior is otherwise unchanged from v162.

## v162 — 2026-08-23
- Bumped the active Monster Hunter port build from v161 to v162 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v162.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Drop deferred pre-map replay again; probe fresh post-map Figure instances
- Removed the v161 single-actor `MAPDEFER` replay because testing showed it still reproduced the same old failure cycle: hunter on the black transition frame followed by the white/magenta overlay.
- Restored `MAPDROP queued=...` at `MAPREADY`, clearing the stale pre-map Figure queue again.
- Kept the normal live post-map actor Figure route and added a bounded fallback route for up to two **fresh unknown gameplay-context pattern==0** Figure calls: `PLAY162 FIGUNLIVE#...`.
- Unknown post-map Figure passes continue to be dropped by default, while the native active-pattern and visible-face Figure filters remain in place.
- Updated the on-screen version badge to `V162`.

## v161 — 2026-08-23
- Bumped the active Monster Hunter port build from v160 to v161.
- Kept the package as the **Monster Hunter/game edition** (not Empty); history stays consolidated in `changelog.md`.

### Deferred single-actor submit after map composition
- v160 reached `MAPREADY` with `queued=4`, then dropped the queue; no later live actor call appeared. The hunter therefore exists only in the pre-map submissions.
- v161 waits until the gameplay Image has already been copied to the Canvas, selects one conservative queued actor candidate (prefer the last `pattern==0` entry), submits it to NativeJ3D, and deliberately does **not** flush there.
- The normal Canvas present will flush the 2D map first and NativeJ3D second. This isolates whether the old black hunter frame came from flushing the actor before the map Canvas was presented.
- Added `PLAY161 MAPDEFER slot=...`; kept the active-pattern/visible-face corruption filters.
- Recompiled the DoJa compatibility classes from the v161 source and patched class files back to Java 45.3.

## v160 — 2026-08-23
- Bumped the active Monster Hunter build from v159 to v160.
- Fixed the stale `make check` rules that still required removed v158 diagnostics (`MAPLATE`, `stage=firstmap`, `FIGSYNCBUF`).
- Build checks now match the actual v160 runtime path: `MAPDROP` plus live post-map `FIGLIVE`.
- Recompiled the DoJa compatibility classes from the current source and re-embedded them as Java 45.3 so `Graphics.class` is no longer just a renamed older bytecode build.
- Corrected the hard-coded on-screen badge to **V160**.
- Runtime gameplay logic otherwise follows v159: stale pre-map Figure queue is dropped; only known live post-map actor Figures may reach NativeJ3D; tiny active/visible Figure filters remain enabled.
- Package remains the **Monster Hunter/game edition**, not Empty; historical notes remain consolidated in this `changelog.md`.

## v159 — 2026-08-23
- Bumped the active Monster Hunter port build from v158 to v159 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v159.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Drop stale pre-map queue again; route only live post-map actor Figures
- Removed the v158 first-map join attempt because testing showed it still recreated the old black-transition hunter frame and the white/magenta overlay cycle.
- At `MAPREADY`, any remaining queued pre-map Figures are dropped again via `PLAY159 MAPDROP queued=...`.
- Added a direct live post-map Figure route for known actor Figures: `PLAY159 FIGLIVE#...`.
- Unknown post-map Figure passes continue to be dropped, while the native tiny active-pattern filters remain in place.
- Updated the on-screen version badge to `V159`.

## v158 — 2026-08-23
- Bumped the active Monster Hunter port build from v157 to v158.
- Kept the package as the **Monster Hunter/game edition** (not Empty); version/header/banner/marker/manifest/runtime tags are aligned to v158.

### First-map actor join
- v157 reached `MAPREADY` with `queued=4`, but no `MAPJOIN` followed. This proves the gameplay terrain PrimitiveArray is submitted only once, before the delayed MAPREADY gate.
- v158 now submits the verified terrain primitive first and immediately drains the queued actor Figures into the **same native command buffer** on that first map submission.
- No manual actor-only flush and no synthetic MAPFRAME rebuild are used. The game's normal flush presents the combined map+actor buffer.
- `PLAY158 MAPJOIN#... stage=firstmap` confirms the new path.
- `PLAY158 MAPLATE ...` is only a fallback diagnostic if any actor remains queued by the later MAPREADY point.
- Retained `FIGAFILTER` and `FIGVFILTER` protections against the recurring white/magenta scratch subset.

## v157 — 2026-08-23
- Bumped the active Monster Hunter port build from v156 to v157 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty); source/header/banner/marker/manifest/runtime tags and build checks are aligned to v157.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Synchronize actors to a real map frame
- `MAPREADY` now arms queued actors (`PLAY157 MAPARM`) instead of replaying/dropping them immediately.
- The next real gameplay `PrimitiveArray` is submitted first; queued actors are replayed into the same NativeJ3D command buffer (`PLAY157 MAPJOIN`) and the game's normal flush presents map+actors together.
- Known post-map actor calls are buffered (`PLAY157 FIGSYNCBUF`) until another real gameplay primitive arrives, preventing actor-only swaps. Unknown post-map Figure passes are dropped pending identification.
- Added `PLAY157 FIGVFILTER#` to reject strict actor passes where only a tiny visible subset survives the current transform, preventing the recurring white/magenta slab.
- Fixed the hard-coded screen badge to **V157**.

## v156 — 2026-08-23
- Bumped the active Monster Hunter port build from v155 to v156 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v156.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Build-fix for stale MAPFRAME check
- Fixed the `Makefile` check that still required `PLAY... MAPFRAME#` even though the runtime logic had already removed MAPFRAME and switched back to `MAPDROP queued=...`.
- Updated build-time version/check text to v156 and refreshed the indexed BMP diagnostic tag to `J3D BMP156 INDEXED`.
- Runtime behavior is otherwise unchanged from v155: queued pre-map Figures are dropped at `MAPREADY`, and only live post-map Figures are allowed to render.

## v155 — 2026-08-22
- Bumped the active Monster Hunter port build from v154 to v155 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v155.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Disable MAPFRAME replay; keep only live post-map Figures
- Removed the synthetic `MAPFRAME` rebuild/replay path introduced in v154 because testing showed it directly recreated the old failures: hunter on the black transition frame and the recurring white/magenta overlay corruption.
- At `MAPREADY`, queued pre-map Figures are dropped again via `PLAY155 MAPDROP queued=...`.
- Kept gameplay PrimitiveArray snapshot diagnostics (`MAPSNAP`) for reference, but no longer use that snapshot to synthesize a combined hardware frame.
- Retained the verified live post-map Figure route plus the global and active-pattern tiny-Figure filters in NativeJ3D.
- Updated the on-screen version badge to `V155`.

## v154 — 2026-08-22
- Bumped the active Monster Hunter port build from v153 to v154.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and kept all history in `changelog.md`.

### Map + actor single-frame replay
- v153 reached a stable visible `MAPREADY` with four buffered Figures, but dropping those Figures leaves the hunter absent.
- v150 showed that flushing buffered actors by themselves produces an actor-only black frame.
- v154 caches the last verified gameplay `PrimitiveArray` and its complete texture/view/projection/clip state.
- At `MAPREADY`, v154 redraws the cached map batch, replays queued actors, then flushes once so map and hunter share the same DS 3D buffer.
- Added `PLAY154 MAPSNAP#...` and `PLAY154 MAPFRAME#...`.
- Retained the active-pattern `FIGAFILTER` used to reject the tiny white/magenta overlay path.

## v153 — 2026-08-22
- Fixed the v152 build-time validation mismatch: Makefile now checks `PLAY153 MAPDROP queued=` instead of the obsolete `MAPREPLAY` token.
- Fixed the malformed `PLAY153 FIGAFILTER` C string literal before it could fail compilation after the Makefile check.
- Recompiled all DoJa compatibility classes and replaced them in `embedded/game.jar`; runtime `Graphics.class` now really contains the MAPDROP behavior from source.
- Updated the native badge to `V153`, synchronized metadata/manifest/marker, and kept the jar fully STORED.
- Package remains the **Monster Hunter/game edition** (not Empty); history remains consolidated in this single file.

## v152 — 2026-08-22
- Bumped the active Monster Hunter port build from v151 to v152 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v152.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Build-fix for stale validation checks
- Fixed `Makefile` check metadata that still printed `v150` and still looked for the old indexed-texture diagnostic tag.
- Updated the validation gate to check `J3D BMP152 INDEXED id=` instead of the stale `BMP150` string.
- Updated the tiny-Figure filter check to the actual runtime diagnostic `PLAY152 FIGAFILTER#...`.
- Normalized stale `v142`/`v150` wording in build-time error messages so future failure logs point to the correct build generation.
- Runtime behavior is otherwise unchanged from v151.

## v151 — 2026-08-22
- Bumped the active Monster Hunter port build from v150 to v151 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v151.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Drop stale pre-map replay; filter tiny active-pattern overlays
- Removed the immediate `MAPREADY` replay introduced in v150. Queued pre-map Figures are now dropped at `MAPREADY`, while post-map live Figure calls continue to route normally.
- Added `PLAY151 MAPDROP queued=...` to show how many stale pre-map actors were discarded.
- Added an active-pattern Figure filter in NativeJ3D to reject tiny subsets (for example the 12-face / 36-vertex white-magenta overlay) even when they come from the large hunter MBAC.
- Added `PLAY151 FIGAFILTER#...` diagnostics for those dropped tiny active-pattern Figure passes.
- Updated the on-screen version badge to `V151`.

## v150 — 2026-08-22
- Bumped the active Monster Hunter port build from v149 to v150 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header/banner/marker/embedded `game.jar`/runtime tags/filename to v150.
- Historical notes remain consolidated in `changelog.md`; no scattered status logs are reintroduced.

### MAPREADY actor replay fix
- v149 reached `MAPREADY` with `queued=4`, but replay was only invoked by a later `renderPrimitives()` call; no later call arrived, so the actor queue remained stuck.
- v150 now replays queued Figures immediately after the verified gameplay Image has been painted and `MAPREADY` is asserted.
- It immediately calls NativeJ3D `flush()` after replay, so the actor frame can become visible even without a subsequent PrimitiveArray submission.
- Added `PLAY150 MAPREPLAY queued=<n> replayTotal=<n>` to verify this path.
- Tiny-Figure filtering, RGB256 texture handling, queued actor snapshots, depth recovery, and camera recovery remain unchanged.

## v149 — 2026-08-22
- Bumped the active Monster Hunter port build from v148 to v149 to avoid confusion with prior diagnostics.
- Kept the package as the **Monster Hunter/game edition** (not Empty); source/header/banner/marker/embedded `game.jar`/runtime tags/output filename are aligned to v149.
- Historical notes remain consolidated in `changelog.md`; no scattered status logs were reintroduced.

### Hardware-visible map-ready gate
- v148 stayed at `MAPBLANK` even while the map was visibly rendered because the 240x320 gameplay Image is hardware-backed and its Java software bitmap can remain blank.
- Removed the software-bitmap blankness requirement from actor replay readiness.
- v149 records the real Canvas present counter at the first verified gameplay context (`PLAY149 MAPLATCH`).
- Queued Figure replay is released only after **90 real Canvas presents** and at least **4 completed compositions** of the exact gameplay Image.
- New diagnostics: `PLAY149 MAPWAIT age=... comp=... blank=...` and `PLAY149 MAPREADY age=... comp=... queued=...`.
- This deliberately trades a short actor-appearance delay for a safer transition: no pre-map actor draw while still allowing replay even when the software Image remains blank.
- The global tiny-Figure filter and actor-only depth/camera recovery from v148 are retained.

## v148 — 2026-08-22
- Bumped the active Monster Hunter port build from v147 to v148.
- Kept the package as the **Monster Hunter/game edition** (not Empty); historical notes remain consolidated in `changelog.md`.

### Visible-map Figure gate
- Fixed the remaining pre-map hunter draw: `legacyFigureHardwareTarget()` can no longer bypass the visible-map gate through the normal `c=120,200` hardware route.
- Figure calls are now buffered until the gameplay image has actually been painted to the Canvas, even if the gameplay context has already latched.
- `MAPREADY` is no longer counted at the start of `drawImage()`. It is recorded only **after a successful compose**, and only when the gameplay image is nonblank.
- New traces: `PLAY148 MAPBLANK#`, `PLAY148 MAPWAIT ... painted-*`, `PLAY148 MAPREADY painted=...`.
- Increased the pending Figure queue from 8 to 16 entries while waiting for a visible map.

### Tiny Figure corruption filter
- The white/magenta map corruption was confirmed to come from a tiny 12-face Figure that could arrive without the strict-actor flag.
- NativeJ3D now drops **all Figure meshes under 128 faces** before polygon submission. The verified hunter model is about 1029 faces, while terrain uses `PrimitiveArray`.
- `PLAY148 FIGFILTER#... strict=...` records rejected tiny Figure calls.
- Existing hunter depth/camera recovery remains enabled for full actor models only.

## v147 — 2026-08-22
- Bumped the active Monster Hunter build from v146 to v147 to avoid mixing test ROMs.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and retained the single `changelog.md` history.

### Map-stable actor replay
- v146 proved that the first compose of the gameplay 240x320 Image can still occur on the black transition frame.
- Queued actor Figures now wait for **8 consecutive composes of the exact latched gameplay Image** before replay.
- Added `PLAY147 MAPWAIT n/8` and `PLAY147 MAPREADY stable=...` diagnostics.

### Scratch-Figure containment
- Queued/known actor Figure submissions now carry a strict actor bit into NativeJ3D.
- Under that strict route, MBAC models below **128 faces are dropped before any polygon draw**, preventing the small scratch Figure that produced the large white/magenta map overlay in v146.
- Added `PLAY147 FIGFILTER#...` diagnostics for filtered scratch Figures.
- The existing synthetic bind-pose/local-probe path remains disabled.
- Existing indexed RGB256 texture path, PrimitiveArray side reject, Figure queue/replay, depth recovery and camera recovery are retained for the large actor model.

## v146 — 2026-08-22
- Bumped the active Monster Hunter port build from v145 to v146.
- Kept the package as the **Monster Hunter/game edition** (not Empty); historical notes remain consolidated in this `changelog.md`.

### Figure timing / map corruption fix
- v145 proved camera translation recovery can reconstruct the hunter-sized model, but it also exposed two side effects: the recovered actor was drawn on the black pre-map frame, and tiny/scratch Figure submissions could later corrupt the map.
- Pre-map Figure replay is now delayed until the real 240x320 gameplay Image has been composed to the visible Canvas at least once (`PLAY146 MAPREADY`).
- Sibling Image Figure routing is no longer broad. Only Figure objects previously observed in the pre-map actor queue can use the post-map actor route.
- Native depth/X/Y recovery now requires an explicit actor flag plus a minimum model complexity (`faces>=128`, `activeVerts>=384`), preventing tiny 12-face scratch Figures from entering the recovery path.
- Added `PLAY146 FIGNOREC#...` diagnostics for non-actor Figures that are intentionally left unmodified.
- Existing texture, PrimitiveArray `PRIMSKIP`, Figure queue/replay, and synthetic local-probe disablement are retained.

## v145 — 2026-08-22
- Bumped the active Monster Hunter gameplay build from v144 to v145.
- Kept the package as the **Monster Hunter/game edition** (not Empty), with version/header/banner/marker/manifest/runtime tags aligned to v145.
- Historical notes remain consolidated in this single `changelog.md`.

### Figure camera-translation recovery
- v144 diagnostics showed the Figure model itself is compact (`span≈349×267×243`) and the Z retry successfully projects all 3087 active vertices, but the resulting Y bbox is tens of thousands of pixels off-screen.
- Added a tightly guarded camera-space translation retry for compact Figures only. It preserves the game matrix rotation, vertex scale, UVs, pattern and recovered depth; it removes only the obviously invalid camera-space model-center translation.
- The retry is bounded to projected boxes up to 192×192 and cannot run as the old synthetic bind-pose/local-probe renderer.
- Added `PLAY145 FIGCAMTRY#`, `PLAY145 FIGCAMFIX#`, and persistent `PLAY145 CAMSTAT` diagnostics.
- Updated the on-screen badge to `V145`.

## v144 — 2026-08-22
- Bumped the active Monster Hunter port build from v143 to v144.
- Kept the package as the **Monster Hunter/game edition** (not Empty); source/header/banner/marker/embedded game.jar/runtime tags/output filename are aligned to v144.
- Historical notes remain consolidated in `changelog.md`; no scattered status logs were added.

### Figure depth recovery v2
- v143 telemetry proves the Figure camera-space Z is about `36028..36271` while the gameplay near/far range is `128..10240`, so all 3087 active vertices are behind the far plane.
- Removed the arbitrary `spanX/spanY <= 4096` gate that prevented v143's Z recovery from even attempting projection.
- Recovery still changes **camera-space Z only** first; it never normalizes/rescales the mesh.
- Added a full projected-bbox safety preflight. Polygons are submitted only when the shifted Figure remains bounded (`<=224x224`), preventing old full-screen slab artifacts.
- Added `PLAY144 FIGZTRY#...` for every depth attempt, including rejected attempts, with reason/span/target/depth-shift/projected bbox.
- Extended persistent `PLAY144 FIGSTAT` with `zr/zs/zt/zd/zp/zb/zn` fields so the exact rejection reason remains visible at flush time.
- Updated the screen badge to `V144`.

## v143 — 2026-08-22
- Bumped the active Monster Hunter port build from v142 to v143 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header/banner/marker/embedded `game.jar`/runtime tags/output filename to v143.
- Historical notes remain consolidated in `changelog.md`; scattered status logs are not reintroduced.

### Figure depth recovery
- v142 runtime diagnostics reached `fc=4/fr=4` but reported `FIGSTAT ... proj=0 valid=0/...`, proving routing is complete and all active Figure vertices are failing near/far depth before projection.
- Added persistent camera-space Z diagnostics (`z=min..max`, `cz`, and current view translation) to `PLAY143 FIGSTAT`.
- Added a conservative `FIGDEPTH` path that shifts only camera-space Z when every Figure vertex fails depth. Rotation, X/Y camera coordinates, UVs, pattern and mesh geometry are preserved.
- Target depth is derived from the active camera-space span and bounded to the configured near/far range; the recovery is limited to coherent actor-sized spans.
- Existing small screen-offset recovery can still be used after depth becomes projectable.
- Synthetic bind-pose/local-probe rendering remains disabled.

## v142 — 2026-08-22
- Bumped the active Monster Hunter port from v141 to v142 to avoid mixing this build with the broken v141 package.
- Fixed the v141 compile failure: `play141FigMoveCount`, `play141LastFigMove*`, `play141LastFigDraw/Proj/Valid/Active`, and `play141LastFigBox*` were referenced by the Figure renderer/flush summary but were never declared.
- Added the corresponding file-global v142 diagnostic state declarations so both `play96_draw_figure_model()` and `NativeJ3D_flush()` share valid state.
- Added Makefile/verifier guards so a future package cannot pass preparation checks if these Figure diagnostic variables are missing.
- Kept the v141 Figure buffer/replay and conservative screen-offset logic unchanged; this release is a compile-fix plus version cleanup, not another rendering heuristic.
- Updated the on-screen badge to `V142`.
- Package remains the **Monster Hunter/game edition**, not Empty. Historical notes remain consolidated in this single `changelog.md`.

## v141 — 2026-08-22
- Bumped the active Monster Hunter port build from v140 to v141.
- Confirmed from the v140 runtime screenshot that Figure routing is no longer the blocker: `fc=4 fr=4 fd=0`, with three pre-latch calls replayed (`fb=3 rp=3`).
- Kept the package as the **Monster Hunter/game edition** (not Empty) and retained the single `changelog.md` history.

### Figure placement pass
- Added a conservative **screen-offset-only** recovery for Figures that have valid depth and a compact projection but are completely outside the LCD.
- The recovery preserves the game's rotation, scale, Z/depth, UVs, pattern mask, and texture. It never normalizes or rescales geometry, unlike the old synthetic probe/rescue paths.
- Recovery is tightly gated to compact actor-sized projected bounds and limited shift distance to avoid the giant-model regressions seen in earlier builds.
- Added `PLAY141 FIGMOVE#...` when this correction actually draws faces.
- Added persistent `PLAY141 FIGSTAT ...` at empty flush so the last Figure projection remains visible even after earlier diagnostics scroll away.
- Synthetic bind-pose/local-probe normalization remains disabled.

## v140 — 2026-08-22
- Bumped the active Monster Hunter port build from v139 to v140.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and synchronized source/header/banner/prepared marker/embedded `game.jar`/runtime tags/output filename to v140.
- Historical notes remain consolidated in `changelog.md`; no separate old status logs were reintroduced.

### Pre-latch Figure buffering
- v139 still reported roughly `fc=4 / fr=1 / fd=3`: most Figure calls occur before the verified map PrimitiveArray context latches, so broad post-latch routing alone cannot recover them.
- v140 buffers up to eight sane 240x320 image-backed Figure submissions while gameplay is not yet latched instead of drawing them on the pre-map black screen.
- On the first verified `c=120,200 / clip=0,64,240,236` gameplay PrimitiveArray pass, the buffered Figures are replayed immediately using the original Graphics3D context snapshots and texture references, then the map context is restored before PrimitiveArray submission.
- Synthetic Figure rescue/local-probe rendering remains disabled, so this does not reintroduce the v134 fake actor or map corruption.
- New diagnostics: `PLAY140 FIGBUF#`, `PLAY140 FIGQUEUE ready=`, `PLAY140 FIGREPLAY#`, and JSTAT counters `fb/rp/fq/bd`.
- On-screen badge updated to `V140`.

## v139 — 2026-08-21
- Bumped the active Monster Hunter port build from v138 to v139 to avoid mixing diagnostic ROMs.
- Kept the package as the **Monster Hunter/game edition** (not Empty); source/header, ROM/banner metadata, prepared marker, embedded `game.jar`, runtime tags, filenames and build checks are aligned to v139.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Post-gameplay broad Figure routing
- v138 still shows about `fc=4 / fr=1 / fd=3`, so three actor Figure calls are coming from sibling Graphics/Image targets rather than the single latched scene Image.
- After the verified gameplay pass has latched, v139 routes every sane Figure target to NativeJ3D. Before gameplay latch, those calls remain blocked, so the old pre-map model leak stays suppressed.
- Removed the redundant NativeJ3D center-range gate; Java is now the authoritative post-gameplay route gate.
- Sibling actor Images are not marked hardware-backed, preventing their later Image composition from corrupting the map.
- Synthetic Figure rescue/local-probe rendering remains disabled.
- Added `PLAY139 FIGALL#...`; the key check is whether `JSTAT fr` rises toward `fc` and `fd` falls toward zero.
- Updated the on-screen badge to `V139`.

## v138 — 2026-08-21
- Bumped the active Monster Hunter port build from v137 to v138 to avoid confusion with earlier diagnostics.
- Kept the package as the **Monster Hunter/game edition** (not Empty); version/header/banner/marker/manifest/runtime tags/output filename are aligned to v138.
- Historical notes remain consolidated in `changelog.md`; no scattered status logs were reintroduced.

### Persistent scene-Image Figure routing
- v137 `COMPOSE3D` traces proved that Monster Hunter repeatedly composites one persistent 240x320 3D Image while Java had `fc=4` Figure calls but only `fr=1` routed Figure.
- v138 latches the **exact Image object** when the verified gameplay context (`c=120,200`, clip `0,64,240,236`) first reaches the hardware renderer.
- After that latch, every sane Figure submitted to that same persistent scene Image is routed, even if the game temporarily changes center/clip values.
- Temporary 240x320 warm-up Images remain blocked because they are different Image instances, preventing the old pre-map model leak.
- Added `PLAY138 SCENEIMG` and `PLAY138 SCENEFIG#` diagnostics. `JSTAT` now also reports `si=1` when the persistent scene Image has been latched.
- Synthetic Figure rescue/local-probe rendering remains disabled.
- Reduced repeated `COMPOSE3D` diagnostic spam.

## v137 — 2026-08-21
- Bumped the active Monster Hunter port build from v136 to v137 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header, ROM/banner metadata, prepared marker, embedded `game.jar`, runtime tags, filename, build checks, and verifier to v137.
- Historical notes remain consolidated in `changelog.md`; no scattered status logs were reintroduced.

### Persistent Figure/composition diagnostics
- Kept v136 rendering behavior: synthetic Figure rescue and local-probe draws remain disabled, so the map should stay clean.
- Added Java-side persistent Figure counters: total calls, routed calls, dropped calls, gameplay latch, last center, pattern, action, and frame.
- Added `PLAY137 JSTAT ...` from `Graphics3D.flush()` so current Figure routing state remains visible even when older `FIGCALL` lines scroll away.
- Added `PLAY137 COMPOSE3D#...` whenever a hardware-backed 3D image is later composited to the real Canvas. This is intended to prove whether Monster Hunter renders the hunter to an off-screen 240x320 image and then reuses/blits that image.
- Fixed the hardware badge to `V137` (v136 runtime still displayed the stale hard-coded V134 badge).

## v136 — 2026-08-21
- Bumped the active Monster Hunter port build from v135 to v136 to avoid mixing it with the failed v135 build package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime tags, filenames, build scripts and verifier checks to v136.
- Historical notes remain consolidated in `changelog.md`; no old standalone status/build logs are included in the package.

### Build-check hotfix
- Fixed the stale Makefile check that still required the old active `centerY==200` Figure rescue guard.
- v135 intentionally disabled synthetic Figure rescue with `if(0 && ...)`, so the old check stopped the build before compilation.
- The v136 Makefile now verifies the **disabled** synthetic rescue guard instead.
- `verify_prepared.py` now explicitly rejects a build if the synthetic local Figure probe becomes active again.

## v135 — 2026-08-20
- Bumped the active Monster Hunter port build from v134 to v135 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v135.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Revert synthetic Figure fallback side effects
- Disabled the synthetic Figure local-probe/bind-pose draw that was added in v134.
- Disabled the synthetic Figure rescue draw path as an active renderer, leaving only diagnostics.
- Goal: remove the pre-map actor-on-black-screen artifact and the in-map corruption caused by synthetic Figure fallback rendering.
- Added `PLAY135 FIGOFF#...` so a zero-draw Figure still leaves a diagnostic trail without drawing anything synthetic.
- Updated the on-screen version badge to `V135`.

## v134 — 2026-08-21
- Bumped the active Monster Hunter port build from v133 to v134.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header, ROM/banner metadata, prepared marker, embedded `game.jar`, runtime tags, filenames, build checks, and verifier to v134.
- Historical notes remain consolidated in `changelog.md`; no scattered status logs were reintroduced.

### Figure zero-draw probe
- v133 confirms one Figure reaches NativeJ3D (`EMPTY ... fig=1/0 totalFig=1`) but still produces zero rendered faces.
- Added a **bounded local-space Figure fallback** that renders only the active-pattern bind pose when the real camera transform draws zero faces.
- The fallback is deliberately capped to a small on-screen box, keeps the real texture/UV/pattern mask, and cannot reproduce the giant full-screen rescue artifacts from earlier builds.
- Added `PLAY134 FIGSAFE ...` so the next test distinguishes “MBAC model/texture are valid” from “world/view transform is wrong.”
- Fixed the on-screen diagnostic badge to `V134`.

## v133 — 2026-08-21
- Bumped the active Monster Hunter port from v132 to v133. The package remains the **Monster Hunter/game edition**, not Empty.
- Kept all history consolidated in `changelog.md`; no scattered status logs were added.

### Figure routing diagnostics / safe fallback
- v132 still shows the terrain correctly while the actor model remains absent. The visible tail contains `PRIMSKIP`, but no useful current Figure trace.
- Added `PLAY133 FIGCALL#...` directly at `Graphics3D.renderFigure()` so actor Figure calls report route state, gameplay latch, target type, viewport, depth range, pattern, action and frame before any routing decision.
- Relaxed the **Figure-only** image route after gameplay is latched: sane 240x320 actor contexts with center Y `120..220` are accepted. PrimitiveArray routing is unchanged.
- Native Figure acceptance matches the bounded center range. Emergency Figure recenter rescue remains restricted to center Y `200`, preventing the old pre-map giant-model artifact from returning.
- Added `PLAY133 FIGALT#...` for non-200 Figure contexts and `PLAY133 EMPTY ...` summaries when 3D calls occur but zero faces are emitted.
- Recompiled the DoJa compatibility classes and embedded the new `Graphics.class` as Java class version 45.3.

## v132 — 2026-08-20
- Bumped the active Monster Hunter port build from v131 to v132 and kept the package as the **Monster Hunter/game edition**.
- Version/header/banner/prepared marker/embedded `game.jar`/runtime tags/filenames/verifier are aligned to v132.
- Historical notes remain consolidated in this single `changelog.md`.

### Gameplay-latched Figure routing
- v131 confirms the six-triangle `mode=80` batch projects at roughly `111..305, -206..-21`; it is a large off-screen batch and is intentionally left rejected instead of being rescued.
- Added a separate Figure-only route for the game's 240x320 `center=120,160` Graphics3D context **only after** a verified `center=120,200 / clip=0,64,240,236` gameplay draw has occurred.
- This avoids reintroducing the pre-map giant Figure leak while allowing hunter/monster Figures submitted through the secondary 120,160 context to reach NativeJ3D once the map is active.
- Native Figure routing now accepts the latched 120,160 context, but its emergency recenter rescue remains disabled there; only the real transform is tested.
- Added `PLAY132 FIGROUTE#`, `PLAY132 FIGCTX#`, and `PLAY132 FIG160MISS#` diagnostics.
- Updated the on-screen badge to `V132`.

## v131 — 2026-08-20
- Bumped the active Monster Hunter port build from v130 to v131 to avoid mixing this corrected package with the broken v130 build.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned source/header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime tags, filenames, build scripts, and verifier checks to v131.
- Historical notes remain consolidated in `changelog.md`; no scattered status logs were added.

### Build fix
- Fixed the three malformed C diagnostic strings introduced in v130: `PLAY131 PRIMRESCUE`, `PLAY131 PRIMSKIP`, and `PLAY131 PRIMPRE`.
- Each log message now uses an escaped `\n` inside one valid C string literal instead of an accidental physical newline that terminated the string.
- Added a verifier regression check so these diagnostic strings cannot silently become multiline/broken again.
- Rendering behavior remains the guarded PrimitiveArray rescue/skip behavior intended for v130; this release is primarily the compile-safe correction.

## v130 — 2026-08-20
- Bumped the active Monster Hunter port build from v129 to v130 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v130.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Primitive rescue containment
- Tightened the gameplay PrimitiveArray rescue introduced in v129.
- Large off-screen batches no longer get pulled into the viewport as giant magenta/black textured slabs.
- Rescue now applies only to very small, tightly bounded batches with limited shift distance.
- Added `PLAY130 PRIMSKIP ...` diagnostics when a batch is intentionally left rejected instead of being rescued.
- Updated the on-screen version badge to `V130`.

## v129 — 2026-08-20
- Bumped the active Monster Hunter port from v128 to v129 and kept the package explicitly as the Monster Hunter/game edition.
- Version is aligned across source/header, ROM/banner metadata, prepared marker, embedded `game.jar`, runtime tags, filenames, build checks and verifier.
- Historical notes remain consolidated in this single `changelog.md`.

### PrimitiveArray side-reject fix
- v128 confirmed the map/texture path is stable, but the remaining gameplay geometry batch reports `count=6 draw=0 rejS=6`: all six triangles project to one side of the LCD and are discarded.
- Added a **small-batch preflight** for the verified gameplay `mode=80` PrimitiveArray path.
- If the whole batch has valid depth, a compact projected bounding box, and is entirely outside one screen side, v129 shifts the projected batch **as one rigid unit** to the game's projection center. Vertices, Z/depth and UV coordinates are not modified.
- The rescue is intentionally limited to gameplay center `120,200`, clip `0,64,240,236`, `mode=80`, and batches of at most 16 primitives to avoid reintroducing the giant pre-map Figure artifact.
- Added `PLAY129 PRIMPRE` and `PLAY129 PRIMRESCUE` traces so the next test shows the exact projected box and correction.

## v128 — 2026-08-20
- Bumped the active Monster Hunter port from v127 to v128 and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime tags, filenames, build checks, verifier, and on-screen badge.
- Kept the package as the **Monster Hunter/game edition** (not Empty). Historical notes remain consolidated in this single `changelog.md`.

### Figure pattern-mask fix
- v126 proved that MBAC geometry and indexed texture decode can produce a recognizable hunter, but drawing every captured polygon at once exposed giant/exploded appearance variants.
- v128 now preserves the previously discarded polygon-format bitfield and uses `Figure.setPattern(int)` as a **32-bit appearance mask** when the data actually discriminates faces.
- Pattern filtering is guarded: if the bitfield does not produce a meaningful subset for the current nonzero pattern, the renderer falls back to all faces rather than blanking the model.
- Figure camera/recovery bounds are now computed from **active pattern faces only**, so hidden equipment/appearance variants no longer dominate the rescue bbox.
- Added pattern details to `PLAY128 FIGCAM#`, `FIGRESCUE#`, `FIGSKIP#`, and `POLY` diagnostics.
- Corrected the on-screen badge to **V128**.

## v127 — 2026-08-20
- Bumped the active Monster Hunter port build from v126 to v127 to avoid confusion with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, runtime log tags, filenames, build scripts, and verifier checks to v127.
- Historical notes remain consolidated in `changelog.md`; old scattered status logs are not reintroduced.

### Figure artifact containment
- Tightened the diagnostic Figure rescue path introduced in v126.
- Giant off-scene/pre-map Figure rescues are now **suppressed** unless the model looks plausibly gameplay-sized and near the viewport.
- Added `PLAY127 FIGSKIP#...` diagnostics when a Figure draw is skipped instead of being forcibly recentered.
- Preserved the normal gameplay Figure path and kept the rescue path available only for bounded, plausible cases.
- Goal: remove the huge black-background / giant overlay artifact so the next logs reflect the real in-map visibility problem instead of the rescue artifact.

## v126 — 2026-08-20
- v125 hardware test confirms the new **GL_RGB256 indexed texture path is correct**: the terrain texture is no longer magenta, scrambled, or striped.
- Remaining visible problem is now isolated to gameplay geometry: the hunter/foreground 3D object is still absent while the log reports a PrimitiveArray call with `draw=0` and `rejS=1`.
- Fixed the on-screen version badge, which was still drawing the hard-coded digits `V122`; v126 now draws `V126`.
- Re-enabled the existing Figure camera-space rescue **only when a real texture handle is present**. This avoids the old white/yellow placeholder failure while allowing zero-visible-face Figure geometry to be centered at a safe diagnostic depth.
- Added `PLAY126 REJS#` diagnostics for the first side-rejected PrimitiveArray faces. Each line records raw vertex 0, projected vertex 0, projected bounding box, gameplay center/clip, and view translation so the next hardware capture can distinguish a bad transform from a genuinely off-screen primitive.
- Kept the full-resolution indexed 256x256 texture path from v125 unchanged.
- Kept the package as the **Monster Hunter/game edition**, with source/header, ROM/banner metadata, prepared marker, embedded `game.jar`, runtime tags, filenames, build checks and verifier aligned to v126.
- Historical notes remain consolidated in this single `changelog.md`; no old standalone status logs were restored.

### Expected traces
- `J3D BMP126 INDEXED ... fmt=RGB256 ...`
- If a Figure needs the diagnostic placement rescue: `PLAY126 FIGRESCUE#...`
- For rejected PrimitiveArray geometry: `PLAY126 REJS#... raw0=... proj0=... box=...`

## v125 — 2026-08-20
- Bumped the active Monster Hunter port from v124 to v125. Source/header, ROM/banner metadata, prepared marker, embedded `game.jar`, runtime tags, output filename, build checks, and verifier are aligned to v125.
- Kept the package as the **Monster Hunter/game edition** and retained the single `changelog.md` history file.

### Texture path correction
- Removed the v123/v124 manual 8x8 pre-swizzle from the active upload path. The stripe-heavy v124 result showed that rearranging the CPU texture buffer before `glTexImage2D` was incorrect for this libnds path.
- Replaced the 16-bit RGBA expansion with native **GL_RGB256 indexed textures** for Monster Hunter's 8-bit BMP assets.
- A 256x256 map texture now consumes 64 KiB of texture VRAM instead of 128 KiB, while keeping the original 256x256 resolution.
- Removed the active 256x256 -> 128x128 RGBA fallback, so gameplay UVs remain at their original scale instead of being halved for the emergency texture.
- Uploads the BMP palette into texture-palette VRAM and enables `GL_TEXTURE_COLOR0_TRANSPARENT` only when the DoJa texture requests transparency.
- Reduced the rolling texture cache to 3 entries. If texture VRAM is fragmented, v125 purges that cache and retries the **full-resolution indexed** texture once rather than downscaling it.

### Expected runtime trace
- `J3D BMP125 INDEXED id=<id> ... fmt=RGB256 pal=256 ...`
- Optional retry: `PLAY125 INDEXED VRAM retry src=<w>x<h> cache-purge=1`
- The old `PLAY124 TEX FALLBACK ... gx=128x128` trace should not appear in the active v125 texture path.

## v124 — 2026-08-20
- Bumped the active package from v123 to **v124** so it cannot be confused with the failed v123 build.
- Fixed the v123 build-check regression reported by `last_build(20260820-022251).log`: the Makefile still printed/check-labeled v122 and still required the removed `DC_FlushRange(bmpDirectScratch,...)` path.
- Makefile now checks the actual v124 texture path: `play124_swizzle_direct_texture` plus `DC_FlushRange(bmpUploadScratch,...)`.
- Normalized active source headers, ROM/banner metadata, prepared marker, embedded `game.jar` manifest/classes, runtime tags, filenames, build scripts, and verifier checks to v124.
- Kept the Monster Hunter/game edition and the single `changelog.md`; no old scattered status logs were restored.
- The v123 8×8 DS texture-swizzle hotfix is retained unchanged functionally, only renamed/aligned to v124 diagnostics.

## v123 — 2026-08-20
- Bumped the active Monster Hunter port build from v122 to v123 to avoid mixing it with the previous diagnostic package.
- Kept the package as the **Monster Hunter/game edition** (not Empty) and aligned the source header, ROM/banner metadata, prepared marker, embedded `game.jar` manifest, diagnostic tags, filenames, build scripts, and verifier checks to v123.
- Retained the single-file changelog flow: historical notes stay in `changelog.md`; old scattered status logs are not reintroduced.

### Texture corruption hotfix
- Root cause addressed: runtime BMP textures were uploaded in plain linear row order, while Nintendo DS texture memory expects 8×8 tiled order.
- Added a dedicated direct-color **8×8 tile swizzle** step before every `glTexImage2D` upload.
- Applied the same swizzle path to the **256→128 low-VRAM fallback** upload so fallback textures no longer appear scrambled/magenta.
- Snapshot/probe uploads now reuse the same swizzled bytes as the live GX texture upload path, keeping diagnostic captures faithful to the real texture.
- Success log now prints `swizzle=8x8` in the `J3D BMP113 DIRECT` trace so the new path is easy to confirm.

### Expected runtime traces
- `J3D BMP113 DIRECT id=<id> ... swizzle=8x8 ...`
- `PLAY123 TEX FALLBACK h=<id> src=256x256 gx=128x128 hash=<hash>` when low-VRAM fallback is used.

## v122 — 2026-08-20

- Bumped the active Monster Hunter port build from v121 to v122 to prevent test-build confusion.
- Runtime diagnostic tags now use `PLAY122`; the on-screen badge is `V122`.
- Source header, generated header, ROM banner metadata, prepared marker, embedded `game.jar` manifest, build/verifier checks, and output filename are aligned to v122.
- Consolidated the old `V*_STATUS.txt` / hotfix notes into this single `changelog.md` and removed the old standalone status/log files from the package.
- Removed stale prepared-version markers; only `prepared_v122.ok` remains.
- Kept the v121 VRAM fallback/runtime behavior unchanged in this packaging/version-cleanup build.
- Corrected the prepared JAM/build identity from the old `*-empty` label to `v122-monster-hunter`.

## Legacy development notes

### V121_STATUS

DoJa v121 status

- Skip drawing gameplay figures until a real texture handle exists (prevents giant white/yellow silhouettes).
- Disable the diagnostic figure-rescue path in gameplay.
- On 256x256 direct texture upload failure, purge cached texture handles and retry once with a 128x128 downscaled fallback.
- Cache the successful fallback under the original source hash so repeated uploads stop reallocating VRAM.
- HOTFIX: wire the existing 256x256 -> 128x128 retry after direct VRAM allocation failure.
- HOTFIX: after first VRAM failure, keep later 256x256 uploads in compact 128x128 mode and rescale UVs.
- HOTFIX: preserve actual fallback texture dimensions on cache hits and clear stale metadata on purge.
- HOTFIX: release evicted GX texture handles instead of leaking VRAM.
- HOTFIX: on-screen diagnostic badge now correctly reads V121 (was still hardcoded V119).

### V121_HOTFIX

DoJa v121 Monster Hunter runtime hotfix

Observed failure:
  J3D BMP113: direct VRAM upload failed 256x256

Cause:
  NativeJ3D expanded indexed BMPs to RGBA16. A 256x256 RGBA16 texture is 128 KiB,
  while the runtime maps VRAM B + D (256 KiB total) as texture memory. The v121
  source already contained a 128x128 emergency helper, but uploadTexture() never
  called it. Cache replacement also leaked old GX texture handles.

Fix:
  - Purge stale cached direct textures after the first 256x256 allocation failure.
  - Enter persistent low-VRAM mode: later 256x256 sources go straight to 128x128.
  - Retry from the same decoded pixels at 128x128 and cache under the original hash.
  - Rescale UVs from logical 256x256 coordinates to the actual 128x128 GX texture.
  - Keep the actual 128x128 GX dimensions on later cache hits.
  - Delete evicted cache textures and clear their metadata.
  - Correct the screen badge from V119 to V121.

Expected new trace when VRAM pressure occurs:
  J3D BMP113: direct VRAM upload failed 256x256; enter low-VRAM fallback
  PLAY121 TEX FALLBACK h=<id> src=256x256 gx=128x128 hash=<hash>

### V120_STATUS

DoJa v121 status

- Stops routing generic c=120,160 image-backed J3D passes to hardware.
- Only gameplay window c=120,200 clip=0,64,240,236 drives NativeJ3D.
- Figure rendering no longer falls back to an older showroom model when the current parse/store misses.
- Adds a small RAM-fingerprint texture cache for repeated 256x256 BMP uploads to prevent texture VRAM exhaustion and white silhouettes.

### V120_BUILDFIX_STATUS

DoJa v121 Monster Hunter build-fix

- Fixes Makefile check: NativeJ3D KNI handle scopes now have equal Start/End counts.
- Keeps one cleanup label in NativeJ3D.figure instead of an extra KNI_EndHandles on the skip path.
- Restores missing v121 texture-cache declarations/helpers.
- Fixes texture hash variable scope so cache lookup/store can compile.
- Does not revert the Monster Hunter edition or the gameplay route/audio/JAM fixes.

### V119_STATUS

DoJa v121 status

- Fix target: gameplay background appears in v118 but hunter/monsters are absent.
- Root cause: the actual gameplay J3D pass is Image-backed c=120,200, clip=0,64,240,236 and v118 classified it IMAGE-SKIP.
- v121 routes that exact context as IMAGE-GAME to NativeJ3D.
- Gameplay J3D projection is now 1:1 (240 px centered at x=8, logical y=64 cropped to DS y=0), not the old 3/5 144x192 aspect-fit.
- The earlier c=120,160 IMAGE-3D route remains for surviving compatible effects.
- v117 safe JAM transition patch and v118 AudioPresenter accessor fix are preserved.
- Expected log: PLAY121 TARGET IMAGE-GAME 240x320 c=120,200 ... followed by FIGCAM/FIG lines.

### V118_STATUS

DoJa v121 status

Root cause fixed:
- v116/v117 replaced AudioPresenter.class to add getCurrentTime()I, but AudioPresenter$1.class in game.jar was left from an older compile.
- The stale anonymous Thread class calls synthetic accessor access$100(AudioPresenter,int)V.
- The new AudioPresenter.class exposes access$000, access$102 and access$200 instead, causing NoSuchMethodError at runtime.

v121:
- Recompiles AudioPresenter.java once.
- Installs AudioPresenter.class AND AudioPresenter$1.class as one matched pair.
- Keeps getCurrentTime()I.
- Preserves v117 safe direct-JAM transition cleanup in b.class.

### V117_STATUS

DoJa v121 status

Cause of v116 fatal error:
- v116 jumped directly from bytecode offset 0 to offset 1236 inside b.a(I)V.
- KVM/CLDC uses preverified pointer stack maps for GC.
- The stack map at 1236 assumes local object references created by the skipped transition body.
- Those locals were never initialized, so System.gc() in the cleanup path interpreted garbage cells as heap pointers -> FATAL VM: Bad dynamic heap objects found.

v121 direct JAM fix:
- Restores original b.class first.
- Replaces only offsets 0..89 of b.a(I)V with straight-line cleanup bytecode.
- No branch into an old stack-map frame.
- Restores Graphics3D center=(120,200).
- Restores clip=(0,64,240,236).
- Clears/presents once through the original b.a(false) helper.
- Resets transition state fields g/f/aF/aE.
- Returns before the unsupported transition body.
- AudioPresenter.getCurrentTime()I from v116 is retained.

### V116_STATUS

DoJa v121

Fixes from the v115 test:
1. Frame stacking: v115 returned immediately from b.a(I)V and skipped the original cleanup/present tail. v121 jumps directly to bytecode offset 1236, preserving that tail while skipping only the unsupported 3D transition body.
2. Fatal JVM NoSuchMethodError: AudioPresenter.getCurrentTime()I is now implemented in the compatibility API and recompiled as Java 45.3.
3. Main gameplay J3D center/clip is restored by the original game bytecode: center 120,200; clip 0,64,240,236.

Expected result: no stale transition frame accumulation, and no fatal getCurrentTime()I crash.

### V115_STATUS

DoJa v121 status

ROOT CAUSE FOUND FROM THE GAME BYTECODE:
- Monster Hunter class b has a dedicated public a(int) 3D transition/effect method.
- That method switches J3D to screenCenter(120,160), clipRect3D(0,0,240,320).
- The white-screen log repeatedly reports exactly c=120,160, proving the port is stuck/occupied in this transition path, not the normal gameplay camera.
- Normal gameplay J3D is configured elsewhere as center(120,200), clipRect3D(0,64,240,236).

v121 patches b.class directly inside game.jar: b.a(I)V now returns immediately.
This removes the unsupported full-screen 3D transition without shrinking the game or changing its normal gameplay coordinate system.

### V114_STATUS

DoJa v121 status

- This update stays inside the JAM bytecode path only.
- No new native split-screen or screen-size forcing.
- game.jar bytecode patch: Graphics.class now carries a blank-240x320 compose guard.
- If a hardware IMAGE-3D frame is followed by a full-screen blank/flat 240x320 image compose, that copy is suppressed inside the JAM bytecode layer.
- It also suppresses one full-screen owner fillRect clear while a hardware IMAGE-3D frame is pending.
- New diagnostics:
  PLAY121 BYTECODE skip blank 240x320 compose
  PLAY121 BYTECODE skip blank region compose
  PLAY121 BYTECODE skip full clear

### V113_STATUS

DoJa v121 status

- One-screen gameplay on the main LCD.
- Lower LCD is the always-visible streaming debug log.
- IMAGE-3D is routed to the DS hardware 3D engine.
- New: IMAGE-3D off-screen Images are tagged hardware-backed.
- New: when gameplay later drawImage()s that Image, the untouched blank MIDP backing bitmap is skipped so it cannot overwrite the hardware 3D result.
- Diagnostic marker: PLAY121 COMPOSE keep hardware IMAGE-3D.

### V110_STATUS

DoJa v121 status

- Reverted to ONE gameplay screen, like the pre dual-screen experiments.
- Main LCD: gameplay 2D + hardware 3D.
- Sub LCD: black diagnostic surface with only LOG when hidden.
- Touch LOG opens buffered diagnostics; [X] closes it.
- X hitbox enlarged.
- Keeps transparent 3D clear and stable texture fixes.
- Routes the known 240x320 center=120,160 map context as IMAGE-3D while retaining center=120,200 gameplay context.
- All v107-v109 two-screen split/staging/tagged-present paths are removed by returning to the v104 Canvas/Video presenter.

### V104_STATUS

DoJa v121 status

- Focus: route NativeJ3D diagnostic iprintf through the hidden LOG buffer.
- Hidden state should no longer leak PLAY121 STATE/PRIM/FIG lines onto the sub screen.
- LOG button remains in the top-right corner.
- Opened log keeps [X] LOG on row 0 and content from row 1.

### V103_STATUS

DoJa v121 status

- Focus: keep native log fully hidden behind a LOG touch button.
- Hidden state: only LOG button at top-right.
- Visible state: [X] LOG header on row 0 and log text starts from row 1.
- Logs are buffered while hidden, then dumped when opened.
- Prevent duplicate LOG labels and direct log leakage.

### V102_STATUS

DoJa v121 status

- Focus: hide native log behind a touch button.
- Lower screen starts in hidden-log mode.
- Top-right touch target displays "LOG".
- Touch LOG -> reveal log console.
- While visible, top row is reserved for header/close area.
- Touch X (top-left) -> hide log again.
- Gameplay/3D fixes from v100-v101 retained.

### V101_STATUS

DoJa v121 status

- Focus: split 240x320 gameplay across both DS screens when oversized.
- Main screen: upper half of gameplay.
- Sub screen: lower half of gameplay by default.
- Logs: hidden behind a touch button labelled LOG.
- Touch LOG: opens the log panel on the sub screen.
- Log panel: reserves the top row for a close button X.
- Previous fixes retained: stable textures, target routing, gameplay camera fit, V121 badge.

### V100_STATUS

DoJa v121 Monster Hunter Figure camera-space diagnostics + rescue transform build

- Keeps v98 per-Graphics state/view restore and v97 240x320 -> 144x192 aspect-fit camera.
- Adds full Figure camera-space bounds diagnostics (PLAY121 FIGCAM#).
- Separates near/far and left/right/top/bottom Figure rejection counts.
- If the real Figure placement draws zero faces, preserves the game's rotation/scale but temporarily removes only camera-space translation and chooses a safe depth (PLAY121 FIGRESCUE#).
- PrimitiveArray diagnostic spam reduced: first 8 calls, then periodic severe-reject samples.
- Retains stable direct-color textures / cache flush / global GL_TEXTURE_2D hold.
- Top-screen badge: V121.
- Output ROM: monster_hunter_i_for_sh_v121.nds
