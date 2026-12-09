#pragma once

#include "game.hpp"

static inline const PreviewOverride *findPreviewOverride(const char *songId, int ratingClass)
{
    if (!songId)
        return nullptr;

    for (const auto &entry : kPreviewOverrides)
    {
        if (entry.ratingClass == ratingClass && str_cmp(entry.songId, songId) == 0)
            return &entry;
    }
    return nullptr;
}

extern "C" void hook_play_song_preview(void *self, void *song, int ratingClass, void (*orig)(void *, void *, int))
{
    if (!song)
    {
        orig(self, song, ratingClass);
        return;
    }

    const char *songId = gameStrText(reinterpret_cast<const GameStr *>(song));
    const PreviewOverride *ovr = findPreviewOverride(songId, ratingClass);
    if (!ovr)
    {
        orig(self, song, ratingClass);
        return;
    }

    auto *pStart = reinterpret_cast<int32_t *>(reinterpret_cast<uintptr_t>(song) + OFF_SONG_PREVIEW_START);
    auto *pEnd = reinterpret_cast<int32_t *>(reinterpret_cast<uintptr_t>(song) + OFF_SONG_PREVIEW_END);
    const int32_t savedStart = *pStart;
    const int32_t savedEnd = *pEnd;

    *pStart = ovr->audioPreview;
    *pEnd = ovr->audioPreviewEnd;
    orig(self, song, ratingClass);
    *pStart = savedStart;
    *pEnd = savedEnd;
}
