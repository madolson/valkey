main-thread samples: base 95338286876, cand 95453022540

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `hashtableNext` | 22.8 | 23.8 | +1.1 |
| `_addReplyPayloadToList` | 9.8 | 9.6 | -0.1 |
| `prefetchBucketEntries` | 5.7 | 6.3 | +0.6 |
| `sinterGenericCommand` | 5.3 | 5.0 | -0.3 |
| `__memmove_avx512_unaligned_erms` | 5.1 | 4.4 | -0.7 |
| `_addReplyBulkCBufferFused` | 4.6 | 4.8 | +0.2 |
| `sdslen` | 4.6 | 4.8 | +0.2 |
| `sdsType` | 3.3 | 3.2 | -0.1 |
| `setTypeNext` | 3.3 | 2.9 | -0.4 |
| `isCopyAvoidPreferred` | 2.9 | 2.6 | -0.3 |
| `_addReplyToBufferOrList` | 2.8 | 2.7 | -0.1 |
| `prepareClientToWrite` | 2.6 | 2.0 | -0.5 |
| `addReplyBulkCBuffer` | 1.9 | 2.0 | +0.1 |
| `_addReplyToBuffer` | 1.7 | 1.5 | -0.2 |
| `validateElementIfNeeded` | 1.2 | 1.5 | +0.2 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 89.8 | 52.0 | -37.8 |
| `[processClientsCommandsBatch]` | 0.0 | 87.7 | +87.7 |
| `[call]` | 87.3 | 87.2 | -0.1 |
| `sinterGenericCommand` | 87.0 | 87.0 | -0.1 |
| `setTypeNext` | 44.3 | 46.3 | +2.0 |
| `[beforeSleep]` | 0.4 | 38.3 | +37.9 |
| `hashtableNext` | 33.2 | 35.6 | +2.4 |
| `_addReplyBulkCBufferFused` | 30.0 | 28.9 | -1.0 |
| `_addReplyPayloadToList` | 15.3 | 15.1 | -0.2 |
| `[kernel leaf]` | 10.2 | 10.1 | -0.0 |
| `prefetchNextBucketEntries` | 8.5 | 9.3 | +0.8 |
| `sdslen` | 7.8 | 7.9 | +0.1 |
| `_addReplyToBufferOrList` | 7.5 | 6.8 | -0.7 |
| `addReplyBulkCBuffer` | 6.5 | 6.2 | -0.3 |
| `prefetchBucketEntries` | 5.8 | 6.4 | +0.6 |
