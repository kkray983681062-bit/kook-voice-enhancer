#ifndef KOOK_UI_LIMIT_H
#define KOOK_UI_LIMIT_H

#include <wchar.h>

static inline int klimit_max(int level)
{
    static const int caps[] = {64, 128, 192, 256, 256, 320, 320};
    return level >= 0 && level <= 6 ? caps[level] : 0;
}

static inline int klimit_valid_kbps(int kbps)
{
    return kbps >= 6 && kbps <= 320;
}

/* Existing channels may retain a lower limit after a server upgrade. */
static inline int klimit_recommend(int level, int channel_kbps)
{
    int cap = klimit_max(level);
    if (!klimit_valid_kbps(channel_kbps)) return cap;
    return !cap || channel_kbps < cap ? channel_kbps : cap;
}

static inline int klimit_warn(int request_kbps, int level, int channel_kbps)
{
    int cap = klimit_recommend(level, channel_kbps);
    return klimit_valid_kbps(request_kbps) && cap > 0 && request_kbps > cap;
}

/* A valid channel entry is still a known limit when automation is unavailable. */
static inline int klimit_confirm(int request_kbps, int level, int channel_kbps)
{
    int cap = klimit_recommend(level, channel_kbps);
    return klimit_valid_kbps(request_kbps) && (!cap || request_kbps > cap);
}

static inline const wchar_t *klimit_skip(const wchar_t *p)
{
    return p + wcsspn(p, L" \t\r\n\v\f\u00a0\u2002\u2003\u2009\u200a\u202f\u3000");
}

static inline int klimit_word(const wchar_t **p, const wchar_t *word)
{
    size_t n = wcslen(word);
    if (wcsncmp(*p, word, n) != 0) return 0;
    *p = klimit_skip(*p + n);
    return 1;
}

static inline int klimit_one(const wchar_t **p, const wchar_t *chars)
{
    if (!**p || !wcschr(chars, **p)) return 0;
    *p = klimit_skip(*p + 1);
    return 1;
}

/* Accept only a complete, unambiguous progress suffix. */
static inline int klimit_tail(const wchar_t *p)
{
    if (!*p) return 1;
    if (klimit_one(&p, L".。!！")) return !*p;
    klimit_one(&p, L",，;；");

    const wchar_t *close = NULL;
    if (klimit_word(&p, L"（")) close = L"）";
    else if (klimit_word(&p, L"(")) close = L")";

    if (!klimit_word(&p, L"还差") && !klimit_word(&p, L"还需")) return 0;
    size_t n = wcsspn(p, L"0123456789");
    if (!n) return 0;
    p = klimit_skip(p + n);
    klimit_word(&p, L"个");
    if (!klimit_word(&p, L"助力包") && !klimit_word(&p, L"助力")) return 0;
    if (close && !klimit_word(&p, close)) return 0;
    klimit_one(&p, L".。!！");
    return !*p;
}

/* In a dialog or without a usable header rectangle, require a server label. */
static inline int klimit_label(const wchar_t *text, int boost_context, int require_server)
{
    if (!text) return -1;
    const wchar_t *p = klimit_skip(text);
    if (wcslen(text) > 96) return -1;
    int current = klimit_word(&p, L"当前");
    int server = klimit_word(&p, L"服务器");
    if (server && klimit_word(&p, L"当前")) {
        klimit_word(&p, L"服务器");
        current = 1;
    }
    int boost = klimit_word(&p, L"助力");
    int label = (server || boost) && klimit_word(&p, L"等级");
    if (require_server && !server) return -1;

    if (label || (server && boost)) {
        klimit_word(&p, L"为");
        klimit_one(&p, L":：∶");
    } else if (current || server || boost || boost_context != 1) {
        return -1;
    }

    int lv = klimit_one(&p, L"Ll");
    if (lv) {
        if (!klimit_one(&p, L"Vv")) return -1;
        klimit_one(&p, L".．。");
    }

    if (*p < L'0' || *p > L'6') return -1;
    int level = (int)(*p - L'0');
    p = klimit_skip(p + 1);
    int unit = klimit_word(&p, L"级");
    if (!label && !lv && !unit) return -1;
    return klimit_tail(p) ? level : -1;
}

static inline int klimit_parse(const wchar_t *text, int boost_context)
{
    return klimit_label(text, boost_context, 0);
}

/* Only for the two direct text children of the current server's badge. */
static inline int klimit_badge_pair(const wchar_t *prefix, const wchar_t *digit)
{
    if (!prefix || !digit) return -1;
    const wchar_t *p = klimit_skip(prefix);
    if (!klimit_one(&p, L"Ll") || !klimit_one(&p, L"Vv")) return -1;
    klimit_one(&p, L".．");
    const wchar_t *n = klimit_skip(digit);
    return !*p && *n >= L'0' && *n <= L'6' && !*klimit_skip(n + 1) ? *n - L'0' : -1;
}

#endif
