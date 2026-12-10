main-thread samples: base 94819981726, cand 94668156040

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `genericZrangebyrankCommand` | 45.9 | 6.9 | -39.1 |
| `__memmove_avx512_unaligned_erms` | 8.6 | 26.1 | +17.5 |
| `fbtreePrefetchAhead` | 0.0 | 7.4 | +7.4 |
| `_raw_spin_lock` | 2.5 | 3.6 | +1.0 |
| `getSubtreeSize` | 2.2 | 2.8 | +0.7 |
| `_addReplyBulkCBufferFused` | 1.8 | 2.7 | +0.9 |
| `fbtreeNext` | 2.5 | 0.6 | -1.9 |
| `ena_start_xmit` | 1.6 | 2.3 | +0.7 |
| `fbtreeLength` | 1.5 | 2.0 | +0.5 |
| `rep_movs_alternative` | 1.4 | 2.0 | +0.7 |
| `tcp_sendmsg_locked` | 1.2 | 1.7 | +0.5 |
| `zrangeResultEmitCBufferToClient` | 1.1 | 1.6 | +0.5 |
| `sock_poll` | 0.6 | 1.3 | +0.7 |
| `sdslen` | 1.3 | 0.7 | -0.6 |
| `tcp_recvmsg_locked` | 0.8 | 1.3 | +0.5 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 81.3 | 49.3 | -32.0 |
| `[call]` | 72.6 | 59.7 | -12.8 |
| `zrangeCommand` | 71.7 | 58.4 | -13.3 |
| `zrangeGenericCommand` | 71.7 | 58.4 | -13.3 |
| `genericZrangebyrankCommand` | 69.2 | 57.3 | -11.9 |
| `[processClientsCommandsBatch]` | 0.0 | 62.2 | +62.2 |
| `[beforeSleep]` | 15.2 | 45.3 | +30.0 |
| `zrangeResultEmitCBufferToClient` | 15.3 | 35.5 | +20.2 |
| `[kernel leaf]` | 22.8 | 32.9 | +10.0 |
| `_addReplyBulkCBufferFused` | 13.1 | 32.3 | +19.2 |
| `__memmove_avx512_unaligned_erms` | 8.6 | 26.1 | +17.5 |
| `[writeToClient]` | 15.0 | 21.3 | +6.3 |
| `[connSocketRead]` | 5.3 | 8.0 | +2.7 |
| `orderedIndexPrefetchAhead` | 0.0 | 7.6 | +7.6 |
| `fbtreePrefetchAhead` | 0.0 | 7.4 | +7.4 |
