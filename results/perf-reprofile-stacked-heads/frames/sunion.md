main-thread samples: base 97273143922, cand 96236521083

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `hashtableNext` | 8.1 | 18.8 | +10.7 |
| `siphash` | 10.7 | 9.5 | -1.2 |
| `findBucketForInsert` | 9.9 | 0.0 | -9.9 |
| `_addReplyPayloadToList` | 0.5 | 7.4 | +6.8 |
| `prefetchBucketEntries` | 2.9 | 5.4 | +2.5 |
| `sdslen` | 3.0 | 4.8 | +1.8 |
| `_addReplyBulkCBufferFused` | 1.7 | 4.3 | +2.6 |
| `__memmove_avx512_unaligned_erms` | 2.0 | 3.7 | +1.7 |
| `sdsType` | 1.9 | 3.4 | +1.6 |
| `sunionDiffGenericCommand` | 0.2 | 3.3 | +3.1 |
| `smp_call_function_many_cond` | 3.0 | 0.0 | -3.0 |
| `findKeyInBucketSSE2` | 2.3 | 2.9 | +0.6 |
| `rehashEntry` | 2.7 | 0.0 | -2.7 |
| `_addReplyToBufferOrList` | 0.5 | 2.4 | +1.9 |
| `findBucket` | 2.1 | 2.2 | +0.1 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 97.2 | 89.3 | -7.9 |
| `[call]` | 96.6 | 91.8 | -4.8 |
| `sunionDiffGenericCommand` | 96.6 | 91.7 | -4.9 |
| `[processClientsCommandsBatch]` | 0.0 | 92.1 | +92.1 |
| `setTypeAddAux` | 72.1 | 0.0 | -72.1 |
| `hashtableFindPositionForInsert` | 56.3 | 0.0 | -56.3 |
| `setTypeNext` | 17.0 | 37.4 | +20.4 |
| `findBucket` | 36.7 | 8.1 | -28.6 |
| `rehashStepOnReadIfNeeded` | 30.5 | 0.2 | -30.3 |
| `hashtableNext` | 13.9 | 28.8 | +14.9 |
| `rehashStepExpand` | 28.2 | 0.0 | -28.2 |
| `_addReplyBulkCBufferFused` | 6.0 | 24.6 | +18.6 |
| `hashtableFind` | 0.0 | 20.9 | +20.8 |
| `rehashEntry` | 17.3 | 0.0 | -17.3 |
| `findBucketForInsert` | 16.9 | 0.0 | -16.9 |
