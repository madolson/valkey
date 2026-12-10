main-thread samples: base 96108475714, cand 96104802357

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `siphash` | 17.5 | 18.2 | +0.7 |
| `hashtableNext` | 13.5 | 13.3 | -0.2 |
| `sdsType` | 13.2 | 12.3 | -0.9 |
| `findKeyInBucketSSE2` | 5.1 | 8.6 | +3.5 |
| `findBucket` | 7.9 | 5.1 | -2.9 |
| `prefetchBucketEntries` | 4.8 | 4.8 | +0.0 |
| `sdslen` | 3.9 | 4.2 | +0.3 |
| `setTypeNext` | 2.5 | 2.8 | +0.3 |
| `__memcmp_evex_movbe` | 2.7 | 2.3 | -0.4 |
| `setTypeIsMemberAux` | 1.9 | 2.1 | +0.2 |
| `sinterGenericCommand` | 1.9 | 1.9 | +0.1 |
| `hashtableFind` | 1.6 | 1.4 | -0.2 |
| `_mm_set_epi8` | 1.6 | 1.4 | -0.2 |
| `hashtableSize` | 1.6 | 1.5 | -0.1 |
| `hashKey` | 1.3 | 1.3 | +0.0 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 94.5 | 84.9 | -9.6 |
| `[processClientsCommandsBatch]` | 0.0 | 92.9 | +92.9 |
| `[call]` | 91.6 | 92.4 | +0.7 |
| `sinterGenericCommand` | 91.4 | 92.2 | +0.8 |
| `setTypeIsMemberAux` | 56.3 | 56.8 | +0.5 |
| `hashtableFind` | 53.5 | 53.9 | +0.4 |
| `setTypeNext` | 30.6 | 31.2 | +0.5 |
| `findBucket` | 30.7 | 30.5 | -0.2 |
| `findKeyInBucketSSE2` | 21.1 | 23.6 | +2.5 |
| `hashtableNext` | 22.7 | 23.2 | +0.5 |
| `hashKey` | 20.5 | 21.2 | +0.8 |
| `siphash` | 17.5 | 18.1 | +0.7 |
| `sdslen` | 17.0 | 16.4 | -0.6 |
| `checkCandidateInBucket` | 14.0 | 13.2 | -0.8 |
| `compareKeys` | 13.5 | 12.6 | -0.9 |
