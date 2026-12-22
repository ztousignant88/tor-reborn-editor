/* Steam 1.0.8.0. Keep the original device/context calls and argument setup.
 * Each site loads the COM vtable before preparing arguments. Our typed wrapper
 * performs the same lookup, leaving enough room for one near call. */
typedef struct ID3D11Device ID3D11Device;
typedef struct ID3D11DeviceContext ID3D11DeviceContext;
typedef struct ID3D11Texture2D ID3D11Texture2D;
typedef struct ID3D11ShaderResourceView ID3D11ShaderResourceView;
typedef struct D3D11_TEXTURE2D_DESC D3D11_TEXTURE2D_DESC;
typedef struct D3D11_SUBRESOURCE_DATA D3D11_SUBRESOURCE_DATA;
extern HRESULT WINAPI terrain_create(ID3D11Device*,const D3D11_TEXTURE2D_DESC*,const D3D11_SUBRESOURCE_DATA*,ID3D11Texture2D**);
extern void WINAPI terrain_bind(ID3D11DeviceContext*,UINT,UINT,ID3D11ShaderResourceView *const *);
extern void WINAPI terrain_bind_draw(ID3D11DeviceContext*,UINT,UINT,ID3D11ShaderResourceView *const *);
static volatile LONG scenery_caption_refresh;
void terrain_confirmed(void){
    // Never send a synchronous window message from the rendering thread.
    InterlockedExchange(&scenery_caption_refresh,1);
    if(mm_window)PostMessageW(mm_window,WM_NULL,0,0);
}
int terrain_hash(const BYTE *p,ULONG size,BYTE *out){return mpg_sha256(p,size,out);}
void terrain_message(const char *message){mm_log(message);}
static volatile LONG scenery_ready;
extern void terrain_target(ID3D11ShaderResourceView*,UINT,UINT,const BYTE*);
extern void terrain_switch(LONG);

/* The engine first queues a BTX -> RenderTexture copy and then draws the
 * battle with that long-lived texture. Pass its identity on at that copy.
 * No map state or engine texture pointers are retained by the mod. */
typedef void *(*SceneryCopy)(void*,const UINT*,void*);
static void *scenery_copy(void *target,const UINT *source,void *shader,const BYTE *btx){
    void *command=((SceneryCopy)(mm_base+0x18c740))(target,source,shader);
    const BYTE *core=(const BYTE*)target;
    if(!command || !mm_readable(core,0x158) ||
       *(const BYTE *const *)core!=mm_base+0xbbbf40)return command;
    ID3D11ShaderResourceView *view=*(ID3D11ShaderResourceView *const *)(core+0x150);
    if(!view)return command;
    const BYTE *data=NULL;
    UINT w=0,h=0;
    if(mm_readable(btx,52) && !memcmp(btx,"btx\0",4) && btx[16]==13){
        UINT wh=mpg_u32(btx+8),start=mpg_u32(btx+24),size=mpg_u32(btx+32);
        w=wh&65535;h=wh>>16;
        if(w>=128 && h>=128 && w<=2048 && h<=2048 && !((w|h)&3) &&
           mpg_u32(btx+12)==w*4 && start>=52 && start<=4096 &&
           size>=start+w*h && mm_readable(btx,start+w*h))data=btx+start;
    }
    /* Clear the previous tag too if a pooled surface changes owners. */
    terrain_target(view,w,h,data);
    return command;
}

static int scenery_button(UINT msg, WPARAM key, LPARAM bits,int focus,int mods){
    if(!focus || mods || msg!=WM_KEYDOWN || key!=VK_F6 || !scenery_ready)return 0;
    if(!(bits&(1L<<30))){
        LONG state=scenery_mode==1?2:1;
        terrain_switch(state);
        mm_log(state==1?"PSP scenery: F6 selected filtered terrain and objects.\r\n":
                        "PSP scenery: F6 selected Reborn terrain and objects.\r\n");
    }
    return 1;
}
static int scenery_route(unsigned site,const uint8_t *expected,unsigned length,const uint8_t *relay){
    uint8_t patched[32];
    if(length>sizeof patched || length<7 || memcmp(mm_base+site,expected,length))return 0;
    intptr_t delta=(intptr_t)relay-(intptr_t)(mm_base+site+length-1);
    if(delta<INT32_MIN || delta>INT32_MAX)return 0;
    int32_t rel=(int32_t)delta;
    memcpy(patched,expected+3,length-6);
    patched[length-6]=0xe8;
    memcpy(patched+length-5,&rel,4);
    patched[length-1]=0x90;
    return mm_write(mm_base+site,patched,length);
}
static void scenery_install(void){
    const unsigned create=0xa671c,bind=0x69f52,draw=0x1077a7,copy=0x16dec9;
    static const uint8_t copy_context[]={0x48,0x8b,0x83,0xc0,0,0,0,0x48,0x8d,0x48,0x10,0x48,0x85,0xc0,0x49,0x0f,0x44,0xcc,
        0x4c,0x8b,0x87,0x18,0x33,0x98,0,0x48,0x8d,0x54,0x24,0x50,0xe8,0x72,0xe8,0x01,0x00};
    static const uint8_t save_btx[]={0x4c,0x89,0x45,0xa0};
    static const uint8_t upload[]={0x48,0x8b,0x06,0x4c,0x8b,0xcb,0x4c,0x8b,0x44,0x24,0x68,
        0x48,0x8d,0x55,0xf0,0x48,0x8b,0xce,0xff,0x50,0x28};
    static const uint8_t ps[]={0x48,0x8b,0x07,0x4c,0x8d,0x4c,0x24,0x30,0x0f,0xb7,0xdd,0x41,0xb8,
        1,0,0,0,0x8b,0xd3,0x48,0x8b,0xcf,0xff,0x50,0x40};
    /* The material dispatcher has two branches: an inline batch setter
     * and a virtual per-parameter setter. The second keeps the SRV in
     * rsp+20 and uses r14w for the slot. Both set one pixel texture. */
    static const uint8_t ps_draw[]={0x48,0x8b,0x07,0x4c,0x8d,0x4c,0x24,0x20,0x41,0x0f,0xb7,0xde,
        0x41,0xb8,1,0,0,0,0x8b,0xd3,0x48,0x8b,0xcf,0xff,0x50,0x40};
    if(memcmp(mm_base+draw,ps_draw,sizeof ps_draw) ||
       memcmp(mm_base+create,upload,sizeof upload) || memcmp(mm_base+bind,ps,sizeof ps) ||
       memcmp(mm_base+0x16d99c,save_btx,sizeof save_btx) ||
       memcmp(mm_base+0x16deab,copy_context,sizeof copy_context)){
        mm_log("PSP scenery: unsupported graphics path. Keeping original textures.\r\n");
        return;
    }
    uint8_t *page=mm_near_page();
    if(page){
        mm_abs_jump(page,(void*)terrain_create);
        mm_abs_jump(page+16,(void*)terrain_bind);
        // At this call site the BTX argument is still saved in [rbp-60h].
        const BYTE btx_arg[]={0x4c,0x8b,0x4d,0xa0}; // mov r9,[rbp-60h]
        memcpy(page+32,btx_arg,sizeof btx_arg);
        mm_abs_jump(page+36,(void*)scenery_copy);
        mm_abs_jump(page+64,(void*)terrain_bind_draw);
        intptr_t delta=(intptr_t)(page+32)-(intptr_t)(mm_base+copy+5);
        if(delta<INT32_MIN || delta>INT32_MAX)return;
        BYTE copy_call[5]={0xe8};int32_t rel=(int32_t)delta;
        memcpy(copy_call+1,&rel,4);
        DWORD old;
        if(VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old) &&
           FlushInstructionCache(GetCurrentProcess(),page,78) &&
           scenery_route(create,upload,sizeof upload,page)){
            if(mm_write(mm_base+copy,copy_call,sizeof copy_call)){
              if(scenery_route(bind,ps,sizeof ps,page+16)){
                if(scenery_route(draw,ps_draw,sizeof ps_draw,page+64)){
                    InterlockedExchange(&scenery_ready,1);
                    mm_log("PSP scenery: F6 ready. RC7 batch and individual texture paths. Starting with Reborn terrain and objects.\r\n");
                    return;
                }
                mm_write(mm_base+bind,ps,sizeof ps);
              }
              mm_write(mm_base+copy,copy_context+sizeof copy_context-5,5);
            }
            mm_write(mm_base+create,upload,sizeof upload);
        }
    }
    mm_log("PSP scenery: unavailable. Keeping original textures.\r\n");
}
