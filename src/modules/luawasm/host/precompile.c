/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Build-time tool: compile guest/lua.wasm with the module's default engine
 * configuration and write the serialized artifact, which the module embeds
 * and loads with wasmtime_module_deserialize() instead of compiling the
 * guest at every server start.
 *
 *   precompile <in.wasm> <out.cwasm>
 */

#include "config.h"

#include <stdio.h>
#include <stdlib.h>

static int fail(const char *what, wasmtime_error_t *err) {
    wasm_byte_vec_t msg = {0};
    if (err) wasmtime_error_message(err, &msg);
    fprintf(stderr, "precompile: %s: %.*s\n", what, (int)msg.size, msg.data ? msg.data : "");
    return 1;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <in.wasm> <out.cwasm>\n", argv[0]);
        return 1;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) return fail(argv[1], NULL);
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *wasm = malloc(len);
    if (fread(wasm, 1, len, f) != (size_t)len) return fail(argv[1], NULL);
    fclose(f);

    wasm_engine_t *engine = wasm_engine_new_with_config(luawasmConfig(1));
    wasmtime_module_t *module = NULL;
    wasmtime_error_t *err = wasmtime_module_new(engine, wasm, len, &module);
    if (err) return fail("compile", err);
    wasm_byte_vec_t out;
    err = wasmtime_module_serialize(module, &out);
    if (err) return fail("serialize", err);

    f = fopen(argv[2], "wb");
    if (!f || fwrite(out.data, 1, out.size, f) != out.size || fclose(f)) return fail(argv[2], NULL);
    wasm_byte_vec_delete(&out);
    wasmtime_module_delete(module);
    wasm_engine_delete(engine);
    free(wasm);
    return 0;
}
