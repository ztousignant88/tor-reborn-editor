/* Isolated D3D11 layer for the free area of the formation screen. A deferred
 * command list preserves Reborn's shaders, targets, viewport and blend state. */
#include <d3dcompiler.h>
#include "coop_ui.h"
#include "coop_pixels.h"
enum { CP_ICON_SWAP=12,CP_ICON_SETTINGS,CP_ICON_CUSTOM };
_Static_assert(sizeof cp_menu==CP_MENU_PIXELS*4,"multiplayer artwork");

enum { CP_W=1360,CP_H=1200 };
typedef struct {
    ID3D11Device *device;
    ID3D11DeviceContext *ctx;
    ID3D11VertexShader *vs;
    ID3D11PixelShader *ps;
    ID3D11BlendState *blend;
    ID3D11SamplerState *sampler;
    ID3D11Buffer *quads;
    ID3D11ShaderResourceView *atlas;
    CoopFrame cached;
} CpResources;
static CpResources cp;
typedef struct {float rect[4],uv[4];} CpQuad;
typedef struct {CpQuad quad[10];float opacity,padding[3];} CpDraw;
#define CP_RELEASE(obj) do { if(obj) { (obj)->lpVtbl->Release(obj); (obj)=NULL; } } while(0)
static void cp_release(void) {
    CP_RELEASE(cp.ctx);CP_RELEASE(cp.vs);CP_RELEASE(cp.ps);CP_RELEASE(cp.blend);
    CP_RELEASE(cp.sampler);CP_RELEASE(cp.quads);CP_RELEASE(cp.atlas);CP_RELEASE(cp.device);
}
static const char cp_shader[]=
"struct Quad {float4 r; float4 uv;}; cbuffer B {Quad q[10];float opacity;};"
"struct Point {float4 p:SV_POSITION;float2 uv:TEXCOORD0;float alpha:TEXCOORD1;};"
"Point vert(uint n:SV_VertexID){Point o;o.alpha=opacity;uint i=n/6; uint v=n%6;"
"float2 p=float2(v==1||v==4||v==5,v==2||v==3||v==5);"
"o.p=float4(q[i].r.xy+p*q[i].r.zw,0,1);o.uv=q[i].uv.xy+p*q[i].uv.zw;return o;}"
"Texture2D art; SamplerState filtering;"
"float4 frag(Point p):SV_TARGET{float4 c=art.Sample(filtering,p.uv);c.a*=p.alpha;return c;}";
static int cp_init(ID3D11Device *d) {
    cp_release();
    HMODULE lib=LoadLibraryExW(L"d3dcompiler_47.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib) return 0;
    __typeof__(&D3DCompile) compile=(__typeof__(&D3DCompile))(void*)GetProcAddress(lib,"D3DCompile");
    ID3DBlob *v=NULL,*p=NULL;
    int ok=compile && SUCCEEDED(compile(cp_shader,sizeof cp_shader-1,NULL,NULL,NULL,"vert","vs_4_0",0,0,&v,NULL)) &&
        SUCCEEDED(compile(cp_shader,sizeof cp_shader-1,NULL,NULL,NULL,"frag","ps_4_0",0,0,&p,NULL)) &&
        SUCCEEDED(ID3D11Device_CreateVertexShader(d,v->lpVtbl->GetBufferPointer(v),v->lpVtbl->GetBufferSize(v),NULL,&cp.vs)) &&
        SUCCEEDED(ID3D11Device_CreatePixelShader(d,p->lpVtbl->GetBufferPointer(p),p->lpVtbl->GetBufferSize(p),NULL,&cp.ps));
    CP_RELEASE(v);CP_RELEASE(p);FreeLibrary(lib);
    D3D11_BLEND_DESC blend={0};
    blend.RenderTarget[0]=(D3D11_RENDER_TARGET_BLEND_DESC){TRUE,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_INV_SRC_ALPHA,
        D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
    D3D11_BUFFER_DESC bd={sizeof(CpDraw),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
    D3D11_SAMPLER_DESC sd={.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT,.AddressU=D3D11_TEXTURE_ADDRESS_CLAMP,
        .AddressV=D3D11_TEXTURE_ADDRESS_CLAMP,.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP,
        .ComparisonFunc=D3D11_COMPARISON_NEVER,.MaxAnisotropy=1,.MaxLOD=D3D11_FLOAT32_MAX};
    if (!ok || FAILED(ID3D11Device_CreateDeferredContext(d,0,&cp.ctx)) ||
        FAILED(ID3D11Device_CreateBuffer(d,&bd,NULL,&cp.quads)) ||
        FAILED(ID3D11Device_CreateBlendState(d,&blend,&cp.blend)) ||
        FAILED(ID3D11Device_CreateSamplerState(d,&sd,&cp.sampler))) {
        cp_release();
        return 0;
    }
    cp.device=d;
    ID3D11Device_AddRef(d);
    return 1;
}
static void cp_box(uint32_t *a,int x,int y,int w,int h,int r,uint32_t rgba) {
    for (int j=0;j<h;j++) for (int i=0;i<w;i++) {
        int dx=i<r?r-i:i>=w-r?i-w+r+1:0;
        int dy=j<r?r-j:j>=h-r?j-h+r+1:0;
        if (dx*dx+dy*dy<=r*r) a[(y+j)*CP_W+x+i]=rgba;
    }
}
static void cp_label(HDC dc,int x,int y,int w,const wchar_t *s,UINT align) {
    /* Leave room for descenders even when GDI rounds a 34 px
     * requested em up to a 46 px line box. */
    RECT area={x,y-7,x+w,y+47};
    DrawTextW(dc,s,-1,&area,DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|align);
}


/* Atlas coordinates are independent of screen positions and hit areas. */
static void cp_stamp(uint32_t *a,int x,int y,unsigned id,int w,int h) {
    unsigned start=0,sw=0,sh=0;
    if(id<4){sw=sh=64;start=id*4096;}
    else if(id<8){sw=sh=80;start=CP_PAD_PIXELS+(id-4)*6400;}
    else if(id<10){sw=sh=36;start=CP_NAV_PIXELS+(id-8)*1296;}
    else if(id==10){sw=128;sh=80;start=CP_WING_PIXELS;}
    else if(id==11){sw=460;sh=56;start=CP_BUTTON_PIXELS;}
    else if(id>=CP_ICON_SWAP && id<=CP_ICON_CUSTOM){sw=sh=64;start=CP_VERSUS_PIXELS+(id-CP_ICON_SWAP)*4096;}
    else return;
    for(int yy=0;yy<h;++yy) for(int xx=0;xx<w;++xx) {
        const unsigned char *src=cp_menu+4*(start+(yy*sh/h)*sw+xx*sw/w);
        unsigned alpha=src[3];
        if (!alpha) continue;
        uint32_t *dst=a+(y+yy)*CP_W+x+xx, orig=*dst;
        unsigned under=((orig>>24)*(255-alpha)+127)/255,total=under+alpha;
        uint32_t out=total<<24;
        for(unsigned k=0;k<3;k++)
            out|=((src[k]*alpha+((orig>>(8*k))&255)*under+total/2)/total)<<(k*8);
        *dst=out;
    }
}
/* The game draws the real disc, glow, tooltip and cursor on the rail.
 * Within the popup draw one continuous band and the selected arrow. */
static void cp_band(uint32_t *a,int left,int top,int w,int h) {
    for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
        unsigned edge=x<w-x?x:w-x;
        unsigned k=edge<38?edge:38;
        unsigned grain=(x*17+y*47+x*y)%5;
        unsigned b=229-(41+((x*11/83+y/7)%5))*k/38+grain,g=245-13*k/38+grain;
        a[(top+y)*CP_W+left+x]=0xff0000ffu|(g<<8)|(b<<16);
    }
}
static void cp_arrow(uint32_t *a,int x,int y,unsigned art,int size,int selected) {
    if (selected) {
        cp_box(a,x-3,y-3,size+6,size+6,9,0xff4da8ef);
        cp_box(a,x-1,y-1,size+2,size+2,7,0xffaceeff);
    }
    cp_stamp(a,x,y,art,size,size);
}
static void cp_paper(uint32_t *a,int x,int y,int w,int h) {
    cp_box(a,x,y,w,h,13,0xff1d2630);
    cp_box(a,x+2,y+2,w-4,h-4,11,0xff83b3da);
    cp_box(a,x+4,y+4,w-8,h-8,9,0xff5d6674);
    cp_box(a,x+6,y+6,w-12,h-12,8,0xffebf5fd);
    for(int j=10;j<h-10;j++) for(int i=8;i<w-8;i++) {
        unsigned grain=((i*37+j*397+i*j*17)^(j*i>>7))%4;
        unsigned u=(unsigned)(i/5+13*(j/4));
        grain+=((u*509u^(u>>2))%11<2)?3:0;
        a[(j+y)*CP_W+x+i]-=grain*0x10101;
    }
}
/* The assignment panel is independent of the native formation popup.
 * Keep mouse hot spots at the fingertip/quill tip. The horizontal wing
 * belongs to keyboard and pad focus, never to a moving mouse. */
static int cp_oval(float u,float v,int x,int y,int a,int b) {
    float dx=u-x,dy=v-y;
    return dx*dx*b*b+dy*dy*a*a<=a*a*b*b;
}
static void cp_pointer_art(uint32_t *a,int x,int y,int hand) {
    for(int j=0;j<68;j++) for(int i=0;i<68;i++) {
        unsigned n=0,r=0,g=0,b=0;
        for (int sample=0;sample<16;sample++) {
        float u=i+j-10+(sample%4+sample/4-3)*.25f,v=j-i+(sample/4-sample%4)*.25f;
        unsigned ink=0xff191710,light=0xfffffefc,ice=0xfff8ecbe,mid=0xffcab57e,deep=0xff86703e;
        unsigned c=0;
        if (hand) {
            float finger=v+u/15;
            if (cp_oval(u,finger,24,0,32,9) || cp_oval(u,v,57,0,30,24) ||
                cp_oval(u,v,75,0,14,27)) c=ink;
            if (cp_oval(u,finger,24,0,28,6)) c=finger>2?mid:finger>0?ice:light;
            if (cp_oval(u,v,57,0,27,21)) c=v>13?deep:v>7?mid:v>1?ice:light;
            for (int k=0;k<3;k++) {
                int yy=5+6*k;
                if(cp_oval(u,v,44+3*k,yy,13,6)) c=deep;
                if(cp_oval(u,v,44+3*k,yy-1,12,5)) c=v>yy?mid:ice;
                if(cp_oval(u,v,42+3*k,yy-2,9,3)) c=light;
            }
            if(cp_oval(u,v,54,-10,14,10)) c=mid;
            if(cp_oval(u,v,55,-12,14,9)) c=ice;
            if(cp_oval(u,v,54,-12,11,7)) c=light;
            if(cp_oval(u,v,75,0,11,24)) c=v>16?deep:v>8?mid:ice;
            if(cp_oval(u,v,75,-5,9,17)) c=light;
            if(cp_oval(u,v,79,0,8,18)) c=deep;
            if(cp_oval(u,v,81,2,6,13)) c=ink;
        } else if(u>=-3 && u<=88) {
            int w=u<39?3+u/3:16-(u-39)/7;
            float delta=v<0?-v:v;
            if(u>49 && (int)(u-2*delta)%13<3) w-=5;
            if(delta<=w) c=ink;
            if(delta<=w-3) c=v>3?mid:v>0?ice:light;
            if(delta<2 && u>18) c=deep;
            if(u>52 && delta+3<w && (int)(u-2*delta)%13<6) c=deep;
        }
        if(c){n++;r+=c&255;g+=(c>>8)&255;b+=(c>>16)&255;}
        }
        if(n) a[(y+j)*CP_W+x+i]=((n*255/16)<<24)|((b/n)<<16)|((g/n)<<8)|(r/n);
    }
}
static void cp_team_pixels(uint32_t *a,HDC dc,const CoopFrame *f,int top) {
    unsigned n=f->teams.players,focus=f->focus;
    int world=f->mode==CP_WORLD || f->pass,free_mode=world && f->free_for_all;
    int solo=n==1 && f->versus && !free_mode;
    int valid=solo || (!f->versus && !world) || cp_balanced(f->teams);
    unsigned bottom=cp_team_buttons(f->teams);
    int offset=world?CP_WORLD_OFFSET:0,pitch=world?CP_WORLD_H:CP_TEAM_H;
    wchar_t s[64];
    if (world) {
        if (focus==CP_FORMAT_ROW) cp_band(a,60,top+55,1224,63);
        cp_stamp(a,88,top+58,CP_ICON_CUSTOM,56,56);
        cp_label(dc,169,top+65,395,L"Versus",DT_LEFT);
        cp_label(dc,CP_TEAM_LEFT+CP_TEAM_STEP+109,top+65,231,L"Free-for-All",DT_LEFT);
        cp_arrow(a,1040,top+65,8,42,focus==CP_FORMAT_ROW && f->side==1);
        cp_label(dc,1082,top+65,118,free_mode?L"ON":L"OFF",DT_CENTER);
        cp_arrow(a,1200,top+65,9,42,focus==CP_FORMAT_ROW && f->side==2);
    }
    top+=offset;
    for (unsigned j=0;j<2;j++) {
        int x=CP_TEAM_LEFT+j*CP_TEAM_STEP;
        if (focus==j) cp_band(a,x,top+58,CP_TEAM_W,84);
        cp_stamp(a,x+28,top+68,j?0:CP_ICON_SWAP,64,64);
        cp_label(dc,x+109,top+79,244,j?L"Players":L"Command Swap",DT_LEFT);
        cp_arrow(a,x+354,top+79,8,42,focus==j && f->side==1);
        cp_arrow(a,x+514,top+79,9,42,focus==j && f->side==2);
        if (j) swprintf(s,64,L"%u",n);
        else wcscpy(s,f->versus?L"ON":L"OFF");
        cp_label(dc,x+396,top+79,118,s,DT_CENTER);
        cp_box(a,x,top+150,CP_TEAM_W,43,8,0xff434346);
        cp_label(dc,x,top+151,CP_TEAM_W,j?L"Enemies":L"Party",DT_CENTER);
        for (unsigned i=0;i<4;i++) {
            int y=top+CP_TEAM_TOP+i*pitch;
            int active=i<n;
            int selected=active ? !!cp_member(cp_mask(f->teams,j+1),i+1) :
                (!!(f->teams.enemies&(1u<<i))==(int)j);
            int current=active && !solo && focus==i+2 && (f->pointer && f->side ? f->side==j+1:selected);
            if (current) cp_band(a,x,y,CP_TEAM_W,pitch);
            cp_box(a,x+6,y+pitch-1,CP_TEAM_W-12,1,0,0xffc1cbd4);
            if (solo && !i && !j) {
                cp_label(dc,x,y+pitch/2-21,CP_TEAM_W,L"AI",DT_CENTER);
            } else if (selected) {
                cp_stamp(a,x+33,y+4,4+i,pitch-8,pitch-8);
                swprintf(s,64,L"Player %u",i+1);
                cp_label(dc,x+132,y+pitch/2-21,190,s,DT_LEFT);
                if (!active) wcscpy(s,L"None");
                else if (f->connected&(1u<<f->pad[i])) swprintf(s,64,L"Gamepad %u",f->pad[i]+1);
                else wcscpy(s,i?L"AI cover":L"Keyboard");
                cp_label(dc,x+303,y+pitch/2-21,247,s,DT_RIGHT);
            } else if (current) {
                swprintf(s,64,L"Move Player %u here",i+1);
                cp_label(dc,x,y+pitch/2-21,CP_TEAM_W,s,DT_CENTER);
            } else cp_box(a,x+281,y+pitch/2-1,36,3,1,0xffc1cbd4);
        }
    }
    cp_box(a,671,top+151,2,CP_TEAM_TOP+pitch*4-151,0,0xffc1cbd4);
    top-=offset;
    for (unsigned j=0;j<2;j++) {
        int x=j?712:172;
        if (focus==bottom+j) cp_box(a,x-3,top+577,466,62,10,0xff3dcaff);
        cp_stamp(a,x,top+580,11,460,56);
        cp_label(dc,x,top+587,460,j?L"Apply":L"Cancel",DT_CENTER);
    }
    cp_label(dc,30,top+642,CP_DW-60,!valid?L"Assign at least one player to each side.":
        f->next_match?L"Changes apply to the next match. This formation keeps its current teams.":
        f->pass?L"Team changes apply now. Command Swap affects the next regular battle.":
        solo?L"You command the enemies. The AI controls your deployed party.":
        free_mode?L"Each player leads an army. These teams apply only to Command Swap.":
        world?L"Versus uses these teams. Command Swap applies to the next battle.":
        !f->versus?L"Turn on Command Swap to take control of the enemy army.":
        f->pointer?L"Select a column to move a player, then choose Apply.":
        L"W / S   Select      A / D   Change      Enter   Confirm      Backspace   Back",DT_CENTER);
}
static void cp_menu_pixels(uint32_t *a,HDC dc,const CoopFrame *f) {
    wchar_t s[64];
    if(f->mode==CP_FORM && f->open==1) {
        cp_paper(a,0,0,CP_WIDTH,CP_STEP*CP_MENU_ROWS+CP_MARGIN*2);
        for(unsigned i=0;i<CP_MENU_ROWS;i++) {
            int y=CP_MARGIN+i*CP_STEP;
            if(i==f->focus) cp_band(a,6,y,CP_WIDTH-12,CP_STEP);
            if(i) cp_box(a,16,y,CP_WIDTH-32,1,0,0xffc1cbd4);
            cp_stamp(a,36,y+5,i==CP_VERSUS-CP_TILES?CP_ICON_SETTINGS:i+1,64,64);
            cp_label(dc,111,y+16,310,((const wchar_t*[]){f->versus && !f->pass?L"Co-op by Tile":L"Assign by Tile",L"Assign Controllers",L"Settings"})[i],DT_LEFT);
        }
    }
    cp_pointer_art(a,1190,390,0);cp_pointer_art(a,1262,390,1);
    cp_stamp(a,924,400,10,128,80);
    cp_stamp(a,1080,400,3,56,56);
    if(f->open!=2 && f->open!=CP_TEAMS) return;
    const int top=480;
    cp_paper(a,0,top,CP_DW,CP_DH);
    cp_box(a,20,top+16,CP_DW-40,34,9,0xff434346);
    cp_box(a,1170,410,8,8,0,0x70000000);
    HFONT header=CreateFontW(-22,16,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HGDIOBJ old=header?SelectObject(dc,header):NULL;
    cp_label(dc,47,top+12,500,f->open==CP_TEAMS?L"SETTINGS":L"OPTIONS",DT_LEFT);
    if (header) {SelectObject(dc,old);DeleteObject(header);}
    if (f->open==CP_TEAMS) {cp_team_pixels(a,dc,f,top);return;}
    cp_stamp(a,468,top+60,0,64,64);
    cp_label(dc,544,top+72,460,L"Controller Assignments",DT_LEFT);
    for(unsigned i=0;i<4;i++) {
        int y=top+134+100*i;
        cp_box(a,55,y,1230,1,0,0xffc4d0db);
        if(i==f->focus) cp_band(a,46,y+1,1252,99);
        cp_stamp(a,130,y+10,4+i,80,80);
        swprintf(s,64,L"Player %u",i+1);cp_label(dc,243,y+30,207,s,DT_LEFT);
        cp_arrow(a,472,y+29,8,42,i==f->focus && f->side==1);
        cp_arrow(a,1211,y+29,9,42,i==f->focus && f->side==2);
        cp_box(a,536,y+19,652,62,10,i==f->focus?0xffa3c7e1:0xffd0d9e0);
        unsigned slot=f->pad[i];
        if(f->detecting==i+1) wcscpy(s,L"Release, then press a gamepad button.");
        else swprintf(s,64,L"Gamepad %u       %ls",slot+1,
                      f->connected&(1u<<slot)?L"Connected":L"Disconnected");
        cp_label(dc,542,y+30,640,s,DT_CENTER);

    }
    cp_box(a,55,top+534,1230,1,0,0xffc4d0db);
    for(unsigned i=0;i<2;i++) {
        int x=i?712:172;
        if(f->mouse==(i?CP_APPLY:CP_DETECT) || (!f->pointer && f->focus==4+i)) cp_box(a,x-3,top+577,466,62,10,0xff3dcaff);
        cp_stamp(a,x,top+580,11,460,56);
        swprintf(s,64,L"Detect Gamepad for P%u",1+f->capture);
        cp_label(dc,x,top+587,460,i?L"Apply":f->detecting?L"Cancel Detection":s,DT_CENTER);
    }
    cp_label(dc,36,top+642,CP_DW-72,L"W / S   Select     A / D   Change pad     Y   Detect     Enter   Confirm     Backspace   Back",DT_CENTER);
}
/* Versus replaces just the lower part of the Objectives sheet. The game
 * still animates the parchment, the heading and the screen dimmer. */
static void cp_objective_pixels(uint32_t *a,HDC dc,uint32_t *mask,const CoopFrame *f) {
    unsigned team=cp_army_mask(f->teams,f->pass,f->free_for_all),count=cp_size(team);
    int pitch=count==3?74:86;
    HFONT gold=CreateFontW(-54,23,0,0,FW_MEDIUM,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HGDIOBJ old=gold?SelectObject(dc,gold):NULL;
    /* Local origin (240,320) in the 1920x1080 reference viewport. */
    for (unsigned i=0;i<=count;i++) {
        wchar_t line[64];
        if (!i && f->teams.players==1 && f->pass==1) wcscpy(line,L"Select the AI party!");
        else if (!i) swprintf(line,64,L"Player %u, select your units!",cp_nth(team,0));
        else if (i<count) swprintf(line,64,L"Assign units to Player %u!",cp_nth(team,i));
        else wcscpy(line,f->free_for_all?L"Be the last army standing!":L"Vanquish the enemy!");
        RECT box={108,14+pitch*(int)i,885,94+pitch*(int)i};
        DrawTextW(dc,line,-1,&box,DT_VCENTER|DT_LEFT|DT_NOPREFIX|DT_SINGLELINE);
    }
    if (gold) {SelectObject(dc,old);DeleteObject(gold);}
    HFONT heading=CreateFontW(-33,14,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if (heading) old=SelectObject(dc,heading);
    cp_label(dc,23,334,500,f->teams.players==1 && f->pass==1?L"AI Party":
        f->free_for_all?L"Your Army":L"Your Team",DT_LEFT);
    if (heading) {SelectObject(dc,old);DeleteObject(heading);}
    GdiFlush();
    /* Soft amber edge for objective letters. Use the original coverage
     * as the bright centre, keeping the surrounding curtain transparent. */
    for (int y=2;y<328;y++) for (int x=85;x<890;x++) {
        int k=y*CP_W+x,sum=0;
        for (int i=-8;i<=8;i++) sum+=(9-abs(i))*(int)(mask[k+i]&255);
        mask[k]=(mask[k]&255)|((unsigned)sum<<8);
    }
    for (int y=10;y<375;y++) for (int x=10;x<890;x++) {
        int k=y*CP_W+x,ink=mask[k]&255,edge=0,halo=0;
        if (y<321 && x<85) continue;
        if (y>=321 && x>275) continue;
        for (int j=-2;j<=2;j++) for(int i=-2;i<=2;i++) {
            int v=mask[k+j*CP_W+i]&255;
            if (v>edge) edge=v;
        }
        if (y<321) for (int j=-8;j<=8;j++) halo+=(9-abs(j))*(int)(mask[k+j*CP_W]>>8);
        if (!(edge|halo)) continue;
        if (y>=321) a[k]=((unsigned)edge<<24)|((unsigned)ink*0x10101);
        else {
            unsigned alpha=(unsigned)(edge/4+ink*3/4+halo/6859);
            if (alpha>255) alpha=255;
            a[k]=(alpha<<24)|255u|((174u+ink*72/255)<<8)|((48u+ink*164/255)<<16);
        }
    }
    for (unsigned x=24;x<644;x++)
        a[378*CP_W+x]=((unsigned)(150-(x-24)/5)<<24)|0xd3e9ff;
    for (unsigned i=0;i<count;i++) cp_stamp(a,19+151*i,394,3+cp_nth(team,i),122,122);
}
/* Composite antialiased glyph coverage from GDI into straight-alpha RGBA.
 * The supplied player art and bronze button use their original alpha. */
static int cp_pixels(uint32_t *a,const CoopFrame *f) {
    BITMAPINFO info={0};
    info.bmiHeader=(BITMAPINFOHEADER){.biSize=sizeof(BITMAPINFOHEADER),.biWidth=CP_W,.biHeight=-CP_H,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB};
    uint32_t *mask=NULL;
    HDC dc=CreateCompatibleDC(NULL);
    if (!dc) return 0;
    HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&mask,NULL,0);
    HFONT font=CreateFontW(-29,11,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if (!bmp || !font || !mask) { DeleteObject(font);DeleteObject(bmp);DeleteDC(dc);return 0; }
    HGDIOBJ old=SelectObject(dc,bmp),of=SelectObject(dc,font);
    memset(mask,0,CP_W*CP_H*4);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
    if (f->objective) {
        cp_objective_pixels(a,dc,mask,f);
        SelectObject(dc,of);SelectObject(dc,old);DeleteObject(bmp);DeleteObject(font);DeleteDC(dc);
        return 1;
    }
    wchar_t s[80];
    HFONT menu_font=CreateFontW(-34,16,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if (menu_font) SelectObject(dc,menu_font);
    cp_menu_pixels(a,dc,f);
    if (menu_font) {SelectObject(dc,font);DeleteObject(menu_font);}
    if (f->pass) {
        unsigned team=cp_army_mask(f->teams,f->pass,f->free_for_all);
        wchar_t members[24]={0};
        for (unsigned j=0;j<cp_size(team);j++) {
            wchar_t item[8];
            swprintf(item,8,L"%lsP%u",j?L" / ":L"",cp_nth(team,j));
            wcscat(members,item);
        }
        swprintf(s,80,L"Formation %u     %ls     %ls",f->pass,members,
            cp_size(team)>1?L"Press a player's number to assign a unit.":
            f->pass==1?L"To Battle passes control to the other team.":L"To Battle begins the match.");
        if (f->teams.players==1)
            wcscpy(s,f->pass==1?L"Formation 1     Choose the AI party.":L"Formation 2     Choose your army.");
        else if (f->free_for_all) {
            if (f->split_banks) swprintf(s,80,L"P%u of %u   Split terrain. Bring flight or range.",f->pass,f->free_for_all);
            else if (f->pass==f->free_for_all) swprintf(s,80,L"P%u of %u   To Battle begins the match.",f->pass,f->free_for_all);
            else swprintf(s,80,L"P%u of %u   To Battle passes control to Player %u.",f->pass,f->free_for_all,f->pass+1);
        }
        const wchar_t *hint=f->warning==1?L"Leave a unit for each remaining player.":
            f->warning==2?L"Choose different units and stay within the team limit.":
            f->warning==3?L"Unit graphics unavailable. Change the lineup.":
            s;
        cp_label(dc,8,324,810,hint,DT_LEFT);
    } else if (f->versus) {
        wchar_t names[2][24]={{0}};
        for (unsigned j=0;j<2;j++) {
            unsigned mask=cp_mask(f->teams,j+1);
            for (unsigned i=1;i<=4;i++) if (cp_member(mask,i)) {
                swprintf(s,80,L"%lsP%u",names[j][0]?L" / ":L"",i);
                wcscat(names[j],s);
            }
        }
        if (f->teams.players==1) wcscpy(s,L"Command Swap      Party   AI          Enemies   P1");
        else swprintf(s,80,L"Versus      Party   %ls          Enemies   %ls",names[0],names[1]);
        cp_label(dc,8,324,810,s,DT_LEFT);
    } else for (unsigned i=0;i<f->players;i++) {
        int x=8+(int)i*210;
        cp_box(a,x-1,327,36,36,6,0xff161616);
        cp_box(a,x,328,34,34,5,0xfffafafa);
        cp_box(a,x+2,330,30,30,3,0xff0a0a0a);
        swprintf(s,80,L"%u",i+1);cp_label(dc,x,324,34,s,DT_CENTER);
        swprintf(s,80,L"Player %u",i+1);cp_label(dc,x+48,324,132,s,DT_LEFT);
    }
    GdiFlush();
    for (int y=3;y<(f->open>=2?1198:380);y++) for (int x=3;x<CP_W-3;x++) {
        int off=x+y*CP_W;
        unsigned value=mask[off]&255;
        if (y>=320 && y<375 && x<850 && (f->versus || x%210>=50)) {
            unsigned shadow=0;
            for(int j=-2;j<=2;j++) for(int k=-2;k<=2;k++) {
                unsigned n=mask[off+j*CP_W+k]&255;
                if (n>shadow) shadow=n;
            }
            if (shadow) a[off]=(shadow<<24)|(value*0x10101);
        } else if (value) {
            int band=(f->mode==CP_WORLD || f->pass)?690:630;
            int white=(y>=320 && y<375) || (f->open==CP_TEAMS && y>=band && y<band+43) ||
                (x>=600 && y>=99 && y<=155) || (y>=492 && y<535) || (y>=1060 && y<1117);
            uint32_t bg=a[off],dst=0xff000000;
            for (unsigned k=0;k<24;k+=8)
                dst|=((((white?0xffffffu:0x17202bu)>>k)&255)*value/255+((bg>>k)&255)*(255-value)/255)<<k;
            a[off]=dst;
        }
    }
    SelectObject(dc,of);SelectObject(dc,old);DeleteObject(bmp);DeleteObject(font);DeleteDC(dc);
    for (unsigned i=0;i<4;i++) {
        unsigned x=(i+1)*128;
        for(unsigned y=0;y<40;y++)
            memcpy(a+(400+y)*CP_W+x,cp_heads[i]+y*512,512);
        for(unsigned y=0;y<36;y++)
            memcpy(a+(442+y)*CP_W+x,cp_heads[i]+128*40*4+y*176,176);
    }
    return 1;
}
static int cp_upload(const CoopFrame *f) {
    CoopFrame key=*f;
    key.opacity=0; /* Animate in the shader, keep the glyphs and team art cached. */
    key.tick=key.selected=key.manual=key.rotation=key.badge=0;
    key.x=key.y=key.mx=key.my=0;
    if (key.open==1) {key.mouse=0;key.pointer=0;}
    if (cp.atlas && !memcmp(&key,&cp.cached,sizeof key)) return 1;
    uint32_t *pix=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,CP_W*CP_H*4);
    if (!pix) return 0;
    D3D11_TEXTURE2D_DESC td={.Width=CP_W,.Height=CP_H,.MipLevels=1,.ArraySize=1,.Format=DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc={1,0},.Usage=D3D11_USAGE_IMMUTABLE,.BindFlags=D3D11_BIND_SHADER_RESOURCE};
    D3D11_SUBRESOURCE_DATA data={pix,4*CP_W,0};
    ID3D11Texture2D *t=NULL;
    ID3D11ShaderResourceView *view=NULL;
    int ok=cp_pixels(pix,f) && SUCCEEDED(ID3D11Device_CreateTexture2D(cp.device,&td,&data,&t)) &&
        SUCCEEDED(ID3D11Device_CreateShaderResourceView(cp.device,(ID3D11Resource *)t,NULL,&view));
    HeapFree(GetProcessHeap(),0,pix);
    CP_RELEASE(t);
    if (ok) {CP_RELEASE(cp.atlas);cp.atlas=view;cp.cached=key;}
    return ok;
}
static CpQuad cp_quad(int x,int y,int u,int v,int w,int h) {
    return (CpQuad){{x/960.f-1,1-y/540.f,w/960.f,-h/540.f},
        {u/(float)CP_W,v/(float)CP_H,w/(float)CP_W,h/(float)CP_H}};
}
/* Battle's AT marker dips twice in 80 frames. Keep the text still and
 * time the triangle independently of menu input and atlas refreshes. */
static int cp_arrow_drop(uint64_t ms) {
    float frame=(float)((ms%2000)*3%2000)*.02f;
    if (frame<=18.f) return 0;
    if (frame<20.f) return (int)(.5f+8.f*(frame-18.f));
    float rise=(40.f-frame)*.05f;
    return (int)(.5f+16.f*rise*rise);
}
static int cp_draw_at(ID3D11Texture2D *buffer,ID3D11Device *device,const CoopFrame *frame,uint64_t ms) {
    if (frame->mode==CP_AI) return 0;
    D3D11_TEXTURE2D_DESC desc;
    ID3D11Texture2D_GetDesc(buffer,&desc);
    if (desc.Width<640 || desc.Height<360 || (device!=cp.device && !cp_init(device)) || !cp_upload(frame)) return 0;
    ID3D11RenderTargetView *target=NULL;
    if (FAILED(ID3D11Device_CreateRenderTargetView(device,(ID3D11Resource*)buffer,NULL,&target))) return 0;
    ID3D11DeviceContext *dc=cp.ctx;
    float w=(float)desc.Width,h=(float)desc.Height,s=w/1920<h/1080?w/1920:h/1080;
    D3D11_VIEWPORT vp={(w-1920*s)*.5f,(h-1080*s)*.5f,1920*s,1080*s,0,1};
    CpDraw draw={.opacity=frame->objective?frame->opacity/255.f:1.f};
    CpQuad *q=draw.quad;
    unsigned n=0;
    if(frame->objective) {
        /* Fade the entire contents as one layer with the native sheet.
         * A horizontal crop showed the icons before the first sentence. */
        if (frame->opacity) q[n++]=cp_quad(240,320,0,0,900,530);
    } else if(frame->mode==CP_FORM) {
        if (!frame->open) q[n++]=cp_quad(82,987,0,320,848,50);
        if (frame->owner && frame->owner<=4 && !frame->open) {
            int u=128*frame->owner;
            q[n++]=cp_quad(frame->x-22,frame->y-137+cp_arrow_drop(ms),u,442,44,36);
            q[n++]=cp_quad(frame->x-64,frame->y-157,u,400,128,40);
        }
        if (frame->open==1) {
            q[n++]=cp_quad(CP_LEFT,CP_TOP,0,0,CP_WIDTH,CP_STEP*CP_MENU_ROWS+2*CP_MARGIN);
            if(frame->pointer) q[n++]=cp_quad(CP_LEFT+CP_WIDTH-29,CP_TOP-25,1080,400,56,56);
        }
    }
    if (frame->open==2 || frame->open==CP_TEAMS) {
        CpQuad shade=cp_quad(0,0,1174,414,1920,1080);
        shade.uv[2]=shade.uv[3]=0;
        q[n++]=shade;
        q[n++]=cp_quad(CP_DX,CP_DY,0,480,CP_DW,CP_DH);
        if(frame->pointer) q[n++]=cp_quad(CP_DX+CP_DW-32,CP_DY-24,1080,400,56,56);
    }
    /* Match the wing at the left edge of the original command menu.
     * The mouse tip remains visible anywhere over the assignment dialog,
     * including gaps between controls. Never draw over the native rail. */
    int x=0,y=0,mouse=0;
    unsigned wave=(GetTickCount()/33)%32;
    int bob=(int)(wave<16?wave:32-wave)-8;
    if (frame->open==2 || frame->open==CP_TEAMS) {
        if (frame->pointer) {
            mouse=frame->mouse==CP_CANCEL || cp_inside(frame->mx,frame->my,CP_DX,CP_DY,CP_DW,CP_DH);
        } else if (frame->open==CP_TEAMS) {
            unsigned row=frame->focus,bottom=cp_team_buttons(frame->teams);
            int world=frame->mode==CP_WORLD || frame->pass;
            if (row==CP_FORMAT_ROW && world) {
                x=CP_DX+84+bob;y=CP_DY+86;
            } else if (row>=bottom) {
                x=CP_DX+(row==bottom?185:725)+bob;
                y=CP_DY+608;
            } else {
                unsigned col=row<2?row:cp_member(cp_mask(frame->teams,2),row-1);
                x=CP_DX+CP_TEAM_LEFT+CP_TEAM_STEP*col+24+bob;
                unsigned pitch=world?CP_WORLD_H:CP_TEAM_H;
                y=CP_DY+(world?CP_WORLD_OFFSET:0)+(row<2?100:CP_TEAM_TOP+pitch*(row-2)+pitch/2);
            }
        } else {
            x=CP_DX+(frame->focus<4?127:frame->focus==4?185:725)+bob;
            y=CP_DY+(frame->focus<4?184+100*frame->focus:608);
        }
    } else if (frame->open==1) {
        if (frame->pointer) {
            mouse=frame->mouse==CP_CANCEL || cp_inside(frame->mx,frame->my,CP_LEFT,CP_TOP,CP_WIDTH,CP_MENU_ROWS*CP_STEP+2*CP_MARGIN);
        } else {
            x=CP_LEFT+36+bob;y=CP_TOP+CP_MARGIN+CP_STEP/2+CP_STEP*frame->focus;
        }
    }
    if(mouse) q[n++]=cp_quad(frame->mx-5,frame->my-5,frame->mouse?1262:1190,390,68,68);
    else if(x) q[n++]=cp_quad(x-108,y-36,924,400,128,80);
    ID3D11DeviceContext_UpdateSubresource(dc,(ID3D11Resource*)cp.quads,0,NULL,&draw,0,0);
    ID3D11DeviceContext_VSSetConstantBuffers(dc,0,1,&cp.quads);
    ID3D11DeviceContext_OMSetRenderTargets(dc,1,&target,NULL);
    ID3D11DeviceContext_OMSetBlendState(dc,cp.blend,NULL,0xffffffff);
    ID3D11DeviceContext_RSSetViewports(dc,1,&vp);
    ID3D11DeviceContext_VSSetShader(dc,cp.vs,NULL,0);
    ID3D11DeviceContext_PSSetShader(dc,cp.ps,NULL,0);
    ID3D11DeviceContext_PSSetShaderResources(dc,0,1,&cp.atlas);
    ID3D11DeviceContext_PSSetSamplers(dc,0,1,&cp.sampler);
    ID3D11DeviceContext_IASetPrimitiveTopology(dc,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_Draw(dc,6*n,0);
    ID3D11CommandList *commands=NULL;
    int ok=SUCCEEDED(ID3D11DeviceContext_FinishCommandList(dc,FALSE,&commands));
    if (ok) {
        ID3D11DeviceContext *immediate=NULL;
        ID3D11Device_GetImmediateContext(device,&immediate);
        ID3D11DeviceContext_ExecuteCommandList(immediate,commands,TRUE);
        CP_RELEASE(immediate);CP_RELEASE(commands);
    }
    CP_RELEASE(target);
    return ok;
}
static void coop_render(IDXGISwapChain *chain) {
    CoopFrame f;
    if (!coop_ui_frame(&f)) { if (cp.device) cp_release(); return; }
    ID3D11Texture2D *buffer=NULL;
    if (FAILED(IDXGISwapChain_GetBuffer(chain,0,&vs_texture_iid,(void**)&buffer))) return;
    ID3D11Device *device=NULL;
    ID3D11Texture2D_GetDevice(buffer,&device);
    cp_draw_at(buffer,device,&f,GetTickCount64());
    CP_RELEASE(device);CP_RELEASE(buffer);
}
#undef CP_RELEASE
