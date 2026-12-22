/* Steam 1.0.8.0. Track original uploads and the engine's live atlas copies.
 * The device and context stay unmodified.
 * All ownership of the alternate view is tied to its source resource. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct { BYTE hash[32]; UINT width,height,kind; } SceneEntry;
static const SceneEntry catalog[]={
#include "terrain_index.inc"
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
// Compiled during the loader build. No first-use HLSL compilation on F6.
static const BYTE terrain_code[]={
#embed <psp_terrain.cso>
};
static const BYTE prop_code[]={
#embed <psp_prop.cso>
};
static const BYTE world_code[]={
#embed <psp_world.cso>
};
#pragma clang diagnostic pop
static const GUID kind_id={0xdbe70170,0x6db6,0x48b6,{0x8d,0xca,0x26,0xce,0xc3,0x4e,0x90,0xac}};
static const GUID view_id={0x4b419c4b,0xe5e0,0x407d,{0xbc,0xfd,0x31,0x8a,0xa6,0x1b,0xf0,0x24}};
static const GUID serial_id={0x89495005,0x4344,0x4fb8,{0xa5,0xf8,0xac,0x6e,0x96,0x43,0x8a,0x41}};
static const GUID cs_id={0x50e299ff,0x9fc6,0x4a8c,{0xb4,0x3c,0xae,0xc8,0xa2,0x7d,0x69,0x5f}};
static const GUID dst_id={0x0f1a4848,0x3299,0x48df,{0x80,0x32,0x75,0xd0,0xc7,0x5c,0x34,0x24}};
// WORLD identifies only Denam's three known map sheets, including grayscale.
enum { WORLD=3, LIVE_TARGET=4 };
extern volatile LONG psl_epoch;
extern int terrain_hash(const BYTE *,ULONG,BYTE *);
extern void terrain_message(const char *);
extern volatile LONG scenery_mode;
static volatile LONG seen[4],shown[4],warning;
static volatile LONG revision=1,reported[4],tracked[4];
extern void terrain_confirmed(void);
int terrain_pending(void){
    return scenery_mode!=0 && reported[1]!=revision;
}
void terrain_switch(LONG mode){
    InterlockedExchange(&scenery_mode,mode);
    InterlockedIncrement(&revision);
}
static void warn(const char *msg){
    if(!InterlockedExchange(&warning,1))terrain_message(msg);
}

static const BYTE *const programs[]={terrain_code,prop_code,world_code};
static const SIZE_T program_sizes[]={sizeof terrain_code,sizeof prop_code,sizeof world_code};
/* The driver may prepare a shader asynchronously. Start that work when a
 * known atlas arrives. A texture owns one reference to its shader holder.
 * The pool is non-owning, so after the final surface goes away no resource
 * or D3D device remains pinned by the filter. No source pixels are stored. */
typedef struct TerrainProgram {
    IUnknown base;
    LONG refs;
    ID3D11Device *owner;
    UINT kind;
    ID3D11ComputeShader *shader;
} TerrainProgram;
static const GUID holder_id={0x391f2552,0xd56f,0x4c4d,{0xb1,0x68,0x5e,0xaf,0x5c,0x83,0x59,0xb1}};
static SRWLOCK program_lock=SRWLOCK_INIT;
static TerrainProgram *active_programs[3];
static ULONG WINAPI program_ref(IUnknown *obj){
    return (ULONG)InterlockedIncrement(&((TerrainProgram*)obj)->refs);
}
static ULONG WINAPI program_release(IUnknown *obj){
    TerrainProgram *p=(TerrainProgram*)obj;
    AcquireSRWLockExclusive(&program_lock);
    LONG count=InterlockedDecrement(&p->refs);
    if(!count && active_programs[p->kind-1]==p)active_programs[p->kind-1]=NULL;
    ReleaseSRWLockExclusive(&program_lock);
    if(!count){
        ID3D11ComputeShader_Release(p->shader);
        HeapFree(GetProcessHeap(),0,p);
    }
    return (ULONG)count;
}
static HRESULT WINAPI program_query(IUnknown *obj,REFIID iid,void **out){
    static const GUID unknown={0,0,0,{0xc0,0,0,0,0,0,0,0x46}};
    if(!out)return E_POINTER;
    *out=NULL;
    if(!IsEqualGUID(iid,&unknown))return E_NOINTERFACE;
    program_ref(obj);
    *out=obj;
    return S_OK;
}
static IUnknownVtbl program_vtable={program_query,program_ref,program_release};
static TerrainProgram *take_existing(ID3D11Device *dev,UINT kind){
    TerrainProgram *p=active_programs[kind-1];
    if(p && p->owner==dev){program_ref(&p->base);return p;}
    return NULL;
}
static TerrainProgram *get_program(ID3D11Device *dev,UINT kind){
    AcquireSRWLockShared(&program_lock);
    TerrainProgram *p=take_existing(dev,kind);
    ReleaseSRWLockShared(&program_lock);
    if(p)return p;
    TerrainProgram *fresh=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(*fresh));
    if(!fresh)return NULL;
    fresh->base.lpVtbl=&program_vtable;
    fresh->refs=1;
    fresh->kind=kind;
    fresh->owner=dev;
    // No driver calls under program_lock, including shader releases.
    if(FAILED(ID3D11Device_CreateComputeShader(dev,programs[kind-1],program_sizes[kind-1],NULL,&fresh->shader))){
        HeapFree(GetProcessHeap(),0,fresh);
        return NULL;
    }
    AcquireSRWLockExclusive(&program_lock);
    p=take_existing(dev,kind);
    if(!p)active_programs[kind-1]=fresh;
    ReleaseSRWLockExclusive(&program_lock);
    if(p){program_release(&fresh->base);return p;}
    return fresh;
}
static void prepare_program(ID3D11Resource *res,UINT kind){
    if(!kind || kind>WORLD)return;
    ID3D11Device *dev=NULL;
    ID3D11Resource_GetDevice(res,&dev);
    if(!dev)return;
    if(ID3D11Device_GetFeatureLevel(dev)>=D3D_FEATURE_LEVEL_11_0){
        TerrainProgram *p=get_program(dev,kind);
        if(p){
            ID3D11Resource_SetPrivateDataInterface(res,&holder_id,&p->base);
            program_release(&p->base);
        }
    }
    ID3D11Device_Release(dev);
}


static unsigned identify(const D3D11_TEXTURE2D_DESC *desc,const D3D11_SUBRESOURCE_DATA *raw){
    if(!desc || !raw || !raw->pSysMem || desc->ArraySize!=1 || desc->SampleDesc.Count!=1 ||
       !(desc->BindFlags&D3D11_BIND_SHADER_RESOURCE) || desc->Width<128 || desc->Height<128 ||
       desc->Width>2048 || desc->Height>2048 || (desc->Width|desc->Height)&3 ||
       (desc->Format!=DXGI_FORMAT_BC7_UNORM && desc->Format!=DXGI_FORMAT_BC7_UNORM_SRGB &&
        desc->Format!=DXGI_FORMAT_BC7_TYPELESS) || raw->SysMemPitch!=4*desc->Width)return 0;
    BYTE hash[32];
    if(!terrain_hash(raw->pSysMem,desc->Width*desc->Height,hash))return 0;
    unsigned a=0,b=ARRAYSIZE(catalog);
    while(a<b){
        unsigned i=(a+b)/2;
        int cmp=memcmp(hash,catalog[i].hash,32);
        if(cmp<0)b=i;
        else if(cmp>0)a=i+1;
        else return (catalog[i].width==desc->Width && catalog[i].height==desc->Height)?catalog[i].kind:0;
    }
    return 0;
}
/* Unlike the source BC7 uploads, the destination of a game blit is an
 * ordinary colour render target. Only follow a verified source through
 * the actual engine copy. Never classify other targets by size alone. */
void terrain_target(ID3D11ShaderResourceView *view,UINT w,UINT h,const BYTE *data){
    ID3D11Resource *res=NULL;
    ID3D11ShaderResourceView_GetResource(view,&res);
    if(!res)return;
    D3D11_RESOURCE_DIMENSION dim;
    ID3D11Resource_GetType(res,&dim);
    if(dim!=D3D11_RESOURCE_DIMENSION_TEXTURE2D)goto done;
    D3D11_TEXTURE2D_DESC desc;
    ID3D11Texture2D_GetDesc((ID3D11Texture2D*)res,&desc);
    if(!(desc.BindFlags&D3D11_BIND_RENDER_TARGET))goto done;
    UINT tag=0,n=sizeof tag;
    if(SUCCEEDED(ID3D11Resource_GetPrivateData(res,&kind_id,&n,&tag)) && (tag&LIVE_TARGET)){
        ID3D11Resource_SetPrivateData(res,&kind_id,0,NULL);
        ID3D11Resource_SetPrivateData(res,&serial_id,0,NULL);
        ID3D11Resource_SetPrivateDataInterface(res,&view_id,NULL);
        ID3D11Resource_SetPrivateDataInterface(res,&holder_id,NULL);
    }
    if(!data || w!=desc.Width || h!=desc.Height)goto done;
    desc.Format=DXGI_FORMAT_BC7_UNORM;
    D3D11_SUBRESOURCE_DATA pixels={data,w*4,0};
    UINT k=identify(&desc,&pixels);
    tag=k|LIVE_TARGET;
    if(k && SUCCEEDED(ID3D11Resource_SetPrivateData(res,&kind_id,sizeof tag,&tag))){
        prepare_program(res,k);
        InterlockedExchange(&seen[k],1);
        if(!InterlockedExchange(&tracked[k],1))
            terrain_message(k==WORLD?"Live PSP sprites: tracking world map Denam.\r\n":k==1?"PSP scenery: tracking live battlefield atlas.\r\n":
                                  "PSP scenery: tracking live object surface.\r\n");
    }
done:
    ID3D11Resource_Release(res);
}

HRESULT WINAPI terrain_create(ID3D11Device *dev,const D3D11_TEXTURE2D_DESC *desc,
                              const D3D11_SUBRESOURCE_DATA *initial,ID3D11Texture2D **out){
    HRESULT hr=ID3D11Device_CreateTexture2D(dev,desc,initial,out);
    if(SUCCEEDED(hr) && out && *out){
        UINT k=identify(desc,initial);
        if(k && SUCCEEDED(ID3D11Texture2D_SetPrivateData(*out,&kind_id,sizeof k,&k))){
            prepare_program((ID3D11Resource*)*out,k);
            if(!InterlockedExchange(&seen[k],1))
                terrain_message(k==WORLD?"Live PSP sprites: recognised world map Denam.\r\n":k==1?"PSP scenery: recognised battlefield atlas.\r\n":
                                      "PSP scenery: recognised object texture.\r\n");
        }
    }
    return hr;
}

typedef HRESULT (WINAPI *CompileFn)(const void *,SIZE_T,const char *,const D3D_SHADER_MACRO *,
    ID3DInclude *,const char *,const char *,UINT,UINT,ID3DBlob **,ID3DBlob **);
#define DROP(x) do{if(x)(x)->lpVtbl->Release(x);}while(0)
static ID3D11ShaderResourceView *prepare_view(ID3D11DeviceContext *context,ID3D11ShaderResourceView *source,
                                          ID3D11Resource *resource,UINT kind) {
    if(kind<1 || kind>WORLD || ID3D11DeviceContext_GetType(context)!=D3D11_DEVICE_CONTEXT_IMMEDIATE)return NULL;
    TerrainProgram *holder=NULL;
    D3D11_SHADER_RESOURCE_VIEW_DESC orig;
    ID3D11ShaderResourceView_GetDesc(source,&orig);
    if(orig.ViewDimension!=D3D11_SRV_DIMENSION_TEXTURE2D || orig.Texture2D.MostDetailedMip)return NULL;
    ID3D11Device *dev=NULL;

    ID3D11ComputeShader *cs=NULL;
    ID3D11Texture2D *tex=NULL;
    ID3D11ShaderResourceView *view=NULL;
    ID3D11UnorderedAccessView *dst=NULL;

    int ok=0;
    D3D11_TEXTURE2D_DESC desc;
    ID3D11Texture2D_GetDesc((ID3D11Texture2D*)resource,&desc);
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.MipLevels=1;
    desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    desc.MiscFlags=0;desc.CPUAccessFlags=0;
    ID3D11DeviceContext_GetDevice(context,&dev);
    if(!dev || ID3D11Device_GetFeatureLevel(dev)<D3D_FEATURE_LEVEL_11_0)goto done;
    holder=get_program(dev,kind);
    if(!holder)goto done;
    cs=holder->shader;
    ID3D11ComputeShader_AddRef(cs);
    if(FAILED(ID3D11Device_CreateTexture2D(dev,&desc,NULL,&tex)) ||
       FAILED(ID3D11Device_CreateUnorderedAccessView(dev,(ID3D11Resource*)tex,NULL,&dst)) ||
       FAILED(ID3D11Device_CreateShaderResourceView(dev,(ID3D11Resource*)tex,NULL,&view)))goto done;
    if(FAILED(ID3D11ShaderResourceView_SetPrivateDataInterface(view,&cs_id,(IUnknown*)cs)) ||
       FAILED(ID3D11ShaderResourceView_SetPrivateDataInterface(view,&dst_id,(IUnknown*)dst)) ||
       FAILED(ID3D11Resource_SetPrivateDataInterface(resource,&view_id,(IUnknown*)view)))goto done;
    ok=1;
done:
    if(holder)program_release(&holder->base);
    DROP(dst);DROP(tex);DROP(cs);DROP(dev);
    if(!ok){DROP(view);return NULL;}
    return view;
}

/* Reuse the destination and shader. Do not keep a command list referencing
 * the source on that same resource. It would keep old stages alive. */
static int refresh(ID3D11DeviceContext *context,ID3D11ShaderResourceView *source,
                   ID3D11Resource *resource,ID3D11ShaderResourceView *view){
    ID3D11Device *dev=NULL;
    ID3D11DeviceContext *dc=NULL;
    ID3D11CommandList *commands=NULL;
    ID3D11ComputeShader *cs=NULL;
    ID3D11UnorderedAccessView *dst=NULL;
    D3D11_TEXTURE2D_DESC desc;
    int ok=0;
    ID3D11Texture2D_GetDesc((ID3D11Texture2D*)resource,&desc);
    UINT n=sizeof cs;
    if(FAILED(ID3D11ShaderResourceView_GetPrivateData(view,&cs_id,&n,&cs)))goto done;
    n=sizeof dst;
    if(FAILED(ID3D11ShaderResourceView_GetPrivateData(view,&dst_id,&n,&dst)))goto done;
    ID3D11DeviceContext_GetDevice(context,&dev);
    if(!dev || FAILED(ID3D11Device_CreateDeferredContext(dev,0,&dc)))goto done;
    ID3D11DeviceContext_CSSetShader(dc,cs,NULL,0);
    ID3D11DeviceContext_CSSetShaderResources(dc,0,1,&source);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(dc,0,1,&dst,NULL);
    // Terrain groups share one complete logical tile. Props retain 8x8 groups.
    UINT kind=0, size=sizeof kind;
    if(FAILED(ID3D11Resource_GetPrivateData(resource,&kind_id,&size,&kind)))goto done;
    UINT cell=(kind&~LIVE_TARGET)==1?64u:32u;
    ID3D11DeviceContext_Dispatch(dc,(desc.Width+cell-1)/cell,(desc.Height+cell-1)/cell,1);
    if(FAILED(ID3D11DeviceContext_FinishCommandList(dc,FALSE,&commands)))goto done;
    ID3D11DeviceContext_ExecuteCommandList(context,commands,TRUE);
    ok=1;
done:
    DROP(commands);DROP(dst);DROP(cs);DROP(dc);DROP(dev);
    return ok;
}

/* The engine can redraw water or a door into a live atlas mid-battle.
 * Always feed that pass stock colours and invalidate only its destination.
 * The next normal map draw samples the updated pixels in the current style. */
static int composing(ID3D11DeviceContext *ctx){
    ID3D11RenderTargetView *rt=NULL;
    ID3D11DeviceContext_OMGetRenderTargets(ctx,1,&rt,NULL);
    if(!rt)return 0;
    ID3D11Resource *res=NULL;
    ID3D11RenderTargetView_GetResource(rt,&res);
    DROP(rt);
    if(!res)return 0;
    UINT k=0,n=sizeof k;
    int writing=SUCCEEDED(ID3D11Resource_GetPrivateData(res,&kind_id,&n,&k)) && (k&LIVE_TARGET);
    if(writing)ID3D11Resource_SetPrivateData(res,&serial_id,0,NULL);
    DROP(res);
    return writing;
}
static ID3D11ShaderResourceView *alternate(ID3D11DeviceContext *ctx,ID3D11ShaderResourceView *src,
                                         LONG epoch,LONG mode,LONG unit,UINT *confirm){
    ID3D11Resource *res=NULL;
    ID3D11ShaderResourceView_GetResource(src,&res);
    if(!res)return NULL;
    UINT tag=0,n=sizeof tag;
    ID3D11ShaderResourceView *out=NULL;
    if(FAILED(ID3D11Resource_GetPrivateData(res,&kind_id,&n,&tag)))goto done;
    UINT k=tag&~LIVE_TARGET;
    if(k<1 || k>WORLD || ID3D11DeviceContext_GetType(ctx)!=D3D11_DEVICE_CONTEXT_IMMEDIATE ||
       composing(ctx))goto done;
    // F5 chooses map actors independently of the F6 scenery revision.
    if(k==WORLD){epoch=unit+1;mode=(unit&1)?2:1;}
    if(!mode)goto done;
    if(mode==1){
        n=sizeof out;
        // A recycled live surface can still have the view_id key after
        // SetPrivateDataInterface(NULL). D3D11 then returns S_OK and NULL.
        // Rebuild on this draw, just as for a new surface.
        if(FAILED(ID3D11Resource_GetPrivateData(res,&view_id,&n,&out)) || !out)
            out=prepare_view(ctx,src,res,k);
        LONG previous=0;
        n=sizeof previous;
        HRESULT has=ID3D11Resource_GetPrivateData(res,&serial_id,&n,&previous);
        if(out && (FAILED(has) || ((tag&LIVE_TARGET) && previous!=epoch))){
            if(refresh(ctx,src,res,out))
                ID3D11Resource_SetPrivateData(res,&serial_id,sizeof epoch,&epoch);
            else {DROP(out);out=NULL;}
        }
        if(!out){
            warn("PSP scenery: could not prepare view. Keeping native artwork.\r\n");
            // Keep the live tag so later copy passes remain unfiltered.
            goto done;
        }
        if(!InterlockedExchange(&shown[k],1))
            terrain_message(k==WORLD?"Live PSP sprites: filtered world map Denam.\r\n":k==1?"PSP scenery: drawing filtered battlefield atlas.\r\n":
                                  "PSP scenery: drawing filtered object textures.\r\n");
    }
    if((k==WORLD || k==2 || (tag&LIVE_TARGET)) && reported[k]!=epoch)*confirm=k;
done:
    DROP(res);
    return out;
}
static void route_texture(ID3D11DeviceContext *ctx,UINT slot,UINT count,
                          ID3D11ShaderResourceView *const *src,UINT route){
    static volatile LONG active[2];
    ID3D11ShaderResourceView *view=NULL;
    LONG epoch=revision,mode=scenery_mode,unit=psl_epoch;
    UINT confirm=0;
    int world=seen[WORLD] && (!(unit&1) || reported[WORLD]!=unit+1);
    if(count==1 && src && *src && (world || (mode && (seen[1]||seen[2]) &&
       (mode==1 || (tracked[1] && reported[1]!=epoch) || (seen[2] && reported[2]!=epoch))))){
        if(!active[route] && !InterlockedExchange(&active[route],1))
            terrain_message(route?"PSP scenery: individual texture path active.\r\n":
                                  "PSP scenery: batch texture path active.\r\n");
        view=alternate(ctx,*src,epoch,mode,unit,&confirm);
    }
    ID3D11DeviceContext_PSSetShaderResources(ctx,slot,count,view?&view:src);
    if(confirm==WORLD){
        ID3D11ShaderResourceView *bound=NULL;
        ID3D11DeviceContext_PSGetShaderResources(ctx,slot,1,&bound);
        if(bound && bound==(view?view:*src) && unit==psl_epoch &&
           InterlockedExchange(&reported[WORLD],unit+1)!=unit+1)
            terrain_message(unit&1?"Live PSP sprites: world map Denam draw Reborn.\r\n":
                                   "Live PSP sprites: world map Denam draw PSP.\r\n");
        DROP(bound);
    }else if(confirm && epoch==revision && mode==scenery_mode){
        // A conflicting render target can make D3D bind NULL. Confirm the
        // actual slot on the first matching draw after each key press.
        ID3D11ShaderResourceView *bound=NULL;
        ID3D11DeviceContext_PSGetShaderResources(ctx,slot,1,&bound);
        if(bound && bound==(view?view:*src) && epoch==revision &&
           InterlockedExchange(&reported[confirm],epoch)!=epoch){
            if(confirm==1){
                terrain_message(mode==1?"PSP scenery: live atlas draw PSP.\r\n":
                                         "PSP scenery: live atlas draw Reborn.\r\n");
                terrain_message(route?"PSP scenery: individual atlas binding verified.\r\n":
                                      "PSP scenery: batch atlas binding verified.\r\n");
                terrain_confirmed();
            }else terrain_message(mode==1?"PSP scenery: object draw PSP.\r\n":
                                           "PSP scenery: object draw Reborn.\r\n");
        }
        DROP(bound);
    }
    DROP(view);
}
void WINAPI terrain_bind(ID3D11DeviceContext *ctx,UINT slot,UINT count,ID3D11ShaderResourceView *const *src){
    route_texture(ctx,slot,count,src,0);
}
void WINAPI terrain_bind_draw(ID3D11DeviceContext *ctx,UINT slot,UINT count,ID3D11ShaderResourceView *const *src){
    route_texture(ctx,slot,count,src,1);
}
