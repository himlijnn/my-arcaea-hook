#pragma once

#include "game.hpp"

static inline const char *st3Path(void)
{
    static char path[256] = {0};
    if (path[0])
        return path;

    char pkg[128] = {0};
    void *fp = elf_fopen("/proc/self/cmdline", "rb");
    if (fp)
    {
        const size_t n = elf_fread(pkg, 1, sizeof(pkg) - 1, fp);
        elf_fclose(fp);
        if (n == 0)
            pkg[0] = 0;
    }
    if (pkg[0] == 0)
        mem_cpy(pkg, PACKAGE_NAME, sizeof(PACKAGE_NAME));

    static constexpr char kObbPre[] = "/sdcard/Android/obb/";
    static constexpr char kObbSuf[] = "/st3";
    const size_t preLen = sizeof(kObbPre) - 1;
    const size_t pkgLen = str_len(pkg);
    const size_t sufLen = sizeof(kObbSuf) - 1;
    if (preLen + pkgLen + sufLen + 1 <= sizeof(path))
    {
        mem_cpy(path, kObbPre, preLen);
        mem_cpy(path + preLen, pkg, pkgLen);
        mem_cpy(path + preLen + pkgLen, kObbSuf, sufLen + 1);
    }
    return path;
}

static constexpr size_t kOffCellUser = OFF_CELL_USER;
static constexpr size_t kOffCellKind = OFF_CELL_KIND;
static constexpr size_t kOffCellRoot = OFF_CELL_ROOT;
static constexpr size_t kOffUserPtt = OFF_USER_PTT;

static constexpr int kKindOnline = 2;
static constexpr int kKindOffline = 3;

static const int64_t kUnit = 3000000;
static const int64_t kUnitToShown = 180000;
static const int64_t kConstToUnit = 300000;

static const int kScoreMax = 10000000;
static const int kScoreHigh = 9800000;
static const int kScoreBase = 9500000;

static const int kBestCount = 50;
static const int kBestTopCount = 10;

static const int kMaxDifficulty = 5;
static const int kMaxEntries = 4096;
static const int kMaxSongIdLen = 48;

static const int64_t kPttFailed = -2;
static const int kPttNoData = -1;

namespace
{
    struct Sqlite3
    {
        int (*open_v2)(const char *, void **, int, const char *) = nullptr;
        int (*prepare_v2)(void *, const char *, int, void **, const char **) = nullptr;
        int (*step)(void *) = nullptr;
        int (*finalize)(void *) = nullptr;
        int (*close)(void *) = nullptr;
        int (*column_int)(void *, int) = nullptr;
        const unsigned char *(*column_text)(void *, int) = nullptr;
        bool ok = false;
    };

    Sqlite3 g_sqlite;

    const int kSqliteOk = 0;
    const int kSqliteRow = 100;
    const int kSqliteDone = 101;
    const int kSqliteOpenReadOnly = 0x00000001;

    bool loadSqlite()
    {
        if (g_sqlite.ok)
            return true;

        void *sym = nullptr;
#define ARC_LOAD_SQLITE(field, name) \
    sym = elf_dlsym(nullptr, name);  \
    if (!sym)                        \
        return false;                \
    g_sqlite.field = reinterpret_cast<decltype(g_sqlite.field)>(sym)

        ARC_LOAD_SQLITE(open_v2, "sqlite3_open_v2");
        ARC_LOAD_SQLITE(prepare_v2, "sqlite3_prepare_v2");
        ARC_LOAD_SQLITE(step, "sqlite3_step");
        ARC_LOAD_SQLITE(finalize, "sqlite3_finalize");
        ARC_LOAD_SQLITE(close, "sqlite3_close");
        ARC_LOAD_SQLITE(column_int, "sqlite3_column_int");
        ARC_LOAD_SQLITE(column_text, "sqlite3_column_text");

#undef ARC_LOAD_SQLITE

        g_sqlite.ok = true;
        return true;
    }
} // namespace

static inline int lookupConstantX10(const char *songId, int difficulty)
{
    if (!songId || difficulty < 0 || difficulty >= kMaxDifficulty)
        return 0;

    int lo = 0;
    int hi = kSongConstantCount - 1;
    while (lo <= hi)
    {
        const int mid = lo + (hi - lo) / 2;
        const SongConstant &e = kSongConstants[mid];
        const int cmp = str_cmp(e.songId, songId);
        if (cmp < 0)
        {
            lo = mid + 1;
            continue;
        }
        if (cmp > 0)
        {
            hi = mid - 1;
            continue;
        }
        switch (difficulty)
        {
        case 0:
            return e.pst;
        case 1:
            return e.prs;
        case 2:
            return e.ftr;
        case 3:
            return e.byd;
        case 4:
            return e.etr;
        default:
            return 0;
        }
    }
    return 0;
}

static inline int64_t playPttUnit(int constantX10, int score, int clearType)
{
    int64_t value = static_cast<int64_t>(constantX10) * kConstToUnit;

    if (score >= kScoreMax)
        value += 2 * kUnit;
    else if (score >= kScoreHigh)
        value += kUnit + static_cast<int64_t>(score - kScoreHigh) * 15;
    else
        value += static_cast<int64_t>(score - kScoreBase) * 10;

    if (clearType != 0)
        value += 600000;

    return value < 0 ? 0 : value;
}

struct PlayEntry
{
    int songIdOffset;
    int difficulty;
    int score;
    int clearType;
};

static char g_songIdPool[kMaxEntries * kMaxSongIdLen];
static int g_songIdPoolUsed = 0;
static int64_t g_playPtt[kMaxEntries];
static PlayEntry g_plays[kMaxEntries];

static inline bool readPlays(void *db, PlayEntry *plays, int &playCount)
{
    static const char kSql[] =
        "SELECT s.songId, s.songDifficulty, s.score, IFNULL(c.clearType, 0)"
        " FROM scores s"
        " LEFT JOIN cleartypes c"
        " ON c.songId = s.songId AND c.songDifficulty = s.songDifficulty";

    void *stmt = nullptr;
    if (g_sqlite.prepare_v2(db, kSql, -1, &stmt, nullptr) != kSqliteOk)
        return false;

    playCount = 0;
    int src = kSqliteRow;
    while ((src = g_sqlite.step(stmt)) == kSqliteRow && playCount < kMaxEntries)
    {
        const unsigned char *text = g_sqlite.column_text(stmt, 0);
        if (!text)
            continue;

        const size_t len = str_len(reinterpret_cast<const char *>(text));
        if (len == 0 || len >= static_cast<size_t>(kMaxSongIdLen))
            continue;
        if (g_songIdPoolUsed + static_cast<int>(len) + 1 > static_cast<int>(sizeof(g_songIdPool)))
            continue;

        const int offset = g_songIdPoolUsed;
        mem_cpy(g_songIdPool + offset, text, len + 1);
        g_songIdPoolUsed += static_cast<int>(len) + 1;

        PlayEntry &e = plays[playCount++];
        e.songIdOffset = offset;
        e.difficulty = g_sqlite.column_int(stmt, 1);
        e.score = g_sqlite.column_int(stmt, 2);
        e.clearType = g_sqlite.column_int(stmt, 3);
    }

    const bool stepOk = (src == kSqliteRow || src == kSqliteDone);
    g_sqlite.finalize(stmt);
    return stepOk;
}

static inline int64_t computePttUnit(void)
{
    if (!loadSqlite())
        return kPttFailed;

    void *db = nullptr;
    if (g_sqlite.open_v2(st3Path(), &db, kSqliteOpenReadOnly, nullptr) != kSqliteOk || !db)
    {
        if (db)
            g_sqlite.close(db);
        return kPttFailed;
    }

    g_songIdPoolUsed = 0;
    int playCount = 0;
    const bool playsOk = readPlays(db, g_plays, playCount);
    g_sqlite.close(db);

    if (!playsOk)
        return kPttFailed;
    if (playCount <= 0)
        return 0;

    int valueCount = 0;
    for (int i = 0; i < playCount; ++i)
    {
        const int constantX10 =
            lookupConstantX10(g_songIdPool + g_plays[i].songIdOffset, g_plays[i].difficulty);
        if (constantX10 <= 0)
            continue;

        const int64_t value = playPttUnit(constantX10, g_plays[i].score, g_plays[i].clearType);
        if (value <= 0)
            continue;
        g_playPtt[valueCount++] = value;
    }

    if (valueCount <= 0)
        return 0;

    for (int i = 1; i < valueCount; ++i)
    {
        const int64_t key = g_playPtt[i];
        int j = i - 1;
        while (j >= 0 && g_playPtt[j] < key)
        {
            g_playPtt[j + 1] = g_playPtt[j];
            --j;
        }
        g_playPtt[j + 1] = key;
    }

    int64_t sum = 0;
    for (int i = 0; i < valueCount && i < kBestCount; ++i)
        sum += g_playPtt[i];
    for (int i = 0; i < valueCount && i < kBestTopCount; ++i)
        sum += g_playPtt[i];

    return sum;
}

static int g_cached = 0;
static bool g_attempted = false;

static inline int pttGetX1000(void)
{
    if (g_attempted)
        return g_cached;

    const int64_t unit = computePttUnit();
    if (unit == kPttFailed)
        return -2;

    int64_t shown = unit / kUnitToShown;
    if (shown < 0)
        shown = 0;
    g_cached = static_cast<int>(shown);
    g_attempted = true;
    return g_cached;
}

static inline void pttInvalidate(void)
{
    g_attempted = false;
    g_cached = 0;
}

static inline bool showPotentialOn(void)
{
    getPrefs::ShowPotential();
    return settingsIsShowPotential() != 0;
}

typedef uintptr_t (*PFN_RatingPanel)(void *);
static PFN_RatingPanel g_orig_rating_panel = nullptr;

static void *g_topBar = nullptr;
static int g_shownPtt = -1;
static int g_pendingDelta = 0;
static int g_pendingPtt = -1;
static bool g_pendingValid = false;
static void *g_lastPanel = nullptr;

struct PanelPatch
{
    int oldPtt = 0;
    bool pttFilled = false;
};

static inline void preparePanel(void *self, PanelPatch &patch, int ptt, bool onlyOurs)
{
    *reinterpret_cast<int *>(static_cast<char *>(self) + kOffCellKind) = kKindOnline;

    void *user = *reinterpret_cast<void **>(static_cast<char *>(self) + kOffCellUser);
    if (!user)
        return;

    if (onlyOurs && g_pendingValid && g_pendingDelta != 0 && g_shownPtt >= 0)
        ptt = g_shownPtt;

    int *field = reinterpret_cast<int *>(static_cast<char *>(user) + kOffUserPtt);
    patch.oldPtt = *field;
    *field = ptt;
    patch.pttFilled = true;
}

static inline void restorePanel(void *self, const PanelPatch &patch)
{
    *reinterpret_cast<int *>(static_cast<char *>(self) + kOffCellKind) = kKindOffline;

    if (!patch.pttFilled)
        return;

    void *user = *reinterpret_cast<void **>(static_cast<char *>(self) + kOffCellUser);
    if (!user)
        return;
    *reinterpret_cast<int *>(static_cast<char *>(user) + kOffUserPtt) = patch.oldPtt;
}

static inline void *panelRootOf(void *panel)
{
    return *reinterpret_cast<void **>(static_cast<char *>(panel) + kOffCellRoot);
}

static inline void *pttContainerOf(void *panel)
{
    void *root = panelRootOf(panel);
    return root ? childByName(root, "rating_text_container") : nullptr;
}

static inline void hideRatingUi(void *panel)
{
    if (!panel)
        return;

    void *root = panelRootOf(panel);
    if (!root)
        return;

    void *bg = childByName(root, "rating_bg");
    if (bg)
        gameVcall<void (*)(void *, int)>(bg, OFF_VT_SET_VISIBLE, 0);

    void *box = childByName(root, "rating_text_container");
    if (box)
        gameVcall<void (*)(void *, int)>(box, OFF_VT_SET_VISIBLE, 0);

    void *candidates[3] = {g_topBar, box, root};
    for (void *p : candidates)
    {
        if (!p)
            continue;
        void *change = childByName(p, "rating_change");
        if (change)
            gameVcall<void (*)(void *, int)>(change, OFF_VT_SET_VISIBLE, 0);
    }
}

static void showRatingChange(void *parent, int delta)
{
    if (!parent)
        return;

    void *node = childByName(parent, "rating_change");
    const bool reused = (node != nullptr);
    if (!reused)
    {
        withGameStr("layouts/results/RatingChange.csb", [&](void *str)
                    {
            node = game_load_csb(str);
            return true; });
        if (!node)
            return;

        game_node_update_tree(node);
    }

    void *bg = childByName(node, "bg");
    void *text = childByName(node, "text");
    void *keepText = childByName(node, "keep_text");

    const char *texName = "layouts/results/rating_keep.png";
    if (delta > 0)
        texName = "layouts/results/rating_up.png";
    else if (delta < 0)
        texName = "layouts/results/rating_down.png";

    if (bg)
        withGameStr(texName, [&](void *str)
                    {
            gameVcall<void (*)(void *, void *)>(bg, OFF_VT_SET_TEXTURE, str);
            return true; });

    if (text)
    {
        if (delta == 0)
        {
            gameVcall<void (*)(void *, int)>(text, OFF_VT_SET_VISIBLE, 0);
        }
        else
        {
            char buf[32];
            const int absD = delta < 0 ? -delta : delta;
            const int whole = absD / 1000;
            const int frac = absD % 1000;
            size_t p = 0;
            buf[p++] = (delta > 0) ? '+' : '-';
            buf[p++] = ' ';
            char wtmp[12];
            int wt = 0;
            int w = whole;
            do
            {
                wtmp[wt++] = static_cast<char>('0' + (w % 10));
                w /= 10;
            } while (w > 0);
            while (wt > 0)
                buf[p++] = wtmp[--wt];
            buf[p++] = '.';
            buf[p++] = static_cast<char>('0' + ((frac / 100) % 10));
            buf[p++] = static_cast<char>('0' + ((frac / 10) % 10));
            buf[p++] = static_cast<char>('0' + (frac % 10));
            buf[p] = '\0';
            withGameStr(buf, [&](void *str)
                        {
                game_label_set_string(text, str);
                return true; });

            unsigned char color[4];
            if (delta > 0)
            {
                color[0] = 0x03;
                color[1] = 0x85;
                color[2] = 0x85;
            }
            else
            {
                color[0] = 0xD4;
                color[1] = 0x48;
                color[2] = 0x5B;
            }
            color[3] = 0xFF;

            game_label_set_color(text, color, 1);
            gameVcall<void (*)(void *, int)>(text, OFF_VT_SET_VISIBLE, 1);
        }

        if (keepText)
            gameVcall<void (*)(void *, int)>(keepText, OFF_VT_SET_VISIBLE, delta == 0 ? 1 : 0);
    }

    gameVcall<void (*)(void *, float)>(node, OFF_VT_SET_SCALE, 0.6f);

    float visible[2] = {0.0f, 0.0f};
    callGetVisibleSize(visible);
    float pos[2] = {visible[0] * 0.5f + 110.0f, visible[1] + 10.0f};
    if (parent != g_topBar && delta > 0)
    {
        pos[0] += 25.0f;
        pos[1] += -5.0f;
    }
    gameVcall<void (*)(void *, const void *)>(node, OFF_VT_SET_POSITION, pos);

    gameVcall<void (*)(void *, int)>(node, OFF_VT_SET_VISIBLE, 1);
    gameVcall<void (*)(void *, int)>(node, OFF_VT_SET_CASCADE_OPACITY, 1);

    if (reused)
    {
        gameVcall<void (*)(void *, int)>(node, OFF_VT_SET_OPACITY, 255);
        return;
    }

    gameVcall<void (*)(void *, int)>(node, OFF_VT_SET_OPACITY, 0);
    void *fade = game_make_fade_in(0.7f);
    const float moveVec[2] = {0.0f, -10.0f};
    void *move = game_make_move_by(moveVec, 0.7f);

    if (fade && move)
    {
        void *wrapped = game_wrap_action(move);
        void *spawn = game_spawn_create(fade, wrapped, nullptr);
        gameVcall<void (*)(void *, void *)>(node, OFF_VT_RUN_ACTION, spawn ? spawn : fade);
    }
    else if (fade)
    {
        gameVcall<void (*)(void *, void *)>(node, OFF_VT_RUN_ACTION, fade);
    }

    withGameStr("rating_change", [&](void *str)
                {
        gameVcall<void (*)(void *, void *, int, void *)>(parent, OFF_VT_ADD_CHILD_NAMED, node, 0x7FFFFFF, str);
        return true; });
}

static inline void playPttChange(void *panel, int delta, int newPtt)
{
    if (!panel)
        return;

    void *user = *reinterpret_cast<void **>(static_cast<char *>(panel) + kOffCellUser);
    if (user)
        *reinterpret_cast<int *>(static_cast<char *>(user) + kOffUserPtt) = newPtt;

    game_user_cell_animate_rating(panel, delta);
}

void potentialOnToggled(int on)
{
    pttInvalidate();
    g_pendingValid = false;

    void *panel = g_lastPanel;
    if (!panel)
        return;

    if (!on)
    {
        hideRatingUi(panel);
        return;
    }

    const int v = pttGetX1000();
    const int ptt = (v == -2) ? kPttNoData : v;

    if (!g_orig_rating_panel)
        return;

    PanelPatch patch;
    preparePanel(panel, patch, ptt, true);
    g_orig_rating_panel(panel);
    restorePanel(panel, patch);

    if (ptt >= 0)
        g_shownPtt = ptt;
}

extern "C" uintptr_t onPanel(void *self, PFN_RatingPanel orig)
{
    g_orig_rating_panel = orig;

    if (!self)
        return orig(self);

    const bool ours = (pttContainerOf(self) != nullptr);
    if (ours || !g_lastPanel)
        g_lastPanel = self;

    if (!showPotentialOn())
    {
        hideRatingUi(self);
        return orig(self);
    }

    int ptt = pttGetX1000();
    const bool painted = (ptt == -2);
    if (painted)
        ptt = kPttNoData;

    PanelPatch patch;
    preparePanel(self, patch, ptt, ours);

    const uintptr_t ret = orig(self);

    restorePanel(self, patch);

    if (painted)
    {
        g_pendingValid = false;
        return ret;
    }

    if (g_pendingValid && ours)
    {
        void *container = pttContainerOf(self);
        void *parent = g_topBar ? g_topBar : (container ? container : panelRootOf(self));
        showRatingChange(parent, g_pendingDelta);

        if (g_pendingDelta != 0)
            playPttChange(self, g_pendingDelta, g_pendingPtt);

        g_shownPtt = g_pendingPtt;
        g_pendingValid = false;
    }
    else if (ours)
    {
        g_shownPtt = ptt;
    }

    return ret;
}

extern "C" void onOfflineResult(void *scene, int flag, void (*orig)(void *, int))
{
    const int oldPtt = g_shownPtt;

    orig(scene, flag);

    if (!showPotentialOn() || securityIsNotSaved())
    {
        g_pendingValid = false;
        return;
    }

    pttInvalidate();
    const int newPtt = pttGetX1000();

    if (newPtt == -2)
    {
        g_pendingValid = false;
        return;
    }

    g_pendingPtt = newPtt;
    g_pendingDelta = (oldPtt >= 0) ? (newPtt - oldPtt) : 0;
    g_pendingValid = true;
}

extern "C" bool onTopBarInit(void *self, void *name, int a2, int a3, int a4, void *delegate, int a6,
                             bool (*orig)(void *, void *, int, int, int, void *, int))
{
    g_topBar = self;
    g_lastPanel = nullptr;
    return orig(self, name, a2, a3, a4, delegate, a6);
}
