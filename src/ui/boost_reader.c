#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define COBJMACROS
#include <windows.h>
#include <oleauto.h>
#include <initguid.h>
#include <uiautomationclient.h>
#include <wchar.h>
#include "limit.h"
#include "boost_panel.h"

#define KB_DROP(p) do { if (p) (p)->lpVtbl->Release(p); } while (0)
enum { KB_ERROR = -1, KB_SKIP = -2, KB_MAX_ITEMS = 32 };
enum { KB_TAG = 1, KB_HEADER = 2, KB_INFO = 4, KB_DIALOG = 8, KB_BOOST_DIALOG = 16 };

typedef struct {
    KBoostReading *source;
    RECT frame, normal;
    int dpi, background, level, trusted, inspected;
    ULONGLONG deadline;
    IUIAutomation2 *ui;
    IUIAutomationElement *root;
    IUIAutomationTreeWalker *walker;
} BoostReader;

/* Minimized Chromium windows can have a zero client area and UIA rectangle.
   Keep the icon's origin as well as the placement of the restored window. */
static BOOL CALLBACK find_kook(HWND h, LPARAM arg)
{
    BoostReader *r = (BoostReader *)arg;
    KBoostReading *s = r->source;
    wchar_t buf[32768];
    DWORD pid = 0, size = ARRAYSIZE(buf);
    RECT frame, normal, client;
    if (GetWindow(h, GW_OWNER) || (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) ||
        !GetClassNameW(h, buf, 64) || wcscmp(buf, L"Chrome_WidgetWin_1") ||
        !GetWindowRect(h, &frame)) return TRUE;
    int minimized = !!IsIconic(h);
    normal = frame;
    if (minimized) {
        WINDOWPLACEMENT wp = {.length = sizeof(wp)};
        if (!GetWindowPlacement(h, &wp)) return TRUE;
        normal = wp.rcNormalPosition;
        int width = normal.right - normal.left, height = normal.bottom - normal.top;
        if (width < 640 || height < 400) return TRUE;
        frame.right = frame.left + width;
        frame.bottom = frame.top + height;
    } else if (!GetClientRect(h, &client) || client.right < 640 || client.bottom < 400)
        return TRUE;

    DWORD thread = GetWindowThreadProcessId(h, &pid);
    if (!thread) return TRUE;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return TRUE;
    FILETIME created, exit_time, kernel, user;
    BOOL ok = QueryFullProcessImageNameW(process, 0, buf, &size) &&
              GetProcessTimes(process, &created, &exit_time, &kernel, &user);
    CloseHandle(process);
    const wchar_t *base = ok ? wcsrchr(buf, L'\\') : NULL;
    if (!base || _wcsicmp(base + 1, L"KOOK.exe")) return TRUE;
    if (++s->windows != 1) return TRUE;
    s->hwnd = h;
    s->pid = pid;
    s->thread = thread;
    s->created = created;
    s->hidden = !IsWindowVisible(h);
    s->minimized = minimized;
    r->frame = frame;
    r->normal = normal;
    r->dpi = (int)GetDpiForWindow(h);
    r->background = minimized || s->hidden || !MonitorFromWindow(h, MONITOR_DEFAULTTONULL);
    return TRUE;
}

int kboost_current(const KBoostReading *s)
{
    DWORD pid = 0;
    return s->windows == 1 && s->hwnd && GetWindowThreadProcessId(s->hwnd, &pid) == s->thread &&
           pid == s->pid && (!IsWindowVisible(s->hwnd)) == s->hidden &&
           (!!IsIconic(s->hwnd)) == s->minimized;
}

static int same_window(const KBoostReading *s)
{
    KBoostReading check = {0};
    BoostReader r = {.source = &check};
    return EnumWindows(find_kook, (LPARAM)&r) && check.windows == 1 &&
           check.hwnd == s->hwnd && check.pid == s->pid && check.thread == s->thread &&
           CompareFileTime(&check.created, &s->created) == 0 &&
           check.hidden == s->hidden && check.minimized == s->minimized;
}

static const PROPERTYID label_props[] = {
    UIA_NamePropertyId, UIA_HelpTextPropertyId, UIA_FullDescriptionPropertyId,
    UIA_ItemStatusPropertyId, UIA_LegacyIAccessibleDescriptionPropertyId,
    UIA_LegacyIAccessibleHelpPropertyId
};

static BOOL contains(BoostReader *r, PROPERTYID id, const wchar_t *word,
                     IUIAutomationCondition **out)
{
    VARIANT v;
    VariantInit(&v);
    V_VT(&v) = VT_BSTR;
    V_BSTR(&v) = SysAllocString(word);
    if (!V_BSTR(&v)) return FALSE;
    /* MatchSubstring (2) is missing from some MinGW headers. */
    HRESULT hr = IUIAutomation2_CreatePropertyConditionEx(r->ui, id, v,
                       (enum PropertyConditionFlags)(2 | PropertyConditionFlags_IgnoreCase), out);
    VariantClear(&v);
    return hr == S_OK && *out;
}

/* Match two tokens in the SAME property. The provider filters the tree, never
   return all text (or all Lv numbers) for the application to search. */
static BOOL label_condition(BoostReader *r, PROPERTYID id, IUIAutomationCondition **out)
{
    IUIAutomationCondition *server = NULL, *boost = NULL, *level = NULL;
    IUIAutomationCondition *prefix = NULL, *full = NULL, *short_form = NULL;
    BOOL ok = contains(r, id, L"服务器", &server) && contains(r, id, L"助力", &boost) &&
        contains(r, id, L"等级", &level) &&
        IUIAutomation2_CreateOrCondition(r->ui, server, boost, &prefix) == S_OK && prefix &&
        IUIAutomation2_CreateAndCondition(r->ui, prefix, level, &full) == S_OK && full &&
        IUIAutomation2_CreateAndCondition(r->ui, server, boost, &short_form) == S_OK && short_form &&
        IUIAutomation2_CreateOrCondition(r->ui, full, short_form, out) == S_OK && *out;
    KB_DROP(short_form);
    KB_DROP(full);
    KB_DROP(prefix);
    KB_DROP(level);
    KB_DROP(boost);
    KB_DROP(server);
    return ok;
}

static BOOL find_candidates(BoostReader *r, IUIAutomationElement *root, enum TreeScope scope, int inside_tag,
                            IUIAutomationElementArray **out)
{
    IUIAutomationCondition *parts[ARRAYSIZE(label_props) * 2] = {0}, *any = NULL;
    int n = 0;
    BOOL ok = FALSE;
    for (size_t i = 0; i < ARRAYSIZE(label_props); ++i) {
        if (inside_tag) {
            if (!contains(r, label_props[i], L"Lv", &parts[n++]) ||
                !contains(r, label_props[i], L"级", &parts[n++])) goto done;
        } else if (!label_condition(r, label_props[i], &parts[n++])) goto done;
    }
    if (!inside_tag) {
        if (!contains(r, UIA_ClassNamePropertyId, L"guild-boost-current-level", &parts[n++]) ||
            !contains(r, UIA_AutomationIdPropertyId, L"guild-boost-current-level", &parts[n++]))
            goto done;
    }
    if (IUIAutomation2_CreateOrConditionFromNativeArray(r->ui, parts, n, &any) == S_OK && any)
        ok = IUIAutomationElement_FindAll(root, scope, any, out) == S_OK && *out;
done:
    KB_DROP(any);
    for (int i = 0; i < n; ++i) KB_DROP(parts[i]);
    return ok;
}

static int token(const wchar_t *classes, const wchar_t *word)
{
    size_t len = wcslen(word);
    for (const wchar_t *p = klimit_skip(classes); *p; p = klimit_skip(p)) {
        size_t n = wcscspn(p, L" \t\r\n\v\f\u00a0\u3000");
        if (n == len && !wcsncmp(p, word, n)) return 1;
        p += n;
    }
    return 0;
}

static int class_kind(BSTR s)
{
    static const wchar_t *const deny[] = {
        L"message", L"chat", L"member", L"private", L"profile", L"user-", L"personal",
        L"target", L"next-", L"compar", L"benefit", L"privilege", L"perk", L"reward",
        L"upgrade", L"goal", L"menu", L"input", L"tooltip", L"history", L"preview",
        L"guild-boost-level-list", L"guild-boost-level-item", L"self-guild-boost",
        L"guild-boost-tag", L"guild-list-boost-info", L"guild-boost-item",
        L"level-table", L"level-card", L"level-detail", L"nextlevel", L"level-next",
        L"hidden", L"inactive", L"stale", L"cached", L"leaving"
    };
    if (!s || !*s) return 0;
    if (SysStringLen(s) > 1024 || SysStringLen(s) != wcslen(s)) return KB_SKIP;
    _wcslwr_s(s, SysStringLen(s) + 1);
    for (size_t i = 0; i < ARRAYSIZE(deny); ++i)
        if (wcsstr(s, deny[i])) return KB_SKIP;
    int kind = 0;
    if (token(s, L"guild-boost-current-level")) kind |= KB_TAG;
    if (token(s, L"guild-header") || token(s, L"guild-display-bar") ||
        token(s, L"guild-title") || token(s, L"server-header")) kind |= KB_HEADER;
    if (token(s, L"guild-boost-guild-info")) kind |= KB_INFO;
    if (token(s, L"dialog-guild-boost")) kind |= KB_BOOST_DIALOG;
    return kind;
}

/* Limit inspection to structure until the process, root and header are known.
   Never ask ancestors for their accessible names, values or text ranges. */
static int node_kind(BoostReader *r, IUIAutomationElement *e, int parent)
{
    int pid;
    CONTROLTYPEID t;
    if (IUIAutomationElement_get_CurrentProcessId(e, &pid) != S_OK ||
        (DWORD)pid != r->source->pid ||
        IUIAutomationElement_get_CurrentControlType(e, &t) != S_OK) return KB_ERROR;
    if (t != UIA_TextControlTypeId && t != UIA_GroupControlTypeId &&
        t != UIA_CustomControlTypeId && t != UIA_ImageControlTypeId &&
        t != UIA_ButtonControlTypeId && !(parent && (t == UIA_PaneControlTypeId ||
        t == UIA_DocumentControlTypeId || t == UIA_WindowControlTypeId ||
        t == UIA_ToolBarControlTypeId))) return KB_SKIP;

    BSTR cls = NULL, id = NULL, role = NULL;
    int kind = KB_ERROR;
    if (IUIAutomationElement_get_CurrentClassName(e, &cls) == S_OK &&
        IUIAutomationElement_get_CurrentAutomationId(e, &id) == S_OK &&
        IUIAutomationElement_get_CurrentAriaRole(e, &role) == S_OK) {
        int a = class_kind(cls), b = class_kind(id);
        kind = a < 0 || b < 0 ? KB_SKIP : a | b;
        if (kind >= 0 && role) {
            if (!wcscmp(role, L"dialog")) kind |= KB_DIALOG;
            else if (!wcscmp(role, L"log") || !wcscmp(role, L"feed") ||
                     !wcscmp(role, L"article") || !wcscmp(role, L"row") ||
                     !wcscmp(role, L"listitem") || !wcscmp(role, L"table") ||
                     !wcscmp(role, L"grid") || !wcscmp(role, L"menu")) kind = KB_SKIP;
        }
    }
    SysFreeString(role);
    SysFreeString(id);
    SysFreeString(cls);
    return kind;
}

static int parent_context(BoostReader *r, IUIAutomationElement *e)
{
    int result = KB_ERROR, context = 0;
    IUIAutomationElement_AddRef(e);
    for (int depth = 0; depth < 32; ++depth) {
        IUIAutomationElement *parent = NULL;
        HRESULT hr = IUIAutomationTreeWalker_GetParentElement(r->walker, e, &parent);
        KB_DROP(e);
        e = parent;
        BOOL same = FALSE;
        if (hr != S_OK || !e ||
            IUIAutomation2_CompareElements(r->ui, e, r->root, &same) != S_OK) break;
        if (same) { result = context; break; }
        int kind = node_kind(r, e, 1);
        if (kind < 0) { result = kind; break; }
        context |= kind;
    }
    KB_DROP(e);
    return result;
}

static BOOL in_frame(RECT b, RECT f)
{
    return !IsRectEmpty(&b) && b.left >= f.left && b.top >= f.top &&
           b.right <= f.right && b.bottom <= f.bottom;
}

static BOOL in_header(RECT b, RECT f, int dpi)
{
    return in_frame(b, f) && b.left - f.left <= MulDiv(240, dpi, 96) &&
           b.right - f.left <= MulDiv(320, dpi, 96) &&
           b.bottom - f.top <= MulDiv(180, dpi, 96) &&
           b.right - f.left <= (f.right - f.left) / 2 &&
           b.bottom - f.top <= (f.bottom - f.top) / 3;
}

static BOOL read_items(BoostReader *r, IUIAutomationElement *root, enum TreeScope scope, int inside_tag);

static BOOL read_candidate(BoostReader *r, IUIAutomationElement *e, int inside_tag)
{
    int kind = node_kind(r, e, 0);
    if (kind < 0) return kind == KB_SKIP;
    RECT b;
    BOOL off;
    if (IUIAutomationElement_get_CurrentBoundingRectangle(e, &b) != S_OK ||
        IUIAutomationElement_get_CurrentIsOffscreen(e, &off) != S_OK) return FALSE;
    int empty = IsRectEmpty(&b);
    if (!r->background && (empty || (off && MonitorFromRect(&b, MONITOR_DEFAULTTONULL))))
        return TRUE;
    int parents = parent_context(r, e);
    if (parents < 0) return parents == KB_SKIP;
    int context = kind | parents;
    int info = context & (KB_INFO | KB_BOOST_DIALOG);
    if ((context & KB_DIALOG) && !info) return TRUE;
    if (inside_tag && !(parents & KB_TAG)) return TRUE;
    if (empty) {
        /* No location: only a structurally identified current guild area. */
        if (!(context & (KB_HEADER | KB_INFO))) return TRUE;
    } else if (info) {
        if (!in_frame(b, r->frame) && !in_frame(b, r->normal)) return TRUE;
    } else if (!in_header(b, r->frame, r->dpi) &&
               !(r->source->minimized && in_header(b, r->normal, r->dpi))) return TRUE;

    int tag = !!(context & KB_TAG);
    int require_server = !tag && (info || (r->background && !(context & KB_HEADER)));
    int require_current = info != 0;
    for (size_t i = 0; i < ARRAYSIZE(label_props); ++i) {
        VARIANT v;
        VariantInit(&v);
        HRESULT hr = IUIAutomationElement_GetCurrentPropertyValueEx(e, label_props[i], TRUE, &v);
        int level = -1;
        if (hr == S_OK && V_VT(&v) == VT_BSTR) {
            BSTR s = V_BSTR(&v);
            if (s && SysStringLen(s) <= 96 && SysStringLen(s) == wcslen(s)) {
                if (require_current) {
                    /* Dialogs need explicit current-server wording. Exclude
                       level comparisons and unlabeled benefit badges. */
                    if (wcsstr(s,L"当前")) level = klimit_label(s, 0, 1);
                } else level = klimit_parse(s, tag);
                /* An unscoped label can veto a conflicting level but cannot
                   establish a background recommendation by itself. */
                if (level >= 0 && (!require_server || klimit_label(s, tag, 1) >= 0))
                    r->trusted = 1;
            }
        }
        VariantClear(&v);
        if (FAILED(hr) && hr != E_NOTIMPL) return FALSE;
        if (level < 0) continue;
        if (r->level >= 0 && r->level != level) {
            r->source->conflict = 1;
            return FALSE;
        }
        r->level = level;
    }
    /* Chromium can put the numeric label on a child of the tag itself. */
    return inside_tag || !(kind & KB_TAG) || read_items(r, e, TreeScope_Descendants, 1);
}

static BOOL read_items(BoostReader *r, IUIAutomationElement *root, enum TreeScope scope, int inside_tag)
{
    IUIAutomationElementArray *items = NULL;
    int count = 0;
    BOOL ok = find_candidates(r, root, scope, inside_tag, &items) &&
              IUIAutomationElementArray_get_Length(items, &count) == S_OK;
    if (count < 0 || count > KB_MAX_ITEMS - r->inspected) {
        KB_DROP(items);
        return FALSE;
    }
    if (!inside_tag) r->source->candidates += count;
    r->inspected += count;
    for (int i = 0; ok && i < count; ++i) {
        IUIAutomationElement *e = NULL;
        ok = GetTickCount64() < r->deadline &&
             IUIAutomationElementArray_GetElement(items, i, &e) == S_OK && e &&
             read_candidate(r, e, inside_tag);
        KB_DROP(e);
    }
    KB_DROP(items);
    return ok;
}


/* Keep the previous explicit-label format for direct controls and known
   server header containers. Never run name filters over a page of messages.
   A boost dialog can describe a different server or an unloaded value. */
static BOOL read_server_labels(BoostReader *r, IUIAutomationElement *doc)
{
    static const wchar_t *const headers[] = {
        L"guild-header", L"server-header", L"guild-display-bar", L"guild-boost-current-level"
    };
    IUIAutomationCondition *parts[ARRAYSIZE(headers)] = {0}, *match = NULL;
    IUIAutomationElementArray *items = NULL;
    int n = 0;
    BOOL ok = FALSE;
    if (!read_items(r, doc, TreeScope_Children, 0)) return FALSE;
    for (size_t i = 0; i < ARRAYSIZE(headers); ++i)
        if (!contains(r, UIA_ClassNamePropertyId, headers[i], &parts[i])) goto done;
    if (IUIAutomation2_CreateOrConditionFromNativeArray(r->ui, parts, ARRAYSIZE(parts),
            &match) != S_OK || !match ||
        IUIAutomationElement_FindAll(doc, TreeScope_Descendants, match, &items) != S_OK ||
        !items || IUIAutomationElementArray_get_Length(items, &n) != S_OK || n > 8) goto done;
    ok = TRUE;
    for (int i = 0; ok && i < n; ++i) {
        IUIAutomationElement *e = NULL;
        ok = GetTickCount64() < r->deadline &&
             IUIAutomationElementArray_GetElement(items, i, &e) == S_OK && e;
        if (ok) {
            int kind = node_kind(r, e, 0);
            if (kind == KB_ERROR) ok = FALSE;
            else if (kind >= 0 && (kind & (KB_HEADER | KB_TAG)))
                ok = read_items(r, e, TreeScope_Subtree, 0);
        }
        KB_DROP(e);
    }
done:
    for (size_t i = 0; i < ARRAYSIZE(parts); ++i) KB_DROP(parts[i]);
    KB_DROP(items);
    KB_DROP(match);
    return ok;
}

/* Only look at the one KOOK document, never at link targets, the window
   caption or lists of joined servers. Route slices only live in the two
   temporary UIA values for this read. No identifier survives the scan. */
typedef struct {
    VARIANT value[2];
    const wchar_t *guild;
    size_t length;
    int page;
} BoostRoute;

static int page_from_value(const wchar_t *s, const wchar_t **guild, size_t *length)
{
    if (!s || !*s) return KB_PAGE_UNKNOWN;
    if (*s != L'/') {
        const wchar_t *scheme = wcspbrk(s, L":/?#");
        if (!scheme || wcsncmp(scheme, L"://", 3)) return KB_PAGE_UNKNOWN;
        s = scheme + 3;
        s += wcscspn(s, L"/?#");
    }
    if (wcsncmp(s, L"/app/", 5)) return KB_PAGE_UNKNOWN;
    s += 5;
    if (!wcsncmp(s, L"discover", 8) && wcschr(L"/?#", s[8])) return KB_DISCOVER;
    if (!wcsncmp(s, L"home", 4) && wcschr(L"/?#", s[4])) return KB_HOME;
    if (wcsncmp(s, L"channels/", 9)) return KB_PAGE_UNKNOWN;
    s += 9;
    size_t n = wcsspn(s, L"0123456789");
    if (!n || n > 24 || *s == L'0' || !wcschr(L"/?#", s[n])) return KB_PAGE_UNKNOWN;
    *guild = s;
    *length = n;
    return KB_SERVER;
}

static int read_route(IUIAutomationElement *doc, BoostRoute *out)
{
    static const PROPERTYID ids[] = { UIA_ValueValuePropertyId, UIA_LegacyIAccessibleValuePropertyId };
    for (int i = 0; i < 2; ++i) {
        VARIANT *v = &out->value[i];
        if (IUIAutomationElement_GetCurrentPropertyValueEx(doc, ids[i], TRUE, v) != S_OK ||
            V_VT(v) != VT_BSTR || !V_BSTR(v) || !*V_BSTR(v)) continue;
        BSTR value = V_BSTR(v);
        const wchar_t *guild = NULL;
        size_t length = 0;
        if (SysStringLen(value) != wcslen(value)) return KB_PAGE_UNKNOWN;
        int page = page_from_value(value, &guild, &length);
        if (page == KB_PAGE_UNKNOWN) return page;
        if (out->page && (page != out->page || length != out->length ||
            (length && wcsncmp(out->guild, guild, length)))) return KB_CHANGED;
        out->page = page;
        out->guild = guild;
        out->length = length;
    }
    return out->page;
}

static void clear_route(BoostRoute *route)
{
    for (int i = 0; i < 2; ++i) VariantClear(&route->value[i]);
}

static BOOL single_document(BoostReader *r, IUIAutomationElement *root, IUIAutomationElement **doc)
{
    IUIAutomationCondition *condition = NULL;
    IUIAutomationElementArray *docs = NULL;
    VARIANT type;
    VariantInit(&type);
    V_VT(&type) = VT_I4;
    V_I4(&type) = UIA_DocumentControlTypeId;
    int n = 0, pid = 0;
    BOOL ok = IUIAutomation2_CreatePropertyCondition(r->ui, UIA_ControlTypePropertyId,
                  type, &condition) == S_OK && condition &&
              IUIAutomationElement_FindAll(root, TreeScope_Subtree, condition, &docs) == S_OK &&
              docs && IUIAutomationElementArray_get_Length(docs, &n) == S_OK && n <= 1 &&
              (!n || (IUIAutomationElementArray_GetElement(docs, 0, doc) == S_OK && *doc &&
               IUIAutomationElement_get_CurrentProcessId(*doc, &pid) == S_OK && (DWORD)pid == r->source->pid));
    KB_DROP(docs);
    KB_DROP(condition);
    return ok;
}

/* An invisible window may omit its renderer from the HWND tree. Only try
   the single direct renderer belonging to the already verified process. */
static BOOL current_document(BoostReader *r, IUIAutomationElement **doc)
{
    if (!single_document(r, r->root, doc)) return FALSE;
    if (*doc) return TRUE;
    HWND h = FindWindowExW(r->source->hwnd, NULL, L"Chrome_RenderWidgetHostHWND", NULL);
    DWORD pid = 0;
    if (!h || FindWindowExW(r->source->hwnd, h, L"Chrome_RenderWidgetHostHWND", NULL) ||
        !GetWindowThreadProcessId(h, &pid) || pid != r->source->pid) return FALSE;
    IUIAutomationElement *renderer = NULL;
    BOOL ok = IUIAutomation2_ElementFromHandle(r->ui, h, &renderer) == S_OK && renderer &&
              single_document(r, renderer, doc) && *doc;
    KB_DROP(renderer);
    return ok;
}

static BOOL badge_path(BoostReader *r, IUIAutomationElement *badge)
{
    static const wchar_t *const path[] = {
        L"guild-display-bar", L"server-left-top-bg", L"server-left-top", L"server-left-container"
    };
    IUIAutomationElement *e = badge;
    IUIAutomationElement_AddRef(e);
    BOOL ok = TRUE;
    for (size_t i = 0; ok && i < ARRAYSIZE(path); ++i) {
        IUIAutomationElement *p = NULL;
        BSTR cls = NULL;
        int pid = 0;
        ok = IUIAutomationTreeWalker_GetParentElement(r->walker, e, &p) == S_OK && p &&
             IUIAutomationElement_get_CurrentProcessId(p, &pid) == S_OK && (DWORD)pid == r->source->pid &&
             IUIAutomationElement_get_CurrentClassName(p, &cls) == S_OK && cls &&
             class_kind(cls) >= 0 && token(cls, path[i]);
        SysFreeString(cls);
        KB_DROP(e);
        e = p;
    }
    KB_DROP(e);
    return ok;
}

/* The actual Electron header exposes two *separate* text children: "LV"
   and a digit. An empty badge or the CSS modifier alone is never a level. */
static int badge_value(BoostReader *r, IUIAutomationElement *badge)
{
    IUIAutomationCondition *all = NULL;
    IUIAutomationElementArray *children = NULL;
    BSTR label[2] = {NULL, NULL};
    int n = 0, result = -1;
    BOOL ok = IUIAutomation2_CreateTrueCondition(r->ui, &all) == S_OK && all &&
              IUIAutomationElement_FindAll(badge, TreeScope_Children, all, &children) == S_OK &&
              children && IUIAutomationElementArray_get_Length(children, &n) == S_OK &&
              (n == 1 || n == 2);
    for (int i = 0; ok && i < n; ++i) {
        IUIAutomationElement *child = NULL;
        int pid = 0, type = 0;
        ok = IUIAutomationElementArray_GetElement(children, i, &child) == S_OK && child &&
             IUIAutomationElement_get_CurrentProcessId(child, &pid) == S_OK &&
             (DWORD)pid == r->source->pid &&
             IUIAutomationElement_get_CurrentControlType(child, &type) == S_OK &&
             type == UIA_TextControlTypeId &&
             IUIAutomationElement_get_CurrentName(child, &label[i]) == S_OK && label[i] &&
             SysStringLen(label[i]) <= 16 && SysStringLen(label[i]) == wcslen(label[i]);
        KB_DROP(child);
    }
    if (ok) result = n == 2 ? klimit_badge_pair(label[0], label[1]) : klimit_parse(label[0], 1);
    for (int i = 0; i < 2; ++i) SysFreeString(label[i]);
    KB_DROP(children);
    KB_DROP(all);
    return result;
}

static BOOL read_badge(BoostReader *r, IUIAutomationElement *doc)
{
    IUIAutomationCondition *match = NULL;
    IUIAutomationElementArray *items = NULL;
    IUIAutomationElement *e = NULL;
    BSTR cls = NULL;
    int count = 0;
    BOOL ok = contains(r, UIA_ClassNamePropertyId, L"guild-booster-level", &match) &&
              IUIAutomationElement_FindAll(doc, TreeScope_Descendants, match, &items) == S_OK &&
              items && IUIAutomationElementArray_get_Length(items, &count) == S_OK;
    if (!ok || !count) goto done;
    r->source->candidates = count;
    if (count != 1) { r->source->conflict = 1; goto done; }
    RECT b;
    BOOL off;
    if (IUIAutomationElementArray_GetElement(items, 0, &e) != S_OK || !e ||
        node_kind(r, e, 0) < 0 ||
        IUIAutomationElement_get_CurrentClassName(e, &cls) != S_OK || !cls ||
        !token(cls, L"guild-booster-level") ||
        IUIAutomationElement_get_CurrentBoundingRectangle(e, &b) != S_OK ||
        IUIAutomationElement_get_CurrentIsOffscreen(e, &off) != S_OK ||
        (!r->background && (off || !in_header(b, r->frame, r->dpi))) ||
        !badge_path(r, e)) goto done;
    int level = badge_value(r, e);
    if (level < 0) goto done;
    if (token(cls, L"zero") && level != 0) { r->source->conflict = 1; goto done; }
    r->level = level;
    r->trusted = 1;
    r->source->signal = KB_HEADER_BADGE;
done:
    SysFreeString(cls);
    KB_DROP(e);
    KB_DROP(items);
    KB_DROP(match);
    return ok;
}

/* A hidden HWND provider can omit children from FindAll even though their
   own providers and path back to the exact same root are still available. */
static BOOL read_hidden_children(BoostReader *r)
{
    HWND main = r->source->hwnd;
    int visited = 0;
    for (HWND h = GetWindow(main, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (++visited > 64 || GetTickCount64() >= r->deadline) return FALSE;
        wchar_t cls[128];
        RECT b;
        DWORD pid = 0;
        if (!(GetWindowLongPtrW(h, GWL_STYLE) & WS_VISIBLE) ||
            !GetWindowThreadProcessId(h, &pid) || pid != r->source->pid ||
            GetParent(h) != main || !GetClassNameW(h, cls, ARRAYSIZE(cls))) continue;
        if ((_wcsicmp(cls, L"Static") && _wcsicmp(cls, L"Button")) ||
            !GetWindowRect(h, &b) || (!in_header(b, r->frame, r->dpi) &&
            !in_header(b, r->normal, r->dpi))) continue;
        IUIAutomationElement *child = NULL;
        BOOL ok = IUIAutomation2_ElementFromHandle(r->ui, h, &child) == S_OK && child &&
                  read_items(r, child, TreeScope_Element, 0);
        KB_DROP(child);
        if (!ok) return FALSE;
    }
    return TRUE;
}

int kboost_read(KBoostReading *reading)
{
    *reading = (KBoostReading){0};
    BoostReader r = {.source = reading, .level = -1, .deadline = GetTickCount64() + 5000};
    int result = -1, pid = 0;
    if (!EnumWindows(find_kook, (LPARAM)&r) || reading->windows != 1 || !r.dpi ||
        FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return -1;
    if (CoCreateInstance(&CLSID_CUIAutomation8, NULL, CLSCTX_INPROC_SERVER,
                         &IID_IUIAutomation2, (void **)&r.ui) != S_OK || !r.ui ||
        IUIAutomation2_put_ConnectionTimeout(r.ui, 1000) != S_OK ||
        IUIAutomation2_put_TransactionTimeout(r.ui, 1500) != S_OK ||
        IUIAutomation2_ElementFromHandle(r.ui, reading->hwnd, &r.root) != S_OK || !r.root ||
        IUIAutomationElement_get_CurrentProcessId(r.root, &pid) != S_OK ||
        (DWORD)pid != reading->pid ||
        IUIAutomation2_get_RawViewWalker(r.ui, &r.walker) != S_OK || !r.walker) goto done;

    RECT uia;
    BOOL root_off = FALSE;
    if (IUIAutomationElement_get_CurrentIsOffscreen(r.root, &root_off) == S_OK && root_off)
        r.background = 1;
    if (IUIAutomationElement_get_CurrentBoundingRectangle(r.root, &uia) == S_OK &&
        !IsRectEmpty(&uia) && !reading->minimized) r.frame = uia;
    IUIAutomationElement *doc = NULL;
    BoostRoute start = {0}, end = {0};
    if (current_document(&r, &doc)) {
        reading->queried = 1;
        reading->page = read_route(doc, &start);
        if (reading->page == KB_SERVER && GetTickCount64() < r.deadline) {
            reading->queried = read_badge(&r, doc);
            if (reading->queried && !reading->candidates && GetTickCount64() < r.deadline) {
                reading->queried = read_server_labels(&r, doc) &&
                                   (!reading->hidden || read_hidden_children(&r));
                if (r.trusted) reading->signal = KB_LABEL;
            }
            if (read_route(doc, &end) != KB_SERVER || start.length != end.length ||
                wcsncmp(start.guild, end.guild, start.length)) reading->page = KB_CHANGED;
        }
    }
    clear_route(&start);
    clear_route(&end);
    KB_DROP(doc);
    if (reading->page == KB_SERVER && reading->queried && r.trusted &&
        same_window(reading) && GetTickCount64() < r.deadline)
        result = r.level;
    else reading->signal = KB_NO_SIGNAL;
done:
    KB_DROP(r.walker);
    KB_DROP(r.root);
    KB_DROP(r.ui);
    CoUninitialize();
    return result;
}
