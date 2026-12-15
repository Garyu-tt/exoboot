/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../nyx/nyx_gui/frontend/registry/root_routes.h"
#include "../nyx/nyx_gui/frontend/widgets/menu_icons.h"
#include "../nyx/nyx_gui/frontend/widgets/status_links.h"
#include "../bdk/exo_brand_mark.h"
#include "../bdk/libs/lvgl/lv_objx/exo_scroll_math.h"
#include "../nyx/nyx_gui/frontend/widgets/stick_nav.h"
#include "../nyx/nyx_gui/frontend/widgets/ui_timing.h"
#include "../nyx/nyx_gui/frontend/widgets/home_telemetry.h"
#include "../bdk/thermal/fan_telemetry.h"
#include "../nyx/nyx_gui/frontend/widgets/storage_telemetry.h"
#include "../nyx/nyx_gui/frontend/widgets/link_telemetry.h"
#include "../nyx/nyx_gui/frontend/widgets/telemetry_registry.h"
#include "../nyx/nyx_gui/frontend/widgets/telemetry_engine.h"
#include "../nyx/nyx_gui/frontend/widgets/telemetry_wire.h"

_Static_assert(EXO_PAGE_ABOUT == 0 && EXO_PAGE_BOOT == 1 &&
    EXO_PAGE_TOOLS == 2 && EXO_PAGE_HARDWARE == 3 &&
    EXO_PAGE_SETUP == 4 && EXO_PAGE_VIRTUAL == 5 &&
    EXO_PAGE_USB == 6 && EXO_PAGE_MANAGEMENT == 7 &&
    EXO_PAGE_MAINTENANCE == 8 && EXO_PAGE_DIAGNOSTICS == 9 &&
    EXO_PAGE_SECURITY == 10 && EXO_PAGE_POWER == 11, "legacy ABI");
_Static_assert(EXO_ROOT_HOME == 12 && EXO_PAGE_COUNT == 17, "root ABI");

int main(void)
{
    unsigned roots[EXO_PAGE_COUNT] = {0};
    unsigned children[EXO_LEGACY_COUNT] = {0};
    unsigned per_root[EXO_PAGE_COUNT] = {0};
    unsigned root_count = 0, child_count = 0;
#define CHECK_ROOT(id, name, description) do { \
    assert((id) >= EXO_ROOT_HOME && (id) < EXO_PAGE_COUNT); \
    assert(++roots[id] == 1); \
    assert(exo_root_for_page(id) == (id)); \
    assert(sizeof(name) > 1 && sizeof(description) > 1); \
    ++root_count; \
} while (0);
    EXO_ROOT_ROUTES(CHECK_ROOT)
#undef CHECK_ROOT
#define CHECK_CHILD(root, id, name, description) do { \
    assert((unsigned)(id) < (unsigned)EXO_LEGACY_COUNT && roots[root]); \
    assert(++children[id] == 1); \
    assert(exo_root_for_page(id) == (root)); \
    assert((root) != EXO_ROOT_HOME); \
    assert(sizeof(name) > 1 && sizeof(description) > 1); \
    ++per_root[root]; ++child_count; \
} while (0);
    EXO_CHILD_ROUTES(CHECK_CHILD)
#undef CHECK_CHILD
    assert(root_count == 5 && child_count == 12);
    for (unsigned i = 0; i < EXO_LEGACY_COUNT; ++i) assert(children[i] == 1);
    assert(per_root[EXO_ROOT_HOME] == 0);
    assert(per_root[EXO_ROOT_BOOT] == 2);
    assert(per_root[EXO_ROOT_DEVICE] == 4);
    assert(per_root[EXO_ROOT_CONNECTIONS] == 2);
    assert(per_root[EXO_ROOT_SETTINGS] == 4);
    assert(exo_root_for_page(EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_for_page(~0u) == EXO_PAGE_COUNT);
    /* Directional navigation is a pure proposal, not an activation. */
    unsigned transitions = 0;
    for (unsigned root = EXO_ROOT_HOME; root < EXO_PAGE_COUNT; ++root) {
        assert(exo_root_step(root, root, 0, -1, EXO_PAGE_COUNT) ==
               (root == EXO_ROOT_HOME ? root : root - 1));
        assert(exo_root_step(root, root, 0, 1, EXO_PAGE_COUNT) ==
               (root == EXO_ROOT_SETTINGS ? root : root + 1));
        assert(exo_root_step(root, root, -1, 0, EXO_PAGE_COUNT) == root);
        unsigned first = exo_root_step(root, root, 1, 0, EXO_PAGE_COUNT);
        assert(root == EXO_ROOT_HOME ? first == root : first < EXO_LEGACY_COUNT);
        assert(exo_root_for_page(first) == root);
        transitions += 4;
        for (unsigned child = 0; child < EXO_LEGACY_COUNT; ++child) {
            unsigned selected = exo_root_step(root, root, 1, 0, child);
            assert(selected == (exo_root_for_page(child) == root ? child : first));
            ++transitions;
            if (exo_root_for_page(child) != root) {
                assert(exo_root_step(root, child, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
                ++transitions;
                continue;
            }
            assert(exo_root_step(root, child, -1, 0, EXO_PAGE_COUNT) == root);
            assert(exo_root_step(root, child, 1, 0, EXO_PAGE_COUNT) == child);
            unsigned next = exo_root_step(root, child, 0, 1, EXO_PAGE_COUNT);
            unsigned prev = exo_root_step(root, child, 0, -1, EXO_PAGE_COUNT);
            assert(exo_root_for_page(next) == root && exo_root_for_page(prev) == root);
            if (next != child) assert(exo_root_step(root, next, 0, -1, EXO_PAGE_COUNT) == child);
            if (prev != child) assert(exo_root_step(root, prev, 0, 1, EXO_PAGE_COUNT) == child);
            transitions += 4;
        }
    }
    assert(exo_root_step(EXO_ROOT_BOOT, EXO_ROOT_DEVICE, 1, 0, EXO_PAGE_COUNT) == EXO_ROOT_DEVICE);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_PAGE_COUNT, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_ROOT_HOME, 1, 1, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_ROOT_HOME, 0, 0, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_HOME, EXO_ROOT_HOME, 2, 0, EXO_PAGE_COUNT) == EXO_PAGE_COUNT);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_HARDWARE, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_TOOLS);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_TOOLS, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_DIAGNOSTICS);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_DIAGNOSTICS, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_POWER);
    assert(exo_root_step(EXO_ROOT_DEVICE, EXO_PAGE_POWER, 0, 1, EXO_PAGE_COUNT) == EXO_PAGE_POWER);
    printf("PASS: five roots, twelve stable legacy routes, no Home actions; %u directional cases plus boundaries\n", transitions);
    _Static_assert(EXO_ICON_SIZE == 24 && EXO_ICON_BYTES == 288, "packed icon ABI");
    unsigned masks = 0;
    for (unsigned id = 0; id < EXO_PAGE_COUNT; ++id) {
        const struct exo_menu_icon *icon = exo_menu_icon_for(id);
        assert(icon && icon->key && *icon->key);
        unsigned coverage = 0, transparent = 0, partial = 0, opaque = 0;
        for (unsigned j = 0; j < sizeof(icon->alpha); ++j) {
            for (unsigned k = 0; k < 2; ++k) {
                unsigned a = (icon->alpha[j] >> (k * 4)) & 15;
                coverage += a;
                transparent += a == 0;
                partial += a > 0 && a < 15;
                opaque += a == 15;
            }
        }
        assert(coverage > 200 && coverage < 6000);
        assert(transparent && partial && opaque);
        for (unsigned j = 0; j < id; ++j) {
            assert(strcmp(icon->key, exo_menu_icon_for(j)->key));
            assert(memcmp(icon->alpha, exo_menu_icon_for(j)->alpha, EXO_ICON_BYTES));
        }
        ++masks;
    }
    assert(!exo_menu_icon_for(EXO_PAGE_COUNT));
    assert(!exo_menu_icon_for(~0u));
    printf("PASS: %u distinct antialiased icons, %u packed bytes\n", masks, masks * EXO_ICON_BYTES);
    static const enum exo_link_service_state expected[8] = {
        EXO_LINK_OFF, EXO_LINK_OFF, EXO_LINK_OFF, EXO_LINK_OFF,
        EXO_LINK_WAIT, EXO_LINK_WAIT, EXO_LINK_DISCOVERY, EXO_LINK_MEAPI_READY
    };
    for (unsigned i = 0; i < 8; ++i) {
        enum exo_link_service_state state =
            exo_link_service_state((i >> 2) & 1, (i >> 1) & 1, i & 1);
        assert(state == expected[i]);
        assert(exo_link_service_label(state)[0]);
    }
    assert(!strcmp(exo_link_service_label(EXO_LINK_OFF), "USB: idle"));
    assert(!strcmp(exo_link_service_label(EXO_LINK_WAIT), "USB: wait"));
    assert(!strcmp(exo_link_service_label(EXO_LINK_DISCOVERY), "USB: ready"));
    assert(!strcmp(exo_link_service_label(EXO_LINK_MEAPI_READY), "MEAPI: ready"));
    assert(!strcmp(exo_link_service_label((enum exo_link_service_state)99), "USB: ?"));
    puts("PASS: 8 passive service flag combinations; 5 label states");
    unsigned ink = 0;
    for (unsigned y = 0; y < 100; ++y)
        for (unsigned x = 0; x < 134; ++x) {
            unsigned off = y < 50 ? y : 99 - y;
            unsigned expected = (x >= off && x < off + 34) ||
                                (x >= off + 50 && x < off + 84);
            assert(exo_mark_contains(x, y, 134, 100) == expected);
            ink += expected;
        }
    assert(ink == 6800);
    for (unsigned y = 0; y < 24; ++y) {
        unsigned runs = 0, prev = 0;
        for (unsigned x = 0; x < 32; ++x) {
            unsigned on = exo_mark_contains(x, y, 32, 24);
            runs += on && !prev;
            prev = on;
        }
        assert(runs == 2);
    }
    assert(!exo_mark_contains(0, 0, 0, 24));
    assert(!exo_mark_contains(32, 0, 32, 24));
    assert(!exo_mark_contains(0, 24, 32, 24));
    puts("PASS: 13400 original brand pixels and 24 scaled two-chevron scanlines");
    unsigned scroll_cases = 0;
    for (int track = 24; track <= 720; track += 29)
        for (int thumb = 12; thumb < track; thumb += 17)
            for (int range = 1; range <= 4096; range += 127) {
                int travel = track - thumb;
                int grab = thumb / 2;
                assert(exo_scroll_offset(-100, grab, 6, track, thumb, range) == 0);
                assert(exo_scroll_offset(6 + grab + travel, grab, 6, track, thumb, range) == range);
                assert(exo_scroll_offset(100000, grab, 6, track, thumb, range) == range);
                int prev = -1;
                for (int pos = 0; pos <= travel; ++pos) {
                    int v = exo_scroll_offset(6 + grab + pos, grab, 6, track, thumb, range);
                    assert(v >= prev && v <= range);
                    prev = v;
                    ++scroll_cases;
                }
                assert(exo_scroll_grab(100, 100, thumb) == 0);
                assert(exo_scroll_grab(100 + thumb - 1, 100, thumb) == thumb - 1);
                assert(exo_scroll_grab(99, 100, thumb) == grab);
            }
    assert(exo_scroll_offset(42, 0, 0, 100, 100, 1000) == 0);
    assert(exo_scroll_offset(42, 0, 0, 100, 10, 0) == 0);
    assert(exo_scroll_offset(42, 0, 0, 100, 0, 1000) == 0);
    printf("PASS: %u monotonic scrollbar mapping samples, bounds and grab point\n", scroll_cases);
    unsigned reveal_cases = 0;
    for (int view = 16; view <= 720; view += 31)
        for (int content = view + 1; content <= 1500; content += 97)
            for (int offset = 0; offset <= content - view; offset += 43)
                for (int top = 0; top < content; top += 53) {
                    int bottom = top + 14;
                    if (bottom > content) bottom = content;
                    int result = exo_scroll_reveal(offset, view, content, top, bottom);
                    assert(result >= 0 && result <= content - view);
                    assert(result <= top && result + view >= bottom);
                    if (top >= offset && bottom <= offset + view) assert(result == offset);
                    else if (top < offset) assert(result == top);
                    else assert(result == bottom - view);
                    assert(exo_scroll_reveal(result, view, content, top, bottom) == result);
                    ++reveal_cases;
                }
    assert(exo_scroll_reveal(0, 688, 592, 10, 20) == 0);
    assert(exo_scroll_reveal(50, 100, 500, -1, 10) == 50);
    assert(exo_scroll_reveal(50, 100, 500, 490, 501) == 50);
    assert(exo_scroll_reveal(50, 100, 500, 200, 350) == 200);
    assert(exo_scroll_reveal(50, 0, 500, 20, 30) == 0);
    printf("PASS: %u focus reveal cases, idempotence and boundaries\n", reveal_cases);
    unsigned stick_cases = 0;
    const unsigned previous[] = {0,1,2,4,8};
    for (int x = -2048; x <= 2048; x += 32)
        for (int y = -2048; y <= 2048; y += 32)
            for (unsigned i = 0; i < sizeof(previous)/sizeof(previous[0]); ++i) {
                unsigned d = exo_stick_direction(x, y, previous[i]);
                assert(d == 0 || d == 1 || d == 2 || d == 4 || d == 8);
                if (d == 1) assert(y > 0);
                if (d == 2) assert(y < 0);
                if (d == 4) assert(x > 0);
                if (d == 8) assert(x < 0);
                if (x > -300 && x < 300 && y > -300 && y < 300) assert(!d);
                assert(exo_stick_direction(x, y, d) == d);
                ++stick_cases;
            }
    assert(exo_stick_direction(479,0,0) == 0);
    assert(exo_stick_direction(480,0,0) == EXO_STICK_RIGHT);
    assert(exo_stick_direction(300,0,EXO_STICK_RIGHT) == EXO_STICK_RIGHT);
    assert(exo_stick_direction(299,0,EXO_STICK_RIGHT) == 0);
    assert(exo_stick_direction(600,600,EXO_STICK_DOWN) == EXO_STICK_DOWN);
    assert(exo_stick_direction(600,800,EXO_STICK_RIGHT) == EXO_STICK_DOWN);
    for (int y = -4095; y <= 4095; ++y) {
        int step = exo_stick_read_step(y);
        assert(step >= -32 && step <= 32);
        assert(step == -exo_stick_read_step(-y));
        if (y > -480 && y < 480) assert(!step);
        for (int pos=0;pos<=100;pos+=10) {
            int next=exo_stick_scroll_clamp(pos,step,100);
            assert(next>=0&&next<=100);
            if (step>0) assert(next>=pos);
            if (step<0) assert(next<=pos);
        }
    }
    assert(exo_stick_scroll_clamp(10,10,0)==0);
    printf("PASS: %u cardinal stick samples; hysteresis, reading speed and scroll clamps\n",stick_cases);
    struct exo_ui_timing timing = {0};
    for (unsigned i=0;i<1024;++i) {
        uint32_t ms=i%41, us=i%1000;
        exo_ui_timing_record(&timing,ms,us);
        unsigned expected=0;
        for (unsigned j=0;j<timing.count;++j)
            expected += timing.work_us[j]>EXO_UI_BUDGET_US;
        assert(timing.over_budget==expected);
        assert(timing.count==(i<128?i+1:128));
        assert(timing.next==(i+1)%128);
        assert(timing.max_us>=ms*1000+us);
    }
    exo_ui_timing_record(&timing,UINT32_MAX,UINT32_MAX);
    assert(timing.max_us==UINT32_MAX);
    struct exo_ui_timing boundary={0};
    exo_ui_timing_record(&boundary,16,667);
    assert(!boundary.over_budget);
    exo_ui_timing_record(&boundary,16,668);
    assert(boundary.over_budget==1);
    struct exo_ui_poll_timing poll={0};
    exo_ui_poll_record(&poll,UINT32_MAX-7999);
    exo_ui_poll_record(&poll,8000);
    assert(poll.gap_us==16000&&poll.max_gap_us==16000);
    exo_ui_poll_record(&poll,32000);
    assert(poll.gap_us==24000&&poll.max_gap_us==24000);
    exo_ui_poll_record(&poll,48000);
    assert(poll.gap_us==16000&&poll.max_gap_us==24000&&poll.count==4);
    puts("PASS: 1024 rolling frame samples, budget boundary, saturation and poll timer wrap");
    struct exo_home_history history={0};
    assert(exo_home_at(&history,59,0)==EXO_HOME_MISSING);
    unsigned history_cases=0;
    for (unsigned i=0;i<1000;++i) {
        exo_home_push(&history,(int)i,-(int)i,i%5?1000*(int)i:EXO_HOME_MISSING);
        for(unsigned slot=0;slot<60;++slot) {
            int n=(int)i-59+(int)slot;
            assert(exo_home_at(&history,slot,0)==(n<0?EXO_HOME_MISSING:n));
            assert(exo_home_at(&history,slot,1)==(n<0?EXO_HOME_MISSING:-n));
            assert(exo_home_at(&history,slot,2)==(n<0||n%5==0?EXO_HOME_MISSING:1000*n));
            ++history_cases;
        }
    }
    assert(exo_home_at(&history,60,0)==EXO_HOME_MISSING);
    assert(exo_home_at(&history,0,3)==EXO_HOME_MISSING);
    assert(exo_home_y(EXO_HOME_MISSING,0,100,78)==-1);
    assert(exo_home_y(0,0,100,78)==77);
    assert(exo_home_y(100,0,100,78)==0);
    assert(exo_home_y(50,0,100,78)==38);
    assert(exo_home_y(120,0,100,78)==0);
    assert(exo_home_y(-20001,-20000,20000,78)==77);
    assert(exo_home_power_mw(4000,-500000)==-2000);
    assert(exo_home_power_mw(4000,500000)==2000);
    assert(exo_home_power_mw(4000,0)==0);
    assert(exo_home_power_mw(0,0)==EXO_HOME_MISSING);
    printf("PASS: %u chronological dashboard slots, missing data, signed power and plot bounds\n",history_cases);
    unsigned tach_cases = 0;
    for (unsigned base_case = 0; base_case < 2; ++base_case) {
        uint32_t base = base_case ? UINT32_MAX - 1000000u : 0;
        for (unsigned period = 3000; period <= 30000; period += 3000) {
            struct exo_fan_tach tach = {0};
            uint32_t rpm = 0;
            assert(!exo_fan_tach_read(&tach, base, &rpm));
            for (uint32_t t = 0; t <= EXO_FAN_WINDOW_US; t += 250)
                exo_fan_tach_poll(&tach, base + t, (t % period) < period / 2);
            assert(exo_fan_tach_read(&tach, base + EXO_FAN_WINDOW_US, &rpm));
            unsigned expected = 30000000u / period;
            assert(rpm + 16 >= expected && rpm <= expected + 16);
            assert(!exo_fan_tach_read(&tach, base + EXO_FAN_WINDOW_US + 501, &rpm));
            exo_fan_tach_poll(&tach, base + EXO_FAN_WINDOW_US + 501, 0);
            assert(!exo_fan_tach_read(&tach, base + EXO_FAN_WINDOW_US + 501, &rpm));
            exo_fan_tach_reset(&tach);
            assert(!tach.active && !tach.valid);
            ++tach_cases;
        }
    }
    struct exo_fan_tach stopped = {0};
    uint32_t stopped_rpm = 99;
    for (uint32_t t = 0; t <= EXO_FAN_WINDOW_US; t += 500)
        exo_fan_tach_poll(&stopped, t, 0);
    assert(exo_fan_tach_read(&stopped, EXO_FAN_WINDOW_US, &stopped_rpm));
    assert(stopped_rpm == 0);
    printf("PASS: %u tachometer windows, wrap, gap rejection and zero observed speed\n", tach_cases);
    unsigned storage_cases = 0;
    for (uint32_t ms = 1000; ms <= 10000; ms += 1000)
        for (uint32_t sectors = 0; sectors <= 200000; sectors += 1000) {
            assert(exo_storage_rate(123456, 123456 + sectors, ms) ==
                   (uint64_t)sectors * 500 / ms);
            ++storage_cases;
        }
    assert(exo_storage_rate(100, 99, 1000) == EXO_STORAGE_RATE_NA);
    assert(exo_storage_rate(0, 100, 999) == EXO_STORAGE_RATE_NA);
    assert(exo_storage_rate(0, 100, 10001) == EXO_STORAGE_RATE_NA);
    assert(exo_storage_rate(0, UINT64_MAX, 1000) == EXO_STORAGE_RATE_NA);
    assert(exo_storage_rate(0, (uint64_t)UINT32_MAX * 2, 1000) == EXO_STORAGE_RATE_NA);
    assert(exo_storage_rate(100, 100, 5000) == 0);
    printf("PASS: %u logical storage rate cases and six boundaries\n", storage_cases);
    unsigned link_cases = 0;
    for (uint32_t ms = 1000; ms <= 10000; ms += 1000)
        for (uint32_t bytes = 0; bytes <= 1000000; bytes += 10000) {
            assert(exo_link_rate(765432, 765432u + bytes, ms) ==
                   (uint64_t)bytes * 1000 / ms);
            ++link_cases;
        }
    assert(exo_link_rate(0, 1, 999) == EXO_LINK_RATE_NA);
    assert(exo_link_rate(0, 1, 10001) == EXO_LINK_RATE_NA);
    assert(exo_link_rate(2, 1, 5000) == EXO_LINK_RATE_NA);
    assert(exo_link_rate(0, UINT64_MAX, 5000) == EXO_LINK_RATE_NA);
    assert(exo_link_rate(0, UINT32_MAX, 1000) == EXO_LINK_RATE_NA);
    assert(exo_link_rate(7, 7, 5000) == 0);
    assert(!strcmp(exo_link_owner_label(EXO_USB_PASSIVE), "passive service"));
    assert(!strcmp(exo_link_owner_label(99), "unknown"));
    assert(!strcmp(exo_link_phase_label(EXO_USB_RUNNING), "running"));
    assert(!strcmp(exo_link_phase_label(99), "unknown"));
    assert(!strcmp(exo_link_wlan_label(NW_VIEW_NO_SAMPLE), "no sample"));
    assert(!strcmp(exo_link_wlan_label(NW_VIEW_EXPIRED), "expired"));
    assert(!strcmp(exo_link_wlan_label(NW_VIEW_EMPTY), "empty scan"));
    assert(!strcmp(exo_link_wlan_label(NW_VIEW_AVAILABLE), "cached scan"));
    assert(!strcmp(exo_link_wlan_label(NW_VIEW_INVALID), "invalid"));
    printf("PASS: %u link rate cases, six boundaries and nine state labels\n", link_cases);
    struct exo_tm_registry registry = {0};
    unsigned tm_cases = 0;
    for (unsigned id = 0; id < EXO_TM_COUNT; ++id) {
        uint32_t interval = exo_tm_interval(id);
        assert(exo_tm_due(&registry, id, 0));
        assert(exo_tm_read(&registry, id, 0).state == EXO_TM_UNOBSERVED);
        for (unsigned i = 0; i < 1000; ++i) {
            uint32_t now = UINT32_MAX - 10000u + i * interval;
            int32_t value = i % 7 ? (int32_t)i : EXO_TM_NA;
            exo_tm_publish(&registry, id, now, value);
            struct exo_tm_sample latest = exo_tm_read(&registry, id, now);
            assert(latest.at_ms == now && latest.value == value);
            assert(latest.state == (i % 7 ? EXO_TM_VALID : EXO_TM_FAILED));
            assert(!exo_tm_due(&registry, id, now + interval - 1));
            assert(exo_tm_due(&registry, id, now + interval));
            assert(exo_tm_read(&registry, id, now + 3 * interval).state == EXO_TM_STALE);
            assert(exo_tm_read(&registry, id, now + 3 * interval).value == EXO_TM_NA);
            for (unsigned age = 0; age < EXO_TM_HISTORY && age <= i; ++age) {
                unsigned j = i - age;
                struct exo_tm_sample h = exo_tm_history(&registry, id, age);
                assert(h.at_ms == UINT32_MAX - 10000u + j * interval);
                assert(h.value == (j % 7 ? (int32_t)j : EXO_TM_NA));
                ++tm_cases;
            }
        }
        assert(exo_tm_history(&registry, id, EXO_TM_HISTORY).state == EXO_TM_UNOBSERVED);
    }
    assert(!exo_tm_due(&registry, EXO_TM_COUNT, 0));
    assert(exo_tm_read(&registry, EXO_TM_COUNT, 0).state == EXO_TM_UNOBSERVED);
    printf("PASS: %u timestamped telemetry history entries, wrap, failure and freshness\n", tm_cases);
    uint8_t wire[400];
    struct exo_tm_registry wire_registry = {0};
    memset(wire, 0xa5, sizeof wire);
    assert(!exo_tm_wire_snapshot(&wire_registry, 0, wire, EXO_TM_WIRE_SNAPSHOT_BYTES-1));
    assert(wire[0] == 0xa5);
    assert(exo_tm_wire_snapshot(&wire_registry, 0, wire, sizeof wire) == EXO_TM_WIRE_SNAPSHOT_BYTES);
    assert(wire[0] == 1 && wire[4] == EXO_TM_WIRE_V1_COUNT);
    uint8_t extended[EXO_TM_WIRE_V2_BYTES];
    exo_tm_publish(&wire_registry, EXO_TM_SAMPLER_OVERRUNS, 10, 7);
    assert(!exo_tm_wire_snapshot_version(&wire_registry,2,10,extended,sizeof extended-1));
    assert(!exo_tm_wire_snapshot_version(&wire_registry,4,10,extended,sizeof extended));
    uint8_t newest[EXO_TM_WIRE_V3_BYTES];
    exo_tm_publish(&wire_registry, EXO_TM_STATUS_DUTY_PPM, 10, 3000);
    assert(!exo_tm_wire_snapshot_version(&wire_registry,3,10,newest,sizeof newest-1));
    assert(exo_tm_wire_snapshot_version(&wire_registry,3,10,newest,sizeof newest)==492);
    assert(newest[0]==3 && newest[4]==30 && newest[476]==29 && newest[484]==0xb8 && newest[485]==0x0b && newest[488]==EXO_TM_VALID);
    assert(exo_tm_wire_snapshot_version(&wire_registry,2,10,extended,sizeof extended)==444);
    assert(extended[0]==2 && extended[4]==27 && extended[428]==26 && extended[436]==7 && extended[440]==EXO_TM_VALID);
    assert(wire[24] == EXO_TM_UNOBSERVED && wire[23] == 0x80);
    for (unsigned i=0;i<60;i++)
        exo_tm_publish(&wire_registry, EXO_TM_BAT_UA, 1000+i*5000, -(int32_t)i);
    assert(exo_tm_wire_history(&wire_registry, EXO_TM_BAT_UA, 0, 32, 0, 296000, wire, sizeof wire) == 400);
    assert(wire[8] == 32 && wire[20] == (uint8_t)-59);
    assert(exo_tm_wire_history(&wire_registry, EXO_TM_BAT_UA, 32, 32, 296000, 296000, wire, sizeof wire) == 352);
    assert(wire[8] == 28 && wire[20] == (uint8_t)-27);
    assert(!exo_tm_wire_history(&wire_registry, EXO_TM_BAT_UA, 32, 32, 295999, 296000, wire, sizeof wire));
    assert(!exo_tm_wire_history(&wire_registry, EXO_TM_BAT_UA, 0, 33, 0, 296000, wire, sizeof wire));
    assert(!exo_tm_wire_history(&wire_registry, EXO_TM_COUNT, 0, 32, 0, 296000, wire, sizeof wire));
    assert(!exo_tm_wire_history(&wire_registry, EXO_TM_BAT_UA, 0, 32, 0, 296000, wire, 399));
    exo_tm_publish(&wire_registry, EXO_TM_BAT_UA, 301000, -60);
    assert(!exo_tm_wire_history(&wire_registry, EXO_TM_BAT_UA, 32, 32, 296000, 301000, wire, sizeof wire));
    puts("PASS: telemetry wire size, signed value, paging, stale anchor and bounds");
    struct exo_tm_registry scheduled = {0};
    struct exo_tm_engine engine = {0};
    unsigned seen[EXO_TM_COUNT] = {0};
    uint32_t tick = UINT32_MAX - 15000u;
    assert(!exo_tm_engine_set_budget(&engine, 999));
    assert(!exo_tm_engine_set_budget(&engine, 10001));
    assert(exo_tm_engine_set_budget(&engine, 3000));
    for(unsigned i=0;i<1000;i++,tick+=5000u){
        assert(exo_tm_engine_pick(&engine,&scheduled,tick,0)==EXO_TM_COUNT);
        unsigned id=exo_tm_engine_pick(&engine,&scheduled,tick,1);
        assert(id>=EXO_TM_PCB_C&&id<=EXO_TM_EMC_KHZ);
        ++seen[id];
        exo_tm_publish(&scheduled,id,tick,100);
        exo_tm_engine_complete(&engine,tick,2000);
        assert(exo_tm_engine_pick(&engine,&scheduled,tick+1,1)==EXO_TM_COUNT);
    }
    for(unsigned id=EXO_TM_PCB_C;id<=EXO_TM_EMC_KHZ;id++)assert(seen[id]==250);
    assert(engine.runs==1000&&engine.overruns==0&&engine.peak_us==2000);
    for(unsigned i=0;i<4;i++){
        unsigned id=exo_tm_engine_pick(&engine,&scheduled,tick,1);
        assert(id<EXO_TM_COUNT);
        exo_tm_publish(&scheduled,id,tick,EXO_TM_NA);
        exo_tm_engine_complete(&engine,tick,4000);
        assert(engine.cooldown_ms==(i==0?10000u:i==1?20000u:40000u));
        assert(exo_tm_engine_pick(&engine,&scheduled,tick+engine.cooldown_ms-1,1)==EXO_TM_COUNT);
        tick+=engine.cooldown_ms;
    }
    assert(engine.overruns==4&&engine.peak_us==4000);
    unsigned resumed=exo_tm_engine_pick(&engine,&scheduled,tick,1);
    assert(resumed<EXO_TM_COUNT);
    exo_tm_engine_complete(&engine,tick,1000);
    assert(engine.cooldown_ms==4000);
    assert(exo_tm_engine_pick(&engine,&scheduled,tick+3999,1)==EXO_TM_COUNT);
    assert(exo_tm_engine_pick(&engine,&scheduled,tick+4900,1)<EXO_TM_COUNT);
    puts("PASS: 1000 scheduler ticks, fair rotation, wrap, disabled gate, backoff and recovery");
    struct exo_tm_registry paged = {0};
    uint8_t page[488];
    assert(EXO_TM_COUNT==31);
    assert(exo_tm_wire_page(&paged,0,0,0,page,sizeof page)==488);
    assert(page[0]==4 && page[4]==31 && page[12]==29 && page[16]==0);
    assert(exo_tm_wire_page(&paged,29,0,0,page,sizeof page)==56);
    assert(page[8]==29 && page[12]==2 && page[24]==29 && page[40]==30);
    exo_tm_publish(&paged,EXO_TM_ACTMON_BPMP_COUNT,10,1234);
    assert(!exo_tm_wire_page(&paged,29,0,10,page,sizeof page));
    assert(!exo_tm_wire_page(&paged,0,1,10,page,sizeof page));
    assert(!exo_tm_wire_page(&paged,31,1,10,page,sizeof page));
    assert(!exo_tm_wire_page(&paged,0,0,10,page,487));
    assert(exo_tm_wire_page(&paged,0,0,10,page,sizeof page)==488 && page[16]==1);
    assert(exo_tm_wire_page(&paged,29,1,10,page,sizeof page)==56);
    assert(page[40]==30 && page[48]==0xd2 && page[49]==4 && page[52]==EXO_TM_VALID);
    paged.generation=UINT32_MAX;
    exo_tm_publish(&paged,EXO_TM_ACTMON_BPMP_COUNT,20,4321);
    assert(paged.generation==1);
    puts("PASS: v4 paging, generation changes, bounds and wrap");
    return 0;
}
