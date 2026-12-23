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
  if(rowWindows){const SSNativeWindowRow&r=windowRows[u.Num][line];
   u.DispCnt=(u.DispCnt&~0xe000u)|(r.enable&0xe000u);
   for(unsigned off=0;off<6;off++)u.Write16(0x40+2*off,r.reg[off]);
   unsigned y0=u.Win0Coords[2],y1=u.Win0Coords[3];u.Win0Active=((y0<=y1?(line>=y0&&line<y1):(line>=y0||line<y1))?1:0)|(u.Win0Coords[0]>u.Win0Coords[1]?2:0);
   y0=u.Win1Coords[2];y1=u.Win1Coords[3];u.Win1Active=((y0<=y1?(line>=y0&&line<y1):(line>=y0||line<y1))?1:0)|(u.Win1Coords[0]>u.Win1Coords[1]?2:0);
  }
}
