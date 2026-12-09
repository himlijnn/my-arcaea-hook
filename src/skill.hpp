#pragma once

#include "game.hpp"

typedef int64_t (*PFN_RenderCharUI)(int64_t a1);
static PFN_RenderCharUI g_orig_render_char_ui = nullptr;

static inline const CharInfo *findChar(int id)
{
    for (int i = 0; i < g_char_num; i++)
        if (g_char_info[i].id == id)
            return &g_char_info[i];
    return nullptr;
}

static inline bool hasUncap(int id)
{
    const CharInfo *ci = findChar(id);
    return ci && ci->has_uncap;
}

static inline const char *skillIdForChar(int cid, bool uncap)
{
    const CharInfo *ci = findChar(cid);
    if (!ci)
        return nullptr;
    if (uncap && ci->skill_id_uncap[0])
        return ci->skill_id_uncap;
    return ci->skill_id[0] ? ci->skill_id : nullptr;
}

static inline bool buildOnlineSkill(int64_t obj, const char *skillId)
{
    if (!obj || !skillId || !*skillId)
        return false;
    GameStr name = {};
    gameStrInit(&name, skillId);
    void *ab = g_online_skill(&name);
    gameStrFree(&name);

    if (!ab)
        return false;

    g_ref_add(ab);
    *reinterpret_cast<void **>(obj + OFF_CHAR_OBJ_ABILITY) = ab;
    return true;
}

static inline void rebuildSkill(int64_t obj, int cid)
{
    const CharInfo *ci = findChar(cid);
    if (!obj || !ci)
        return;
    if (!ci->skill_id_uncap[0])
        return;
    const char *sid = settingsIsAwakened(cid) ? ci->skill_id_uncap : ci->skill_id;

    if (!sid[0] || !buildOnlineSkill(obj, sid))
        *reinterpret_cast<void **>(obj + OFF_CHAR_OBJ_ABILITY) = nullptr;
}

static inline void setNodeVisible(int64_t node_addr_field, bool vis)
{
    void *node = *(void **)(node_addr_field);
    if (!node || !*(void **)node)
        return;
    typedef void (*SV)(void *, bool);
    SV sv = *(SV *)((char *)*(void **)node + OFF_VT_SET_VISIBLE);
    if (sv)
        sv(node, vis);
}

static inline void setWidgetEnabled(int64_t node_addr_field, bool en)
{
    void *node = *(void **)(node_addr_field);
    if (!node || !*(void **)node)
        return;
    typedef void (*SE)(void *, bool);
    SE se = *(SE *)((char *)*(void **)node + OFF_VT_SET_ENABLED);
    if (se)
        se(node, en);
}

static inline void forceAwakenUi(int64_t a1, int64_t obj, int cid)
{
    if (!obj || cid < 0 || cid >= g_char_num || !hasUncap(cid))
        return;
    setNodeVisible(a1 + OFF_CHAR_UI_AWAKEN_ICON, true);
    setNodeVisible(a1 + OFF_CHAR_UI_AWAKEN_TEXT, true);
    setNodeVisible(a1 + OFF_CHAR_UI_AWAKEN_BTN, true);
    setWidgetEnabled(a1 + OFF_CHAR_UI_AWAKEN_BTN, true);
}

extern "C" int64_t onRenderCharUI(int64_t a1, PFN_RenderCharUI orig)
{
    g_orig_render_char_ui = orig;
    getPrefs::Awakened();

    int64_t ret = orig(a1);

    int64_t obj = a1 ? *(int64_t *)(a1 + OFF_CHAR_UI_OBJ) : 0;
    int cid = obj ? *(int *)(obj + OFF_CHAR_OBJ_ID) : -1;
    forceAwakenUi(a1, obj, cid);
    return ret;
}

extern "C" int onAwakenCheck(int64_t a1)
{
    int cid = a1 ? *(int *)(a1 + OFF_CHAR_OBJ_ID) : -1;
    if (cid >= 0 && cid < g_char_num && hasUncap(cid))
        return 1;

    return (a1 && *reinterpret_cast<const uint64_t *>(a1 + 0x118) != 0) ? 1 : 0;
}

extern "C" int64_t onModifyCharState(int64_t a1, int64_t a2, char a3, char a4, char a5,
                                     int64_t (*orig)(int64_t, int64_t, char, char, char),
                                     uintptr_t lr)
{
    const uintptr_t awakenCaller = resolve_addr(OFF_AWAKEN_CALLER);

    getPrefs::Awakened();

    int cid = a2 ? *(int *)(a2 + OFF_CHAR_OBJ_ID) : -1;
    if (lr == awakenCaller && cid >= 0 && cid < g_char_num && hasUncap(cid))
    {
        settingsSetAwaken(cid, !settingsIsAwakened(cid));
        const int on = settingsIsAwakened(cid);
        *(uint8_t *)(a2 + OFF_CHAR_OBJ_AWAKEN_FORM) = (uint8_t)on;
        *(uint8_t *)(a2 + OFF_CHAR_OBJ_AWAKEN_FLAG) = (uint8_t)on;
        *(int *)(a2 + OFF_CHAR_OBJ_TYPE) = on;
        *(uint8_t *)(a2 + OFF_CHAR_OBJ_AWAKEN_ICON) = (uint8_t)(on ? 0 : 1);
        *(int *)(a2 + OFF_CHAR_OBJ_LEVEL) = 30;
        rebuildSkill(a2, cid);
    }

    return orig(a1, a2, a3, a4, a5);
}

extern "C" int64_t onRefreshCharState(int64_t a1, char a2, int64_t (*orig)(int64_t, char), uintptr_t lr)
{
    const uintptr_t awakenCall = resolve_addr(OFF_AWAKEN_CALL);

    getPrefs::Awakened();

    int64_t obj = a1 ? *(int64_t *)(a1 + OFF_CHAR_UI_OBJ) : 0;
    int cid = obj ? *(int *)(obj + OFF_CHAR_OBJ_ID) : -1;
    bool isAwakenBtn = (lr == awakenCall);

    int64_t ret = orig(a1, a2);

    if (obj && cid >= 0 && cid < g_char_num && hasUncap(cid))
    {
        const int on = settingsIsAwakened(cid);
        if (isAwakenBtn)
            *(uint8_t *)(obj + OFF_CHAR_OBJ_AWAKEN_FORM) = (uint8_t)on;
        *(uint8_t *)(obj + OFF_CHAR_OBJ_AWAKEN_ICON) = (uint8_t)(on ? 0 : 1);
        *(int *)(obj + OFF_CHAR_OBJ_LEVEL) = 30;
    }

    if (isAwakenBtn && g_orig_render_char_ui)
        onRenderCharUI(a1, g_orig_render_char_ui);

    return ret;
}

extern "C" int64_t setupSkill(int64_t obj, int char_id)
{
    getPrefs::Awakened();
    getPrefs::AutoPlay();
    getPrefs::Konzetsu();

    *reinterpret_cast<int *>(obj + OFF_CHAR_OBJ_ID) = char_id;
    *reinterpret_cast<uint8_t *>(obj + OFF_CHAR_OBJ_AWAKEN_FORM) = 0;
    if (hasUncap(char_id))
        *reinterpret_cast<uint8_t *>(obj + OFF_CHAR_OBJ_AWAKEN_FORM) = (uint8_t)settingsIsAwakened(char_id);

    g_file_name_ctor(reinterpret_cast<void *>(obj), char_id);

    const CharInfo *ci = findChar(char_id);

    if (!ci && char_id != -1)
        return 0;

    int v5 = 0;
    switch (char_id)
    {
    case 3:
    case 6:
        v5 = 2;
        break;
    case 31:
    case 32:
    case 38:
    case 51:
    case 52:
    case 60:
    case 74:
        v5 = 1;
        break;
    default:
        break;
    }

    if (ci)
    {
        const bool uncap = settingsIsAwakened(char_id) != 0;
        const char *sid = skillIdForChar(char_id, uncap);
        if (sid)
            buildOnlineSkill(obj, sid);
    }

    *reinterpret_cast<int *>(obj + OFF_CHAR_OBJ_TYPE) = v5;
    *reinterpret_cast<int *>(obj + OFF_CHAR_OBJ_LEVEL) = hasUncap(char_id) ? 30 : 20;

    if (char_id >= 0 && char_id < g_char_num && hasUncap(char_id))
    {
        const int on = settingsIsAwakened(char_id);
        *reinterpret_cast<int *>(obj + OFF_CHAR_OBJ_TYPE) = on;
        *reinterpret_cast<uint8_t *>(obj + OFF_CHAR_OBJ_AWAKEN_ICON) = (uint8_t)(on ? 0 : 1);
    }
    return 1;
}

struct FakeUserSlot
{
    uint8_t pad[0x28];
    uint8_t name[24];
    uint8_t tail[0x28];
};

extern "C" FakeUserSlot g_fake_user =
    []() constexpr
{
    FakeUserSlot slot = {};
    constexpr size_t n = sizeof(CHAR101USERNAME) - 1;
    slot.name[0] = static_cast<uint8_t>(n << 1);
    for (size_t i = 0; i < n; i++)
        slot.name[1 + i] = static_cast<uint8_t>(CHAR101USERNAME[i]);
    return slot;
}();
