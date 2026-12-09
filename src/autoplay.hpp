#pragma once

#include "game.hpp"

extern "C" int g_ap_enabled = 0;

static constexpr int AP_STARTED_MAX = 256;
static int g_started_cnt = 0;
static uintptr_t g_started[AP_STARTED_MAX] = {0};

static inline uintptr_t rdptr(uintptr_t addr)
{
    uintptr_t value = 0;
    mem_cpy(&value, reinterpret_cast<const void *>(addr), sizeof(value));
    return value;
}

static inline int32_t rdword(uintptr_t addr)
{
    int32_t value = 0;
    mem_cpy(&value, reinterpret_cast<const void *>(addr), sizeof(value));
    return value;
}

static inline bool isStarted(uintptr_t note)
{
    const int limit = g_started_cnt < AP_STARTED_MAX ? g_started_cnt : AP_STARTED_MAX;
    for (int i = 0; i < limit; i++)
        if (g_started[i] == note)
            return true;
    return false;
}

static inline bool markStartedOnce(uintptr_t note)
{
    if (isStarted(note))
        return false;
    g_started[g_started_cnt % AP_STARTED_MAX] = note;
    g_started_cnt++;
    return true;
}

static inline int32_t nowMs(uintptr_t ctx)
{
    const uintptr_t cfg = rdptr(ctx + 0x30);
    const int32_t cfg28 = rdword(cfg + 0x28);
    if ((rdword(cfg + 0x2d) & 0xff) != 0)
        return rdword(cfg + 0x20) - cfg28;

    const int32_t c34 = rdword(cfg + 0x34);
    return c34 - cfg28 + (c34 > 0 ? 0 : -3000);
}

static inline void startArcHit(uintptr_t note, uintptr_t startFn, int32_t now)
{
    unsigned char hitCtx[0x40];
    mem_set(hitCtx, 0, sizeof(hitCtx));
    *reinterpret_cast<int32_t *>(hitCtx + 0x34) = -1;
    reinterpret_cast<void (*)(uintptr_t, void *, int32_t)>(startFn)(note, hitCtx, now);
}

static void tickLongNotes(uintptr_t ctx)
{
    const uintptr_t vtArc = resolve_addr(OFF_AP_VT_ARC);
    const uintptr_t vtHold = resolve_addr(OFF_AP_VT_HOLD);
    const uintptr_t begin = rdptr(ctx + 0xa0), end = rdptr(ctx + 0xa8);
    const int32_t now = nowMs(ctx);

    for (uintptr_t slot = begin; slot < end; slot += 8)
    {
        const uintptr_t note = rdptr(slot);
        const uintptr_t vt = rdptr(note);
        const bool isArc = (vt == vtArc);
        const bool isHold = (vt == vtHold);
        if (!isArc && !isHold)
            continue;

        const int32_t startTime = rdword(note + 0x18), endTime = rdword(note + 0x1c);
        const unsigned flag54 = *reinterpret_cast<unsigned char *>(note + 0x54);
        const unsigned flag64 = *reinterpret_cast<unsigned char *>(note + 0x64);
        const int32_t stateA4 = rdword(note + 0xa4);

        if (flag54 == 0)
            continue;

        const uintptr_t segBegin = rdptr(note + 0x78), segEnd = rdptr(note + 0x80);
        const int64_t segBytes = static_cast<int64_t>(segEnd) - static_cast<int64_t>(segBegin);
        if (segBytes < 0xc || (segBytes % 0xc) != 0)
            continue;

        if (now < startTime || now > endTime + 100)
            continue;

        if (isArc)
        {
            if (stateA4 != 0)
                continue;

            if (startTime == endTime)
            {
                *reinterpret_cast<uint32_t *>(note + 0xa4) = 1;
                continue;
            }

            const uintptr_t vis = rdptr(note + 0xe0);

            if (flag64 == 0 && markStartedOnce(note))
            {
                const uintptr_t startFn = rdptr(vt + 0x60);
                if (startFn)
                    startArcHit(note, startFn, now);
            }

            if (vis)
            {
                *reinterpret_cast<uint16_t *>(vis + 0x10) = 0x0101;
                *reinterpret_cast<unsigned char *>(vis + 0x12) = 1;
                *reinterpret_cast<float *>(vis + 0x14) = static_cast<float>(now + 500);
            }
        }
        else
        {
            if (now < startTime + 16)
                continue;

            if (flag64 == 0 && markStartedOnce(note))
            {
                const uintptr_t startFn = rdptr(vt + 0x60);
                if (startFn)
                    reinterpret_cast<void (*)(uintptr_t, uintptr_t, int32_t)>(startFn)(note, 0, now);
            }

            *reinterpret_cast<uint32_t *>(note + 0x30) = 0;
            *reinterpret_cast<unsigned char *>(note + 0xa8) = 1;
        }

        *reinterpret_cast<uint16_t *>(note + 0x64) = 0x0101;
    }
}

void autoplayApply(int on)
{
    if (!on)
        g_started_cnt = 0;
    g_ap_enabled = on ? 1 : 0;
}

extern "C" int64_t hook_ap_scan(int64_t ctx, int64_t note, int64_t (*orig)(int64_t, int64_t))
{
    if (g_ap_enabled)
        tickLongNotes(static_cast<uintptr_t>(ctx));
    return orig(ctx, note);
}
