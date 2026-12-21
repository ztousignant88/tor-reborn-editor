/* The game's command and Options objects tick independently of formation.
 * A saved panel address is an identity token only. Revalidate the current
 * fighter and the panel supplied by Reborn on every command. */
typedef uintptr_t (*CoopMenuEvent)(uint8_t *,uint8_t *);
static CoopMenuEvent cp_native_options,cp_native_command;
static int cp_recent(DWORD t) {return t && (DWORD)(GetTickCount()-t)<145;}
static int coop_fresh(void) {return cp_recent(draft.view.tick) && !coop.disabled;}
/* The inspected fighter is independent of the current turn. Only use
 * the last validated seat here. The input and render threads must never
 * follow a pointer into the game's menu or battle objects. */
static unsigned cp_ai_owner(void) {
    if (coop.disabled || !cp_recent(draft.ai_tick)) return 0;
    if (coop.versus) return draft.ai_owner;
    if (!draft.ai_square || draft.ai_square>MP_SQUARES) return 0;
    const MpSeat *seat=&coop.seats[draft.ai_square-1];
    return seat->actor==draft.ai_id ? seat->owner : 0;
}
static unsigned cp_context(void) {
    if (draft.world) return CP_WORLD;
    if (cp_recent(draft.options_tick)) return CP_OPTIONS;
    if (cp_ai_owner()) return CP_AI;
    return CP_FORM;
}
static void cp_close(void) {
    if (draft.world) draft.release=2;
    if (draft.open==2) coop.detecting=0;
    draft.native_popup=0;draft.open=0;draft.row=0;
    draft.hover=draft.side=0;
}
static int cp_snapshot(CoopFrame *out) {
    unsigned mode=cp_context();
    if (draft.last_mode!=mode) {
        cp_close();
        draft.last_mode=mode;
    }
    if (mode==CP_WORLD && draft.open!=CP_TEAMS) return 0;
    if (mode==CP_FORM && !draft.native_popup && !coop_fresh()) {
        if (draft.open) cp_close();
        return 0;
    }
    *out=mode==CP_FORM?draft.view:(CoopFrame){0};
    out->mode=mode;
    out->open=draft.open;
    out->native_popup=draft.native_popup;
    if (cv_forming() && mode==CP_FORM) {
        out->pass=cv.pass;out->warning=cv.warning;
        out->free_for_all=cv.free_for_all;
        out->split_banks=cv.map && cv_layout() && !cv_layout()->step;
    }
    if (draft.open==CP_TEAMS && (mode==CP_WORLD || out->pass)) {
        out->free_for_all=draft.custom_free?draft.teams.players:0;
        out->next_match=out->pass && !cv_plan_live(out->free_for_all);
    }
    out->focus=draft.row;
    out->side=draft.side;
    out->pointer=draft.mouse_mode;
    out->capture=draft.capture;
    out->versus=mode==CP_FORM ? (cv_forming() || draft.versus) : mode==CP_AI && coop.versus;
    out->teams=draft.open==CP_TEAMS?draft.teams:coop.teams;
    if (draft.open==CP_TEAMS) out->versus=draft.enabled;
    out->players=out->versus?out->teams.players:coop.players;
    out->connected=coop.connected;
    out->detecting=coop.detecting;
    memcpy(out->pad,draft.open==2?draft.edit:coop.pad,sizeof out->pad);
    return 1;
}
static unsigned cp_mouse(CoopFrame *f,HWND hwnd) {
    RECT r;POINT p;
    f->mx=f->my=-500;
    if (!hwnd || !GetClientRect(hwnd,&r) || !GetCursorPos(&p) || !ScreenToClient(hwnd,&p) ||
        r.right<=0 || r.bottom<=0) return 0;
    double sx=(double)r.right/1920,sy=(double)r.bottom/1080,s=sx<sy?sx:sy;
    f->mx=(int)((p.x-r.right*.5)/s+960);
    f->my=(int)((p.y-r.bottom*.5)/s+540);
    return coop_hit(f,f->mx,f->my);
}
/* A resting pointer must never steal focus back from a key or pad.
 * Hover, click, the help ribbon and the preview all use the same row. */
static void cp_hover(unsigned hit) {
    draft.hover=hit;
    draft.side=0;
    if (draft.open==1) {
        if (hit>=CP_TILES && hit<=CP_VERSUS) draft.row=hit-CP_TILES;
    } else if (draft.open==CP_TEAMS) {
        if (hit==CP_FORMAT_PREV || hit==CP_FORMAT_NEXT) {
            draft.row=CP_FORMAT_ROW;draft.side=hit==CP_FORMAT_PREV?1:2;
        }
        if (hit==CP_SWITCH) draft.row=0;
        if (hit==CP_LESS || hit==CP_PLUS) {draft.row=1;draft.side=hit==CP_LESS?1:2;}
        if (hit>=CP_PARTY && hit<CP_ENEMY+4) {
            draft.row=2+(hit-CP_PARTY)%4;
            draft.side=hit>=CP_ENEMY?2:1;
        }
        if (hit==CP_CANCEL || hit==CP_APPLY) draft.row=cp_team_buttons(draft.teams)+(hit==CP_APPLY);
    } else if (draft.open==2 && !coop.detecting && hit>=CP_PAD && hit<CP_APPLY) {
        draft.capture=draft.row=(hit-CP_PAD)%4;
        draft.side=hit>=CP_NEXT?2:hit>=CP_PREV?1:0;
    }
}
int coop_ui_frame(CoopFrame *out) {
    AcquireSRWLockExclusive(&coop_lock);
    if (cv_forming() && cv.objective) {
        *out=(CoopFrame){.mode=CP_FORM,.objective=1,.opacity=cv.opacity,.teams=coop.teams,.pass=cv.pass,
            .free_for_all=cv.free_for_all,.split_banks=cv.map && cv_layout() && !cv_layout()->step};
        ReleaseSRWLockExclusive(&coop_lock);
        return 1;
    }
    int valid=cp_snapshot(out);
    ReleaseSRWLockExclusive(&coop_lock);
    if (!valid || out->native_popup || out->mode==CP_AI || (out->mode==CP_OPTIONS && !out->open)) return 0;
    unsigned hit=cp_mouse(out,mm_window?mm_window:GetForegroundWindow());
    AcquireSRWLockExclusive(&coop_lock);
    if (draft.open==out->open && cp_context()==out->mode) {
        if (out->mx!=-500 && (out->mx!=draft.mx || out->my!=draft.my)) {
            draft.mx=out->mx;draft.my=out->my;
            draft.mouse_mode=1;
        }
        if (draft.mouse_mode) {
            if (draft.open) cp_hover(hit);
            out->mouse=hit;
        }
        out->pointer=draft.mouse_mode;
        out->focus=draft.row;
        out->side=draft.side;
    }
    ReleaseSRWLockExclusive(&coop_lock);
    return 1;
}
static void cp_swap(unsigned player,unsigned slot) {
    for(unsigned i=0;i<4;++i) if (draft.edit[i]==slot) {
        draft.edit[i]=draft.edit[player];draft.edit[player]=slot;break;
    }
}
/* Both world commands and the formation popup edit the same team split.
 * Only the destination of the On/Off switch depends on the caller. */
static void cp_open_teams(unsigned enabled) {
    draft.open=CP_TEAMS;draft.row=draft.side=draft.hover=0;
    /* The active FFA roster is synthetic. Edit the saved two-column
     * Command Swap split, just as on the world map. */
    draft.enabled=cv_forming()?cv.prior_arm:enabled;
    draft.teams=cv_forming()?cv.prior:coop.teams;
    if (!draft.enabled && draft.teams.players==1) draft.teams=cp_resize_teams(draft.teams,coop.players);
    draft.custom_free=(draft.world || cv_forming())?coop.custom_free:0;
    if (draft.world || cv_forming()) draft.row=CP_FORMAT_ROW;
    if (mm_window) {
        CoopFrame f={0};
        cp_mouse(&f,mm_window);
        draft.mx=f.mx;draft.my=f.my;
    }
}
/* Called only with the co-op lock held. The detected device is staged
 * until Apply. Cancel never changes the live XInput permutation. */
static int coop_action(unsigned hit) {
    CoopFrame f;
    if (!hit || !cp_snapshot(&f)) return 0;
    if (f.pass && cv.objective) return 0;
    if (hit==CP_CANCEL) {
        if (f.mode==CP_WORLD) cp_close();
        else if (draft.open==CP_TEAMS) {draft.open=1;draft.row=CP_VERSUS-CP_TILES;draft.side=0;draft.release=2;}
        else if (draft.open==2 && draft.return_to) {draft.open=1;draft.row=CP_SETUP-CP_TILES;draft.side=0;coop.detecting=0;}
        else cp_close();
    } else if (draft.open==CP_TEAMS) {
        if ((f.mode==CP_WORLD || f.pass) && (hit==CP_FORMAT_PREV || hit==CP_FORMAT_NEXT)) {
            draft.custom_free=!draft.custom_free;
            if (draft.custom_free && draft.teams.players==1) draft.teams=cp_resize_teams(draft.teams,2);
            draft.row=CP_FORMAT_ROW;
            draft.side=hit==CP_FORMAT_PREV?1:2;
        } else if (hit==CP_APPLY) {
            int valid=cp_balanced(draft.teams) ||
                (draft.enabled && !draft.custom_free && draft.teams.players==1);
            if ((draft.enabled || f.mode==CP_WORLD || f.pass) && !valid) return 1;
            coop_set_players(draft.teams.players);
            if (f.pass) {
                cv.prior=draft.teams;
                cv.prior_arm=draft.enabled;
                if (draft.enabled) cv.prior_disabled=0;
                coop.custom_free=draft.custom_free;
                if (!f.next_match) {
                    unsigned captain=cv_captain();
                    cv_set_teams(draft.teams,f.free_for_all);
                    draft.take=(CoopFormPick){0};
                    cv.warning=0;
                    if (captain!=cv_captain()) {
                        coop.gate=(MpGate){0};coop.drain=coop.connected;
                    }
                }
                /* Keep formation in Versus even with Command Swap off. */
                draft.versus=1;
            } else if (f.mode==CP_WORLD) {
                coop.teams=draft.teams;
                coop.custom_free=draft.custom_free;
                coop.arm_versus=draft.enabled;
                if (coop.arm_versus) coop.disabled=0;
                coop_dirty();
                mm_log(coop.arm_versus?"Versus Settings: teams applied, next battle armed.\r\n":
                                       "Versus Settings: teams applied, next battle unarmed.\r\n");
            } else {
                coop.teams=valid?draft.teams:cp_resize_teams(coop.teams,draft.teams.players);
                /* A solo swap cannot also launch a one-army Free-for-All. */
                if (coop.teams.players==1) coop.custom_free=0;
                draft.versus=draft.enabled;
                draft.take=(CoopFormPick){0};
                draft.apply_tiles=0;
                mm_log(draft.versus?"Versus: teams confirmed for this battle.\r\n":
                                    "Versus: restored co-op assignments.\r\n");
            }
            cp_close();
        } else if (hit==CP_SWITCH) {
            draft.enabled=!draft.enabled;
            if (!draft.enabled && draft.teams.players==1) draft.teams=cp_resize_teams(draft.teams,2);
        } else if (hit==CP_LESS || hit==CP_PLUS) {
            unsigned n=draft.teams.players;
            unsigned min_players=draft.enabled && !draft.custom_free?1:2;
            n=hit==CP_LESS?(n<=min_players?4:n-1):(n==4?min_players:n+1);
            draft.teams=cp_resize_teams(draft.teams,n);
        } else if (hit>=CP_PARTY && hit<CP_ENEMY+4) {
            unsigned i=(hit-CP_PARTY)%4;
            if (draft.teams.players==1 || i>=draft.teams.players) return 0;
            if (hit>=CP_ENEMY) draft.teams.enemies|=1u<<i;
            else draft.teams.enemies&=~(1u<<i);
            draft.side=hit>=CP_ENEMY?2:1;
        } else return 0;
    } else if (draft.open==2) {
        if (hit==CP_APPLY) {
            memcpy(coop.pad,draft.edit,sizeof coop.pad);
            cp_close();cp_save();coop.gate=(MpGate){0};
        } else if (hit==CP_DETECT) {
            draft.row=draft.capture%4;
            coop.detecting=coop.detecting?0:draft.row+1;
            coop.released=0;
        } else if (hit>=CP_PAD && hit<CP_APPLY) {
            draft.capture=draft.row=(hit-CP_PAD)%4;
            coop.detecting=0;
            if (hit>=CP_PREV) cp_swap(draft.row,(draft.edit[draft.row]+(hit<CP_NEXT?3:1))%4);
        } else return 0;
    } else if (hit==CP_SETUP && (draft.open || f.mode==CP_OPTIONS)) {
        draft.return_to=draft.open==1;draft.open=2;draft.row=draft.capture=draft.side=0;
        memcpy(draft.edit,coop.pad,sizeof coop.pad);
        if (mm_window) {
            /* Sample the current position before hiding a native sheet.
             * Do not let an idle mouse immediately steal pad focus. */
            cp_mouse(&f,mm_window);
            draft.mx=f.mx;draft.my=f.my;
        }
        coop.detecting=0;
    } else if (hit>=CP_KEY && hit<CP_PAD) {
        unsigned player=hit-CP_KEY+1,sq=draft.focus;
        unsigned side=f.mode==CP_AI?draft.ai_side:(f.pass?f.pass:1);
        if (player>f.players || (f.versus && !cp_member(coop_mask(side),player))) return 0;
        if (f.mode==CP_AI) {
            /* Consume this request on the next tick of this exact flyout. */
            if (!draft.ai_pick) draft.ai_pick=player;
        }
        else {
            if (f.mode!=CP_FORM || draft.open || !sq || sq>MP_SQUARES || f.selected!=sq ||
                !draft.choices[sq-1].ch) return 0;
            /* No game objects on the input thread. The board validates the
             * same AI-controlled character before switching it to Manual. */
            if (!f.owner || f.pass) {
                draft.take=(CoopFormPick){draft.choices[sq-1].ch,draft.id[sq-1],
                                         sq,player,f.tick};
                return 1;
            }
            if (draft.versus) {
                draft.choices[sq-1].versus_player=player;
                return 1;
            }
            draft.choices[sq-1].player=draft.owner[sq-1]=player;
            char line[80];
            snprintf(line,sizeof line,"Co-op: assigned formation square %u to P%u.\r\n",sq,player);
            mm_log(line);
        }
    } else if (hit==CP_BUTTON && f.mode==CP_FORM) {
        draft.open=!draft.open;draft.row=0;draft.side=0;coop.detecting=0;
    } else if (hit==CP_VERSUS && draft.open==1 && f.mode==CP_FORM && draft.board && !coop.disabled) {
        cp_open_teams(draft.versus);
    } else if (draft.open==1 && hit==CP_TILES) {
        if (f.mode!=CP_FORM || !draft.board || coop.disabled) return 0;
        if (f.pass) {
            /* Versus uses temporary owners. Never edit campaign AI profiles. */
            memset(cv.assigned,0,sizeof cv.assigned);
            draft.take=(CoopFormPick){0};
            for (unsigned i=0;i<MP_SQUARES;i++)
                draft.choices[i].versus_player=draft.lifted[i].versus_player=0;
        } else {
            draft.versus=0;
            coop.rotation=0;coop_clear_choices();draft.apply_tiles=1;
        }
        cp_close();
    } else return 0;
    coop_dirty();
    return 1;
}
static unsigned cp_nav_key(unsigned key) {
    switch(key) {
        case 'W': return VK_UP;
        case 'A': return VK_LEFT;
        case 'S': return VK_DOWN;
        case 'D': return VK_RIGHT;
        case VK_BACK: return VK_ESCAPE;
        default: return key;
    }
}
static int cp_key(unsigned key) {
    draft.mouse_mode=0;draft.hover=draft.side=0;
    key=cp_nav_key(key);
    if (draft.native_popup) return 0;
    if (draft.open==CP_TEAMS) {
        unsigned bottom=cp_team_buttons(draft.teams),row=draft.row;
        int left=key==VK_LEFT,right=key==VK_RIGHT,ok=key==VK_RETURN || key==VK_SPACE;
        if (key==VK_ESCAPE) coop_action(CP_CANCEL);
        else if (key==VK_UP || key==VK_DOWN || key==VK_TAB) {
            unsigned up=key==VK_UP,first=0;
            if ((draft.world || cv_forming()) && row==CP_FORMAT_ROW) draft.row=up?bottom+1:first;
            else if ((draft.world || cv_forming()) && row==(up?first:bottom+1)) draft.row=CP_FORMAT_ROW;
            else draft.row=(row+(up?bottom+1:1))%(bottom+2);
        }
        else if (left || right || ok) {
            if ((draft.world || cv_forming()) && row==CP_FORMAT_ROW) coop_action(left?CP_FORMAT_PREV:CP_FORMAT_NEXT);
            else if (!row) coop_action(CP_SWITCH);
            else if (row==1) {
                draft.side=left?1:2;
                coop_action(left?CP_LESS:CP_PLUS);
            } else if (row<bottom) {
                unsigned enemy=right || (ok && cp_member(cp_mask(draft.teams,1),row-1));
                coop_action((enemy?CP_ENEMY:CP_PARTY)+row-2);
            } else if (ok) coop_action(row==bottom?CP_CANCEL:CP_APPLY);
            else draft.row=bottom+right;
        }
        return 1;
    }
    if (draft.open) {
        unsigned n=draft.open==1?CP_MENU_ROWS:6;
        if (key==VK_ESCAPE) {if (coop.detecting) coop.detecting=0;else coop_action(CP_CANCEL);}
        else if (coop.detecting) return 1;
        else if (key==VK_UP || key==VK_DOWN || key==VK_TAB)
            draft.row=(draft.row+(key==VK_UP?n-1:1))%n;
        else if (key==VK_LEFT || key==VK_RIGHT) {
            if (draft.open==2 && draft.row>=4) draft.row=key==VK_LEFT?4:5;
            else if (draft.open==2) {
                draft.side=key==VK_LEFT?1:2;
                coop_action((key==VK_LEFT?CP_PREV:CP_NEXT)+draft.row);
            }
        } else if (key==VK_RETURN || key==VK_SPACE) {
            if (draft.open==1) coop_action(CP_TILES+draft.row);
            else if (draft.row==4) {draft.row=draft.capture%4;coop_action(CP_DETECT);}
            /* A native popup can open the picker before the same Enter
             * reaches DispatchMessage. Only an actual assignment change
             * makes Confirm a shortcut for Apply on a player row. */
            else if (draft.row==5 || memcmp(draft.edit,coop.pad,sizeof draft.edit))
                coop_action(CP_APPLY);
        } else if (key=='Y' && draft.open==2) {
            if (draft.row<4) draft.capture=draft.row;
            coop_action(CP_DETECT);
        }
        if (draft.open==2 && draft.row<4) draft.capture=draft.row;
        return 1;
    }
    unsigned mode=cp_context();
    if (mode==CP_OPTIONS) return (key=='C' || key==VK_F10) && coop_action(CP_SETUP);
    if (mode==CP_FORM && key==VK_F10) return coop_action(CP_BUTTON);
    /* In battle only number shortcuts are ours. Let the game's mapped
     * directions, repeat, accept and cancel reach both native rows. */
    if (key>=VK_NUMPAD1 && key<=VK_NUMPAD4) key='1'+key-VK_NUMPAD1;
    return key>='1' && key<='4' && coop_action(CP_KEY+key-'1');
}
static int coop_ui_input(const MSG *msg) {
    if (!coop_ready() || !coop_hud_live || !msg->hwnd ||
        (msg->message!=WM_KEYDOWN && msg->message!=WM_LBUTTONDOWN &&
         msg->message!=WM_LBUTTONUP && msg->message!=WM_LBUTTONDBLCLK && msg->message!=WM_RBUTTONDOWN) ||
        GetAncestor(msg->hwnd,GA_ROOT)!=GetForegroundWindow()) return 0;
    CoopFrame f;
    int handled=0;
    AcquireSRWLockExclusive(&coop_lock);
    unsigned before=draft.open;
    if (msg->message==WM_KEYDOWN && msg->wParam==VK_F10 && (GetKeyState(VK_CONTROL)&0x8000) &&
        !draft.open && !draft.world && !coop_fresh() && !coop.actor && !coop.match && !coop.versus && !cp_recent(draft.options_tick)) {
        if (!(msg->lParam & (1L<<30))) {
            coop.arm_versus=!coop.arm_versus;
            if (coop.arm_versus) coop.disabled=0;
            coop_dirty();
        }
        handled=1;
    } else if (draft.native_popup) {
        if (msg->message==WM_KEYDOWN && msg->wParam==VK_F6) handled=1;
    } else if (msg->message==WM_LBUTTONUP) {
        handled=draft.button!=0;
        draft.button=0;
    } else if (cp_snapshot(&f)) {
        if (msg->message==WM_KEYDOWN) {
            if (msg->wParam==VK_F6) {cp_close();handled=f.mode==CP_WORLD;}
            else if (msg->lParam&(1L<<30)) {
                unsigned nav=cp_nav_key((unsigned)msg->wParam);
                if (draft.open && nav>=VK_LEFT && nav<=VK_DOWN)
                    handled=cp_key(nav);
                else handled=draft.open ||
                    ((f.mode==CP_AI||f.selected) && ((msg->wParam>='1'&&msg->wParam<'1'+f.players) ||
                    (msg->wParam>=VK_NUMPAD1 && msg->wParam<VK_NUMPAD1+f.players)));
            }
            else if (!((GetKeyState(VK_CONTROL)|GetKeyState(VK_SHIFT)|GetKeyState(VK_MENU))&0x8000))
                handled=cp_key((unsigned)msg->wParam);
        } else if (msg->message==WM_RBUTTONDOWN) {
            if (draft.open) {
                handled=coop_action(CP_CANCEL);draft.release=2;
            }
        } else {
            unsigned hit=cp_mouse(&f,GetAncestor(msg->hwnd,GA_ROOT));
            draft.mouse_mode=1;
            if (draft.open) cp_hover(hit);
            if (hit) handled=coop_action(hit);
            else if (draft.open) {
                handled=1;
                if (draft.open==1 && !cp_inside(f.mx,f.my,CP_LEFT,CP_TOP,CP_WIDTH,CP_MENU_ROWS*CP_STEP+2*CP_MARGIN)) cp_close();
            }
            if (handled && before) draft.release=2;
            draft.button=handled;
        }
    }
    if (before && !draft.open && handled) draft.release=2;
    ReleaseSRWLockExclusive(&coop_lock);
    return handled;
}
/* Reborn's mapped gamepad bits, after trigger/dead-zone normalization. */
static int cp_pad_input(unsigned connected,unsigned neutral,const MpSample pads[4]) {
    unsigned bits=0,pressed=0;
    for (unsigned i=0;i<4;i++) if ((connected&(1u<<i)) && pads[i].buttons) {
        pressed|=1u<<i; bits|=pads[i].buttons;
    }
    unsigned mode=cp_context();
    unsigned fresh=bits&~draft.held;
    draft.held=bits;
    if (mode==CP_AI || (mode==CP_FORM && !coop_fresh())) return 0;
    if (draft.native_popup) return 0;
    if (draft.open==2 && coop.detecting) {
        if (coop.released && pressed && !(pressed&(pressed-1))) {
            for (unsigned i=0;i<4;i++) if (pressed==(1u<<i)) cp_swap(draft.row,i);
            coop.detecting=0;
            coop.drain=pressed;
        }
        coop.released=connected && !pressed;
        return 1;
    }
    if (!draft.open) {
        if (mode==CP_OPTIONS && (fresh&0x100)) coop_action(CP_SETUP);
        else if (mode==CP_FORM && (fresh&0x8000)) cp_key(VK_F10);
        else return 0;
    } else if (fresh) {
        if (fresh&0x200) cp_key(VK_ESCAPE);
        else if (fresh&0x400) cp_key(VK_RETURN);
        else if (fresh&0x100) cp_key('Y');
        else if (fresh&4) cp_key(VK_UP);
        else if (fresh&16) cp_key(VK_DOWN);
        else if (fresh&32) cp_key(VK_LEFT);
        else if (fresh&8) cp_key(VK_RIGHT);
    }
    if (!draft.open) coop.drain=pressed&~neutral;
    return 1;
}

static int cp_position(void *list,unsigned hash,int row,int *x,int *y) {
    if (!list || (uint8_t*)list==mm_base+0xc98880 || !mm_readable(list,0x40)) return 0;
    uint8_t *img=((uint8_t *(*)(void *,unsigned,int))COOP_ENGINE(0x2661c0))(list,hash,row);
    if (!img || img==mm_base+0xc98880 || !mm_readable(img,0x200) || !rv_ptr(img+0x40)) return 0;
    const float *pos=((const float *(*)(void *,unsigned))COOP_ENGINE(0xc7230))(img,0);
    if (!pos || !(pos[0]>0 && pos[0]<1920 && pos[1]>0 && pos[1]<1080)) return 0;
    *x=(int)(pos[0]+.5f);*y=(int)(pos[1]+.5f);
    return 1;
}
/* With a picker open, keep drawing the parent at its current selection.
 * Block its mouse polling and input only. Never intercept teardown. */
static int cp_hold_parent(unsigned event,const void *board) {
    if (event!=4 && event!=13 && event!=15 && event!=16 && event!=17 && event!=25) return 0;
    AcquireSRWLockExclusive(&coop_lock);
    int modal=!draft.native_popup && (draft.open || draft.release) && (board ?
        (board==draft.board && (draft.release || coop_fresh()) && cp_context()==CP_FORM) :
        (cp_context()==CP_OPTIONS));
    if (modal && event==4) {
        if (draft.release) --draft.release;
        if (board) draft.view.tick=GetTickCount();
        else draft.options_tick=GetTickCount();
    }
    ReleaseSRWLockExclusive(&coop_lock);
    return modal;
}
/* The Controls menu has space for thirteen native 32-byte records. Keep
 * all eight original action IDs, value pointers, and localized text IDs.
 * Only the copy of Assign Buttons gets a private marker in an unused field. */
enum { CP_ROW_TAG=0x43504d50 };
static int cp_stacked(const uint8_t *m) {
    return vs_u32(m+0x238)==3 && vs_u32(m+0x8a0)==9 && vs_u32(m+0x72c)==CP_ROW_TAG;
}
static uintptr_t cp_option_count(void *list,unsigned count,uint8_t *m) {
    static const unsigned ids[]={6299,6308,6202,6242,6203,6204,6339,6333};
    int match=count==8 && vs_u32(m+0x238)==3 && vs_u32(m+0x8a0)==8;
    for (unsigned i=0;match && i<8;i++)
        match=vs_u32(m+0x700+i*32)==i && vs_u32(m+0x704+i*32)==ids[i];
    if (match) {
        memmove(m+0x740,m+0x720,7*32);
        memcpy(m+0x720,m+0x700,32);
        unsigned tag=CP_ROW_TAG;
        memcpy(m+0x72c,&tag,4);
        count=9;
        memcpy(m+0x8a0,&count,4);
    }
    return ((uintptr_t (*)(void *,unsigned))COOP_ENGINE(0x280320))(list,count);
}
static uintptr_t cp_option_click(uint8_t *menu,unsigned tab,unsigned row) {
    if(tab==3 && row==1 && cp_stacked(menu)) {
        AcquireSRWLockExclusive(&coop_lock);
        draft.options_tick=GetTickCount();
        if (!draft.open) {
            draft.mouse_mode=vs_u16(mm_base+0xce1a38)==2;
            coop_action(CP_SETUP);
        }
        ReleaseSRWLockExclusive(&coop_lock);
        return 0;
    }
    return ((uintptr_t (*)(void *,unsigned,unsigned))COOP_ENGINE(0x3043f0))(menu,tab,row);
}
static uintptr_t cp_option_apply(uint8_t *menu,int row) {
    /* Native live preview for mouse sensitivity, cursor and icon uses
     * original row numbers rather than the row's value pointer. */
    if (cp_stacked(menu) && row>1 && row<9) --row;
    return ((uintptr_t (*)(void *,int))COOP_ENGINE(0x304ce0))(menu,row);
}
static uintptr_t cp_option_help(uint8_t *menu,unsigned mode,const char *msg,int id,uint8_t flag) {
    if (cp_stacked(menu) &&
        ((int (*)(void *))COOP_ENGINE(0x27e9b0))(rv_ptr(menu+0x510))==1)
        msg="Choose which controller each player uses in battle.";
    return ((uintptr_t (*)(void *,unsigned,const char *,int,uint8_t))COOP_ENGINE(0x2ea9e0))(menu,mode,msg,id,flag);
}
static uintptr_t cp_options_event(uint8_t *menu,uint8_t *e) {
    unsigned event=vs_u32(e);
    if (cp_hold_parent(event,NULL)) return 0;
    uintptr_t result=cp_native_options(menu,e);
    if (event!=4 && event!=7) return result;
    int controls=event==4 && cp_stacked(menu) && !vs_u32(menu+0x240) && !menu[0x244] &&
        !menu[0x24a] && !menu[0x24b];
    if (controls) coop_hud_skip(10,"Co-op: native ninth Controls row active.\r\n");
    AcquireSRWLockExclusive(&coop_lock);
    if (controls) draft.options_tick=GetTickCount();
    else if (draft.options_tick) {draft.options_tick=0;cp_close();}
    ReleaseSRWLockExclusive(&coop_lock);
    return result;
}
static const char *cp_caption(unsigned id,const char *old) {
    if (!old || !mm_readable(old,16) || _strnicmp(old,"Restore Default",15)) return old;
    switch(id) {
        case 6308:return "Reset Gamepad Buttons";
        case 6242:return "Reset Key Bindings";
        case 6333:return "Reset Mouse Settings";
        default:return old;
    }
}
static void cp_label_hook(void *node,const char *old,const uint8_t *row,uint8_t apply) {
    const char *label=vs_u32(row+12)==CP_ROW_TAG ? "Assign Controllers" : cp_caption(vs_u32(row+4),old);
    ((void (*)(void *,const char *,uint8_t,uint8_t))COOP_ENGINE(0x2634f0))(node,label,1,apply);
}
/* 5176af builds the mode-14 AI command panel. Its first vector contains
 * one heading per row. The remaining vectors contain the row commands.
 * 4d6450 copies both into the panel, so the caller keeps its own storage
 * and frees only the original vectors. Texture refs and strings persist. */
typedef struct {void *first,*end,*capacity;} CpAiVector;
_Static_assert(sizeof(CpAiVector)==24,"Steam command vector layout");
typedef uintptr_t (*CpAiBuild)(uint8_t *,CpAiVector *,int,int);
typedef uint8_t (*CpAiSelect)(uint8_t *,uint8_t *,unsigned);
static CoopTexture cp_ai_art[9];
static int cp_ai_installed;
static const uint8_t *const cp_ai_images[]={
    coop_icons[5],coop_icons[6],coop_icons[7],coop_icons[8],coop_icons[9],
    coop_icons[10],coop_icons[11],coop_icons[12],coop_icons[13]
};
static CpAiVector cp_ai_view(void *first,size_t n) {
    uint8_t *end=(uint8_t *)first+n;
    return (CpAiVector){first,end,end};
}
static unsigned cp_ai_count(const void *first,const void *end,unsigned step,unsigned limit) {
    uintptr_t bytes=(uintptr_t)end-(uintptr_t)first;
    if (!first || !bytes || bytes>step*limit || bytes%step || !mm_readable(first,bytes)) return 0;
    return (unsigned)(bytes/step);
}
static int cp_ai_manual(const uint8_t *items,const void *end) {
    unsigned n=cp_ai_count(items,end,128,8);
    return n && vs_u16(items+0x50)==609 && !vs_u16(items+0x6c) && items[0x6e];
}
static int cp_ai_slot(uint8_t *r,unsigned slot,unsigned owner) {
    static const char *const labels[]={"Player Control","Player 1","Player 2","Player 3","Player 4"};
    static const char *const help[]={
        "Choose the player who will control this unit.",
        "Give control of this unit to Player 1.",
        "Give control of this unit to Player 2.",
        "Give control of this unit to Player 3.",
        "Give control of this unit to Player 4."};
    unsigned i=slot && slot==owner?slot+4:slot;
    CoopTexture *tex=coop_load_image(&cp_ai_art[i],cp_ai_images[i]);
    if (!tex) return 0;
    uint8_t *ref=tex->ref;
    memset(r,0,128);
    memcpy(r+0x40,&ref,8);memcpy(r+0x48,&labels[slot],8);
    memset(r+0x50,0xff,6);memcpy(r+0x60,&help[slot],8);
    /* All four choices represent Manual, never an AI profile number.
     * Identify a player by our private texture ref and column. */
    r[0x6c]=slot?0:14;r[0x6e]=r[0x7c]=1;
    memset(r+0x70,0xff,2);memset(r+0x74,0xff,4);
    return 1;
}
static unsigned cp_ai_player(const uint8_t *item) {
    uint8_t *ref=rv_ptr(item+0x40);
    if (ref) for (unsigned i=1;i<=4;i++)
        if (ref==cp_ai_art[i].ref || ref==cp_ai_art[i+4].ref) return i;
    return 0;
}
/* Shared command routines must leave every other menu untouched. */
static unsigned cp_ai_rows(uint8_t *menu,uint8_t **players,uint8_t **manual) {
    if (!menu || rv_ptr(menu)!=mm_base+0x69b168 || vs_u32(menu+0x19f8)!=14 ||
        vs_u32(menu+0x19fc)!=14) return 0;
    uint8_t *g=rv_ptr(menu+0x2a0);
    if (cp_ai_count(g,rv_ptr(menu+0x2a8),64,2)!=2) return 0;
    uint8_t *p=rv_ptr(g+0x28),*m=rv_ptr(g+0x68);
    unsigned n=cp_ai_count(p,rv_ptr(g+0x30),128,4);
    if (!n || !cp_ai_manual(m,rv_ptr(g+0x70))) return 0;
    unsigned last=0;
    for (unsigned i=0;i<n;i++) {
        unsigned player=cp_ai_player(p+128*i);
        if (player<=last) return 0;
        last=player;
    }
    if (players) *players=p;
    if (manual) *manual=m;
    return n;
}
/* Keep the initial keyboard/gamepad focus on the original AI row.
 * Reborn's vertical navigator now sees two groups and handles Up/Down. */
static uintptr_t cp_ai_start(void *nav,int index,uint8_t repaint,uint8_t *menu) {
    if (!index && cp_ai_rows(menu,NULL,NULL) && nav==rv_ptr(menu+0x268)) {
        index=1;
        coop_hud_skip(13,"Co-op: AI row focused by Reborn. Up selects player controls.\r\n");
    }
    return ((uintptr_t (*)(void *,int,uint8_t))COOP_ENGINE(0x27fc70))(nav,index,repaint);
}
static unsigned cp_ai_target(uint8_t *menu) {
    uint8_t *b=rv_ptr(mm_base+0xd6ad30),*u=rv_ptr(menu+0x4c0);
    if (coop.disabled || !coop.stage || coop.stage!=coop_stage() || !b || !mm_readable(b,0x2e50) || b[0x2e4e] ||
        !rv_actual(rv_units(b),u)) return 0;
    if (coop.versus) return coop_same_army(b,u) && coop_vs_player(u)?coop_team(u):0;
    if (!coop_assignable(u+VS_CHARACTER)) return 0;
    uint64_t id=coop_key(u);
    for (unsigned i=0;i<MP_SQUARES;i++)
        if (coop.seats[i].actor==id && coop.seats[i].owner) return i+1;
    return 0;
}
static void cp_ai_clear(void) {
    draft.ai_menu=NULL;
    draft.ai_tick=draft.ai_square=draft.ai_pick=draft.ai_side=draft.ai_owner=0;
}
static uintptr_t cp_ai_build(uint8_t *menu,CpAiVector *src,int x,int y) {
    CpAiBuild build=(CpAiBuild)COOP_ENGINE(0x4d8460);
    if (!cp_ai_installed || !coop_stage() || rv_ptr(menu)!=mm_base+0x69b168 ||
        vs_u32(menu+0x19f8)!=14) return build(menu,src,x,y);
    AcquireSRWLockExclusive(&coop_lock);
    cp_ai_clear();
    coop.transfer.key=0;
    unsigned target=cp_ai_target(menu),side=coop.versus?target:0;
    unsigned mask=side?coop_mask(side):(1u<<coop.players)-1;
    unsigned square=side?0:target,n=cp_size(mask);
    uint8_t *fighter=rv_ptr(menu+0x4c0);
    unsigned owner=side?coop_vs_player(fighter):(square?coop.seats[square-1].owner:0);
    uint64_t id=target?coop_key(fighter):0;
    ReleaseSRWLockExclusive(&coop_lock);
    if (!target || (!side && n<2) || n>4) return build(menu,src,x,y);

    CpAiVector *v=src->first;
    if (cp_ai_count(v,src->end,sizeof *v,2)!=2 ||
        cp_ai_count(v[0].first,v[0].end,128,1)!=1 ||
        vs_u16((uint8_t *)v[0].first+0x50)!=606 ||
        vs_u16((uint8_t *)v[0].first+0x6c)!=14 ||
        !cp_ai_manual(v[1].first,v[1].end)) {
        coop_hud_skip(12,"Co-op: unrecognized AI command list. Keeping original panel.\r\n");
        return build(menu,src,x,y);
    }
    _Alignas(16) uint8_t headings[256],players[4*128];
    if (!cp_ai_slot(headings,0,owner)) return build(menu,src,x,y);
    memcpy(headings+128,v[0].first,128);
    /* The selected controller is the unit's assigned player, including
     * while the AI has orders. Manual can return it to that same pad. */
    for (unsigned i=0;i<n;i++)
        if (!cp_ai_slot(players+128*i,cp_nth(mask,i),owner)) return build(menu,src,x,y);
    CpAiVector rows[]={cp_ai_view(headings,sizeof headings),cp_ai_view(players,128*n),v[1]};
    CpAiVector panel=cp_ai_view(rows,sizeof rows);
    /* Mode dispatch is indexed by group. Leave every original choice,
     * including any AI Plus additions, in its original order. */
    memcpy(menu+0x19fc,menu+0x19f8,4);
    /* The parent supplies its AI button's top left. Keep that row under
     * the pointer on open, leaving room above for the native tooltip. */
    uintptr_t result=build(menu,&panel,x,y>=160?y-64:y);
    if (cp_ai_rows(menu,NULL,NULL)!=n) {
        mm_log("Co-op: command panel did not retain both native rows.\r\n");
        return result;
    }
    AcquireSRWLockExclusive(&coop_lock);
    draft.ai_menu=menu;draft.ai_square=square;draft.ai_side=side;draft.ai_owner=owner;draft.ai_id=id;
    draft.ai_actor=side?coop.opposition.key:0;
    /* Selecting a player clears the shortcut context before the parent
     * receives Manual. Keep disconnect cover separate from that context. */
    uint8_t *battle=rv_ptr(mm_base+0xd6ad30);
    if (battle && mm_readable(battle,0x50)) coop.wait_actor=rv_ptr(battle+0x48);
    ReleaseSRWLockExclusive(&coop_lock);
    char line[128];
    snprintf(line,sizeof line,"Co-op: native command panel, square %u P%u, %u players over %u AI commands.\r\n",
        square,owner,n,cp_ai_count(v[1].first,v[1].end,128,8));
    mm_log(line);
    return result;
}
static unsigned cp_ai_bound(uint8_t *menu) {
    if (menu!=draft.ai_menu || !coop_stage() || (draft.ai_side && draft.ai_actor!=coop.opposition.key)) return 0;
    unsigned target=cp_ai_target(menu);
    if (!target || target!=(coop.versus?draft.ai_side:draft.ai_square)) return 0;
    return coop_key(rv_ptr(menu+0x4c0))==draft.ai_id?target:0;
}
static uint8_t cp_ai_confirm(uint8_t *menu,uint8_t *item,unsigned group) {
    CpAiSelect select=(CpAiSelect)COOP_ENGINE(0x5157f0);
    unsigned pick=group || !item ? 0:cp_ai_player(item);
    if (!pick) {
        if (menu && vs_u32(menu+0x19f8)==14) {
            AcquireSRWLockShared(&coop_lock);
            int reject=coop.versus && coop.match && !cp_ai_target(menu);
            ReleaseSRWLockShared(&coop_lock);
            if (reject) return 0;
        }
        return select(menu,item,group);
    }
    uint8_t *players=NULL,*manual=NULL;
    unsigned n=cp_ai_rows(menu,&players,&manual);
    unsigned col=0;
    while (col<n && item!=players+128*col) col++;
    if (col==n || !item[0x6e] || !menu[0x310] ||
        !menu[0x2f4] || menu[0x2f2]!=2) return 0;
    AcquireSRWLockExclusive(&coop_lock);
    unsigned square=cp_ai_bound(menu);
    uint64_t id=draft.ai_id;
    unsigned side=draft.ai_side;
    unsigned mask=side?coop_mask(side):(1u<<coop.players)-1;
    if (!square || n!=cp_size(mask) || pick!=cp_nth(mask,col)) {
        ReleaseSRWLockExclusive(&coop_lock);
        return 0;
    }
    if (side) {
        coop.transfer.key=id;
        coop.transfer.player=pick;
    }
    cp_ai_clear();
    ReleaseSRWLockExclusive(&coop_lock);
    /* The mode-14 callback returns zero even on success. Native dispatch
     * owns close, sound and the Manual command. Don't hold coop_lock
     * through any callbacks or substitute P2-P4 as AI profiles. */
    uint8_t result=select(menu,manual,1);
    if (side) return result; /* Apply only when Reborn commits Manual. */
    unsigned index=square-1;
    AcquireSRWLockExclusive(&coop_lock);
    if (!coop.disabled && coop.stage && coop.stage==coop_stage() &&
        coop.seats[index].actor==id && pick<=coop.players) {
        coop.manual[index]=coop.seats[index].owner=(enum MpOwner)pick;
        if (coop.square==square) {
            coop.gate=(MpGate){0};coop.result=MP_PASS;coop.missing_since=0;
        }
        coop_dirty();
        char line[96];
        snprintf(line,sizeof line,"Co-op: Manual confirmed for square %u, assigned to P%u.\r\n",square,pick);
        mm_log(line);
    }
    ReleaseSRWLockExclusive(&coop_lock);
    return result;
}
static uintptr_t cp_command_event(uint8_t *menu,uint8_t *e) {
    unsigned event=vs_u32(e);
    uintptr_t result=cp_native_command(menu,e);
    if (event!=4 && event!=7) return result;
    int active=event==4 && menu[0x310] && menu[0x2f4] && menu[0x2f2]<=2;
    unsigned n=active?cp_ai_rows(menu,NULL,NULL):0;
    AcquireSRWLockExclusive(&coop_lock);
    if (draft.ai_menu!=menu || !n || !cp_ai_bound(menu)) {
        if (draft.ai_menu==menu) cp_ai_clear();
        ReleaseSRWLockExclusive(&coop_lock);
        return result;
    }
    unsigned pick=cp_recent(draft.ai_tick)?draft.ai_pick:0;
    unsigned mask=draft.ai_side?coop_mask(draft.ai_side):(1u<<coop.players)-1;
    if (n!=cp_size(mask) || !cp_member(mask,pick))
        draft.ai_pick=pick=0;
    unsigned column=pick?cp_size(mask&((1u<<(pick-1))-1)):0;
    draft.ai_tick=GetTickCount();
    if (menu[0x2f2]!=2) pick=0;
    if (pick) draft.ai_pick=0;
    ReleaseSRWLockExclusive(&coop_lock);
    /* Number shortcuts use exactly the same selectable player commands
     * as the mouse and mapped keyboard/gamepad navigation. */
    typedef uint8_t (*Confirm)(uint8_t *,int,unsigned,uint8_t);
    if (pick && !((Confirm)COOP_ENGINE(0x4d81e0))(menu,(int)column,0,1))
        mm_log("Co-op: player command declined. Assignment unchanged.\r\n");
    return result;
}
static int cp_install_menu(unsigned site,unsigned expected,CoopMenuEvent *orig,CoopMenuEvent hook) {
    memcpy(orig,mm_base+site,sizeof *orig);
    return (void *)*orig==mm_base+expected && mm_write(mm_base+site,&hook,sizeof hook);
}
static int cp_install_ai(void) {
    if (rv_ptr(mm_base+0x69b1b0)!=mm_base+0x5157f0 ||
        mm_base[0x4d5746]!=0xe8 || 0x4d574b+vs_u32(mm_base+0x4d5747)!=0x4d81e0 ||
        !cp_install_menu(0x69b180,0x4d5650,&cp_native_command,cp_command_event)) return 0;
    CpAiSelect hook=cp_ai_confirm;
    if (!mm_write(mm_base+0x69b1b0,&hook,sizeof hook)) {
        mm_write(mm_base+0x69b180,&cp_native_command,sizeof cp_native_command);
        return 0;
    }
    cp_ai_installed=1;
    return 1;
}
