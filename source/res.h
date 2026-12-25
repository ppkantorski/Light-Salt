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

// The game's drawing resolutions, published for Status Monitor beside the frame rate's block
// (fps.h, whose res_offset says where). What SaltyNX's NX-FPS reports: the sizes of the depth
// targets and of the viewports the game set for its last picture, with how often.
#pragma once
#include <switch/types.h>

#define KAIHEN_RES_MAGIC   0x31305345524D4147ull   /* "GAMRES01" */
#define KAIHEN_RES_VERSION 4u
#define KAIHEN_RES_OFFSET  0x80u                   ///< from the start of KaihenFps
#define KAIHEN_RES_SIZES   8

/// status bits
#define KAIHEN_RES_LINKED    0x1u    ///< links to nvnBootstrapLoader were pointed here
#define KAIHEN_RES_ASKED     0x2u    ///< the game asked for NVN's functions through them
#define KAIHEN_RES_VARIABLE  0x4u    ///< an SDK function-pointer variable now points at a watcher
#define KAIHEN_RES_DIRECT    0x8u    ///< links to exported NVN functions point at the watchers
#define KAIHEN_RES_TARGETS   0x10u   ///< the render targets' function is watched
#define KAIHEN_RES_VIEWPORTS 0x20u   ///< a viewport function is watched
#define KAIHEN_RES_GETTERS   0x40u   ///< a texture's size can be asked
#define KAIHEN_RES_SEEN      0x80u   ///< a size was seen
#define KAIHEN_RES_NO_LOADER 0x100u  ///< no module defines nvnBootstrapLoader

typedef struct {
    u16 width, height;
    u32 calls;
} KaihenResSize;

/// Read by Status Monitor (keep the layout: version 4).
typedef struct {
    u64 magic;                                ///< KAIHEN_RES_MAGIC
    u32 version;                              ///< KAIHEN_RES_VERSION
    u32 status;                               ///< KAIHEN_RES_* bits
    u32 seq;                                  ///< odd while being written
    u32 variables;                            ///< SDK variables found
    KaihenResSize render[KAIHEN_RES_SIZES];   ///< depth targets
    KaihenResSize viewport[KAIHEN_RES_SIZES]; ///< viewports and scissors from the corner
    u32 links;                                ///< links pointed at the watchers
    u32 read_only;                            ///< of the links met, those the game can't write
    u32 through_ro;                           ///< of these, those written through RO
    u32 write_rc;                             ///< the first of RO's refusals
    u32 asked;                                ///< functions the game asked NVN's getter for
    u32 calls;                                ///< calls the watchers got while counting (whatever their size)
    u32 last;                                 ///< the last size of these, width << 16 | height
    u32 reserved[4];                          ///< 0
    char hint[48];                            ///< no way in: a symbol of the game that looks like one
} KaihenRes;

/// What relink met.
typedef struct { u32 links, read_only, through_ro, rc; } KaihenLinkStats;

/// The watched functions, by name: where each one's real function is kept, and its watcher (0: only
/// asked by the watchers).
typedef struct {
    const char* name;
    volatile uintptr_t* real;
    uintptr_t watcher;
    u32 status;
} KaihenResHook;

/// The hooks; their count.
u32 kaihenResHooks(const KaihenResHook** out);
/// What a name resolves to: the watcher for p, or p.
uintptr_t kaihenResWatched(const char* name, uintptr_t p);
void kaihenResStatus(u32 bits);
void kaihenResVariables(u32 count);
void kaihenResLinks(const KaihenLinkStats* stats);
void kaihenResAsked(void);
void kaihenResHint(const char* name);
void kaihenResInit(void);
/// The game shows a picture: the sizes counted since the last one are published.
void kaihenResPicture(void);
