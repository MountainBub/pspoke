#include <cstdlib>
#include <cstring>
#include <simulator/g3_handler.h>
#include <simulator/g3_draw.h>
#include <simulator/drawmsg.h>
extern "C" unsigned s_numG3DrawsThisFrame;
unsigned s_numG3DrawsThisFrame = 0;
static draw_command_type_t DecodeG3Op(u32 op) {
    switch (op) {
    case G3OP_NOP:
        return DRAW_CMD_G3_NOP;
    case G3OP_MTX_MODE:
        return DRAW_CMD_G3_MTXMODE;
    case G3OP_MTX_PUSH:
        return DRAW_CMD_G3_PUSHMTX;
    case G3OP_MTX_POP:
        return DRAW_CMD_G3_POPMTX;
    case G3OP_MTX_STORE:
        return DRAW_CMD_G3_STOREMTX;
    case G3OP_MTX_RESTORE:
        return DRAW_CMD_G3_RESTOREMTX;
    case G3OP_MTX_IDENTITY:
        return DRAW_CMD_G3_IDENTITY;
    case G3OP_MTX_LOAD_4x4:
        return DRAW_CMD_G3_LOADMTX44;
    case G3OP_MTX_LOAD_4x3:
        return DRAW_CMD_G3_LOADMTX43;
    case G3OP_MTX_MULT_4x4:
        return DRAW_CMD_G3_MTXMULT44;
    case G3OP_MTX_MULT_4x3:
        return DRAW_CMD_G3_MTXMULT43;
    case G3OP_MTX_MULT_3x3:
        return DRAW_CMD_G3_MTXMULT33;
    case G3OP_MTX_SCALE:
        return DRAW_CMD_G3_SCALE;
    case G3OP_MTX_TRANS:
        return DRAW_CMD_G3_TRANSLATE;
    case G3OP_COLOR:
        return DRAW_CMD_G3_COLOR;
    case G3OP_NORMAL:
        return DRAW_CMD_G3_NORMAL;
    case G3OP_TEXCOORD:
        return DRAW_CMD_G3_TEXCOORD;
    case G3OP_VTX_16:
        return DRAW_CMD_G3_VTX16;
    case G3OP_VTX_10:
        return DRAW_CMD_G3_VTX10;
    case G3OP_VTX_XY:
        return DRAW_CMD_G3_VTXXY;
    case G3OP_VTX_XZ:
        return DRAW_CMD_G3_VTXXZ;
    case G3OP_VTX_YZ:
        return DRAW_CMD_G3_VTXYZ;
    case G3OP_VTX_DIFF:
        return DRAW_CMD_G3_VTXDIFF;
    case G3OP_POLYGON_ATTR:
        return DRAW_CMD_G3_POLYGONATTR;
    case G3OP_TEXIMAGE_PARAM:
        return DRAW_CMD_G3_TEXIMAGEPARAM;
    case G3OP_TEXPLTT_BASE:
        return DRAW_CMD_G3_TEXPLTTBASE;
    case G3OP_DIF_AMB:
        return DRAW_CMD_G3_DIFF_AMB;
    case G3OP_SPE_EMI:
        return DRAW_CMD_G3_SPEC_EMI;
    case G3OP_LIGHT_VECTOR:
        return DRAW_CMD_G3_LIGHTVECTOR;
    case G3OP_LIGHT_COLOR:
        return DRAW_CMD_G3_LIGHTCOLOR;
    case G3OP_SHININESS:
        return DRAW_CMD_G3_SHININESS;
    case G3OP_BEGIN:
        return DRAW_CMD_G3_BEGIN;
    case G3OP_END:
        return DRAW_CMD_G3_END;
    case G3OP_SWAP_BUFFERS:
        return DRAW_CMD_G3_SWAPBUFFERS;
    case G3OP_VIEWPORT:
        return DRAW_CMD_G3_VIEWPORT;
    case G3OP_BOX_TEST:
        return DRAW_CMD_G3_BOXTEST;
    case G3OP_POS_TEST:
        return DRAW_CMD_G3_POSITIONTEST;
    case G3OP_VEC_TEST:
        return DRAW_CMD_G3_VECTORTEST;
    case G3OP_DUMMY_COMMAND:
        return DRAW_CMD_G3_DUMMY;
    default:
        return DRAW_CMD_CNT;
    }
}

static void ConvertMsgParams(draw_msg_t *msg) {
    draw_msg_t tmpMsg;
    memcpy(&tmpMsg, msg, sizeof(draw_msg_t));
    switch (msg->type) {
    // TODO Commands
    case DRAW_CMD_G3_VIEWPORT:
        break;

    case DRAW_CMD_G3_BOXTEST:
        msg->data.boxtest.x = (s16)tmpMsg.data.numsS64[1];
        msg->data.boxtest.y = (s16)tmpMsg.data.numsS64[2];
        msg->data.boxtest.z = (s16)tmpMsg.data.numsS64[3];
        msg->data.boxtest.width = (s16)tmpMsg.data.numsS64[4];
        msg->data.boxtest.height = (s16)tmpMsg.data.numsS64[5];
        msg->data.boxtest.depth = (s16)tmpMsg.data.numsS64[6];
        break;
    case DRAW_CMD_G3_PUSHMTX:
    case DRAW_CMD_G3_END:
    case DRAW_CMD_G3_NOP:
        break;
    case DRAW_CMD_G3_MTXMODE:
    case DRAW_CMD_G3_POPMTX:
    case DRAW_CMD_G3_STOREMTX:
    case DRAW_CMD_G3_RESTOREMTX:
    case DRAW_CMD_G3_BEGIN:
        msg->data.numU8 = msg->data.numsU64[1];
        break;
    case DRAW_CMD_G3_COLOR:
        msg->data.numU16 = msg->data.numsU64[1];
        break;
    case DRAW_CMD_G3_VTX10:
    case DRAW_CMD_G3_VTXDIFF:
    case DRAW_CMD_G3_TEXIMAGEPARAM:
    case DRAW_CMD_G3_TEXPLTTBASE:
    case DRAW_CMD_G3_TEXCOORD:
    case DRAW_CMD_G3_POLYGONATTR:
    case DRAW_CMD_G3_LIGHTVECTOR:
    case DRAW_CMD_G3_DIFF_AMB:
    case DRAW_CMD_G3_NORMAL:
    case DRAW_CMD_G3_LIGHTCOLOR:
    case DRAW_CMD_G3_SPEC_EMI:
        msg->data.numU32 = msg->data.numsU64[1];
        break;
    case DRAW_CMD_G3_VTX:
    case DRAW_CMD_G3_VTX16:
        msg->data.xyz.x = (s16)tmpMsg.data.numsS64[1];
        msg->data.xyz.y = (s16)tmpMsg.data.numsS64[2];
        msg->data.xyz.z = (s16)tmpMsg.data.numsS64[3];
        break;
    case DRAW_CMD_G3_VTXXY:
        msg->data.xyz.x = (s16)tmpMsg.data.numsS64[1];
        msg->data.xyz.y = (s16)tmpMsg.data.numsS64[2];
        break;
    case DRAW_CMD_G3_VTXXZ:
        msg->data.xyz.x = (s16)tmpMsg.data.numsS64[1];
        msg->data.xyz.z = (s16)tmpMsg.data.numsS64[2];
        break;
    case DRAW_CMD_G3_VTXYZ:
        msg->data.xyz.y = (s16)tmpMsg.data.numsS64[1];
        msg->data.xyz.z = (s16)tmpMsg.data.numsS64[2];
        break;
    case DRAW_CMD_G3_SCALE:
    case DRAW_CMD_G3_TRANSLATE:
        msg->data.scale[0] = (s32)tmpMsg.data.numsS64[1];
        msg->data.scale[1] = (s32)tmpMsg.data.numsS64[2];
        msg->data.scale[2] = (s32)tmpMsg.data.numsS64[3];
        break;
    case DRAW_CMD_G3_MTXMULT33:
        msg->data.mtx33._00 = (s32)tmpMsg.data.numsS64[1];
        msg->data.mtx33._01 = (s32)tmpMsg.data.numsS64[2];
        msg->data.mtx33._02 = (s32)tmpMsg.data.numsS64[3];
        msg->data.mtx33._10 = (s32)tmpMsg.data.numsS64[4];
        msg->data.mtx33._11 = (s32)tmpMsg.data.numsS64[5];
        msg->data.mtx33._12 = (s32)tmpMsg.data.numsS64[6];
        msg->data.mtx33._20 = (s32)tmpMsg.data.numsS64[7];
        msg->data.mtx33._21 = (s32)tmpMsg.data.numsS64[8];
        msg->data.mtx33._22 = (s32)tmpMsg.data.numsS64[9];
        break;
    case DRAW_CMD_G3_LOADMTX43:
    case DRAW_CMD_G3_MTXMULT43:
        msg->data.mtx43._00 = (s32)tmpMsg.data.numsS64[1];
        msg->data.mtx43._01 = (s32)tmpMsg.data.numsS64[2];
        msg->data.mtx43._02 = (s32)tmpMsg.data.numsS64[3];
        msg->data.mtx43._10 = (s32)tmpMsg.data.numsS64[4];
        msg->data.mtx43._11 = (s32)tmpMsg.data.numsS64[5];
        msg->data.mtx43._12 = (s32)tmpMsg.data.numsS64[6];
        msg->data.mtx43._20 = (s32)tmpMsg.data.numsS64[7];
        msg->data.mtx43._21 = (s32)tmpMsg.data.numsS64[8];
        msg->data.mtx43._22 = (s32)tmpMsg.data.numsS64[9];
        msg->data.mtx43._30 = (s32)tmpMsg.data.numsS64[10];
        msg->data.mtx43._31 = (s32)tmpMsg.data.numsS64[11];
        msg->data.mtx43._32 = (s32)tmpMsg.data.numsS64[12];
        break;
    case DRAW_CMD_G3_LOADMTX44:
    case DRAW_CMD_G3_MTXMULT44:
        msg->data.mtx44._00 = (s32)tmpMsg.data.numsS64[1];
        msg->data.mtx44._01 = (s32)tmpMsg.data.numsS64[2];
        msg->data.mtx44._02 = (s32)tmpMsg.data.numsS64[3];
        msg->data.mtx44._03 = (s32)tmpMsg.data.numsS64[4];
        msg->data.mtx44._10 = (s32)tmpMsg.data.numsS64[5];
        msg->data.mtx44._11 = (s32)tmpMsg.data.numsS64[6];
        msg->data.mtx44._12 = (s32)tmpMsg.data.numsS64[7];
        msg->data.mtx44._13 = (s32)tmpMsg.data.numsS64[8];
        msg->data.mtx44._20 = (s32)tmpMsg.data.numsS64[9];
        msg->data.mtx44._21 = (s32)tmpMsg.data.numsS64[10];
        msg->data.mtx44._22 = (s32)tmpMsg.data.numsS64[11];
        msg->data.mtx44._23 = (s32)tmpMsg.data.numsS64[12];
        msg->data.mtx44._30 = (s32)tmpMsg.data.numsS64[13];
        msg->data.mtx44._31 = (s32)tmpMsg.data.numsS64[14];
        msg->data.mtx44._32 = (s32)tmpMsg.data.numsS64[15];
        msg->data.mtx44._33 = (s32)tmpMsg.data.numsS64[16];
        break;
    default:
        break;
    }
}

static u8 GetNumParamsFromCommandType(draw_command_type_t type) {
    switch (type) {
    case DRAW_CMD_G3_NOP:
    case DRAW_CMD_G3_END:
    case DRAW_CMD_G3_IDENTITY:
    case DRAW_CMD_G3_PUSHMTX:
    case DRAW_CMD_G3_DUMMY:
        return 0;
    case DRAW_CMD_G3_STOREMTX:
    case DRAW_CMD_G3_RESTOREMTX:
    case DRAW_CMD_G3_MTXMODE:
    case DRAW_CMD_G3_LIGHTVECTOR:
    case DRAW_CMD_G3_DIFF_AMB:
    case DRAW_CMD_G3_SPEC_EMI:
    case DRAW_CMD_G3_POLYGONATTR:
    case DRAW_CMD_G3_LIGHTCOLOR:
    case DRAW_CMD_G3_NORMAL:
    case DRAW_CMD_G3_VIEWPORT:
    case DRAW_CMD_G3_TEXIMAGEPARAM:
    case DRAW_CMD_G3_TEXPLTTBASE:
    case DRAW_CMD_G3_VTX10:
    case DRAW_CMD_G3_VTXDIFF:
    case DRAW_CMD_G3_BEGIN:
    case DRAW_CMD_G3_COLOR:
    case DRAW_CMD_G3_TEXCOORD:
    case DRAW_CMD_G3_SWAPBUFFERS:
        return 1;
    case DRAW_CMD_G3_VTXXY:
    case DRAW_CMD_G3_VTXXZ:
    case DRAW_CMD_G3_VTXYZ:
        return 2;
    case DRAW_CMD_G3_SCALE:
    case DRAW_CMD_G3_TRANSLATE:
        return 3;
    case DRAW_CMD_G3_VTX:
    case DRAW_CMD_G3_VTX16:
    case DRAW_CMD_G3_POPMTX:
        return 4;
    case DRAW_CMD_G3_BOXTEST:
        return 6;
    case DRAW_CMD_G3_MTXMULT33:
        return 9;
    case DRAW_CMD_G3_LOADMTX43:
    case DRAW_CMD_G3_MTXMULT43:
        return 12;
    case DRAW_CMD_G3_LOADMTX44:
    case DRAW_CMD_G3_MTXMULT44:
        return 16;
    default:
        return 0;
    }
}

static u8 GetParamSizeFromCommandType(draw_command_type_t type) {
    switch (type) {
    case DRAW_CMD_G3_NOP:
    case DRAW_CMD_G3_IDENTITY:
    case DRAW_CMD_G3_PUSHMTX:
    case DRAW_CMD_G3_DUMMY:
        return 0;
    case DRAW_CMD_G3_POPMTX:
        return 1;
    case DRAW_CMD_G3_VTX:
    case DRAW_CMD_G3_VTX16:
    case DRAW_CMD_G3_VTXXY:
    case DRAW_CMD_G3_VTXXZ:
    case DRAW_CMD_G3_VTXYZ:
    case DRAW_CMD_G3_BOXTEST:
        return 2;
    case DRAW_CMD_G3_LOADMTX43:
    case DRAW_CMD_G3_LOADMTX44:
    case DRAW_CMD_G3_MTXMULT33:
    case DRAW_CMD_G3_MTXMODE:
    case DRAW_CMD_G3_LIGHTVECTOR:
    case DRAW_CMD_G3_DIFF_AMB:
    case DRAW_CMD_G3_SPEC_EMI:
    case DRAW_CMD_G3_POLYGONATTR:
    case DRAW_CMD_G3_MTXMULT44:
    case DRAW_CMD_G3_LIGHTCOLOR:
    case DRAW_CMD_G3_MTXMULT43:
    case DRAW_CMD_G3_NORMAL:
    case DRAW_CMD_G3_VIEWPORT:
    case DRAW_CMD_G3_SCALE:
    case DRAW_CMD_G3_TRANSLATE:
    case DRAW_CMD_G3_STOREMTX:
    case DRAW_CMD_G3_RESTOREMTX:
    case DRAW_CMD_G3_TEXIMAGEPARAM:
    case DRAW_CMD_G3_TEXPLTTBASE:
    case DRAW_CMD_G3_VTX10:
    case DRAW_CMD_G3_VTXDIFF:
    case DRAW_CMD_G3_BEGIN:
    case DRAW_CMD_G3_COLOR:
    case DRAW_CMD_G3_TEXCOORD:
    case DRAW_CMD_G3_SWAPBUFFERS:
        return 4;
    default:
        return 0;
    }
}

static u8 isParamSigned(draw_command_type_t type) {
    switch (type) {
    case DRAW_CMD_G3_NOP:
    case DRAW_CMD_G3_BEGIN:
    case DRAW_CMD_G3_IDENTITY:
    case DRAW_CMD_G3_PUSHMTX:
    case DRAW_CMD_G3_MTXMODE:
    case DRAW_CMD_G3_LIGHTVECTOR:
    case DRAW_CMD_G3_DIFF_AMB:
    case DRAW_CMD_G3_SPEC_EMI:
    case DRAW_CMD_G3_POLYGONATTR:
    case DRAW_CMD_G3_LIGHTCOLOR:
    case DRAW_CMD_G3_DUMMY:
    case DRAW_CMD_G3_VIEWPORT:
    case DRAW_CMD_G3_STOREMTX:
    case DRAW_CMD_G3_RESTOREMTX:
    case DRAW_CMD_G3_TEXIMAGEPARAM:
    case DRAW_CMD_G3_TEXPLTTBASE:
    case DRAW_CMD_G3_VTX10:
    case DRAW_CMD_G3_VTXDIFF:
    case DRAW_CMD_G3_COLOR:
    case DRAW_CMD_G3_TEXCOORD:
    case DRAW_CMD_G3_SWAPBUFFERS:
        return 0;
    case DRAW_CMD_G3_VTX:
    case DRAW_CMD_G3_VTX16:
    case DRAW_CMD_G3_NORMAL:
    case DRAW_CMD_G3_LOADMTX43:
    case DRAW_CMD_G3_LOADMTX44:
    case DRAW_CMD_G3_MTXMULT44:
    case DRAW_CMD_G3_MTXMULT43:
    case DRAW_CMD_G3_SCALE:
    case DRAW_CMD_G3_TRANSLATE:
    case DRAW_CMD_G3_POPMTX:
    case DRAW_CMD_G3_VTXXY:
    case DRAW_CMD_G3_VTXXZ:
    case DRAW_CMD_G3_VTXYZ:
    case DRAW_CMD_G3_MTXMULT33:
    case DRAW_CMD_G3_BOXTEST:
        return 1;
    default:
        return 0;
    }
}

static xyz_s_t prevXYZ;

#include "geometry_cache.inc"
extern "C" void G3SIM_VtxAssemble(s16, s16, s16);

#include <pspkernel.h>
#include "g3_profile.inc"

static void SIM_HandleG3CommandImpl(draw_msg_t *msg);
static void ProcessCommandList(draw_msg_t *msg);
static unsigned profileDepth;
static unsigned profOuterN;
#if defined(PSPOKE_FULLDEX) && !defined(PSP_NATIVE_DEV) && !defined(PSP_NATIVE_G3_STATS) &&                  \
    !defined(PSP_NATIVE_G3_HWPROF)
static constexpr bool sampleCommands = false;
#else
static constexpr bool sampleCommands = true;
#endif
/* Timer syscalls are not free on hardware: sample one outer call in eight and scale. */
void SIM_HandleG3Command(draw_msg_t *msg) {
    bool outer = profileDepth++ == 0;
    if (outer)
        G3STAT_IMM(msg->type);
    bool sample = sampleCommands && outer && ((++profOuterN & 7) == 0);
    unsigned t = sample ? sceKernelGetSystemTimeLow() : 0;
    SIM_HandleG3CommandImpl(msg);
    --profileDepth;
    if (sample) {
        unsigned dt = (sceKernelGetSystemTimeLow() - t) * 8;
        g3ProfUs += dt;
#ifdef PSP_NATIVE_G3_STATS
        if (msg->type != DRAW_CMD_G3_CMD_LIST) {
            g3CatUs[3] += dt;
            g3CatN[3]++;
        }
#endif
#ifdef PSP_NATIVE_G3_HWPROF
        if (msg->type != DRAW_CMD_G3_CMD_LIST)
            hwImmUs += dt;
#endif
    }
    g3ProfCalls++;
}
// Animated meshes interleave matrix restores with delta vertices, so they
// must be decoded each frame. Update the previous vertex directly instead
// of sending another synthetic VTX16 command through the dispatcher.
static inline void SubmitDeltaVertex(u32 word) {
    prevXYZ.x += (s16)(word << 6) >> 6;
    prevXYZ.y += (s16)(word >> 4) >> 6;
    prevXYZ.z += (s16)(word >> 14) >> 6;
    G3SIM_VtxAssemble(prevXYZ.x, prevXYZ.y, prevXYZ.z);
}
#if defined(PSPOKE_SOULSILVER) && !defined(PSP_NATIVE_G3_STATS)
extern "C" int ssTitleRendering;
// The title's animated strips repeat a three-command cycle across
// four-opcode blocks. All three commands consume exactly one word.
static inline bool SubmitTitleBlock(unsigned ops, const u32 *args) {
    constexpr unsigned n = G3OP_NORMAL, t = G3OP_TEXCOORD, d = G3OP_VTX_DIFF;
    switch (ops) {
    case n | d << 8 | t << 16 | n << 24:
        G3SIM_Normal(args[0]);
        SubmitDeltaVertex(args[1]);
        G3SIM_TexCoord(args[2]);
        G3SIM_Normal(args[3]);
        break;
    case t | n << 8 | d << 16 | t << 24:
        G3SIM_TexCoord(args[0]);
        G3SIM_Normal(args[1]);
        SubmitDeltaVertex(args[2]);
        G3SIM_TexCoord(args[3]);
        break;
    case d | t << 8 | n << 16 | d << 24:
        SubmitDeltaVertex(args[0]);
        G3SIM_TexCoord(args[1]);
        G3SIM_Normal(args[2]);
        SubmitDeltaVertex(args[3]);
        break;
    default:
        return false;
    }
    return true;
}
#endif
static void SIM_HandleG3CommandImpl(draw_msg_t *msg) {
    u32 temp;
    switch (msg->type) {
    case DRAW_CMD_G3_NOP:
    case DRAW_CMD_G3_DUMMY:
        break;
    case DRAW_CMD_G3_BEGIN:
        G3SIM_Begin(static_cast<GXBegin>(msg->data.numU8));
        break;
    case DRAW_CMD_G3_MTXMODE:
        G3SIM_MtxMode(static_cast<GXMtxMode>(msg->data.numU8));
        break;
    case DRAW_CMD_G3_IDENTITY:
        G3SIM_Identity();
        break;
    case DRAW_CMD_G3_PUSHMTX:
        G3SIM_MtxPush();
        break;
    case DRAW_CMD_G3_POPMTX:
        G3SIM_MtxPop(msg->data.numU8);
        break;
    case DRAW_CMD_G3_STOREMTX:
        G3SIM_MtxStore(msg->data.numU8);
        break;
    case DRAW_CMD_G3_RESTOREMTX:
        G3SIM_MtxRestore(msg->data.numU8);
        break;
    case DRAW_CMD_G3_LOADMTX44:
        G3SIM_MtxLoad44(&msg->data.mtx44);
        break;
    case DRAW_CMD_G3_LOADMTX43:
        G3SIM_MtxLoad43(&msg->data.mtx43);
        break;
    case DRAW_CMD_G3_MTXMULT33:
        G3SIM_MtxMult33(&msg->data.mtx33);
        break;
    case DRAW_CMD_G3_MTXMULT43:
        G3SIM_MtxMult43(&msg->data.mtx43);
        break;
    case DRAW_CMD_G3_MTXMULT44:
        G3SIM_MtxMult44(&msg->data.mtx44);
        break;
    case DRAW_CMD_G3_SCALE:
        G3SIM_MtxScale(msg->data.scale);
        break;
    case DRAW_CMD_G3_TRANSLATE:
        G3SIM_MtxTranslate(msg->data.scale);
        break;
    case DRAW_CMD_G3_COLOR:
        G3SIM_Color(msg->data.numU16);
        break;
    case DRAW_CMD_G3_TEXIMAGEPARAM:

        G3SIM_FlushArray();
        G3SIM_TexImageParam(msg->data.numU32);
        break;
    case DRAW_CMD_G3_VTXXY:
        msg->type = DRAW_CMD_G3_VTX16;
        msg->data.xyz.z = prevXYZ.z;
        SIM_HandleG3Command(msg);
        break;
    case DRAW_CMD_G3_VTXXZ:
        msg->type = DRAW_CMD_G3_VTX16;
        msg->data.xyz.y = prevXYZ.y;
        SIM_HandleG3Command(msg);
        break;
    case DRAW_CMD_G3_VTXYZ:
        msg->type = DRAW_CMD_G3_VTX16;
        msg->data.xyz.x = prevXYZ.x;
        SIM_HandleG3Command(msg);
        break;
    case DRAW_CMD_G3_VTXDIFF:
        SubmitDeltaVertex(msg->data.numU32);
        break;
    case DRAW_CMD_G3_VTX10:
        msg->type = DRAW_CMD_G3_VTX16;
        // Convert to fx16
        temp = msg->data.numU32;
        msg->data.xyz.x = (temp & 0b1111111111) << 6;
        msg->data.xyz.y = ((temp >> 10) & 0b1111111111) << 6;
        msg->data.xyz.z = ((temp >> 20) & 0b1111111111) << 6;
        SIM_HandleG3Command(msg);
        break;
    case DRAW_CMD_G3_VTX16:
        prevXYZ.x = msg->data.xyz.x;
        prevXYZ.y = msg->data.xyz.y;
        prevXYZ.z = msg->data.xyz.z;
        G3SIM_VtxAssemble(msg->data.xyz.x, msg->data.xyz.y, msg->data.xyz.z);
        break;
    case DRAW_CMD_G3_LIGHTCOLOR:
        G3SIM_LightColor(msg->data.numU32);
        break;
    case DRAW_CMD_G3_LIGHTVECTOR:
        G3SIM_LightVector(msg->data.numU32);
        break;
    case DRAW_CMD_G3_NORMAL:
        G3SIM_Normal(msg->data.numU32);
        break;
    case DRAW_CMD_G3_TEXCOORD:
        G3SIM_TexCoord(msg->data.numU32);
        break;
    case DRAW_CMD_G3_POLYGONATTR:
        G3SIM_PolygonAttr(msg->data.numU32);
        break;
    case DRAW_CMD_G3_DIFF_AMB:
        G3SIM_DiffAmb(msg->data.numU32);
        break;
    case DRAW_CMD_G3_SPEC_EMI:
        G3SIM_SpecEmi(msg->data.numU32);
        break;
    case DRAW_CMD_G3_DIRECT0:
        msg->type = DecodeG3Op(msg->data.numU32);
        SIM_HandleG3Command(msg);
        break;
    case DRAW_CMD_G3_DIRECT1:
        msg->type = DecodeG3Op(msg->data.numsU64[0]);
        // Get the parameter in the right place
        ConvertMsgParams(msg);
        SIM_HandleG3Command(msg);
        break;
    case DRAW_CMD_G3_SWAPBUFFERS: {
        G3StatsSwap();
        listFrame++;
        boundsBudget = 768;
#ifdef PSP_NATIVE_LIST_TRACE
        printf("[LT-FRAME] listFrame=%u\n", listFrame);
#endif
        u8 depthBufferMode = (msg->data.numU32 & 2) >> 1;
        G3SIM_SwapBuffers(depthBufferMode); // TODO: add flush attributes here for Z/W-buffering!
    } break;
    case DRAW_CMD_G3_VIEWPORT:
        // TODO
        break;
    case DRAW_CMD_G3_TEXPLTTBASE:
        G3SIM_FlushArray();
        G3SIM_TexPlttBase(msg->data.numU32);
        break;
    case DRAW_CMD_G3_BOXTEST:
        G3SIM_BoxTest(msg->data.boxtest.x, msg->data.boxtest.y, msg->data.boxtest.z, msg->data.boxtest.width,
                      msg->data.boxtest.height, msg->data.boxtest.depth);
        break;
    case DRAW_CMD_G3_CMD_LIST:
        ProcessCommandList(msg);
        free(msg->data.ptr);
        // TODO
        break;
    default:
        break;
        // printf( "Draw command %d not implemented\n", msg->type );
    }
}

extern "C" unsigned ModelFrontendPolygons() {
    return s_numG3DrawsThisFrame;
}

static const unsigned long long kPureOps =
    (1ULL << DRAW_CMD_G3_NOP) | (1ULL << DRAW_CMD_G3_COLOR) | (1ULL << DRAW_CMD_G3_NORMAL) |
    (1ULL << DRAW_CMD_G3_TEXCOORD) | (1ULL << DRAW_CMD_G3_VTX) | (1ULL << DRAW_CMD_G3_VTX10) |
    (1ULL << DRAW_CMD_G3_VTX16) | (1ULL << DRAW_CMD_G3_VTXXY) | (1ULL << DRAW_CMD_G3_VTXXZ) |
    (1ULL << DRAW_CMD_G3_VTXYZ) | (1ULL << DRAW_CMD_G3_VTXDIFF) | (1ULL << DRAW_CMD_G3_BEGIN) |
    (1ULL << DRAW_CMD_G3_END);
/* ---- decode optimisations (opt-decode experiment) ----
   OPT_PRESCAN: decide list purity from the op bytes before recording, so impure (setup) lists never
   pay the content hash/probe, entry-state capture, record begin/end and impure-slot marking.
   OPT_FASTDECODE: copy the payload of frequent setup ops straight into the message fields the
   handler reads, instead of widening every parameter to 64 bits and running ConvertMsgParams.
   PSP_NATIVE_DECODE_ORACLE: test build; every fast-decoded op is also run through the generic
   decoder on a copy of the same message and the handler-visible bytes and advance are compared,
   and the prescan result is compared with the loop's own purity result. */
#if defined(OPT_PRESCAN) || defined(OPT_FASTDECODE) || defined(PSP_NATIVE_DECODE_ORACLE)
struct G3OpInfo {
    u8 type, size, pure;
};
static G3OpInfo g3OpInfo[256];
static bool g3OpInfoReady;
static void G3OpInfoBuild() {
    for (unsigned op = 0; op < 256; op++) {
        draw_command_type_t t = DecodeG3Op(op);
        unsigned sz;
        switch (t) {
        case DRAW_CMD_G3_NORMAL:
        case DRAW_CMD_G3_COLOR:
        case DRAW_CMD_G3_TEXCOORD:
        case DRAW_CMD_G3_VTX10:
        case DRAW_CMD_G3_VTXDIFF:
        case DRAW_CMD_G3_POLYGONATTR:
        case DRAW_CMD_G3_TEXIMAGEPARAM:
        case DRAW_CMD_G3_TEXPLTTBASE:
        case DRAW_CMD_G3_LIGHTVECTOR:
        case DRAW_CMD_G3_LIGHTCOLOR:
        case DRAW_CMD_G3_DIFF_AMB:
        case DRAW_CMD_G3_SPEC_EMI:
        case DRAW_CMD_G3_VTXXY:
        case DRAW_CMD_G3_VTXXZ:
        case DRAW_CMD_G3_VTXYZ:
            sz = 4;
            break;
        case DRAW_CMD_G3_VTX16:
        case DRAW_CMD_G3_VTX:
            sz = 8;
            break;
        case DRAW_CMD_G3_NOP:
            sz = 0;
            break;
        default:
            sz = GetNumParamsFromCommandType(t) * GetParamSizeFromCommandType(t);
            break;
        }
        g3OpInfo[op].type = (u8)t;
        g3OpInfo[op].size = (u8)sz;
        g3OpInfo[op].pure = (t < 64 && ((kPureOps >> t) & 1)) ? 1 : 0;
    }
    g3OpInfoReady = true;
}
/* Mirrors the decode loop's block walk exactly (4 ops per block, then their payloads). */
static bool ListAllPure(const void *p, unsigned size) {
    const u8 *b = (const u8 *)p;
    unsigned off = 0;
    while (off < size) {
        const u8 *ops = b + off;
        off += 4;
        for (int i = 0; i < 4; i++) {
            const G3OpInfo &oi = g3OpInfo[ops[i]];
            if (!oi.pure)
                return false;
            off += oi.size;
        }
    }
    return true;
}
#endif
static inline unsigned GenericDecode(draw_msg_t *m, u8 *paramPtr) {
    u8 numParams = GetNumParamsFromCommandType(m->type), paramSize = GetParamSizeFromCommandType(m->type),
       paramSigned = isParamSigned(m->type);
    for (int j = 1; j < numParams + 1; j++) {
        switch (paramSize) {
        case 1:
            if (paramSigned)
                m->data.numsS64[j] = (s64) * (s8 *)paramPtr;
            else
                m->data.numsU64[j] = *(u8 *)paramPtr;
            break;
        case 2:
            if (paramSigned)
                m->data.numsS64[j] = (s64) * (s16 *)paramPtr;
            else
                m->data.numsU64[j] = *(u16 *)paramPtr;
            break;
        case 4:
            if (paramSigned)
                m->data.numsS64[j] = (s64) * (s32 *)paramPtr;
            else
                m->data.numsU64[j] = *(u32 *)paramPtr;
            break;
        case 8:
            if (paramSigned)
                m->data.numsS64[j] = *(s64 *)paramPtr;
            else
                m->data.numsU64[j] = *(u64 *)paramPtr;
            break;
        default:
            break;
        }
        paramPtr += paramSize;
    }
    return (unsigned)numParams * paramSize;
}
#ifdef PSP_NATIVE_DECODE_ORACLE
static unsigned oracleChecked, oracleMismatch, oraclePureChecked, oraclePureMismatch;
static void OracleOp(const draw_msg_t *before, const draw_msg_t *fast, u8 *paramPtr, unsigned fastSize,
                     unsigned fieldBytes) {
    draw_msg_t g;
    memcpy(&g, before, sizeof g);
    unsigned gsz = GenericDecode(&g, paramPtr);
    ConvertMsgParams(&g);
    unsigned n = fieldBytes < 4 ? 4 : fieldBytes;
    oracleChecked++;
    if (gsz != fastSize || g.type != fast->type || memcmp(&g.data, &fast->data, n)) {
        if (oracleMismatch++ < 20)
            printf("[DECODE-ORACLE] MISMATCH type=%d gsz=%u fsz=%u\n", (int)fast->type, gsz, fastSize);
    }
    if (!(oracleChecked % 200000))
        printf("[DECODE-ORACLE] checked=%u mismatches=%u pure_checked=%u pure_mismatches=%u\n", oracleChecked,
               oracleMismatch, oraclePureChecked, oraclePureMismatch);
}
#endif
#if defined(PSPOKE_SOULSILVER) && !defined(PSP_NATIVE_DECODE_ORACLE) && !defined(PSP_NATIVE_G3_STATS)
// Nitro emits the same state-only packets for each field prop and material.
// Match the entire opcode stream before consuming any parameters. They have
// no geometry to record, so bypass the list cache and generic message decoder.
static constexpr unsigned PackOps(unsigned a, unsigned b, unsigned c = 0, unsigned d = 0) {
    return a | (b << 8) | (c << 16) | (d << 24);
}

extern void G3SIM_FieldCamera(const u32 *projection, const u32 *camera);

static bool FieldSetup(u32 *w, unsigned bytes) {
    // Single-command lists still include the whole padded opcode word.
    if (bytes == 4 && (w[0] == G3OP_MTX_PUSH || w[0] == G3OP_END)) {
        if (w[0] == G3OP_MTX_PUSH)
            G3SIM_MtxPush();
        ++g3ProfCalls;
        return true;
    }
    if (bytes == 8) {
        switch (w[0]) {
        case G3OP_MTX_POP:
            G3SIM_MtxPop((u8)w[1]);
            break;
        case G3OP_POLYGON_ATTR:
            G3SIM_PolygonAttr(w[1]);
            break;
        case G3OP_BEGIN:
            G3SIM_Begin(static_cast<GXBegin>((u8)w[1]));
            break;
        default:
            return false;
        }
        ++g3ProfCalls;
        return true;
    }
    if (bytes == 4 * 4 && w[0] == G3OP_BOX_TEST) {
        const s16 *box = reinterpret_cast<const s16 *>(w + 1);
        G3SIM_BoxTest(box[0], box[1], box[2], box[3], box[4], box[5]);
        ++g3ProfCalls;
        return true;
    }
    if (bytes == 7 * 4 && w[0] == PackOps(G3OP_DIF_AMB, G3OP_SPE_EMI, G3OP_POLYGON_ATTR) &&
        w[4] == PackOps(G3OP_TEXIMAGE_PARAM, G3OP_TEXPLTT_BASE)) {
        G3SIM_DiffAmb(w[1]);
        G3SIM_SpecEmi(w[2]);
        G3SIM_PolygonAttr(w[3]);
        G3SIM_FlushArray();
        G3SIM_TexImageParam(w[5]);
        G3SIM_FlushArray();
        G3SIM_TexPlttBase(w[6]);
        g3ProfCalls += 5;
        return true;
    }
    if (bytes == 4 * 4 && w[0] == G3OP_MTX_SCALE) {
        G3SIM_MtxScale(reinterpret_cast<fx32 *>(w + 1));
        ++g3ProfCalls;
        return true;
    }
    // NNS_G3dGlbFlushP sends projection, camera, lights and base transform.
    if (bytes != 63 * 4 || w[0] != PackOps(G3OP_MTX_MODE, G3OP_MTX_LOAD_4x4, G3OP_MTX_MODE, G3OP_MTX_LOAD_4x3) ||
        w[1] != GX_MTXMODE_PROJECTION || w[18] != GX_MTXMODE_POSITION_VECTOR ||
        w[31] != PackOps(G3OP_LIGHT_VECTOR, G3OP_LIGHT_VECTOR, G3OP_LIGHT_VECTOR, G3OP_LIGHT_VECTOR) ||
        w[36] != PackOps(G3OP_DIF_AMB, G3OP_SPE_EMI, G3OP_POLYGON_ATTR, G3OP_VIEWPORT) ||
        w[41] != PackOps(G3OP_LIGHT_COLOR, G3OP_LIGHT_COLOR, G3OP_LIGHT_COLOR, G3OP_LIGHT_COLOR) ||
        w[46] != PackOps(G3OP_MTX_MULT_4x3, G3OP_MTX_SCALE, G3OP_TEXIMAGE_PARAM))
        return false;
    G3SIM_FieldCamera(w + 2, w + 19);
    for (int i = 32; i < 36; ++i)
        G3SIM_LightVector(w[i]);
    G3SIM_DiffAmb(w[37]);
    G3SIM_SpecEmi(w[38]);
    G3SIM_PolygonAttr(w[39]);
    // The viewport command at word 40 is a no-op in the regular decoder.
    for (int i = 42; i < 46; ++i)
        G3SIM_LightColor(w[i]);
    G3SIM_MtxMult43(reinterpret_cast<MtxFx43 *>(w + 47));
    G3SIM_MtxScale(reinterpret_cast<fx32 *>(w + 59));
    G3SIM_FlushArray();
    G3SIM_TexImageParam(w[62]);
    g3ProfCalls += 19;
    return true;
}
#endif

static void ProcessCommandList(draw_msg_t *msg) {
#if defined(OPT_PRESCAN) || defined(OPT_FASTDECODE) || defined(PSP_NATIVE_DECODE_ORACLE)
    if (!g3OpInfoReady)
        G3OpInfoBuild();
#endif
    const void *listPtr = msg->data.ptr;
    unsigned listSize = msg->size;
#if defined(PSPOKE_SOULSILVER) && !defined(PSP_NATIVE_DECODE_ORACLE) && !defined(PSP_NATIVE_G3_STATS)
    if (submittingField && !((uintptr_t)listPtr & 3) && FieldSetup(static_cast<u32 *>(msg->data.ptr), listSize))
        return;
#endif
    G3CAT_BEGIN();
    G3OP_SAMPLE();
#ifdef PSP_NATIVE_LIST_TRACE
    bool lt = listFrame >= 700 && listFrame <= 900;
    unsigned ltPolys0 = s_numG3DrawsThisFrame;
    extern unsigned g3RecCount;
    if (lt)
        g3RecCount = 0;
#endif
    bool rec = false, pure = true, prePure = true;
    (void)prePure;
    ListEntry *le = nullptr;
    G3GeomEntryState entryState;
    unsigned contentH = 0;
    bool contentTry = false;
    xyz_s_t prevIn = prevXYZ;
    unsigned polys0 = s_numG3DrawsThisFrame, nonRaw0 = g3NonRawSubmits;
#if PSP_NATIVE_LIST_CACHE
    // Replay requires BEGIN and a vertex: one four-byte opcode block
    // plus at least two four-byte parameters. Shorter packets still
    // execute through the normal decoder, preserving primitive state.
#ifdef OPT_PRESCAN
    bool deferScan = false;
#endif
    bool cacheCandidate = listSize >= 12 && listSize <= kListMaxOne;
    if (cacheCandidate)
        le = ListFind(listPtr);
    if (le && le->impure && (le->impureSize != listSize || le->impureSig != ListSig(listPtr, listSize)))
        le->impure = 0;
#ifdef PSP_NATIVE_G3_STATS
    if (le && !le->src && !le->impure)
        listMissNoSrc++;
#endif
#ifdef PSP_NATIVE_LIST_CACHE_VERIFY
    ListEntry *verify = nullptr;
    G3SlotState verifyEntrySlots;
    G3SIM_CaptureSlots(&verifyEntrySlots);
#endif
    if (le && le->src && G3SIM_ReplayEligible()) {
#ifdef PSP_NATIVE_G3_STATS
        unsigned h0 = sceKernelGetSystemTimeLow();
        bool bytesSame = le->size == listSize && G3FastEqual(le->src, listPtr, listSize);
        unsigned h1 = sceKernelGetSystemTimeLow();
        g3HitUs[0] += h1 - h0;
        bool stateSame =
            bytesSame &&
            (!(le->deps & G3DEP_PREV) ||
             (prevXYZ.x == le->prevIn.x && prevXYZ.y == le->prevIn.y && prevXYZ.z == le->prevIn.z)) &&
            G3SIM_EntryStateMatches(&le->entry, le->deps);
        unsigned h2 = sceKernelGetSystemTimeLow();
        g3HitUs[1] += h2 - h1;
        if (!bytesSame)
            listMissBytes++;
        else if (!stateSame)
            listMissState++;
        if (stateSame) {
#else
        if (le->size == listSize && G3FastEqual(le->src, listPtr, listSize) &&
            (!(le->deps & G3DEP_PREV) ||
             (prevXYZ.x == le->prevIn.x && prevXYZ.y == le->prevIn.y && prevXYZ.z == le->prevIn.z)) &&
            G3SIM_EntryStateMatches(&le->entry, le->deps)) {
#endif
#ifdef PSP_NATIVE_LIST_CACHE_VERIFY
            verify = le;
            goto record_anyway; /* oracle: decode normally, then compare with the entry */
#endif
            ReplayGeometry(le);
#ifdef PSP_NATIVE_G3_STATS
            unsigned h3 = sceKernelGetSystemTimeLow();
            g3HitUs[2] += h3 - h2;
#endif
            G3SIM_RestoreSlots(&le->exit);
            prevXYZ = le->prevOut;
            s_numG3DrawsThisFrame += le->polys;
#ifdef PSP_NATIVE_G3_STATS
            g3HitUs[3] += sceKernelGetSystemTimeLow() - h3;
#endif
            if (le->lastUse != listFrame)
                listLRU.touch(le - listTable);
            le->lastUse = listFrame;
            le->mismatches = 0;
            listHits++;
            listHitVerts += le->nverts;
            G3StatsList(listPtr, listSize);
            G3CAT_END(0);
#ifdef PSP_NATIVE_LIST_TRACE
            if (lt)
                printf("[LT] f=%u ptr=%p size=%u hit=1 n=%u polys=%u\n", listFrame, listPtr, listSize,
                       le->nverts, le->polys);
#endif
            return;
        }
        /* Same address, different bytes or state: a dynamic buffer. Re-record a few times, then
           leave it alone for a while so a per-frame buffer does not churn the cache. */
        // Map slots rotate. Transfer ownership of the old immutable buffers
        // into the bounded content cache without copying or freeing GE data.
        if (FieldGeometryActive() && le->nverts >= 48 && le->lastUse != listFrame) {
            unsigned bytes = le->size + le->nverts * sizeof(GuVertex);
            unsigned hash = ContentHash(le->src, le->size);
            ContentMakeRoom(bytes);
            ListEntry *saved = ContentSlotFor(hash);
            *saved = *le;
            saved->ptr = nullptr;
            ContentInsert(saved, hash);
            ListDetach(le);
        } else
            ListRelease(le);
        le->lastUse = listFrame;
        if (++le->mismatches >= 4) {
            le->mismatches = 0;
            le->skipUntil = listFrame + 300;
            listVolatile++;
        }
    }
    // Reject mixed command streams before hashing. Scratch buffers with
    // known geometry can defer the full scan until a verified miss.
#ifdef OPT_PRESCAN
    deferScan = le && le->mismatches;
    if (cacheCandidate && !deferScan)
        prePure = ListAllPure(listPtr, listSize);
#endif
    contentTry = cacheCandidate && prePure && G3SIM_ReplayEligible() && !(le && le->impure);
    if (contentTry) {
        contentH = ContentHash(listPtr, listSize);
        ListEntry *ce = ContentFind(listPtr, listSize, contentH);
        bool shared = false;
        if (!ce && FieldGeometryActive()) {
            unsigned index = geometryHint[contentH & 2047];
            if (index) {
                ListEntry *candidate = &listTable[index - 1];
                if (candidate->src && candidate->size == listSize && candidate->impureSig == contentH &&
                    (!(candidate->deps & G3DEP_PREV) ||
                     (prevXYZ.x == candidate->prevIn.x && prevXYZ.y == candidate->prevIn.y &&
                      prevXYZ.z == candidate->prevIn.z)) &&
                    G3SIM_EntryStateMatches(&candidate->entry, candidate->deps) &&
                    G3FastEqual(candidate->src, listPtr, listSize)) {
                    ce = candidate;
                    shared = true;
                    sharedHits++;
                }
            }
        }
        if (ce) {
            fieldReused += ce->nverts;
#ifdef PSP_NATIVE_LIST_CACHE_VERIFY
            verify = ce;
            goto record_anyway;
#endif
            ReplayGeometry(ce);
            G3SIM_RestoreSlots(&ce->exit);
            prevXYZ = ce->prevOut;
            s_numG3DrawsThisFrame += ce->polys;
            if (ce->lastUse != listFrame) {
                if (shared)
                    listLRU.touch(ce - listTable);
                else
                    contentLRU.touch(ce - contentTable);
            }
            ce->lastUse = listFrame;
            listHits++;
            contentHits++;
            listHitVerts += ce->nverts;
            G3StatsList(listPtr, listSize);
            G3CAT_END(0);
            return;
        }
    }
#ifdef OPT_PRESCAN
    if (deferScan)
        prePure = ListAllPure(listPtr, listSize);
#endif
    rec = cacheCandidate && prePure && G3SIM_ReplayEligible() && !(le && le->impure);
#ifdef PSP_NATIVE_LIST_CACHE_VERIFY
record_anyway:
    if (verify)
        rec = true;
#endif
    if (rec) {
        geometryMisses++;
        G3SIM_CaptureEntryState(&entryState, ~0u);
        G3ListRecordBegin();
    }
#endif
    unsigned deps = 0, seen = 0;
    (void)deps;
    (void)seen; /* seen: 1 texcoord, 2 colour/normal, 4 full vertex */
    // Process a command List
    {
        G3SIM_CommandBlock_t *cmdBlockPtr;
        draw_msg_t tempMsg;
        cmdBlockPtr = static_cast<G3SIM_CommandBlock_t *>(msg->data.ptr);
        G3StatsList(msg->data.ptr, msg->size);
        // The parameter cursor already advances over every command payload.
        const u8 *end = reinterpret_cast<const u8 *>(cmdBlockPtr) + msg->size;
        u8 numParams;
        u8 *paramPtr;
        u8 paramSize;
        u8 paramSigned;
#if defined(PSPOKE_SOULSILVER) && !defined(PSP_NATIVE_G3_STATS)
        // Recording needs per-op dependency tracking. Keep sampled lists
        // on the normal path as well so profiling still sees each command.
        bool titleBlocks = ssTitleRendering && !rec;
#ifdef PSP_NATIVE_G3_HWPROF
        titleBlocks &= !opS;
#endif
#endif
        while (reinterpret_cast<const u8 *>(cmdBlockPtr) < end) {
            paramPtr = reinterpret_cast<u8 *>(cmdBlockPtr) + 4;
#if defined(PSPOKE_SOULSILVER) && !defined(PSP_NATIVE_G3_STATS)
            if (titleBlocks && end - paramPtr >= 16) {
                u32 ops;
                memcpy(&ops, cmdBlockPtr, sizeof ops);
                if (SubmitTitleBlock(ops, reinterpret_cast<const u32 *>(paramPtr))) {
                    g3ProfCalls += 5 + (cmdBlockPtr->ops[0] == G3OP_VTX_DIFF);
                    cmdBlockPtr = reinterpret_cast<G3SIM_CommandBlock_t *>(paramPtr + 16);
                    continue;
                }
            }
#endif
            int i = 0;
#if defined(PSPOKE_SOULSILVER) && !defined(PSP_NATIVE_G3_STATS) && !defined(PSP_NATIVE_DECODE_ORACLE)
            // Bone changes break up the repeating cycle. Consume its common
            // prefix directly, then resume normal decoding at the first
            // unfamiliar opcode with the same parameter cursor.
            if (titleBlocks) {
                for (; i < 4; ++i) {
                    switch (cmdBlockPtr->ops[i]) {
                    case G3OP_NOP:
                        continue;
                    case G3OP_MTX_RESTORE:
                        pure = false;
                        G3SIM_MtxRestore(*paramPtr);
                        break;
                    case G3OP_MTX_SCALE:
                        pure = false;
                        G3SIM_MtxScale(reinterpret_cast<fx32 *>(paramPtr));
                        paramPtr += 8;
                        break;
                    case G3OP_NORMAL:
                        G3SIM_Normal(*reinterpret_cast<u32 *>(paramPtr));
                        break;
                    case G3OP_TEXCOORD:
                        G3SIM_TexCoord(*reinterpret_cast<u32 *>(paramPtr));
                        break;
                    case G3OP_VTX_DIFF:
                        SubmitDeltaVertex(*reinterpret_cast<u32 *>(paramPtr));
                        ++g3ProfCalls;
                        break;
                    case G3OP_BEGIN:
                        G3SIM_Begin(static_cast<GXBegin>(*paramPtr));
                        break;
                    default:
                        goto decodeRemaining;
                    }
                    paramPtr += 4;
                    ++g3ProfCalls;
                }
            }
        decodeRemaining:
#endif
            for (; i < 4; i++) {
#ifdef OPT_PRESCAN
                // Reuse the opcode table already built for geometry eligibility.
                const G3OpInfo &op = g3OpInfo[cmdBlockPtr->ops[i]];
                tempMsg.type = (draw_command_type_t)op.type;
                const bool pureOp = op.pure;
#else
                tempMsg.type = DecodeG3Op(cmdBlockPtr->ops[i]);
                const bool pureOp = tempMsg.type < 64 && ((kPureOps >> tempMsg.type) & 1);
#endif
                G3STAT_LIST(tempMsg.type);
                // Only a list being recorded will consume entry dependencies.
                if (!pureOp)
                    pure = false;
                else if (rec)
                    switch (tempMsg.type) {
                    case DRAW_CMD_G3_TEXCOORD:
                        seen |= 1;
                        deps |= G3DEP_TEXCOORD;
                        break;
                    case DRAW_CMD_G3_COLOR:
                        seen |= 2;
                        break;
                    case DRAW_CMD_G3_NORMAL:
                        seen |= 2;
                        deps |= G3DEP_LIGHT;
                        break;
                    case DRAW_CMD_G3_BEGIN:
                        seen |= 8;
                        break;
                    case DRAW_CMD_G3_VTX:
                    case DRAW_CMD_G3_VTX16:
                    case DRAW_CMD_G3_VTX10:
                        if (!(seen & 1))
                            deps |= G3DEP_TEX;
                        if (!(seen & 2))
                            deps |= G3DEP_COLOR;
                        if (!(seen & 8))
                            deps |= G3DEP_SLOTS;
                        seen |= 4;
                        break;
                    case DRAW_CMD_G3_VTXXY:
                    case DRAW_CMD_G3_VTXXZ:
                    case DRAW_CMD_G3_VTXYZ:
                    case DRAW_CMD_G3_VTXDIFF:
                        if (!(seen & 1))
                            deps |= G3DEP_TEX;
                        if (!(seen & 2))
                            deps |= G3DEP_COLOR;
                        if (!(seen & 4))
                            deps |= G3DEP_PREV;
                        if (!(seen & 8))
                            deps |= G3DEP_SLOTS;
                        seen |= 4;
                        break;
                    default:
                        break;
                    }
                // These command payloads already match the native message union.
                // Avoid widening to u64 and copying the entire matrix-sized message.
                switch (tempMsg.type) {
                case DRAW_CMD_G3_NORMAL:
                    G3OP_RUN(G3SIM_Normal(*(u32 *)paramPtr));
                    paramPtr += 4;
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_TEXCOORD:
                    G3OP_RUN(G3SIM_TexCoord(*(u32 *)paramPtr));
                    paramPtr += 4;
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_VTXDIFF:
                    G3OP_RUN(SubmitDeltaVertex(*(u32 *)paramPtr));
                    paramPtr += 4;
                    g3ProfCalls += 2;
                    continue;
                case DRAW_CMD_G3_COLOR:
                case DRAW_CMD_G3_VTX10:
                case DRAW_CMD_G3_POLYGONATTR:
                case DRAW_CMD_G3_TEXIMAGEPARAM:
                case DRAW_CMD_G3_TEXPLTTBASE:
                case DRAW_CMD_G3_LIGHTVECTOR:
                case DRAW_CMD_G3_LIGHTCOLOR:
                case DRAW_CMD_G3_DIFF_AMB:
                case DRAW_CMD_G3_SPEC_EMI:
                    tempMsg.data.numU32 = *(u32 *)paramPtr;
                    paramPtr += 4;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_VTX16:
                    prevXYZ.x = ((s16 *)paramPtr)[0];
                    prevXYZ.y = ((s16 *)paramPtr)[1];
                    prevXYZ.z = ((s16 *)paramPtr)[2];
                    G3OP_RUN(G3SIM_VtxAssemble(prevXYZ.x, prevXYZ.y, prevXYZ.z));
                    paramPtr += 8;
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_VTX:
                    tempMsg.data.xyz.x = ((s16 *)paramPtr)[0];
                    tempMsg.data.xyz.y = ((s16 *)paramPtr)[1];
                    tempMsg.data.xyz.z = ((s16 *)paramPtr)[2];
                    paramPtr += 8;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_VTXXY:
                    tempMsg.data.xyz.x = ((s16 *)paramPtr)[0];
                    tempMsg.data.xyz.y = ((s16 *)paramPtr)[1];
                    tempMsg.data.xyz.z = prevXYZ.z;
                    tempMsg.type = DRAW_CMD_G3_VTX16;
                    paramPtr += 4;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls += 2;
                    continue;
                case DRAW_CMD_G3_VTXXZ:
                    tempMsg.data.xyz.x = ((s16 *)paramPtr)[0];
                    tempMsg.data.xyz.z = ((s16 *)paramPtr)[1];
                    tempMsg.data.xyz.y = prevXYZ.y;
                    tempMsg.type = DRAW_CMD_G3_VTX16;
                    paramPtr += 4;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls += 2;
                    continue;
                case DRAW_CMD_G3_VTXYZ:
                    tempMsg.data.xyz.y = ((s16 *)paramPtr)[0];
                    tempMsg.data.xyz.z = ((s16 *)paramPtr)[1];
                    tempMsg.data.xyz.x = prevXYZ.x;
                    tempMsg.type = DRAW_CMD_G3_VTX16;
                    paramPtr += 4;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls += 2;
                    continue;
                case DRAW_CMD_G3_NOP:
                    continue;
#ifdef OPT_FASTDECODE
#ifdef PSP_NATIVE_DECODE_ORACLE
#define ORACLE_PRE                                                                                           \
    draw_msg_t oracleBefore;                                                                                 \
    memcpy(&oracleBefore, &tempMsg, sizeof tempMsg);
#define ORACLE_POST(sz, fb) OracleOp(&oracleBefore, &tempMsg, paramPtr, sz, fb);
#else
#define ORACLE_PRE
#define ORACLE_POST(sz, fb)
#endif
                case DRAW_CMD_G3_MTXMODE:
                case DRAW_CMD_G3_STOREMTX:
                case DRAW_CMD_G3_BEGIN: {
                    ORACLE_PRE tempMsg.data.numU8 = *(u8 *)paramPtr;
                    ORACLE_POST(4, 1)
                }
                    paramPtr += 4;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_POPMTX: {
                    ORACLE_PRE tempMsg.data.numU8 = *(u8 *)paramPtr;
                    ORACLE_POST(4, 1)
                }
                    paramPtr += 4;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_PUSHMTX:
                case DRAW_CMD_G3_IDENTITY:
                case DRAW_CMD_G3_END: {
                    ORACLE_PRE ORACLE_POST(0, 0)
                }
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_VIEWPORT: /* handler ignores the payload */
                {
                    ORACLE_PRE ORACLE_POST(4, 0)
                }
                    paramPtr += 4;
                    g3ProfCalls++;
                    continue;
                // Animated strips restore and scale a bone between vertices.
                // The list is word-aligned and the scale handler reads three
                // consecutive fx32 values without modifying the payload.
                case DRAW_CMD_G3_RESTOREMTX:
                    G3OP_RUN(G3SIM_MtxRestore(*paramPtr));
                    paramPtr += 4;
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_SCALE:
                    G3OP_RUN(G3SIM_MtxScale(reinterpret_cast<fx32 *>(paramPtr)));
                    paramPtr += 12;
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_TRANSLATE: {
                    ORACLE_PRE memcpy(tempMsg.data.scale, paramPtr, 12);
                    ORACLE_POST(12, 12)
                }
                    paramPtr += 12;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_MTXMULT33: {
                    ORACLE_PRE memcpy(&tempMsg.data.mtx33, paramPtr, 36);
                    ORACLE_POST(36, 36)
                }
                    paramPtr += 36;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_LOADMTX43:
                case DRAW_CMD_G3_MTXMULT43: {
                    ORACLE_PRE memcpy(&tempMsg.data.mtx43, paramPtr, 48);
                    ORACLE_POST(48, 48)
                }
                    paramPtr += 48;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_LOADMTX44:
                case DRAW_CMD_G3_MTXMULT44: {
                    ORACLE_PRE memcpy(&tempMsg.data.mtx44, paramPtr, 64);
                    ORACLE_POST(64, 64)
                }
                    paramPtr += 64;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
                case DRAW_CMD_G3_BOXTEST: {
                    ORACLE_PRE memcpy(&tempMsg.data.boxtest, paramPtr, 12);
                    ORACLE_POST(12, 12)
                }
                    paramPtr += 12;
                    G3OP_RUN(SIM_HandleG3CommandImpl(&tempMsg));
                    g3ProfCalls++;
                    continue;
#endif
                default:
                    break;
                }
                numParams = GetNumParamsFromCommandType(tempMsg.type);
                paramSize = GetParamSizeFromCommandType(tempMsg.type);
                paramSigned = isParamSigned(tempMsg.type);
                for (int j = 1; j < numParams + 1; j++) {
                    switch (paramSize) {
                    case 0:
                        break;
                    case 1:
                        if (paramSigned) {
                            tempMsg.data.numsS64[j] = (s64) * (s8 *)paramPtr;
                        } else {
                            tempMsg.data.numsU64[j] = *(u8 *)paramPtr;
                        }
                        break;
                    case 2:
                        if (paramSigned) {
                            tempMsg.data.numsS64[j] = (s64) * (s16 *)paramPtr;
                        } else {
                            tempMsg.data.numsU64[j] = *(u16 *)paramPtr;
                        }
                        break;
                    case 4:
                        if (paramSigned) {
                            tempMsg.data.numsS64[j] = (s64) * (s32 *)paramPtr;
                        } else {
                            tempMsg.data.numsU64[j] = *(u32 *)paramPtr;
                        }
                        break;
                    case 8:
                        if (paramSigned) {
                            tempMsg.data.numsS64[j] = *(s64 *)paramPtr;
                        } else {
                            tempMsg.data.numsU64[j] = *(u64 *)paramPtr;
                        }
                        break;
                    default:
                        break;
                    }
                    paramPtr += paramSize;
                }

                ConvertMsgParams(&tempMsg);
#if defined(PSP_NATIVE_G3_STATS) && !defined(PSP_NATIVE_G3_STATS_NOOPTIME)
                {
                    unsigned ot = sceKernelGetSystemTimeLow();
                    SIM_HandleG3Command(&tempMsg);
                    g3OpUs[tempMsg.type & 63] += sceKernelGetSystemTimeLow() - ot;
                    g3OpN[tempMsg.type & 63]++;
                }
#elif defined(PSP_NATIVE_G3_HWPROF)
                G3OP_RUN(SIM_HandleG3Command(&tempMsg));
#else
                SIM_HandleG3Command(&tempMsg);
#endif
            }
            cmdBlockPtr = reinterpret_cast<G3SIM_CommandBlock_t *>(paramPtr);
        }
    }
#ifdef PSP_NATIVE_DECODE_ORACLE
    oraclePureChecked++;
    if (ListAllPure(listPtr, listSize) != pure) {
        if (oraclePureMismatch++ < 20)
            printf("[DECODE-ORACLE] PURE MISMATCH size=%u\n", listSize);
    }
#endif
#ifdef PSP_NATIVE_LIST_TRACE
    if (lt)
        printf(
            "[LT] f=%u ptr=%p size=%u hit=0 n=%u polys=%u rec=%d pure=%d deps=%u seen=%u impure=%d skip=%d\n",
            listFrame, listPtr, listSize, g3RecCount, s_numG3DrawsThisFrame - ltPolys0, (int)rec, (int)pure,
            deps, seen, le ? (int)le->impure : -1, le ? (int)(le->skipUntil > listFrame) : -1);
#endif
    G3CAT_END(rec ? 1 : 2);
#if PSP_NATIVE_LIST_CACHE
    if (rec) {
        unsigned n = 0;
        const GuVertex *v = nullptr;
        int intact = G3ListRecordEnd(&n, &v);
        if (!intact)
            listBroken++;
        /* Cacheable: pure ops, every polygon on the GE path, no mid-list flush, at least one
           vertex, and the first vertex after a BEGIN in this list (a list continuing a primitive
           from a previous list depends on the entry slots and is left to the decoder). */
        bool ok = pure && g3NonRawSubmits == nonRaw0 && intact && (seen & 4) && !(deps & G3DEP_SLOTS);
        bool uncacheable = !pure || !(seen & 4) || (deps & G3DEP_SLOTS);
#ifdef PSP_NATIVE_LIST_CACHE_VERIFY
        if (verify) {
            static unsigned reported;
            G3SlotState ex;
            G3SIM_CaptureSlots(&ex);
            unsigned polys = s_numG3DrawsThisFrame - polys0;
            /* generations are relative; oob/zf are only meaningful once finished/zValid; slots the
               list did not write hold whatever was there before and are never read before written */
            auto canon = [](G3SlotState c) {
                for (int i = 0; i < 4; i++) {
                    unsigned g = c.der[i].gen;
                    c.der[i].gen = g == 0 ? 0 : (g == c.gen ? 1 : 2);
                    if (!c.der[i].zValid)
                        c.der[i].zf = 0;
                    if (!c.der[i].finished)
                        c.der[i].oob = 0;
                }
                c.gen = 0;
                return c;
            };
            G3SlotState ca = canon(ex), cb = canon(verify->exit), ce = canon(verifyEntrySlots);
            for (int i = 0; i < 4; i++)
                if (memcmp(&ca.verts[i], &ce.verts[i], sizeof ca.verts[i]) == 0 &&
                    memcmp(&ca.der[i], &ce.der[i], sizeof ca.der[i]) == 0) {
                    memset(&ca.verts[i], 0, sizeof ca.verts[i]);
                    memset(&cb.verts[i], 0, sizeof cb.verts[i]);
                    memset(&ca.der[i], 0, sizeof ca.der[i]);
                    memset(&cb.der[i], 0, sizeof cb.der[i]);
                }
            bool same = ok && n == verify->nverts &&
                        (n == 0 || memcmp(v, verify->verts, n * sizeof(GuVertex)) == 0) &&
                        polys == verify->polys && memcmp(&ca, &cb, sizeof ca) == 0 &&
                        prevXYZ.x == verify->prevOut.x && prevXYZ.y == verify->prevOut.y &&
                        prevXYZ.z == verify->prevOut.z;
            if (!same && reported < 40) {
                reported++;
                const u8 *b = (const u8 *)listPtr;
                printf(
                    "[LIST-VERIFY] MISMATCH frame=%u ptr=%p size=%u pure=%d nonraw=%u n=%u cached_n=%u "
                    "polys=%u cached_polys=%u exit_same=%d prev_same=%d ops=%02x%02x%02x%02x verts_same=%d\n",
                    listFrame, listPtr, listSize, (int)pure, g3NonRawSubmits - nonRaw0, n, verify->nverts,
                    polys, verify->polys, (int)(memcmp(&ex, &verify->exit, sizeof ex) == 0),
                    (int)(prevXYZ.x == verify->prevOut.x && prevXYZ.y == verify->prevOut.y &&
                          prevXYZ.z == verify->prevOut.z),
                    b[0], b[1], b[2], b[3],
                    (int)(n == verify->nverts &&
                          (n == 0 || memcmp(v, verify->verts, n * sizeof(GuVertex)) == 0)));
            }
            static unsigned checked;
            if (++checked % 10000 == 0)
                printf("[LIST-VERIFY] checked=%u\n", checked);
            return;
        }
#endif
        if (!ok) {
            failedRecords++;
            if (uncacheable) {
                ListEntry *e = ListSlotFor(listPtr);
                if (e) {
                    e->impure = 1;
                    e->impureSize = listSize;
                    e->impureSig = ListSig(listPtr, listSize);
                    e->lastUse = listFrame;
                }
            }
            return;
        }
        bool toContent = le && (le->skipUntil > listFrame || le->mismatches > 0);
        // A full address probe range must not force repeated decoding.
        // Use the content cache, with the same byte and state checks.
        ListEntry *e = toContent ? nullptr : ListSlotFor(listPtr);
        if (!toContent && !e && contentH) {
            toContent = true;
            overflowRecords++;
        }
        if (toContent) {
            ContentMakeRoom(listSize + n * sizeof(GuVertex));
            if (!contentH)
                contentH = ContentHash(listPtr, listSize);
            e = ContentSlotFor(contentH);
        } else if (e) {
            ListMakeRoom(listSize + n * sizeof(GuVertex));
        }
        if (!e)
            return;
        e->src = (u8 *)malloc(listSize);
        e->verts = n ? (GuVertex *)memalign(16, n * sizeof(GuVertex)) : nullptr;
        if (!e->src || (n && !e->verts)) {
            free(e->src);
            free(e->verts);
            e->src = nullptr;
            e->verts = nullptr;
            return;
        }
        memcpy(e->src, listPtr, listSize);
        if (n) {
            memcpy(e->verts, v, n * sizeof(GuVertex));
            sceKernelDcacheWritebackRange(e->verts, n * sizeof(GuVertex));
        }
        /* keep only the entry-state fields this list depends on (masked copy compares equal to a masked
         * capture) */
        {
            G3GeomEntryState m;
            memset(&m, 0, sizeof m);
            m.alpha = entryState.alpha;
            m.sSize = entryState.sSize;
            m.tSize = entryState.tSize;
            if (deps & G3DEP_COLOR)
                memcpy(m.color, entryState.color, 3);
            if (deps & G3DEP_LIGHT) {
                m.lightFlag = entryState.lightFlag;
                memcpy(m.lightColor, entryState.lightColor, sizeof m.lightColor);
                memcpy(m.lightVector, entryState.lightVector, sizeof m.lightVector);
                memcpy(m.diffuse, entryState.diffuse, 3);
                memcpy(m.ambient, entryState.ambient, 3);
                memcpy(m.specular, entryState.specular, 3);
                memcpy(m.emission, entryState.emission, 3);
                memcpy(m.vec, entryState.vec, sizeof m.vec);
            }
            if (deps & G3DEP_TEX) {
                m.texS = entryState.texS;
                m.texT = entryState.texT;
            }
            if (deps & G3DEP_TEXCOORD) {
                m.transform = entryState.transform;
                if (m.transform == 1)
                    memcpy(m.texMtx, entryState.texMtx, sizeof m.texMtx);
            }
            entryState = m;
        }
        e->bounds.scanned = 0;
        e->size = listSize;
        e->nverts = n;
        e->polys = s_numG3DrawsThisFrame - polys0;
        e->entry = entryState;
        e->deps = deps;
        e->prevIn = prevIn;
        e->prevOut = prevXYZ;
        G3SIM_CaptureSlots(&e->exit);
        e->lastUse = listFrame;
        e->impure = 0;
        listRecords++;
        if (toContent) {
            e->ptr = nullptr;
            ContentInsert(e, contentH);
            contentStores++;
        } else {
            if (contentH) {
                e->impureSig = contentH;
                geometryHint[contentH & 2047] = (unsigned short)(e - listTable + 1);
            }
            listLRU.append(e - listTable);
            listEntries++;
            listBytes += listSize + n * sizeof(GuVertex);
            if (listBytes > listHighBytes)
                listHighBytes = listBytes;
        }
    }
#endif
}
extern "C" void PSPNativeG3CommandsBorrowed(const void *source, unsigned bytes) {
    draw_msg_t msg;
    msg.type = DRAW_CMD_G3_CMD_LIST;
    msg.size = bytes;
    msg.data.ptr = const_cast<void *>(source);
    bool outer = profileDepth++ == 0;
    bool sample = sampleCommands && outer && ((++profOuterN & 7) == 0);
    unsigned t = sample ? sceKernelGetSystemTimeLow() : 0;
    ProcessCommandList(&msg);
    --profileDepth;
    if (sample)
        g3ProfUs += (sceKernelGetSystemTimeLow() - t) * 8;
    g3ProfCalls++;
}
