#pragma once
// Per-scanline window masks used by SoulSilver map and battle wipes.
// Included after the shared sprite and rectangle drawing helpers.
static bool InWindowY(unsigned y,unsigned bounds){unsigned first=bounds>>8,last=bounds&255;return first<=last?(y>=first&&y<last):(y>=first||y<last);}
static void FillWindowRow(unsigned bounds,unsigned first,unsigned end){
 unsigned left=bounds>>8,right=bounds&255;
 if(left<=right)FillRect(left,first,right,end);
 else{FillRect(0,first,right,end);FillRect(left,first,256,end);}
}
static void SetupRowWindows(GPU2D::Unit&u){
 winActive=true;
 // Stencil starts as outside marker 0x80; OBJ windows decrement it to 0x7f.
 // Both markers are later replaced by exact per-row layer permission bits.
 sceGuPixelMask(0x00FFFFFF);sceGuEnable(GU_STENCIL_TEST);
 sceGuDisable(GU_TEXTURE_2D);sceGuDisable(GU_ALPHA_TEST);
 sceGuStencilFunc(GU_ALWAYS,0x80,255);sceGuStencilOp(GU_REPLACE,GU_REPLACE,GU_REPLACE);FillRect(0,0,256,192);
 bool anyObj=false;for(unsigned y=0;y<192;y++)anyObj|=(windowRows[u.Num][y].enable&0x8000)!=0;
 if(anyObj){sceGuEnable(GU_TEXTURE_2D);sceGuEnable(GU_ALPHA_TEST);sceGuStencilFunc(GU_EQUAL,0x80,255);sceGuStencilOp(GU_KEEP,GU_KEEP,GU_DECR);DrawSprites(u,0,false,true);}
 sceGuDisable(GU_TEXTURE_2D);sceGuDisable(GU_ALPHA_TEST);
 for(unsigned y=0;y<192;){
  const SSNativeWindowRow&r=windowRows[u.Num][y];unsigned end=y+1;
  bool in0=(r.enable&0x2000)&&InWindowY(y,r.reg[2]),in1=(r.enable&0x4000)&&InWindowY(y,r.reg[3]);
  while(end<192&&!memcmp(&r,&windowRows[u.Num][end],sizeof(r))&&in0==((r.enable&0x2000)&&InWindowY(end,r.reg[2]))&&in1==((r.enable&0x4000)&&InWindowY(end,r.reg[3])))end++;
  unsigned outside=(r.enable&0xe000)?r.reg[5]&63:63;
  unsigned obj=(r.enable&0x8000)?(r.reg[5]>>8)&63:outside;
  sceGuStencilFunc(GU_NOTEQUAL,outside,0x80);sceGuStencilOp(GU_KEEP,GU_KEEP,GU_REPLACE);FillRect(0,y,256,end);
  sceGuStencilFunc(GU_NOTEQUAL,obj,0x40);FillRect(0,y,256,end);
  sceGuStencilOp(GU_REPLACE,GU_REPLACE,GU_REPLACE);
  if(in1){sceGuStencilFunc(GU_ALWAYS,(r.reg[4]>>8)&63,255);FillWindowRow(r.reg[1],y,end);}
  if(in0){sceGuStencilFunc(GU_ALWAYS,r.reg[4]&63,255);FillWindowRow(r.reg[0],y,end);}
  y=end;
 }
 sceGuPixelMask(0xFF000000);sceGuStencilOp(GU_KEEP,GU_KEEP,GU_KEEP);
 sceGuEnable(GU_TEXTURE_2D);sceGuEnable(GU_ALPHA_TEST);
}

static void ApplyRowWindow(GPU2D::Unit&u,unsigned line){
  if(HasRowWindows(u)){const SSNativeWindowRow&r=windowRows[u.Num][line];
   u.DispCnt=(u.DispCnt&~0xe000u)|(r.enable&0xe000u);
   for(unsigned off=0;off<6;off++)u.Write16(0x40+2*off,r.reg[off]);
   unsigned y0=u.Win0Coords[2],y1=u.Win0Coords[3];u.Win0Active=((y0<=y1?(line>=y0&&line<y1):(line>=y0||line<y1))?1:0)|(u.Win0Coords[0]>u.Win0Coords[1]?2:0);
   y0=u.Win1Coords[2];y1=u.Win1Coords[3];u.Win1Active=((y0<=y1?(line>=y0&&line<y1):(line>=y0||line<y1))?1:0)|(u.Win1Coords[0]>u.Win1Coords[1]?2:0);
  }
}

// The exit curtains switch between covering and uncovering the map.
// Resolve the DS mask per scanline, then apply it over the wide map and HUD.
struct FieldOpening {
    int left, right;
    bool inverted;
};

static FieldOpening fieldOpening[192];
static bool fieldWipeActive;

static bool PrepareFieldWipe(const GPU2D::Unit &u) {
    if (!HasRowWindows(u))
        return false;

    for (unsigned y = 0; y < 192; ++y) {
        const auto &row = windowRows[0][y];
        if (!row.enable) {
            fieldOpening[y] = {0, 480, false};
            continue;
        }
        // Only a whole-scene curtain can be deferred. Keep selective
        // layer windows and object stencils on the normal composition path.
        if (row.enable != 0x2000)
            return false;
        const unsigned inside = row.reg[4] & 31, outside = row.reg[5] & 31;
        if (!((inside == 31 && outside == 0) || (inside == 0 && outside == 31)))
            return false;

        int left = 0, right = 0;
        if (InWindowY(y, row.reg[2])) {
            left = row.reg[0] >> 8;
            right = row.reg[0] & 255;
        }
        // A wrapped DS window covers both edges. Its complement is the
        // single interval between them. Map the last column to the PSP edge.
        bool inverted = outside == 31;
        if (left > right) {
            std::swap(left, right);
            inverted = !inverted;
        }
        fieldOpening[y] = {(left * 480 + 127) / 255, (right * 480 + 127) / 255, inverted};
    }
    return true;
}

static void DrawFieldWipe() {
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_BLEND);
    const u16 bg = *(const u16 *)GPU::Palette;
    const u32 color = 0xff000000 | ((bg & 0x1f) << 3) | ((bg & 0x3e0) << 6) | ((bg & 0x7c00) << 9);
    for (int y = 0; y < 192;) {
        const auto span = fieldOpening[y];
        int end = y + 1;
        while (end < 192 && fieldOpening[end].left == span.left && fieldOpening[end].right == span.right &&
               fieldOpening[end].inverted == span.inverted)
            ++end;
        const int top = (y * 272 + 96) / 192, bottom = (end * 272 + 96) / 192;
        if (span.inverted) {
            FillRect(span.left, top, span.right, bottom, color);
        } else {
            FillRect(0, top, span.left, bottom, color);
            FillRect(span.right, top, 480, bottom, color);
        }
        y = end;
    }
    sceGuEnable(GU_TEXTURE_2D);
}
