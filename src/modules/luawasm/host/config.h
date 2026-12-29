/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * wasmtime engine configuration, shared by the module and by the build-time
 * precompiler (precompile.c). A precompiled guest only loads into an engine
 * whose code-generation settings match the ones it was compiled with.
 */

#ifndef LUAWASM_CONFIG_H
#define LUAWASM_CONFIG_H

#include <stdbool.h>
#include <wasmtime.h>

static wasm_config_t *luawasmConfig(int signals_based_traps) {
    wasm_config_t *cfg = wasm_config_new();
    wasmtime_config_wasm_exceptions_set(cfg, true);
    wasmtime_config_signals_based_traps_set(cfg, signals_based_traps);
    /* Parallel compilation leaves one idle thread per core, each holding its
     * own malloc arena (about 90 MB RSS on a 32 core box). */
    wasmtime_config_parallel_compilation_set(cfg, false);
    wasmtime_config_cranelift_opt_level_set(cfg, WASMTIME_OPT_LEVEL_SPEED);
    /* Lets the host cache the linear memory base (see gp()). */
    wasmtime_config_memory_may_move_set(cfg, false);
    /* Deep but legal recursion (e.g. converting a self-referencing table
     * until Lua reports its stack limit) needs more than the 512 KiB default. */
    wasmtime_config_max_wasm_stack_set(cfg, 4 << 20);
    wasmtime_config_async_stack_size_set(cfg, 8 << 20); /* must exceed max_wasm_stack; async is unused */
    return cfg;
}

#endif
