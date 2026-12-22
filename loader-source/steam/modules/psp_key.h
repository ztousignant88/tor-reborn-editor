/* Share the game's input path when Fast Forward or co-op is enabled.
 * Without either mod we only consume unmodified F5/F6. Shift+F6 still reaches co-op. */
static MMDispatchFn psl_next_dispatch;
static LRESULT WINAPI psl_dispatch(const MSG *msg){
    if(scenery_caption_refresh && InterlockedExchange(&scenery_caption_refresh,0)){
        InterlockedExchange(&mm_caption_dirty,1);
        if(psl_standalone || ff_native_only)mm_update_caption(L"",0);
        else ff_refresh();
    }
    if(msg && msg->message==WM_KEYDOWN && (msg->wParam==VK_F5 || msg->wParam==VK_F6)) {
        HWND window=GetForegroundWindow();
        int focus=window && msg->hwnd && GetAncestor(msg->hwnd,GA_ROOT)==window;
        int mods=(GetKeyState(VK_CONTROL)|GetKeyState(VK_MENU)|GetKeyState(VK_SHIFT)|
                  GetKeyState(VK_LWIN)|GetKeyState(VK_RWIN))&0x8000;
        if(scenery_button(msg->message,msg->wParam,msg->lParam,focus,mods) ||
           psl_button(msg->message,msg->wParam,msg->lParam,focus,mods)){
            if(!(msg->lParam&(1L<<30))){
                if(msg->wParam==VK_F5)InterlockedExchange(&psl_label,psl_epoch&1?2:1);
                InterlockedExchange(&mm_caption_dirty,1);
                if(psl_standalone || ff_native_only)mm_update_caption(L"",0);
                else ff_refresh();
            }
            return 0;
        }
    }
    return psl_next_dispatch(msg);
}
static void psl_keyboard(int shared){
    if(!InterlockedCompareExchange(&psl_ready,0,0))return;
    HMODULE user=GetModuleHandleW(L"user32.dll");
    MMDispatchFn next=shared?ff_dispatch:(user?(MMDispatchFn)GetProcAddress(user,"DispatchMessageW"):NULL);
    if(next && *(MMDispatchFn *)(mm_base+MM_IAT_DISPATCH)==next){
        MMDispatchFn dispatch=psl_dispatch;
        psl_next_dispatch=next;
        psl_standalone=!shared;
        if(mm_write(mm_base+MM_IAT_DISPATCH,&dispatch,sizeof dispatch)){
            mm_log("Live PSP sprites: F5 ready. Starting with PSP sheets.\r\n");
            return;
        }
    }
    mm_log("Live PSP sprites: F5 unavailable. Leaving game input unchanged.\r\n");
}
