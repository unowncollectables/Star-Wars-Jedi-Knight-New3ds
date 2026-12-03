@ skin_asm.s — 1-weight-vertex skinning fast path (Build 3, RENDER-OPT).
@
@ float sk3_asm_1w(const sk3_vert_t *verts /*r0*/, int n /*r1*/,
@                  const float *bones /*r2*/, float *out /*r3*/)
@
@ Engine shape for a 1-weight vertex: pos = w * (M . p), nrm = M . n,
@ M = the slot-0 bone's 3x4 (row-major). Writes 6 floats per vertex.
@ Returns sum(px) as a checksum sink.
@
@ Why asm: the C compilers on this toolchain never emit vldmia for the
@ 12-float palette row and pay a vcmp+vmrs (VFP scoreboard drain) per
@ slot for the zero-weight test (audit Lane A S3). Here the palette row
@ is block-loaded and there are no compares at all — the caller only
@ feeds verts already known to have exactly 1 weight.
@
@ sk3_vert_t layout (44 bytes): pos @0, nrm @12, weight[0] @24, bone[0] @40.
@ Register map: matrix s0-s11, pos s12-s14, nrm s16-s18, w s19,
@ accumulators s20-s25, sink s26. s16-s26 are callee-saved -> vpush.

    .arch armv6k
    .fpu vfpv2
    .syntax unified
    .text
    .align 2
    .global sk3_asm_1w
    .type sk3_asm_1w, %function
sk3_asm_1w:
    push {r4, r5, lr}
    vpush {s16-s26}
    mov r4, #0
    vmov s26, r4                @ sink = 0.0f
    cmp r1, #0
    ble .Ldone
    mov r5, r1, lsl #5          @ n*32
    add r5, r5, r1, lsl #3      @ + n*8
    add r5, r5, r1, lsl #2      @ + n*4  -> n*44
    add r5, r0, r5              @ end pointer
.Lloop:
    ldrb r4, [r0, #40]          @ bone index (slot 0)
    mov ip, r4, lsl #5          @ idx*32
    add ip, ip, r4, lsl #4      @ idx*48
    add ip, r2, ip              @ matrix pointer
    vldmia ip, {s0-s11}         @ palette row (12 floats)
    vldmia r0, {s12-s14}        @ pos
    add ip, r0, #12
    vldmia ip, {s16-s18}        @ nrm
    vldr s19, [r0, #24]         @ weight[0]
    @ position: px,py,pz -> s20,s21,s22
    vmul.f32 s20, s0, s12
    vmla.f32 s20, s1, s13
    vmla.f32 s20, s2, s14
    vadd.f32 s20, s20, s3
    vmul.f32 s21, s4, s12
    vmla.f32 s21, s5, s13
    vmla.f32 s21, s6, s14
    vadd.f32 s21, s21, s7
    vmul.f32 s22, s8, s12
    vmla.f32 s22, s9, s13
    vmla.f32 s22, s10, s14
    vadd.f32 s22, s22, s11
    @ normal: nx,ny,nz -> s23,s24,s25 (rotation rows only)
    vmul.f32 s23, s0, s16
    vmla.f32 s23, s1, s17
    vmla.f32 s23, s2, s18
    vmul.f32 s24, s4, s16
    vmla.f32 s24, s5, s17
    vmla.f32 s24, s6, s18
    vmul.f32 s25, s8, s16
    vmla.f32 s25, s9, s17
    vmla.f32 s25, s10, s18
    @ scale position by the single weight
    vmul.f32 s20, s20, s19
    vmul.f32 s21, s21, s19
    vmul.f32 s22, s22, s19
    vstmia r3, {s20-s25}
    vadd.f32 s26, s26, s20
    add r3, r3, #24
    add r0, r0, #44
    cmp r0, r5
    bne .Lloop
.Ldone:
    vmov s0, s26
    vpop {s16-s26}
    pop {r4, r5, lr}
    bx lr
    .size sk3_asm_1w, .-sk3_asm_1w
