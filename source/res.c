/*
 * Copyright (c) ouncebrew
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// The game's drawing resolutions, for Status Monitor (res.h). NVN's functions that set the render
// targets, the viewports and the scissors are watched (fps.c points the game at them): each notes
// the size and calls the real function with its arguments as they came. The idea and the rules for
// what counts are SaltyNX's (NX-FPS).
//
// The watchers run on the game's threads, several at once while it records commands: they only
// load, compare and add, without a lock or a system call, and use no floating-point or vector
// register (a viewport's floats are read as whole numbers). One picture in eight is counted: in the
// other seven a watcher costs the game a load and a branch.
#include <string.h>
#include "res.h"

#define GENERAL_REGS __attribute__((target("general-regs-only")))
typedef u64 (*Fn)(u64, u64, u64, u64, u64, u64, u64, u64);
typedef int (*GetFn)(u64);

/// Second in the module's data (module.ld), KAIHEN_RES_OFFSET after kaihenFps.
__attribute__((section(".data.kaihen_res"), aligned(64)))
static volatile KaihenRes kaihenRes = { 0 };

/// The sizes of the picture being drawn. key: width << 16 | height, 0 free.
typedef struct { u32 key, calls; } Live;
static Live s_render[KAIHEN_RES_SIZES], s_viewport[KAIHEN_RES_SIZES];
static u32 s_lastViewport;
enum { kEvery = 8 };
static volatile bool s_counting = true;

static volatile uintptr_t s_targets, s_setViewport, s_setViewports, s_setScissor, s_setScissors;
static volatile uintptr_t s_getWidth, s_getHeight, s_getFormat;

GENERAL_REGS static void note(Live* list, u32 w, u32 h) {
    kaihenRes.calls++;   /* (about: not counted exactly when several threads call at once) */
    kaihenRes.last = w << 16 | (h & 0xFFFF);
    // (a picture's size: not a shadow map or a small effect's, and about a screen's shape)
    if (h <= 160 || h > 2160 || w > 3840 || w * 10 < h * 6 || w * 10 > h * 18) return;
    const u32 key = w << 16 | h;
    for (u32 i = 0; i < KAIHEN_RES_SIZES; i++) {
        u32 k = __atomic_load_n(&list[i].key, __ATOMIC_RELAXED);
        if (!k && __atomic_compare_exchange_n(&list[i].key, &k, key, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
            k = key;
        if (k == key) {
            __atomic_add_fetch(&list[i].calls, 1, __ATOMIC_RELAXED);
            return;
        }
    }
}

GENERAL_REGS static void noteViewport(u32 w, u32 h) {
    note(s_viewport, w, h);
    __atomic_store_n(&s_lastViewport, w << 16 | (h & 0xFFFF), __ATOMIC_RELAXED);
}

/// A scissor counts when it is another size than the viewport set last.
GENERAL_REGS static void noteScissor(u32 w, u32 h) {
    const u32 last = __atomic_load_n(&s_lastViewport, __ATOMIC_RELAXED);
    if (w != last >> 16 && h != (last & 0xFFFF)) note(s_viewport, w, h);
}

/// A float's whole part (0 for one below 1, 0xFFFF from 65536 on).
GENERAL_REGS static u32 whole(u32 bits) {
    const int e = (int)(bits >> 23 & 0xFF) - 127;
    if (bits >> 31 || e < 0) return 0;
    if (e > 15) return 0xFFFF;
    return ((bits & 0x7FFFFF) | 0x800000) >> (23 - e);
}

GENERAL_REGS static u64 targetsWatched(u64 cmd, u64 count, u64 textures, u64 views, u64 depth, u64 view, u64 g, u64 h) {
    const uintptr_t gw = s_getWidth, gh = s_getHeight, gf = s_getFormat;
    if (s_counting && textures && depth && gw && gh && gf) {
        const int format = ((GetFn)gf)(depth);
        if (format >= 51 && format <= 54)   /* (depth of 24 or 32 bits, with or without stencil) */
            note(s_render, (u32)((GetFn)gw)(depth), (u32)((GetFn)gh)(depth));
    }
    return ((Fn)s_targets)(cmd, count, textures, views, depth, view, g, h);
}

GENERAL_REGS static u64 viewportWatched(u64 cmd, u64 x, u64 y, u64 w, u64 h, u64 f, u64 g, u64 i) {
    if (s_counting && !(u32)x && !(u32)y && (s32)w > 1 && (s32)h > 1 && !((w | h) & 0xFFFF0000u)) noteViewport((u32)w, (u32)h);
    return ((Fn)s_setViewport)(cmd, x, y, w, h, f, g, i);
}

GENERAL_REGS static u64 viewportsWatched(u64 cmd, u64 first, u64 count, u64 list, u64 e, u64 f, u64 g, u64 h) {
    const u32* v = (const u32*)list;   /* (each: x, y, width, height, floats) */
    if (s_counting && v) for (s32 i = 0; i < (s32)count && i < 16; i++, v += 4)
        if (!(v[0] << 1) && !(v[1] << 1)) noteViewport(whole(v[2]), whole(v[3]));
    return ((Fn)s_setViewports)(cmd, first, count, list, e, f, g, h);
}

GENERAL_REGS static u64 scissorWatched(u64 cmd, u64 x, u64 y, u64 w, u64 h, u64 f, u64 g, u64 i) {
    if (s_counting && !(u32)x && !(u32)y && (s32)w > 1 && (s32)h > 1 && !((w | h) & 0xFFFF0000u)) noteScissor((u32)w, (u32)h);
    return ((Fn)s_setScissor)(cmd, x, y, w, h, f, g, i);
}

GENERAL_REGS static u64 scissorsWatched(u64 cmd, u64 first, u64 count, u64 list, u64 e, u64 f, u64 g, u64 h) {
    const u32* v = (const u32*)list;   /* (each: x, y, width, height, whole numbers) */
    if (s_counting && v) for (s32 i = 0; i < (s32)count && i < 16; i++, v += 4)
        if (!v[0] && !v[1] && !((v[2] | v[3]) & 0xFFFF0000u)) noteScissor(v[2], v[3]);
    return ((Fn)s_setScissors)(cmd, first, count, list, e, f, g, h);
}

static const KaihenResHook s_hooks[] = {
    { "nvnTextureGetWidth",               &s_getWidth,     0,                           0 },
    { "nvnTextureGetHeight",              &s_getHeight,    0,                           0 },
    { "nvnTextureGetFormat",              &s_getFormat,    0,                           0 },
    { "nvnCommandBufferSetRenderTargets", &s_targets,      (uintptr_t)targetsWatched,   KAIHEN_RES_TARGETS },
    { "nvnCommandBufferSetViewport",      &s_setViewport,  (uintptr_t)viewportWatched,  KAIHEN_RES_VIEWPORTS },
    { "nvnCommandBufferSetViewports",     &s_setViewports, (uintptr_t)viewportsWatched, KAIHEN_RES_VIEWPORTS },
    { "nvnCommandBufferSetScissor",       &s_setScissor,   (uintptr_t)scissorWatched,   KAIHEN_RES_VIEWPORTS },
    { "nvnCommandBufferSetScissors",      &s_setScissors,  (uintptr_t)scissorsWatched,  KAIHEN_RES_VIEWPORTS },
};

u32 kaihenResHooks(const KaihenResHook** out) {
    *out = s_hooks;
    return sizeof s_hooks / sizeof s_hooks[0];
}

void kaihenResStatus(u32 bits) {
    if (s_getWidth && s_getHeight && s_getFormat) bits |= KAIHEN_RES_GETTERS;
    __atomic_or_fetch(&kaihenRes.status, bits, __ATOMIC_RELAXED);
}

uintptr_t kaihenResWatched(const char* name, uintptr_t p) {
    if (!p) return p;
    for (u32 i = 0; i < sizeof s_hooks / sizeof s_hooks[0]; i++) {
        const KaihenResHook* k = &s_hooks[i];
        if (strcmp(name, k->name)) continue;
        if (p == k->watcher) return p;
        __atomic_store_n(k->real, p, __ATOMIC_RELEASE);   /* (before the watcher can be called) */
        kaihenResStatus(k->status);
        return k->watcher ? k->watcher : p;
    }
    return p;
}

void kaihenResVariables(u32 count) { kaihenRes.variables = count; }

void kaihenResLinks(const KaihenLinkStats* stats) {
    kaihenRes.links = stats->links;
    kaihenRes.read_only = stats->read_only;
    kaihenRes.through_ro = stats->through_ro;
    kaihenRes.write_rc = stats->rc;
}

void kaihenResAsked(void) { __atomic_add_fetch(&kaihenRes.asked, 1, __ATOMIC_RELAXED); }

void kaihenResHint(const char* name) {
    for (u32 i = 0; i + 1 < sizeof kaihenRes.hint && name[i]; i++) kaihenRes.hint[i] = name[i];
}

void kaihenResInit(void) {
    kaihenRes.version = KAIHEN_RES_VERSION;
    __atomic_store_n(&kaihenRes.magic, KAIHEN_RES_MAGIC, __ATOMIC_RELEASE);
}

/// A picture without any size keeps the last ones (a game can show one twice), for a second or so.
GENERAL_REGS static void publish(Live* from, volatile KaihenResSize* to, u32* empty) {
    if (!__atomic_load_n(&from[0].key, __ATOMIC_RELAXED) && ++*empty < 60 / kEvery) return;
    if (from[0].key) *empty = 0;
    for (u32 i = 0; i < KAIHEN_RES_SIZES; i++) {
        const u32 key = __atomic_exchange_n(&from[i].key, 0, __ATOMIC_RELAXED);
        const u32 calls = __atomic_exchange_n(&from[i].calls, 0, __ATOMIC_RELAXED);
        to[i].width = (u16)(key >> 16);
        to[i].height = (u16)key;
        to[i].calls = key ? calls : 0;
    }
}

GENERAL_REGS void kaihenResPicture(void) {
    static u32 s_emptyRender, s_emptyViewport, s_picture;
    if (!(kaihenRes.status & (KAIHEN_RES_TARGETS | KAIHEN_RES_VIEWPORTS))) return;
    if (!s_counting) {
        if (++s_picture % (kEvery - 1)) return;
        // (what a watcher added late to the last one counted)
        for (u32 i = 0; i < KAIHEN_RES_SIZES; i++) {
            __atomic_store_n(&s_render[i].key, 0, __ATOMIC_RELAXED);
            __atomic_store_n(&s_render[i].calls, 0, __ATOMIC_RELAXED);
            __atomic_store_n(&s_viewport[i].key, 0, __ATOMIC_RELAXED);
            __atomic_store_n(&s_viewport[i].calls, 0, __ATOMIC_RELAXED);
        }
        __atomic_store_n(&s_lastViewport, 0, __ATOMIC_RELAXED);
        s_counting = true;
        return;
    }
    s_counting = false;
    if (s_render[0].key || s_viewport[0].key) __atomic_or_fetch(&kaihenRes.status, KAIHEN_RES_SEEN, __ATOMIC_RELAXED);
    __atomic_add_fetch(&kaihenRes.seq, 1, __ATOMIC_ACQ_REL);   /* odd: writing */
    publish(s_render, kaihenRes.render, &s_emptyRender);
    publish(s_viewport, kaihenRes.viewport, &s_emptyViewport);
    __atomic_add_fetch(&kaihenRes.seq, 1, __ATOMIC_RELEASE);   /* even: done */
}
