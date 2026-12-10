# zuinext-partial-clear (HYPOTHESES.md row 81)

## Pre-registration (written 2026-12-10 14:07 UTC, before zl-w)

Run `pv-zpc-1210-1406`. Base `1f19559c9d82724caf98beba7a0a07e5780642cc` (#286 head,
`perf-zinter-no-alloc-on-prefetch`), cand `c7218cddcbdfdc0f41b098e3a4bcdfb446266635`. Plain builds.
Spec `pv-zl.yaml` = #286's spec unchanged, fill `fill_zr.py` unchanged. Targets zinter2, zunion2,
zinterstore2, zdiff2; controls smembers, zrange100.

10 rounds (brief: expected +2-4%, under MDE), one discarded warm-up round `zl-w`, no extension, no
second A/B. Decision by verdict.py and paired.py with HARNESS.md "Layout replication". Profiles
(base and cand: zinter2, zunion2, zdiff2) run after the A/B on the same hosts. A layout replication,
if triggered, cannot finish before the 20:40 UTC credential cutoff only if this run ends after
~18:00 UTC; otherwise it runs as a second pre-registered run.

## Gate: where zuiNext's self samples are (before the A/B)

Brief condition: stop NEUTRAL if the memset is not where the samples are. It is.

Source: #286's cand profile, `pv-zinap-1210-1201` `prof-cand-zinter2` and `prof-cand-zunion2`
(`perf script` from `s3://.../runs/pv-zinap-1210-1201/logs/pvperf/`, copies in `annot/`). Leaf
samples whose inline chain contains `zuiNext`, by offset:

| profile | leaf samples in zuiNext | at `zuiNext+0x33` | next offset |
|---|---|---|---|
| cand zinter2 | 1387 of 14986 | 659 (48%) | +0x36: 122 |
| cand zunion2 | 1072 of 27010 | 872 (81%) | +0x0: 29 |

The profiled binary was not kept, so `annot/build/` rebuilds it from the vph source artifact
(`artifacts/src/madolson-valkey-416e5976...tar.gz`) in `amazonlinux:2023` with gcc 11.5.0 and plain
`make`, as vph does. Layout matches the profile (`zuiSdsFromValue+0x75` is the return address of
`call sdswrite`; every offset in the table lands on an instruction boundary). Disassembly
(`annot/zuiNext.base.asm`):

```
  614396:  xor    %eax,%eax
  614398:  mov    $0xe,%ecx          # 14 qwords = 112 B = sizeof(zsetopval)
  61439d:  mov    %r12,%rdi
  6143a0:  rep stos %rax,%es:(%rdi)
  6143a3:  mov    0x8(%rbx),%eax     # zuiNext+0x33: sample skid lands here
```

`zuiNext+0x33` is the instruction after `rep stosq`. Cand (`annot/zuiNext.cand.asm`, same
toolchain): one `pxor` plus five stores (`movl` flags, `movl` elen, `movq` ell, `movq` score,
`movups` ele+estr), no `rep stos`.

## Change

`src/t_zset.c` `zuiNext`: replace `memset(val, 0, sizeof(zsetopval))` with stores to flags, ele,
estr, elen, ell, score. `_buf` is no longer cleared. Its only accesses are `sizeof(val->_buf)` and
the `sdswrite` into it in `zuiSdsFromValue`, which writes the header, bytes and terminator and sets
`ele`; nothing reads `_buf` except through `ele` (`grep -n _buf src/t_zset.c`). The #283 batch
`vals[ZINTER_FIND_BATCH_SIZE]` keeps its once-per-command `memset`; `zuiDiscardDirtyValue` reads
only flags and ele, both still cleared.
