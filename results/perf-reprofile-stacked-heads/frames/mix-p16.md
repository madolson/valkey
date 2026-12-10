main-thread samples: base 95657557350, cand 94933108619

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 15.5 | 1.0 | -14.5 |
| `hashtableIncrementalFindStep` | 5.2 | 5.8 | +0.5 |
| `prefetchStringValue` | 0.0 | 5.3 | +5.3 |
| `__rdtsc` | 4.4 | 5.3 | +0.9 |
| `__memcmp_evex_movbe` | 3.2 | 3.6 | +0.4 |
| `sz_index2size_lookup_impl` | 3.6 | 0.2 | -3.3 |
| `prefetchCommandQueueKeys` | 2.8 | 0.6 | -2.2 |
| `parseMultibulk` | 1.9 | 2.6 | +0.7 |
| `call` | 1.7 | 2.5 | +0.8 |
| `_raw_spin_lock` | 2.5 | 2.4 | -0.0 |
| `sdslen` | 1.3 | 1.8 | +0.5 |
| `ena_start_xmit` | 1.5 | 1.8 | +0.3 |
| `objectGetKey` | 1.6 | 1.8 | +0.2 |
| `processCommand` | 1.3 | 1.7 | +0.4 |
| `siphash` | 1.5 | 1.5 | -0.0 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 83.7 | 80.9 | -2.8 |
| `[call]` | 35.7 | 25.1 | -10.6 |
| `[kernel leaf]` | 19.8 | 24.0 | +4.2 |
| `_addReplyBulkCBufferFused` | 16.2 | 1.8 | -14.5 |
| `__memmove_avx512_unaligned_erms` | 15.4 | 0.9 | -14.6 |
| `[beforeSleep]` | 13.1 | 15.0 | +1.9 |
| `[writeToClient]` | 13.0 | 14.8 | +1.8 |
| `[connSocketRead]` | 5.5 | 6.5 | +1.1 |
| `getMonotonicUs_x86` | 5.3 | 6.3 | +1.0 |
| `lookupKey` | 4.4 | 5.5 | +1.0 |
| `[lookupKey]` | 4.4 | 5.5 | +1.0 |
| `__rdtsc` | 4.4 | 5.3 | +0.9 |
| `getCommand` | 3.9 | 4.8 | +0.9 |
| `getGenericCommand` | 3.9 | 4.8 | +0.9 |
| `lookupKeyReadOrReply` | 3.8 | 4.7 | +0.9 |
