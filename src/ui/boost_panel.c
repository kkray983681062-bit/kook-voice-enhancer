#define WIN32_LEAN_AND_MEAN
#include "boost_panel.h"
#include "limit.h"
#include <stdio.h>
#include <stdlib.h>

enum { SCAN_INTERVAL=2200, SCAN_TIMEOUT=5000, READING_LIFETIME=6000 };
enum { UNKNOWN, CONFLICT, EXPIRED, MULTIPLE, NO_SERVER };
static struct {
    HWND parent, selector, channel;
    HANDLE scan;
    ULONGLONG next_scan, started, expires;
    KBoostReading active, pending;
    int level, manual, discard, completed, reason;
} bar;

/* Only one worker writes pending. Consume it after the thread is signaled. */
static DWORD WINAPI scan_worker(void *pending) {
    int level=kboost_read((KBoostReading *)pending);
    return level>=0 && level<=6 ? (DWORD)(level+1) : 0;
}

static const wchar_t *unknown_reason(void) {
    if(!bar.completed)return L"检测中";
    if(bar.reason==CONFLICT)return L"等级冲突";
    if(bar.reason==NO_SERVER)return L"未选服务器";
    if(bar.reason==MULTIPLE)return L"多个窗口";
    if(bar.reason==EXPIRED)return L"已失效";
    return L"未识别";
}

static const wchar_t *unknown_message(void) {
    if(!bar.completed)return L"正在检测服务器助力";
    if(bar.reason==CONFLICT)return L"助力等级冲突";
    if(bar.reason==NO_SERVER)return L"KOOK 未选服务器";
    if(bar.reason==MULTIPLE)return L"检测到多个 KOOK 窗口";
    if(bar.reason==EXPIRED)return L"助力读数已失效";
    return L"未识别服务器助力";
}

static void set_level(int value) {
    bar.level=value;
    wchar_t text[48];
    if(value<0)swprintf_s(text,48,L"自动 · %ls  ▾",unknown_reason());
    else swprintf_s(text,48,L"%ls · Lv%d  ▾",bar.manual?L"手选":L"自动",value);
    SetWindowTextW(bar.selector,text);
    InvalidateRect(bar.parent,NULL,FALSE);
}

static void expire(void) {
    bar.completed=1;
    bar.reason=EXPIRED;
    bar.next_scan=0;
    set_level(-1);
}

void kb_poll(void) {
    ULONGLONG now=GetTickCount64();
    if(bar.scan && WaitForSingleObject(bar.scan,0)==WAIT_OBJECT_0) {
        DWORD code=0;
        if(!GetExitCodeThread(bar.scan,&code))code=0;
        CloseHandle(bar.scan);
        bar.scan=NULL;
        if(!bar.manual && !bar.discard) {
            int stale=now-bar.started>=SCAN_TIMEOUT;
            int result=code>=1 && code<=7 && !stale && kboost_current(&bar.pending) ? (int)code-1 : -1;
            bar.completed=1;
            bar.reason=bar.pending.windows>1 ? MULTIPLE : bar.pending.conflict ? CONFLICT :
                       !stale && (bar.pending.page==KB_DISCOVER || bar.pending.page==KB_HOME) ? NO_SERVER :
                       stale || bar.pending.page==KB_CHANGED || (result<0 && bar.level>=0) ? EXPIRED : UNKNOWN;
            bar.active=bar.pending;
            bar.expires=bar.started+READING_LIFETIME;
            bar.next_scan=now+SCAN_INTERVAL;
            set_level(result);
        }
        bar.discard=0;
    }
    if(bar.manual)return;
    if(bar.level>=0 && (now>=bar.expires || !kboost_current(&bar.active)))expire();
    if(bar.scan && now-bar.started>=SCAN_TIMEOUT && (!bar.completed || bar.level>=0))expire();
    if(!bar.scan && now>=bar.next_scan) {
        bar.started=now;
        bar.scan=CreateThread(NULL,0,scan_worker,&bar.pending,0,NULL);
        if(!bar.scan) {
            expire();
            bar.next_scan=now+5000;
        }
    }
}

void kb_reset(void) {
    bar.manual=0;
    bar.next_scan=0;
    bar.completed=0;
    bar.discard=bar.scan!=NULL;
    set_level(-1);
    kb_poll();
}

void kb_start(HWND parent,HWND selector,HWND cap_edit) {
    bar.parent=parent;
    bar.selector=selector;
    bar.channel=cap_edit;
    kb_reset();
}

void kb_stop(void) {
    if(bar.scan)CloseHandle(bar.scan);
    bar.scan=NULL;
}

static int channel_cap(void) {
    wchar_t text[16];
    if(!GetWindowTextW(bar.channel,text,16))return 0;
    if(wcsspn(text,L"0123456789")!=wcslen(text))return -1;
    int n=_wtoi(text);
    return klimit_valid_kbps(n)?n:-1;
}

static void pick_level(int level) {
    if(level<0) {kb_reset();return;}
    bar.manual=1;
    bar.discard=bar.scan!=NULL;
    set_level(level);
}

void kb_pick(void) {
    HMENU menu=CreatePopupMenu();
    if(!menu)return;
    AppendMenuW(menu,MF_STRING|(!bar.manual?MF_CHECKED:0),1,L"自动检测选中服务器（含后台）");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    for(int i=0;i<=6;i++) {
        wchar_t row[64];
        swprintf_s(row,64,L"手选 Lv%d\t官方参考 %d kbps",i,klimit_max(i));
        AppendMenuW(menu,MF_STRING|(bar.manual && bar.level==i?MF_CHECKED:0),(UINT_PTR)i+2,row);
    }
    RECT r;GetWindowRect(bar.selector,&r);
    int selected=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_LEFTALIGN,r.left,r.bottom,0,bar.parent,NULL);
    DestroyMenu(menu);
    if(selected>=1 && selected<=8)pick_level(selected-2);
}

/* A server can change between timer ticks. Recheck automatic limits before
   sending, with a bounded wait. Service only sent messages needed by UIA. */
static void verify_for_apply(void) {
    if(bar.manual)return;
    if(bar.level<0) {
        kb_poll();
        if(bar.level<0)return;
    }
    /* A completed-but-unconsumed timer scan may predate a server switch.
       Drain it and require a scan started after this request. */
    bar.discard=bar.scan!=NULL;
    bar.next_scan=0;
    kb_poll();
    ULONGLONG until=GetTickCount64()+1000;
    while(bar.scan && bar.level>=0) {
        ULONGLONG now=GetTickCount64();
        if(now>=until)break;
        DWORD wait=MsgWaitForMultipleObjects(1,&bar.scan,FALSE,(DWORD)(until-now),QS_SENDMESSAGE);
        if(wait==WAIT_OBJECT_0) {
            kb_poll();
            continue;
        }
        if(wait!=WAIT_OBJECT_0+1)break;
        MSG msg;
        PeekMessageW(&msg,NULL,0,0,PM_NOREMOVE);
    }
    if(bar.scan && !bar.manual && bar.level>=0) {
        bar.discard=1;
        expire();
    }
}

int kb_confirm(int request) {
    int channel=channel_cap();
    if(channel<0) {
        MessageBoxW(bar.parent,L"频道上限请填写 6–320 之间的整数，不清楚时留空。",L"请检查频道上限",MB_OK|MB_ICONINFORMATION);
        SetFocus(bar.channel);
        return 0;
    }
    verify_for_apply();
    int limit=klimit_recommend(bar.level,channel);
    if(!klimit_confirm(request,bar.level,channel))return 1;
    wchar_t prompt[260];
    if(!limit) {
        swprintf_s(prompt,260,L"%ls，暂无参考值。\n\n可取消后手选等级或填写频道上限。\n本机码率无法反映收听情况，请对方确认能否听到。\n\n仍要应用 %d kbps 吗？",
                  unknown_message(),request);
    } else {
        const wchar_t *source=channel && channel==limit ? L"手填频道上限" : bar.manual ? L"手选等级的官方音质上限" : L"选中服务器的官方音质上限";
        swprintf_s(prompt,260,L"请求 %d kbps，高于%ls %d kbps。\n\n%d kbps 仅作设置参考。请核对语音所在服务器，\n并请对方确认能否听到。\n\n仍要应用 %d kbps 吗？",
                  request,source,limit,limit,request);
    }
    if(MessageBoxW(bar.parent,prompt,limit?L"高于参考值":L"参考值未知",
                   MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return 0;
    /* Never authorize a lost or newly lower limit via an older prompt. */
    if(limit && bar.level>=0)verify_for_apply();
    else kb_poll();
    int updated=channel_cap();
    if(updated<0)return 0;
    int latest=klimit_recommend(bar.level,updated);
    return limit ? latest>=limit : !latest || request<=latest;
}

static void caption(HDC dc,int dpi,HFONT font,COLORREF color,int x,int y,int w,int h,const wchar_t *text) {
    RECT r={MulDiv(x,dpi,96),MulDiv(y,dpi,96),MulDiv(x+w,dpi,96),MulDiv(y+h,dpi,96)};
    SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,color);
    DrawTextW(dc,text,-1,&r,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
}

void kb_draw(HDC dc,int dpi,HFONT small,HFONT normal,int request,int current) {
    const COLORREF light=RGB(178,192,205),mint=RGB(136,215,189),amber=RGB(255,186,105);
    int channel=channel_cap();
    int limit=klimit_recommend(bar.level,channel);
    int too_high=klimit_warn(request,bar.level,channel);
    int active_high=klimit_warn(current,bar.level,channel);
    wchar_t line[128],cap[32];
    if(limit>0)swprintf_s(cap,32,L"%d kbps",limit);
    else wcscpy_s(cap,32,L"待确认");
    caption(dc,dpi,small,light,26,303,148,21,L"服务器助力");
    caption(dc,dpi,small,light,190,303,130,21,L"频道上限（选填）");
    caption(dc,dpi,small,light,336,303,107,21,channel>0 && channel==limit?L"手填上限":L"官方音质上限");
    caption(dc,dpi,normal,light,278,327,55,32,L"kbps");
    caption(dc,dpi,normal,limit?mint:amber,336,327,106,32,cap);
    COLORREF tone=light;
    if(channel<0) {
        wcscpy_s(line,128,L"频道上限请填 6–320 之间的整数，未知可留空。");
        tone=amber;
    } else if(bar.level<0) {
        tone=amber;
        if(!channel)swprintf_s(line,128,L"%ls，暂无参考值。应用前会提醒，可手选等级或重检。",unknown_message());
        else if(active_high || too_high)swprintf_s(line,128,L"%ls，%ls码率高于手填上限 %d kbps，请对方确认能否听到。",
                                                    unknown_message(),active_high?L"当前":L"请求",limit);
        else swprintf_s(line,128,L"%ls，暂按手填的频道上限。换频道后请核对。",unknown_message());
    } else if(active_high) {
        swprintf_s(line,128,L"当前配置 %d kbps 高于参考值 %d kbps。请核对语音所在服，并请对方确认能否听到。",current,limit);
        tone=amber;
    } else if(too_high) {
        swprintf_s(line,128,L"请求 %d kbps 高于参考值 %d kbps。请核对语音所在服，并请对方确认能否听到。",request,limit);
        tone=amber;
    } else if(channel) {
        swprintf_s(line,128,L"官方音质上限 %d kbps，与手填值取较低者。换频道后请核对手填值。",klimit_max(bar.level));
    } else {
        wcscpy_s(line,128,bar.manual?L"按手选等级显示官方音质上限。频道设置可能更低，换服后请重选。":
                                     L"等级来自 KOOK 选中的服务器，请核对是否与语音所在服务器一致。");
    }
    caption(dc,dpi,small,tone,26,363,508,26,line);
}
