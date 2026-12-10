main-thread samples: base 94973935476, cand 94944356454

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `_raw_spin_lock` | 6.3 | 6.9 | +0.6 |
| `findKeyInBucketSSE2` | 6.5 | 0.3 | -6.2 |
| `ena_start_xmit` | 4.7 | 4.4 | -0.4 |
| `sock_poll` | 4.6 | 4.5 | -0.1 |
| `tcp_recvmsg_locked` | 3.4 | 4.3 | +0.9 |
| `rep_movs_alternative` | 3.3 | 4.0 | +0.7 |
| `tcp_poll` | 2.8 | 3.5 | +0.8 |
| `vsetIsValid` | 3.5 | 0.7 | -2.8 |
| `hashtableIncrementalFindStep` | 0.0 | 2.4 | +2.4 |
| `__alloc_skb` | 1.5 | 1.6 | +0.2 |
| `avc_lookup` | 1.6 | 1.5 | -0.1 |
| `entry_SYSCALL_64` | 1.5 | 1.4 | -0.1 |
| `tcp_current_mss` | 1.5 | 1.5 | +0.0 |
| `skb_clone` | 1.3 | 1.5 | +0.1 |
| `ep_item_poll` | 1.4 | 1.3 | -0.1 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[kernel leaf]` | 67.7 | 72.5 | +4.8 |
| `[readQueryFromClient]` | 48.2 | 39.2 | -9.0 |
| `[beforeSleep]` | 37.9 | 46.1 | +8.2 |
| `[writeToClient]` | 37.5 | 39.2 | +1.7 |
| `[connSocketRead]` | 19.0 | 21.6 | +2.6 |
| `[call]` | 19.8 | 8.8 | -10.9 |
| `[processClientsCommandsBatch]` | 0.0 | 17.5 | +17.5 |
| `hsetCommand` | 16.5 | 5.7 | -10.8 |
| `[epoll_wait]` | 12.2 | 12.7 | +0.5 |
| `findBucket` | 9.5 | 0.9 | -8.6 |
| `hashTypeSet` | 9.1 | 2.9 | -6.2 |
| `findKeyInBucketSSE2` | 8.6 | 0.7 | -7.9 |
| `hashtableFindPositionForInsert` | 7.3 | 0.9 | -6.4 |
| `[prefetchCommands]` | 0.0 | 6.1 | +6.1 |
| `hashTypeHasVolatileFields` | 3.5 | 0.8 | -2.8 |
