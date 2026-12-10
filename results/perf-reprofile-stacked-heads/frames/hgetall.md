main-thread samples: base 94010678146, cand 93463567702

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `__memmove_avx512_unaligned_erms` | 29.7 | 12.2 | -17.5 |
| `_addReplyPayloadToList` | 4.7 | 8.0 | +3.3 |
| `_addReplyBulkCBufferFused` | 5.9 | 7.9 | +2.1 |
| `sdsGetAuxBit` | 6.7 | 1.1 | -5.5 |
| `rep_movs_alternative` | 5.5 | 6.6 | +1.1 |
| `hashtableNext` | 5.3 | 6.3 | +1.0 |
| `sdslen` | 2.7 | 4.9 | +2.2 |
| `prefetchBucketEntries` | 2.3 | 3.9 | +1.6 |
| `_addReplyToBufferOrList` | 1.9 | 2.7 | +0.8 |
| `hashTypeCollectPrefetchBatch` | 0.0 | 2.7 | +2.7 |
| `hashTypeReplyNonVolatileHashtable` | 2.2 | 2.5 | +0.3 |
| `string2ll` | 2.3 | 2.2 | -0.1 |
| `ena_start_xmit` | 1.8 | 2.1 | +0.4 |
| `__iowrite64_copy` | 1.8 | 2.1 | +0.3 |
| `_addReplyPayloadToBuffer` | 1.3 | 2.0 | +0.6 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 78.8 | 37.3 | -41.5 |
| `[call]` | 75.6 | 69.5 | -6.1 |
| `genericHgetallCommand` | 75.2 | 69.0 | -6.2 |
| `hashTypeReplyNonVolatileHashtable` | 73.7 | 68.0 | -5.7 |
| `[processClientsCommandsBatch]` | 0.0 | 70.3 | +70.3 |
| `_addReplyBulkCBufferFused` | 50.6 | 40.6 | -10.0 |
| `addWritePreparedReplyBulkCBuffer` | 50.6 | 40.5 | -10.1 |
| `[beforeSleep]` | 0.8 | 37.3 | +36.4 |
| `__memmove_avx512_unaligned_erms` | 30.2 | 12.4 | -17.8 |
| `[kernel leaf]` | 21.8 | 26.6 | +4.8 |
| `_addReplyPayloadToList` | 12.2 | 17.7 | +5.5 |
| `hashTypeCollectPrefetchBatch` | 0.0 | 15.5 | +15.5 |
| `hashtableNext` | 9.6 | 12.8 | +3.2 |
| `_addReplyToBufferOrList` | 8.3 | 10.8 | +2.5 |
| `entryGetValue` | 10.5 | 7.8 | -2.7 |
