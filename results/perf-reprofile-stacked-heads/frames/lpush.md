main-thread samples: base 94978520294, cand 93684317060

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 9.7 | 10.1 | +0.5 |
| `_raw_spin_lock` | 6.3 | 6.9 | +0.5 |
| `ena_start_xmit` | 4.4 | 4.6 | +0.3 |
| `sock_poll` | 4.4 | 4.1 | -0.3 |
| `tcp_recvmsg_locked` | 3.5 | 3.3 | -0.2 |
| `rep_movs_alternative` | 3.2 | 3.2 | +0.1 |
| `lpFirst` | 2.9 | 2.9 | +0.1 |
| `objectEmbeddedData` | 2.8 | 0.2 | -2.6 |
| `tcp_poll` | 2.7 | 2.6 | -0.1 |
| `quicklistPush` | 1.8 | 2.2 | +0.4 |
| `tcp_current_mss` | 1.6 | 1.3 | -0.4 |
| `avc_lookup` | 1.5 | 1.1 | -0.4 |
| `__alloc_skb` | 1.5 | 1.2 | -0.3 |
| `findKeyInBucketSSE2` | 1.4 | 0.2 | -1.2 |
| `entry_SYSCALL_64` | 1.3 | 1.3 | -0.0 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[kernel leaf]` | 64.2 | 65.7 | +1.5 |
| `[readQueryFromClient]` | 52.1 | 41.4 | -10.7 |
| `[beforeSleep]` | 35.2 | 45.6 | +10.4 |
| `[writeToClient]` | 34.7 | 36.3 | +1.6 |
| `[processClientsCommandsBatch]` | 0.0 | 26.1 | +26.1 |
| `[call]` | 24.4 | 21.6 | -2.8 |
| `pushGenericCommand` | 22.0 | 19.3 | -2.8 |
| `[connSocketRead]` | 19.0 | 18.4 | -0.6 |
| `quicklistPushHead` | 14.0 | 14.7 | +0.7 |
| `lpPrepend` | 13.8 | 14.4 | +0.7 |
| `lpInsertImpl` | 10.9 | 11.4 | +0.6 |
| `lpInsert` | 10.9 | 11.4 | +0.6 |
| `[epoll_wait]` | 11.2 | 11.2 | +0.1 |
| `__memmove_avx512_unaligned_erms` | 10.0 | 10.6 | +0.6 |
| `lookupKeyWrite` | 5.2 | 1.2 | -4.0 |
