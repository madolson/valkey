main-thread samples: base 94768003401, cand 93926217541

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 12.6 | 14.1 | +1.4 |
| `_raw_spin_lock` | 4.9 | 4.5 | -0.4 |
| `rep_movs_alternative` | 3.9 | 3.6 | -0.3 |
| `lpSeek` | 3.3 | 3.1 | -0.1 |
| `ena_start_xmit` | 3.1 | 2.9 | -0.2 |
| `_addReplyBulkCBufferFused` | 2.5 | 2.7 | +0.1 |
| `quicklistNext` | 2.6 | 2.1 | -0.5 |
| `tcp_sendmsg_locked` | 2.4 | 2.6 | +0.2 |
| `lpNext` | 1.6 | 2.3 | +0.7 |
| `sock_poll` | 2.0 | 2.3 | +0.3 |
| `objectEmbeddedData` | 2.3 | 0.1 | -2.1 |
| `tcp_recvmsg_locked` | 2.1 | 1.7 | -0.4 |
| `_addReplyPayloadToBuffer` | 1.6 | 1.9 | +0.3 |
| `lpCurrentEncodedSizeUnsafe` | 1.8 | 1.9 | +0.1 |
| `tcp_poll` | 1.5 | 1.7 | +0.2 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 60.7 | 44.3 | -16.5 |
| `[kernel leaf]` | 48.1 | 48.0 | -0.2 |
| `[beforeSleep]` | 31.7 | 47.5 | +15.8 |
| `[processClientsCommandsBatch]` | 0.0 | 45.8 | +45.8 |
| `[call]` | 42.4 | 42.4 | -0.0 |
| `addListQuicklistRangeReply` | 35.6 | 39.3 | +3.7 |
| `[writeToClient]` | 31.2 | 30.6 | -0.7 |
| `addWritePreparedReplyBulkCBuffer` | 21.2 | 23.1 | +1.9 |
| `_addReplyBulkCBufferFused` | 21.2 | 23.1 | +1.9 |
| `__memmove_avx512_unaligned_erms` | 12.6 | 14.1 | +1.5 |
| `quicklistNext` | 12.8 | 14.1 | +1.3 |
| `_addReplyToBufferOrList` | 11.9 | 11.5 | -0.4 |
| `[connSocketRead]` | 11.7 | 10.7 | -1.0 |
| `_addReplyToBuffer` | 9.8 | 9.6 | -0.2 |
| `_addReplyPayloadToBuffer` | 9.8 | 9.6 | -0.2 |
