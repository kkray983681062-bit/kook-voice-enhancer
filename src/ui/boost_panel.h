#ifndef KOOK_BOOST_PANEL_H
#define KOOK_BOOST_PANEL_H
#include <windows.h>

enum { ID_BOOST=141, ID_CHANNEL_CAP, ID_SCAN_BOOST };
enum { KB_PAGE_UNKNOWN, KB_DISCOVER, KB_HOME, KB_SERVER, KB_CHANGED };
enum { KB_NO_SIGNAL, KB_HEADER_BADGE, KB_LABEL };
typedef struct {
    HWND hwnd;
    DWORD pid, thread;
    FILETIME created;
    int hidden, minimized;
    int windows, candidates, queried, conflict;
    int page, signal;
} KBoostReading;

int kboost_read(KBoostReading *reading);
int kboost_current(const KBoostReading *reading);
void kb_start(HWND parent, HWND selector, HWND cap_edit);
void kb_poll(void);
void kb_stop(void);
void kb_reset(void);
void kb_pick(void);
int kb_confirm(int request);
void kb_draw(HDC dc, int dpi, HFONT small, HFONT normal, int request, int current);

#endif
