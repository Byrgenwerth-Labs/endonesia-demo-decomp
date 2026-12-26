// kkFinalDayEffect (disp/effect.c, 1212 bytes): the original's 303 instructions are right, but ours has four `nop` more in front of the last jump, back to the packets (+4b4)
//
// They are the assembler's (tools/nops.py has its rule): the block of its memory in which the jump's label stands is too long. The label is behind the first loop
// (original's line 532), the jump on line 523. The code is the original's 1212 bytes when a block ends in front of one of the five places before the label, from
// `sub.s f15,f15,f1` to `$L101:` (183 lines tried), and no C statement ends one there. With an assembler that counts from the label it matches, and so does
// print_format: NOTES.md, "The open functions". The records are the same as the original's. In effect.c it stands in front of kkCloudMask.
// Tried: `continue;` in place of `else` (the same four nops), `break;` in each arm (122 of 308 differ), the inner test turned round (21), the outer one (22).
/*
================
kkFinalDayEffect

The end of the last day (FadeOut): the picture is pressed together, once to the top and once to the bottom, in eight steps that become whiter each time.
time goes from 0 to total
================
*/
void kkFinalDayEffect(float total, float time)
{
    QWdata *buf = (QWdata *) 0x70000000;
    float base;
    float span;
    float y0;
    float y1;
    int i;
    int alpha0;
    int alpha1;

    kkBackupDrawFrame();

    if (total < 32.0f) {
        total = 32.0f;
    }
    if (time < 0.0f) {
        time = 0.0f;
    }
    if (time > total) {
        time = total;
    }
    alpha0 = alpha1 = 0;
    y0 = 0.0f;
    y1 = 224.0f;

    time = kkSpline(0.0f, total, total, time);
    span = total / 8.0f;
    for (i = 0, base = 0.0f; i < 9; i++, base += span) {
        if (base <= time) {
            alpha1 = i * 16;
        } else {
            alpha0 = i * 16;
            if (i & 1) {
                y0 = kkSpline(0.0f, 224.0f, span, time + span - base);
                y1 = 224.0f;
            } else {
                y0 = 0.0f;
                y1 = 224.0f - kkSpline(0.0f, 224.0f, span, time + span - base);
            }
            break;
        }
    }

    buf[0].ul64[0] = SCE_GIF_SET_TAG(7, 1, 0, 0, 0, 1);
    buf[0].ul64[1] = SCE_GIF_PACKED_AD;
    buf[1].ul64[0] = SCE_GS_SET_XYOFFSET(1792 << 4, (1936 << 4) + 8);
    buf[1].ul64[1] = SCE_GS_XYOFFSET_1;
    buf[2].ul128 = view.frame_rgb.ul128;
    buf[3].ul128 = view.zbuf_nw.ul128;
    buf[4].ul64[0] = MIX_ALPHA;
    buf[4].ul64[1] = SCE_GS_ALPHA_1;
    buf[5].ul64[0] = 0;
    buf[5].ul64[1] = SCE_GS_TEXFLUSH;
    buf[6].ul64[0] = SCE_GS_SET_TEX0(BACKUP_ADRS, 8, SCE_GS_PSMCT32, 9, 8, 0, 0, 0, 0, 0, 0, 0);
    buf[6].ul64[1] = SCE_GS_TEX0_1;
    buf[7].ul64[0] = SCE_GS_SET_TEX1(0, 0, 0, 1, 0, 0, 0);
    buf[7].ul64[1] = SCE_GS_TEX1_1;
    SEND_GIF((u_int) buf | DMA_SPR, 8);
    sceGsSyncPath(0, 0);

    buf[0].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 3);
    buf[0].ul64[1] = 0x55E;    // a register with its number, and twice XYZ2
    buf[1].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, alpha0, 1);
    buf[1].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[2].ivec, SCREEN_X0, SCREEN_Y0);
    kkFTOI4Vector2D(buf[3].ivec, SCREEN_X1, SCREEN_Y1);

    buf[4].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0), 0, 5);
    buf[4].ul64[1] = 0x5353E;    // a register, and twice UV and XYZ2
    buf[5].ul64[0] = SCE_GS_SET_RGBAQ(128, 128, 128, 128, 1);
    buf[5].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[6].ivec, 0.0f, 0.0f);
    kkFTOI4Vector2D(buf[7].ivec, SCREEN_X0, SCREEN_Y0 + y0);
    kkFTOI4Vector2D(buf[8].ivec, 512.0f, 224.0f);
    kkFTOI4Vector2D(buf[9].ivec, SCREEN_X1, SCREEN_Y0 + y1);

    buf[10].ul64[0] = SCE_GIF_SET_TAG(1, 1, 1, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0), 0, 4);
    buf[10].ul64[1] = 0xE55E;    // a register, twice XYZ2, and one more
    buf[11].ul64[0] = SCE_GS_SET_RGBAQ(255, 255, 255, alpha1, 1);
    buf[11].ul64[1] = SCE_GS_RGBAQ;
    kkFTOI4Vector2D(buf[12].ivec, SCREEN_X0, SCREEN_Y0 + y0);
    kkFTOI4Vector2D(buf[13].ivec, SCREEN_X1, SCREEN_Y0 + y1);
    buf[14].ul64[0] = SCE_GS_SET_XYOFFSET((int) view.de->xyoffset1.OFX, (int) view.de->xyoffset1.OFY);
    buf[14].ul64[1] = SCE_GS_XYOFFSET_1;
    SEND_GIF((u_int) buf | DMA_SPR, 15);
    sceGsSyncPath(0, 0);
}
