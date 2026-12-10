main-thread samples: base 95060865265, cand 94900178344

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `_raw_spin_lock` | 6.9 | 7.1 | +0.1 |
| `objectEmbeddedData` | 5.5 | 1.0 | -4.5 |
| `findKeyInBucketSSE2` | 4.7 | 0.2 | -4.5 |
| `ena_start_xmit` | 3.7 | 4.3 | +0.5 |
| `rep_movs_alternative` | 2.7 | 3.4 | +0.7 |
| `tcp_poll` | 2.0 | 3.2 | +1.2 |
| `sock_poll` | 2.6 | 3.2 | +0.6 |
| `tcp_recvmsg_locked` | 2.7 | 3.1 | +0.4 |
| `sdsType` | 3.1 | 0.2 | -2.9 |
| `_mm256_maskz_sub_epi8` | 1.9 | 2.3 | +0.3 |
| `__memmove_avx512_unaligned_erms` | 1.9 | 0.2 | -1.7 |
| `hashtableIncrementalFindStep` | 0.0 | 1.9 | +1.9 |
| `tcp_current_mss` | 1.4 | 1.7 | +0.3 |
| `avc_lookup` | 1.6 | 1.6 | -0.1 |
| `entry_SYSCALL_64` | 1.3 | 1.6 | +0.3 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[kernel leaf]` | 62.3 | 71.3 | +8.9 |
| `[readQueryFromClient]` | 52.2 | 43.8 | -8.4 |
| `[beforeSleep]` | 37.5 | 42.7 | +5.3 |
| `[writeToClient]` | 37.0 | 40.1 | +3.1 |
| `[call]` | 23.9 | 9.6 | -14.3 |
| `[connSocketRead]` | 17.5 | 20.8 | +3.3 |
| `[processClientsCommandsBatch]` | 0.0 | 16.9 | +16.9 |
| `findBucket` | 13.6 | 4.1 | -9.5 |
| `lookupKey` | 12.3 | 2.9 | -9.4 |
| `[lookupKey]` | 12.3 | 2.9 | -9.4 |
| `dbFindWithDictIndex` | 12.2 | 2.7 | -9.5 |
| `kvstoreHashtableFind` | 12.2 | 2.7 | -9.5 |
| `hashtableFind` | 12.2 | 2.7 | -9.5 |
| `[epoll_wait]` | 8.7 | 11.6 | +2.9 |
| `findKeyInBucketSSE2` | 9.9 | 0.6 | -9.3 |
