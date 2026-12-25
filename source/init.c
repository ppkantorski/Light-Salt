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

// The plugin's start in a game. kaiHEN's LayeredFS adds the module to a game's code as
// one more subsdk (sdmc:/kaihen/plugins/light-salt/light-salt.nso). rtld runs this before
// the game's main; it sets up the frame counter and the drawing's sizes
// (fps.c, res.c) and returns.
//
// A process can hold one connection to the sm: port at a time, and the
// game's SDK holds it, so the module asks SM through the SDK, whose
// functions rtld binds. It uses libounce's IPC helpers, which need only the
// thread's message buffer, and nothing of libounce's process runtime.
#include <switch/types.h>
#include <switch/result.h>
#include <switch/sf/service.h>
#include <switch/kernel/svc.h>
#include <kaihen/protocol.h>
#include "fps.h"

/// rtld keeps its record of this module here; MOD0 points at it.
__attribute__((visibility("hidden"), aligned(16))) u8 kaihenModuleObject[0x400];

// The game SDK's SM client. They are weak: a game whose SDK lacks them
// starts without the module's work instead of failing to start.
extern Result nnSmInitialize(void) __asm__("_ZN2nn2sm10InitializeEv")
    __attribute__((weak));
extern void nnSmFinalize(void) __asm__("_ZN2nn2sm8FinalizeEv")
    __attribute__((weak));
extern Result nnSmGetServiceHandle(Handle* out, const char* name, size_t length)
    __asm__("_ZN2nn2sm16GetServiceHandleEPNS_3svc6HandleEPKcm") __attribute__((weak));

/// Opens ldr:ro through the game's SM session. The SDK's SM initialization
/// is reference-counted; the module returns it to its count.
static Result openRo(Handle* out_session) {
    if (!nnSmInitialize || !nnSmFinalize || !nnSmGetServiceHandle)
        return MAKERESULT(Module_Libnx, LibnxError_NotFound);
    Result rc = nnSmInitialize();
    if (R_FAILED(rc))
        return rc;
    static const char Name[] = "ldr:ro";
    rc = nnSmGetServiceHandle(out_session, Name, sizeof(Name) - 1);
    nnSmFinalize();
    return rc;
}

/// Opens an ldr:ro session that knows this process (AttachProcess), which RO
/// needs before it writes a pointer that the game itself can't.
static bool openAttached(Service* out) {
    Handle session = INVALID_HANDLE;
    if (R_FAILED(openRo(&session)))
        return false;
    Service ro;
    serviceCreate(&ro, session);
    const u64 pid_placeholder = 0;
    const Result rc = serviceDispatchIn(&ro, KaihenRoCommand_AttachProcess, pid_placeholder,
        .in_send_pid = true,
        .in_num_handles = 1,
        .in_handles = {CUR_PROCESS_HANDLE});
    if (R_FAILED(rc)) {
        serviceClose(&ro);
        return false;
    }
    *out = ro;
    return true;
}

/// rtld runs this (DT_INIT) after it relocated the game's modules, before the
/// game's main.
__attribute__((visibility("hidden"))) void lightSaltInit(void) {
    Service ro = {0};
    const bool open = openAttached(&ro);
    kaihenFpsInit(open ? &ro : NULL);
    if (open) serviceClose(&ro);   /* (RO has few sessions: kaiHEN's own module keeps the game's) */
}
