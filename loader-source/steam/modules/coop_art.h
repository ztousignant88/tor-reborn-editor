/* Pixel cache generated on Apply. No game texture files in the loader.
 * The game only receives headers, names and lengths supplied by this module. */
#include "coop_pixels.h"

unsigned char cp_menu[CP_MENU_PIXELS*4];
unsigned char cp_heads[4][CP_HEAD_BYTES];
enum { COOP_ARROW, COOP_LABEL, COOP_TAG, COOP_HOVER, COOP_HELD, COOP_ART_COUNT };
static _Alignas(16) uint8_t coop_btx[4][COOP_ART_COUNT][17792];
static _Alignas(16) uint8_t coop_icons[14][4224];
#define coop_disc_btx coop_icons[0]
#define coop_popup_tiles coop_icons[1]
#define coop_popup_pads coop_icons[2]
#define coop_popup_versus coop_icons[3]
#define cv_btx coop_icons[4]

static int coop_read(HANDLE file, void *buf, DWORD count) {
    DWORD n;
    return ReadFile(file,buf,count,&n,NULL) && n==count;
}
static int coop_icon(HANDLE file, uint8_t *buf, unsigned w,unsigned h, const char *name) {
    size_t n=strlen(name);
    if(n<8 || n>15) return 0;
    uint32_t header[]={0x00787462,0x103,w|(h<<16),w*4,0x0100000d,0x501,80,255,
                       (80+w*h+63)&~63u,52,1,68,0};
    memcpy(buf,header,sizeof header);
    memcpy(buf+52,name,n+1);
    return coop_read(file,buf+80,w*h);
}
static int coop_pixel_stream(HANDLE file) {
    static const unsigned w[]={44,128,128,184,184}, h[]={36,40,44,96,96};
    static const char *const layer[]={"arrow","label","tag","hover","held"};
    static const char *const icons[]={"coop_button","coop_popup1","coop_popup2",
        "coop_versus","coop_custom","coop_command0","coop_command1","coop_command2",
        "coop_command3","coop_command4","coop_command5","coop_command6",
        "coop_command7","coop_command8"};
    char magic[8]; uint32_t count;
    const unsigned expected=sizeof cp_menu+sizeof cp_heads+
        4*(44*36+128*40+128*44+2*184*96)+14*64*64;
    LARGE_INTEGER size;
    if(!GetFileSizeEx(file,&size) || size.QuadPart!=12+expected ||
       !coop_read(file,magic,8) || memcmp(magic,"TORMP01",8) ||
       !coop_read(file,&count,4) || count!=expected ||
       !coop_read(file,cp_menu,sizeof cp_menu) ||
       !coop_read(file,cp_heads,sizeof cp_heads)) return 0;
    for(unsigned i=0;i<4;i++) for(unsigned j=0;j<COOP_ART_COUNT;j++) {
        char name[24];
        snprintf(name,sizeof name,"coop_p%u_%s",i+1,layer[j]);
        if(!coop_icon(file,coop_btx[i][j],w[j],h[j],name)) return 0;
    }
    for(unsigned j=0;j<14;j++)
        if(!coop_icon(file,coop_icons[j],64,64,icons[j])) return 0;
    return 1;
}
static int coop_load_ui(const wchar_t *config) {
    wchar_t path[MAX_PATH];
    const wchar_t *slash=wcsrchr(config,L'\\');
    if(!slash || slash-config>MAX_PATH-32) return 0;
    size_t n=slash-config+1;
    memcpy(path,config,n*sizeof(wchar_t));
    wcscpy(path+n,L"multiplayer-ui.bin");
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE) return 0;
    int ok=coop_pixel_stream(f);
    CloseHandle(f);
    return ok;
}
