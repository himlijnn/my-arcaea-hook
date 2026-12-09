#pragma once

#include <cstddef>
#include <cstdint>
#include "armcave.h"
#include "offset.hpp"

// 运行时外部符号绑定（全部集中置于文件开头，禁止函数体内 bind）
bind_func_by_sym(int, elf_access, (const char *pathname, int mode), "access");
bind_func_by_sym(void *, elf_dlsym, (void *handle, const char *symbol), "dlsym");
bind_func_by_sym(void *, elf_fopen, (const char *path, const char *mode), "fopen");
bind_func_by_sym(size_t, elf_fread, (void *ptr, size_t size, size_t nmemb, void *stream), "fread");
bind_func_by_sym(int, elf_fclose, (void *stream), "fclose");
bind_func_by_sym(void *, game_op_new, (size_t size), "_Znwm");
bind_func_by_sym(void, game_op_delete, (void *ptr), "_ZdlPv");

// 游戏内固定地址函数绑定
struct GameStr
{
    uint64_t hdr;
    uint64_t pad;
    uint64_t dataPtr;
};

struct SizeSret
{
    float w;
    float h;
    uint64_t pad0;
    uint64_t pad1;
};

bind_func_by_addr(void, game_str_ctor, (void *s, const char *text), OFF_StringCtor);
bind_func_by_addr(int, game_user_default_get_bool, (void *self, const char *key, int def), OFF_UserDefaultGetBool);
bind_func_by_addr(void, game_user_default_set_bool, (void *self, const char *key, int val), OFF_UserDefaultSetBool);
bind_func_by_addr(GameStr, game_user_default_get_string, (void *self, const char *key, GameStr *def), OFF_UserDefaultGetString);
bind_func_by_addr(void, game_user_default_set_string, (void *self, const char *key, GameStr *val), OFF_UserDefaultSetString);
bind_func_by_addr(GameStr, game_i18n, (const char *msgid), OFF_I18n);
bind_func_by_addr(void, game_add_category_header, (void *ctx, const GameStr *title), OFF_SettingsDialog_addCategoryHeader);
bind_func_by_addr(void *, game_create_option_row,
                  (const GameStr *, const GameStr *, const GameStr *,
                   void *, void *, void *, int),
                  OFF_SettingsOptionRow_create);
bind_func_by_addr(void *, game_create_settings_group, (void *ptrVec), OFF_SettingsGroup_create);
bind_func_by_addr(void, game_listview_push_back, (void *listView, void *item), OFF_ListView_pushBackCustomItem);
bind_func_by_addr(void, g_file_name_ctor, (void *obj, int charId), OFF_FileNameCtor);
bind_func_by_addr(void, g_ref_add, (void *obj), OFF_RefAdd);
bind_func_by_addr(void *, g_online_skill, (const void *gameStr), OFF_OnlineSkill);
bind_func_by_addr(void *, game_load_csb, (void *gameStr), OFF_CREATE_UI_NODE);
bind_func_by_addr(void, game_node_update_tree, (void *node), OFF_NodeUpdateTree);
bind_func_by_addr(void, game_label_set_string, (void *node, void *gameStr), OFF_LabelSetString);
bind_func_by_addr(void, game_label_set_color, (void *node, const void *color, int flag), OFF_LabelSetColor);
bind_func_by_addr(void *, game_make_fade_in, (float duration), OFF_MakeFadeIn);
bind_func_by_addr(void *, game_make_move_by, (const void *pos, float duration), OFF_MakeMoveBy);
bind_func_by_addr(void *, game_wrap_action, (void *action), OFF_WrapAction);
bind_func_by_addr(void *, game_spawn_create, (void *, void *, void *), OFF_SpawnCreate);
bind_func_by_addr(void, game_user_cell_animate_rating, (void *self, int delta), OFF_UserCellAnimateRating);
bind_func_by_addr(SizeSret, game_get_visible_size, (void), OFF_GetVisibleSize);

// 轻量字符串 / 内存 helper（避免 -target arm64-apple-macosx13.0 引入不兼容符号）
static inline size_t str_len(const char *s)
{
    size_t n = 0;
    if (!s)
        return 0;
    while (s[n])
        ++n;
    return n;
}

static inline int str_cmp(const char *a, const char *b)
{
    if (a == b)
        return 0;
    if (!a)
        return -1;
    if (!b)
        return 1;
    while (*a && (*a == *b))
    {
        ++a;
        ++b;
    }
    return static_cast<unsigned char>(*a) - static_cast<unsigned char>(*b);
}

static inline int str_cmp_n(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; ++i)
    {
        if (a[i] != b[i])
            return static_cast<unsigned char>(a[i]) - static_cast<unsigned char>(b[i]);
        if (a[i] == '\0')
            return 0;
    }
    return 0;
}

static inline const char *str_str(const char *haystack, const char *needle)
{
    if (!haystack || !needle || !*needle)
        return haystack;
    const size_t nlen = str_len(needle);
    for (size_t i = 0; haystack[i]; ++i)
    {
        if (str_cmp_n(haystack + i, needle, nlen) == 0)
            return haystack + i;
    }
    return nullptr;
}

static inline void mem_cpy(void *dst, const void *src, size_t n)
{
    auto *d = static_cast<unsigned char *>(dst);
    const auto *s = static_cast<const unsigned char *>(src);
    for (size_t i = 0; i < n; ++i)
        d[i] = s[i];
}

static inline void mem_set(void *dst, int val, size_t n)
{
    auto *d = static_cast<unsigned char *>(dst);
    const unsigned char v = static_cast<unsigned char>(val);
    for (size_t i = 0; i < n; ++i)
        d[i] = v;
}

// 游戏 ABI std::string Helper

inline bool gameStrIsLong(const GameStr *s)
{
    return (s->hdr & 1) != 0;
}

inline const char *gameStrText(const GameStr *s)
{
    return gameStrIsLong(s) ? reinterpret_cast<const char *>(s->dataPtr)
                            : reinterpret_cast<const char *>(s) + 1;
}

inline void gameOperatorDelete(void *p)
{
    if (p)
        game_op_delete(p);
}

inline void gameStrInit(GameStr *s, const char *text)
{
    game_str_ctor(s, text ? text : "");
}

inline void gameStrFree(GameStr *s)
{
    if (gameStrIsLong(s))
        gameOperatorDelete(reinterpret_cast<void *>(s->dataPtr));
}

class ScopedGameStr
{
public:
    explicit ScopedGameStr(const char *text)
    {
        gameStrInit(&str_, text);
    }

    ~ScopedGameStr()
    {
        gameStrFree(&str_);
    }

    ScopedGameStr(const ScopedGameStr &) = delete;
    ScopedGameStr &operator=(const ScopedGameStr &) = delete;

    GameStr *get() { return &str_; }
    const GameStr *get() const { return &str_; }
    const char *text() const { return gameStrText(&str_); }

private:
    GameStr str_ = {};
};

inline int gameGetBool(const char *key, int def)
{
    return game_user_default_get_bool(nullptr, key, def) ? 1 : 0;
}

inline void gameSetBool(const char *key, int value)
{
    game_user_default_set_bool(nullptr, key, value ? 1 : 0);
}

inline void gameGetString(const char *key, const char *def, char *out, size_t outSize)
{
    if (!out || outSize == 0)
        return;
    out[0] = 0;

    ScopedGameStr defStr(def);
    GameStr value = game_user_default_get_string(nullptr, key, defStr.get());

    const char *text = gameStrText(&value);
    const size_t len = text ? str_len(text) : 0;
    if (len >= outSize)
    {
        mem_cpy(out, text, outSize - 1);
        out[outSize - 1] = 0;
    }
    else
    {
        mem_cpy(out, text, len);
        out[len] = 0;
    }
    gameStrFree(&value);
}

inline void gameSetString(const char *key, const char *value)
{
    ScopedGameStr str(value);
    game_user_default_set_string(nullptr, key, str.get());
}

inline void *gameVslot(const void *obj, size_t byteOffset)
{
    if (!obj)
        return nullptr;
    void *const *vt = *reinterpret_cast<void *const *const *>(obj);
    if (!vt)
        return nullptr;
    return *reinterpret_cast<void *const *>(reinterpret_cast<const char *>(vt) + byteOffset);
}

template <typename Fn, typename... Args>
inline auto gameVcall(void *obj, size_t byteOffset, Args... args) -> decltype(auto)
{
    auto fn = reinterpret_cast<Fn>(gameVslot(obj, byteOffset));
    return fn(obj, args...);
}

template <typename Fn>
inline bool withGameStr(const char *text, Fn fn)
{
    GameStr str;
    gameStrInit(&str, text);
    const bool ok = fn(&str);
    gameStrFree(&str);
    return ok;
}

inline void *childByName(void *root, const char *name)
{
    if (!root)
        return nullptr;
    void *found = nullptr;
    withGameStr(name, [&](void *str)
                {
        found = gameVcall<void *(*)(void *, void *)>(root, OFF_VT_GET_CHILD, str);
        return true; });
    return found;
}

inline void callGetVisibleSize(float out[2])
{
    SizeSret res = game_get_visible_size();
    out[0] = res.w;
    out[1] = res.h;
}

// 前向声明（跨模块调用）
int settingsIsAutoPlay(void);
int settingsIsShowPotential(void);
int settingsIsAwakened(int id);
int settingsIsKonzetsuAny(void);
void settingsSetAwaken(int id, int on);

namespace getPrefs
{
    void Awakened(void);
    void AutoPlay(void);
    void ShowPotential(void);
    void Konzetsu(void);
}

namespace setPrefs
{
    void Awakened(void);
    void AutoPlay(void);
    void ShowPotential(void);
    void Konzetsu(void);
}

void autoplayApply(int on);
void securityApply(int on);
int securityIsNotSaved(void);
void potentialOnToggled(int on);
void konzetsuApply(int index, int on);
