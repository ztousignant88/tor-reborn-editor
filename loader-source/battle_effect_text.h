/* Route extended effect text IDs without moving the stock skill text table. */
static int met_install(void){
    static const unsigned sites[]={MOD_EFFECT_TEXT_SITES};
    static const unsigned char original[]={0x05,0xf9,0x02,0,0};
    static const unsigned char lookup[]={
        0x3d,0x86,0x03,0,0,  /* cmp eax, 902 */
        0x72,0x0f,          /* jb stock */
        0x3d,0xe8,0x03,0,0,  /* cmp eax, 1000 */
        0x73,0x06,          /* jae default */
        0x05,0x2e,0x0d,0,0,  /* add eax, 3374 (ID 902 -> row 4276) */
        0xc3,
        0x31,0xc0,          /* default: xor eax, eax */
        0x05,0xf9,0x02,0,0,  /* stock: add eax, 761 */
        0xc3
    };
    const unsigned count=sizeof(sites)/sizeof(sites[0]);
    for(unsigned i=0;i<count;i++){
        if(memcmp(mm_base+sites[i],original,sizeof(original)))return 0;
    }
    unsigned char *relay=mm_near_page();
    if(!relay)return 0;
    unsigned char branches[sizeof(sites)/sizeof(sites[0])][5];
    for(unsigned i=0;i<count;i++){
        intptr_t distance=(intptr_t)relay-(intptr_t)(mm_base+sites[i]+5);
        if(distance<INT32_MIN||distance>INT32_MAX){
            VirtualFree(relay,0,MEM_RELEASE);
            return 0;
        }
        int32_t displacement=(int32_t)distance;
        branches[i][0]=0xe8;
        memcpy(branches[i]+1,&displacement,sizeof(displacement));
    }
    memcpy(relay,lookup,sizeof(lookup));
    FlushInstructionCache(GetCurrentProcess(),relay,sizeof(lookup));
    for(unsigned i=0;i<count;i++){
        if(!mm_write(mm_base+sites[i],branches[i],sizeof(original))){
            int restored=1;
            for(unsigned n=i+1;n>0;n--){
                if(!mm_write(mm_base+sites[n-1],original,sizeof(original)))restored=0;
            }
            if(restored)VirtualFree(relay,0,MEM_RELEASE);
            return 0;
        }
    }
    return 1;
}

static void mm_install_effect_text(const wchar_t *config){
    const wchar_t *section=L"ModPreparationEffectText";
    if(!GetPrivateProfileIntW(section,L"Enabled",0,config))return;
    if(!mps_verify_archive(config,section)||!met_install()){
        mm_log("Extended effect text disabled: archive or native hook mismatch.\r\n");
        return;
    }
    mm_log("Extended effect text: IDs 902-999.\r\n");
}
