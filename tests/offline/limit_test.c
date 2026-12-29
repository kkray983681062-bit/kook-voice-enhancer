#include "../../src/ui/limit.h"
#include <assert.h>
#include <stdio.h>

static void test_limits(void)
{
    static const int caps[] = {64, 128, 192, 256, 256, 320, 320};
    for (int i = 0; i < 7; ++i) {
        int cap = caps[i];
        assert(klimit_max(i) == cap);
        assert(klimit_recommend(i, 0) == cap);
        assert(klimit_recommend(i, 320) == cap);
        assert(klimit_recommend(i, 6) == 6);
        assert(!klimit_warn(cap, i, 0));
        assert(!klimit_confirm(cap, i, 0));
        assert(klimit_confirm(cap + 1, i, 0) == (cap < 320));
        assert(klimit_warn(cap + 1, i, 0) == (cap < 320));
        assert(klimit_warn(300, i, 0) == (i < 5));
        assert(klimit_warn(320, i, 0) == (i < 5));
    }
    assert(klimit_max(-1) == 0 && klimit_max(7) == 0);
    assert(klimit_recommend(-1, 0) == 0);
    assert(klimit_recommend(-1, 5) == 0);
    assert(klimit_recommend(-1, 321) == 0);
    assert(klimit_recommend(-1, 6) == 6);
    assert(klimit_recommend(-1, 320) == 320);
    assert(klimit_recommend(7, 128) == 128);
    assert(klimit_recommend(2, 321) == 192);
    assert(klimit_recommend(6, 192) == 192);
    assert(!klimit_warn(320, -1, 0));
    assert(!klimit_warn(192, 6, 192));
    assert(klimit_warn(300, 6, 192));
    assert(klimit_warn(320, -1, 300));
    assert(!klimit_warn(300, -1, 300));
    assert(!klimit_warn(5, 0, 6));
    assert(!klimit_warn(6, -1, 6));
    assert(klimit_warn(7, -1, 6));
    assert(!klimit_warn(321, 0, 0));
    assert(klimit_confirm(193, -1, 0));
    assert(klimit_confirm(300, -1, 0));
    assert(klimit_confirm(320, -1, 0));
    assert(!klimit_confirm(128, -1, 128));
    assert(klimit_confirm(129, -1, 128));
    assert(!klimit_confirm(128, 6, 128));
    assert(klimit_confirm(129, 6, 128));
    assert(!klimit_confirm(321, -1, 0));
}

static void test_parse(void)
{
    assert(klimit_badge_pair(L"LV", L"0") == 0);
    assert(klimit_badge_pair(L" Lv. ", L" 6 ") == 6);
    assert(klimit_badge_pair(NULL, L"3") == -1);
    assert(klimit_badge_pair(L"LV", NULL) == -1);
    assert(klimit_badge_pair(L"", L"0") == -1);
    assert(klimit_badge_pair(L"Lv", L"") == -1);
    assert(klimit_badge_pair(L"Lv", L"7") == -1);
    assert(klimit_badge_pair(L"Lv", L"02") == -1);
    assert(klimit_badge_pair(L"Lv", L"2 / 3") == -1);
    assert(klimit_badge_pair(L"目标 Lv", L"2") == -1);
    assert(klimit_badge_pair(L"Lv1", L"2") == -1);
    assert(klimit_badge_pair(L"Lv", L"2级") == -1);

    assert(klimit_parse(L"当前服务器助力等级LV2", 0) == 2);
    assert(klimit_parse(L"服务器等级LV6", 0) == 6);
    assert(klimit_parse(L"服务器当前服务器等级为LV4", 0) == 4);
    assert(klimit_parse(L"服务器助力等级 LV2 还需 15 个助力", 0) == 2);
    assert(klimit_parse(L"服务器助力等级：Lv.2", 0) == 2);
    assert(klimit_parse(L"助力等级 3", 0) == 3);
    assert(klimit_parse(L"服务器等级：LV 0", 0) == 0);
    assert(klimit_parse(L"服务器助力 4级", 0) == 4);
    assert(klimit_parse(L"服务器等级 5 级", 0) == 5);
    assert(klimit_parse(L"服务器等级：6", 0) == 6);
    assert(klimit_parse(L"助力等级：LV.2  还差 15 个助力包", 0) == 2);
    assert(klimit_parse(L" 服务器 助力 等级 : lv. 1　", 0) == 1);
    assert(klimit_label(L" 服务器\u2009助力 等级 : lV. 1　", 0, 1) == 1);
    assert(klimit_label(L"服务器 助力 4 级", 0, 1) == 4);
    assert(klimit_label(L"助力等级 4", 0, 1) == -1);
    assert(klimit_label(L"Lv.5", 1, 1) == -1);
    assert(klimit_parse(L"助力等级：Lv．3（还差2个助力包）", 1) == 3);
    assert(klimit_parse(L"服务器等级: LV4，还差 10 个助力包。", 0) == 4);
    assert(klimit_parse(L"Lv.2", 1) == 2);
    assert(klimit_parse(L"LV4", 1) == 4);
    assert(klimit_parse(L"3级", 1) == 3);
    assert(klimit_parse(L"Lv.2", 0) == -1);
    assert(klimit_parse(L"LV4", 0) == -1);
    assert(klimit_parse(L"3级", 0) == -1);

    static const wchar_t *const bad[] = {
        NULL, L"", L"当前LV4", L"服务器助力满LV1以后", L"助力目标等级：LV5", L"已经达到服务器LV3", L"　", L"3", L"助力", L"服务器助力 4",
        L"已购买 3 个助力包", L"需要 5 个助力包", L"还差 2 个助力包",
        L"服务器助力 3 个助力包", L"服务器等级：3天后到期",
        L"倒计时 2:30", L"频道 3", L"普通会员 Lv.5",
        L"用户等级 2", L"经验等级：Lv.3", L"角色等级 4",
        L"消息：Lv.5", L"聊天消息：服务器等级 Lv.5",
        L"我的助力等级：Lv.3", L"我的服务器助力等级：Lv.2", L"服务器助力等级 5 权益",
        L"服务器 助力 目标等级：Lv.5", L"服务器助力 4级 还需 2 个助力升级至 5 级",
        L"升级至 Lv.3", L"下一级 Lv.4", L"达到服务器等级 5",
        L"还差 2 个助力包升级至 Lv.5", L"服务器助力升级至 Lv.6",
        L"Lv.", L"Lv.20", L"Lv.7", L"Lv.02", L"Lv.2 / Lv.5",
        L"服务器等级：20", L"服务器等级：7", L"服务器等级：2.5",
        L"服务器助力等级：Lv.2 / Lv.5", L"助力等级 3 级 4 级",
        L"助力等级：Lv.2 还差 15 个助力包达到 Lv.3",
        L"服务器等级：Lv.2（还差 3 个助力包"
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        assert(klimit_parse(bad[i], 0) == -1);
        assert(klimit_parse(bad[i], 1) == -1);
    }
}

int main(void)
{
    test_limits();
    test_parse();
    puts("limit tests passed");
    return 0;
}
