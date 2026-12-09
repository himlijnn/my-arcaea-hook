#pragma once

#include "game.hpp"

static constexpr char PREF_KEY_AUTOPLAY[] = "autoPlay";
static constexpr char PREF_KEY_SHOWPOTENTIAL[] = "showPotential";
static constexpr char PREF_KEY_AWAKENED[] = "awakened";
static constexpr char PREF_KEY_KONZETSU[3][24] = {
    "konzetsuChallenge1",
    "konzetsuChallenge2",
    "konzetsuChallenge3",
};

static int g_autoPlay = 0;
static int g_showPotential = 1;
static uint8_t g_awaken[g_char_num] = {0};
static int g_konzetsu[3] = {0, 0, 0};
static bool g_autoPlayLoaded = false;
static bool g_showPotentialLoaded = false;
static bool g_awakenLoaded = false;
static bool g_konzetsuLoaded = false;

int settingsIsAutoPlay(void) { return g_autoPlay; }
int settingsIsShowPotential(void) { return g_showPotential; }
int settingsIsAwakened(int id) { return (id >= 0 && id < g_char_num) ? g_awaken[id] : 0; }
int settingsIsKonzetsuAny(void) { return (g_konzetsu[0] || g_konzetsu[1] || g_konzetsu[2]) ? 1 : 0; }

static inline void applyToggle(int on)
{
    autoplayApply(on);
#if enableSecurityHook
    securityApply(on);
#endif
}

void settingsSetAwaken(int id, int on)
{
    if (id < 0 || id >= g_char_num)
        return;
    g_awaken[id] = on ? 1 : 0;
    setPrefs::Awakened();
}

namespace getPrefs
{
    void Awakened()
    {
        if (g_awakenLoaded)
            return;
        g_awakenLoaded = true;

        char buf[512];
        gameGetString(PREF_KEY_AWAKENED, "", buf, sizeof(buf));
        mem_set(g_awaken, 0, sizeof(g_awaken));

        int id = -1;
        for (const char *ch = buf;; ++ch)
        {
            if (*ch >= '0' && *ch <= '9')
            {
                id = (id < 0 ? 0 : id) * 10 + (*ch - '0');
                if (id >= g_char_num)
                    id = g_char_num;
                continue;
            }
            if (id >= 0 && id < g_char_num)
                g_awaken[id] = 1;
            id = -1;
            if (!*ch)
                break;
        }
    }

    void AutoPlay()
    {
        if (g_autoPlayLoaded)
            return;
        g_autoPlayLoaded = true;
        g_autoPlay = gameGetBool(PREF_KEY_AUTOPLAY, 0);
        applyToggle(g_autoPlay);
    }

    void ShowPotential()
    {
        if (g_showPotentialLoaded)
            return;
        g_showPotentialLoaded = true;
        g_showPotential = gameGetBool(PREF_KEY_SHOWPOTENTIAL, 1);
    }

    void Konzetsu()
    {
        if (g_konzetsuLoaded)
            return;
        g_konzetsuLoaded = true;
        for (int i = 0; i < 3; ++i)
        {
            g_konzetsu[i] = gameGetBool(PREF_KEY_KONZETSU[i], 0);
            konzetsuApply(i + 1, g_konzetsu[i]);
        }
#if enableSecurityHook && enableKonzetsuSecurityHook
        securityApply(settingsIsKonzetsuAny());
#endif
    }
} // namespace getPrefs

namespace setPrefs
{
    void Awakened()
    {
        char value[512];
        value[0] = 0;
        size_t len = 0;

        for (int id = 0; id < g_char_num; id++)
        {
            if (!g_awaken[id])
                continue;

            char tmp[16];
            int tlen = 0;
            int v = id;
            do
            {
                tmp[tlen++] = static_cast<char>('0' + (v % 10));
                v /= 10;
            } while (v > 0);

            const size_t need = (len ? 1u : 0u) + static_cast<size_t>(tlen);
            if (len + need >= sizeof(value))
                break;
            if (len)
                value[len++] = ',';
            while (tlen > 0)
                value[len++] = tmp[--tlen];
            value[len] = 0;
        }

        gameSetString(PREF_KEY_AWAKENED, value);
    }

    void AutoPlay() { gameSetBool(PREF_KEY_AUTOPLAY, g_autoPlay); }
    void ShowPotential() { gameSetBool(PREF_KEY_SHOWPOTENTIAL, g_showPotential); }
    void Konzetsu()
    {
        for (int i = 0; i < 3; ++i)
            gameSetBool(PREF_KEY_KONZETSU[i], g_konzetsu[i]);
    }
} // namespace setPrefs

extern "C" int onAutoPlayGet(void *callable)
{
    (void)callable;
    getPrefs::AutoPlay();
    return g_autoPlay;
}

extern "C" int onAutoPlayTap(void *callable)
{
    (void)callable;
    g_autoPlay = g_autoPlay ? 0 : 1;
    applyToggle(g_autoPlay);
    setPrefs::AutoPlay();
    return g_autoPlay;
}

extern "C" int onShowPotentialGet(void *callable)
{
    (void)callable;
    getPrefs::ShowPotential();
    return g_showPotential ? 1 : 0;
}

extern "C" int onShowPotentialTap(void *callable)
{
    (void)callable;
    g_showPotential = g_showPotential ? 0 : 1;
    setPrefs::ShowPotential();
    potentialOnToggled(g_showPotential);
    return g_showPotential ? 1 : 0;
}

typedef void (*PFN_OrigCreditsLine)(void *, void *, int, int, int, float);

struct CreditLine
{
    char text[48];
    int head;
    int font;
    float scale;
};

static const CreditLine kParticleArts[] = {
    {"\"Particle Arts\"", 0, 30, 0.5f},
    {"Performed by Virtual Self", 1, 24, 0.5f},
    {"Written by Porter Robinson", 1, 24, 0.5f},
    {"Courtesy of Virtual Self and mtheory", 1, 24, 0.5f},
    {"By arrangement with Hidden Track Music", 1, 24, 0.5f},
    {" ", 1, 30, 1.0f},
};

static inline void addCreditLine(void *ctx, const CreditLine &line, PFN_OrigCreditsLine orig)
{
    ScopedGameStr text(line.text);
    orig(ctx, text.get(), line.head, 0, line.font, line.scale);
}

extern "C" void onCreditsLine(void *ctx, void *str, int head, int x3, int font, float scale, PFN_OrigCreditsLine orig)
{
    const bool isAnchor = str &&
                          str_cmp(gameStrText(static_cast<const GameStr *>(str)),
                                  "\"Scarlet Cage\"") == 0;
    if (isAnchor)
        for (const CreditLine &line : kParticleArts)
            addCreditLine(ctx, line, orig);

    orig(ctx, str, head, x3, font, scale);
}

// Login UI hide

static constexpr char kLoginHide[2][20] = {
    "login_button",
    "register_button",
};

static inline void hideLoginParts(void *root)
{
    typedef void *(*PFN_GetChildByName)(void *, void *);
    typedef void (*PFN_SetBool)(void *, int);

    auto getChildByName = reinterpret_cast<PFN_GetChildByName>(gameVslot(root, OFF_VT_GET_CHILD));
    if (!getChildByName)
        return;

    for (const char *name : kLoginHide)
    {
        ScopedGameStr gameName(name);
        void *child = getChildByName(root, gameName.get());
        if (!child)
            continue;

        auto setEnabled = reinterpret_cast<PFN_SetBool>(gameVslot(child, OFF_VT_SET_ENABLED));
        if (setEnabled)
            setEnabled(child, 0);

        auto setVisible = reinterpret_cast<PFN_SetBool>(gameVslot(child, OFF_VT_SET_VISIBLE));
        if (setVisible)
            setVisible(child, 0);
    }
}

extern "C" void *onCreateUiNode(void *path, void *(*orig)(void *))
{
    void *node = orig(path);

    if (node && path && str_str(gameStrText(static_cast<const GameStr *>(path)), "LoggedOutNetwork"))
        hideLoginParts(node);

    return node;
}

// Challenge category
namespace
{
    struct GameIntFuncImpl
    {
        void *const *vtable;
        int index;
        int (*fn)(int);
        uint64_t pad;
    };

    struct GameIntFunction
    {
        GameIntFuncImpl impl;
        void *bound;
    };

    static void funcDtorNoop(void *) {}
    static void funcDestroyDealloc(void *self) { gameOperatorDelete(self); }

    static void funcCloneInto(const void *src, void *dst)
    {
        mem_cpy(dst, src, sizeof(GameIntFuncImpl));
    }

    static void *funcCloneAlloc(const void *src)
    {
        void *dst = game_op_new(sizeof(GameIntFuncImpl));
        if (dst)
            mem_cpy(dst, src, sizeof(GameIntFuncImpl));
        return dst;
    }

    static int funcInvoke(void *self)
    {
        auto *f = static_cast<GameIntFuncImpl *>(self);
        return f->fn(f->index);
    }

    static void *kGameIntFuncVtable[12] = {nullptr};
    static bool kGameIntFuncVtableInited = false;

    static inline void makeGameIntFunction(GameIntFunction *out, int index, int (*fn)(int))
    {
        if (!kGameIntFuncVtableInited)
        {
            kGameIntFuncVtableInited = true;
            kGameIntFuncVtable[0] = reinterpret_cast<void *>(&funcDtorNoop);
            kGameIntFuncVtable[1] = reinterpret_cast<void *>(&funcDtorNoop);
            kGameIntFuncVtable[2] = reinterpret_cast<void *>(&funcCloneAlloc);
            kGameIntFuncVtable[3] = reinterpret_cast<void *>(&funcCloneInto);
            kGameIntFuncVtable[4] = reinterpret_cast<void *>(&funcDtorNoop);
            kGameIntFuncVtable[5] = reinterpret_cast<void *>(&funcDestroyDealloc);
            kGameIntFuncVtable[6] = reinterpret_cast<void *>(&funcInvoke);
        }
        mem_set(out, 0, sizeof(*out));
        out->impl.vtable = kGameIntFuncVtable;
        out->impl.index = index;
        out->impl.fn = fn;
        out->bound = &out->impl;
    }

    static int onKonzetsuGet(int index)
    {
        getPrefs::Konzetsu();
        return (index >= 0 && index < 3) ? (g_konzetsu[index] ? 1 : 0) : 0;
    }

    static int onKonzetsuTap(int index)
    {
        if (index < 0 || index >= 3)
            return 0;
        g_konzetsu[index] = g_konzetsu[index] ? 0 : 1;
        konzetsuApply(index + 1, g_konzetsu[index]);
#if enableSecurityHook && enableKonzetsuSecurityHook
        securityApply(settingsIsKonzetsuAny());
#endif
        setPrefs::Konzetsu();
        return g_konzetsu[index] ? 1 : 0;
    }

    struct CategoryHeaderCtx
    {
        void *settingsDialog;
        float height;
    };

    struct GameStrVec
    {
        GameStr *begin;
        GameStr *end;
        GameStr *cap;
    };

    struct GamePtrVec
    {
        void **begin;
        void **end;
        void **cap;
    };

    struct KonzetsuItemDesc
    {
        char titleMsgId[24];
        char descMsgId[48];
    };

    static const KonzetsuItemDesc kKonzetsuItems[3] = {
        {"I: Obscure Path", "Grow a sense for the imperceptible."},
        {"II: Twisting Path", "Slip free from time."},
        {"III: Vast Path", "Reorient the world."},
    };
} // namespace

extern "C" void *onCreateMainContentBase(void *self, int flag, void *(*orig)(void *, int))
{
    void *listView = orig(self, flag);
    if (!listView)
        return listView;

    getPrefs::Konzetsu();

    CategoryHeaderCtx headerCtx = {self, 70.0f};
    GameStr catTitle = game_i18n("Challenge");
    game_add_category_header(&headerCtx, &catTitle);
    gameStrFree(&catTitle);

    GameStr opts[2] = {game_i18n("Disabled"), game_i18n("Enabled")};
    GameStrVec optVec = {opts, opts + 2, opts + 2};

    void *rows[3] = {nullptr, nullptr, nullptr};
    ScopedGameStr emptyWarn("");
    for (int i = 0; i < 3; ++i)
    {
        GameStr title = game_i18n(kKonzetsuItems[i].titleMsgId);
        GameStr desc = game_i18n(kKonzetsuItems[i].descMsgId);

        GameIntFunction getterFn;
        GameIntFunction tapFn;
        makeGameIntFunction(&getterFn, i, &onKonzetsuGet);
        makeGameIntFunction(&tapFn, i, &onKonzetsuTap);

        rows[i] = game_create_option_row(
            &title, &desc, emptyWarn.get(),
            &tapFn, &optVec, &getterFn, 0);

        gameStrFree(&desc);
        gameStrFree(&title);
    }

    gameStrFree(&opts[0]);
    gameStrFree(&opts[1]);

    GamePtrVec rowVec = {rows, rows + 3, rows + 3};
    void *groupNode = game_create_settings_group(&rowVec);
    if (groupNode)
        game_listview_push_back(listView, groupNode);

    return listView;
}
