#pragma once

#include "game.hpp"

#define ASSETS_HASCOME_VIDEO ASSETS_DIR "songs/hascome/video.mp4"

static char g_redirectedPath[128] = {0};

static inline void readVideoGameStr(const void *self, char *out, size_t cap)
{
    if (!out || cap == 0)
        return;
    out[0] = '\0';
    if (!self)
        return;

    const auto *raw = static_cast<const unsigned char *>(self);
    const char *src = nullptr;
    size_t len = 0;

    if (raw[0] & 1)
    {
        mem_cpy(&src, raw + 16, sizeof(src));
        mem_cpy(&len, raw + 8, sizeof(len));
    }
    else
    {
        len = raw[0] >> 1;
        src = reinterpret_cast<const char *>(raw + 1);
    }

    if (!src)
        return;
    if (len > 0x1000)
        len = 0x1000;
    if (len >= cap)
        len = cap - 1;

    mem_cpy(out, src, len);
    out[len] = '\0';
}

static inline bool writeVideoGameStr(void *self, const char *text)
{
    if (!self || !text)
        return false;

    auto *raw = static_cast<unsigned char *>(self);
    const size_t len = str_len(text);

    if (len <= 22)
    {
        raw[0] = static_cast<unsigned char>(len << 1);
        mem_cpy(raw + 1, text, len);
        raw[1 + len] = '\0';
        return true;
    }

    if (!(raw[0] & 1))
        return false;

    char *heap = nullptr;
    size_t capacity = 0;
    mem_cpy(&heap, raw + 16, sizeof(heap));
    mem_cpy(&capacity, raw + 8, sizeof(capacity));
    if (!heap || capacity < len)
        return false;

    mem_cpy(heap, text, len);
    heap[len] = '\0';
    mem_cpy(raw + 8, &len, sizeof(len));
    return true;
}

extern "C" const char *redirect_path(const char *original_path)
{
    if (!original_path || !*original_path)
        return original_path;

    const char *rel = original_path;
    while (*rel == '/')
        ++rel;

    const char *prefix = "";
    if (str_cmp_n(rel, "undyingmacula/", 14) == 0)
        prefix = "songs/";
    else if (str_cmp_n(rel, "songs/", 6) != 0)
        return original_path;

    const size_t base_len = str_len(ASSETS_DIR);
    const size_t pre_len = str_len(prefix);
    const size_t rel_len = str_len(rel);
    if (base_len + pre_len + rel_len + 1 > sizeof(g_redirectedPath))
        return original_path;

    mem_cpy(g_redirectedPath, ASSETS_DIR, base_len);
    mem_cpy(g_redirectedPath + base_len, prefix, pre_len);
    mem_cpy(g_redirectedPath + base_len + pre_len, rel, rel_len + 1);
    return g_redirectedPath;
}

extern "C" bool video_exists_hook(void *self, const void *name_str)
{
    char name[64];
    readVideoGameStr(name_str, name, sizeof(name));

    if (str_str(name, "hascome_video.mp4") && elf_access(ASSETS_HASCOME_VIDEO, 0) == 0)
        return true;

    typedef bool (*IsFileExistImpl)(void *, const void *, int);
    auto impl = reinterpret_cast<IsFileExistImpl>(
        resolve_vfunc(reinterpret_cast<uintptr_t>(self), OFF_VT_FILEUTILS_IS_FILE_EXIST_IMPL));
    return impl ? impl(self, name_str, 1) : false;
}

extern "C" void rewrite_built_path(const void *name_str, void *out_str)
{
    char name[64];
    readVideoGameStr(name_str, name, sizeof(name));

    if (!str_str(name, "hascome_video.mp4"))
        return;

    writeVideoGameStr(out_str, ASSETS_HASCOME_VIDEO);
}
