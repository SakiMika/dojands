#!/usr/bin/env python3
"""v129 direct JAM patch.

v116 used goto_w 1236 to enter the old transition cleanup tail. KVM's CLDC
pointer stack maps at offset 1236 describe object locals created by the skipped
body. A GC from the tail therefore treats uninitialised integer cells as Java
object pointers and dies with "Bad dynamic heap objects found".

v129 never branches into an old stack-map frame. It replaces bytecodes 0..89 of
b.a(I)V with a straight-line cleanup sequence using only method-entry locals:
restore center 120,200, restore clip 0,64,240,236, clear/present, reset four
transition state ints, RETURN. Original bytecode from offset 90 onward is kept
unmodified but is unreachable.
"""
# The prepared game.jar already contains the patch. See V169_STATUS.txt for the
# exact byte sequence and rationale.
print('v129 patch is already applied to embedded/game.jar')
