# memory-map.py

Accounts for a Valkey server's memory: a jemalloc heap profile of every live
allocation, grouped by allocation site, subsystem and call stack, plus a
breakdown of RSS into jemalloc (live, thread caches, fragmentation, dirty pages,
metadata, per-arena) and everything else (binary, libraries, bss, thread stacks,
libc malloc). It runs at any point: right after startup or after load, without
restarting the server. Python 3.7+, standard library only. Linux only.

## Quick start

    # Build upstream unstable, start the servers, map startup, load 100k keys,
    # map again, print a diff, stop.
    utils/memory-map.py run --workdir /tmp/mm --keys 100000

    # Same with extra server options.
    utils/memory-map.py run --workdir /tmp/mm-io8 --config "io-threads 8"

    # Compare any two snapshots: two times, two SHAs or two configs.
    utils/memory-map.py diff /tmp/mm/startup.json /tmp/mm-io8/startup.json

## Steps

    build    [--sha REF] [--out DIR]       build with jemalloc --enable-prof, print the build dir
    start    --build DIR --workdir W [--config "k v"]... [--lg-sample N] [--port P] [--no-reference]
    load     --workdir W (--keys N [--value-size S] | --cmd "valkey-benchmark -p {port} ...")
    snapshot NAME --workdir W              heap dump + RSS accounting, any time, as often as needed
    snapshot NAME --port P [--ref-port P2] attach to servers this tool did not start
    report   W/NAME.json                   re-render a snapshot
    diff     A.json B.json
    stop     --workdir W

`build` fetches `REF` (default `unstable`) from upstream unless it is a commit
already in the local repo. It extracts the source with `git archive` into
`~/.cache/valkey-memory-map/<sha>` and runs `make JEMALLOC_CONFIGURE_OPTS=--enable-prof`.
`deps/Makefile` appends `JEMALLOC_CONFIGURE_OPTS` to jemalloc's `./configure`.
The option is not part of `.make-settings`, so an existing tree built without
it has to be rebuilt from `make distclean`. That is why the tool builds in its
own directory.

`start` runs two servers from the same build with the same options:

- **profiled** (`--port`, default 27100), started with
  `JE_MALLOC_CONF=prof:true,prof_active:true,lg_prof_sample:0`. The bundled
  jemalloc is built with `--with-jemalloc-prefix=je_`, so it reads `JE_MALLOC_CONF`,
  not `MALLOC_CONF`.
- **reference** (port + 1), with profiling off. Its RSS accounting is the one to
  trust (see below).

Both get `--enable-debug-command local --save ""`. Every snapshot uses
`DEBUG MALLCTL` for jemalloc stats and `DEBUG MALLCTL-STR prof.dump <path>` for the
heap profile. `/proc/<pid>/smaps` and `/proc/<pid>/pagemap` are read directly,
so the tool runs on the same host as the server, as the same user.

To attach to a server you started yourself, start it with
`JE_MALLOC_CONF=prof:true,lg_prof_sample:0` and `enable-debug-command`. Use a build
from `build`. Without `prof:true` you still get the RSS accounting, but no heap
profile.

## Output

Each snapshot writes `NAME.txt` (the report), `NAME.json` (input to `diff`),
`NAME.heap` (the raw dump) and the bundled jeprof's own views (`NAME.jeprof.txt`,
`NAME.collapsed`).

- **Heap profile.** Stack addresses are symbolized with `addr2line`, the tool
  jeprof uses, but keeping file and line for every inlined frame. jeprof's text
  view charges nearly everything to `prof_backtrace_impl`.
  - Allocation site: the first frame outside jemalloc and `zmalloc.c`.
  - Subsystem: the source file of the first frame that is also outside the
    generic containers (`sds`, `dict`, `hashtable`, `rax`, `listpack`, `kvstore`,
    `hdr_histogram`, ...). The list is `GENERIC_FILES`.
- **RSS accounting**, per server:
  - smaps partitions RSS exactly. File-backed mappings, bss (found from the ELF
    program headers and counted with pagemap, since the kernel merges bss with
    adjacent anonymous mmaps), `[heap]`, the main stack, and thread stacks (a
    PROT_NONE guard directly below a rw mapping) are named. The anonymous
    remainder is jemalloc.
  - Against that remainder sit jemalloc's own numbers: live bytes
    (`stats.allocated` minus `tcache_bytes`, comparable to `used_memory`), free
    objects in thread caches, free space in active pages, dirty and muzzy pages,
    `stats.metadata`, and a per-arena table.
  - The last line is the gap between `stats.resident` and the anonymous RSS
    jemalloc really has. It is reported as `REMAINDER` when jemalloc overcounts,
    or `UNEXPLAINED` when the anonymous RSS is bigger than jemalloc accounts for.

## What it cannot see, and how far off it is

- **`lg_prof_sample:0` inflates the profiled server.** jemalloc serves every
  sampled small allocation from a 16 KiB large extent
  (`deps/jemalloc/src/jemalloc.c`, `imalloc_sample`). On the profiled server,
  `allocator_allocated` and jemalloc's resident bytes are ~200x `used_memory`, and
  RSS is inflated too. The heap profile itself records requested usable sizes,
  so the map is right. That server's accounting is only printed with a
  warning. The reference server is the one to read.
- **Reference vs. profiled drift.** The two servers run the same build and
  config but are separate processes. Expect the profile total, the reference
  server's live bytes and `used_memory` to differ by tens of KiB from
  client buffers and timing.
- **The tool's own connection** shows up in the profile: a client
  (`createClient`, 16 KiB), latency histograms for the commands it sends
  (`hdr_init`), query buffers.
- **Allocations before profiling starts:** none. `prof:true` takes effect when
  jemalloc initializes. On an attached server where `prof.active` was turned off
  and on again, allocations made while it was off are missing.
- **Not in the profile:** anything not allocated through jemalloc: libc malloc
  (OpenSSL with TLS builds, the dynamic loader, libgcc's unwinder), static
  data, thread stacks. These show up only as smaps categories.
- **`stats.resident` is an upper bound.** jemalloc counts metadata and active
  pages as resident whether or not they were touched. On an idle server most of
  `stats.metadata` (~7 MiB) is never touched. That is consistent with the 2 MiB
  rtree leaves allocated from base (`LG_VADDR` 48, two-level rtree), but the tool
  cannot attribute RSS inside jemalloc's own mappings. Inside jemalloc, the
  split between metadata and data is jemalloc's estimate. Everything outside
  jemalloc is exact to the page.
- **Heuristics:** thread stacks are guard-page + rw mappings. libc malloc
  thread arenas are 64 MiB-aligned rw mappings followed by PROT_NONE. Any other
  anonymous mapping (for example a module's own mmap) is counted as jemalloc
  and would show up as `UNEXPLAINED`.
- **Sampling** (`--lg-sample N` > 0) gives estimates unsampled the way jeprof
  does. Small sites become noisy.
- **Kernel memory** (socket buffers, page tables, the page cache behind
  file-backed mappings beyond what is mapped) is not in RSS and not reported.
