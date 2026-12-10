main-thread samples: base 96786589210, cand 96069629826

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `hashtableIncrementalFindStep` | 0.3 | 22.6 | +22.4 |
| `sdsType` | 21.3 | 0.5 | -20.8 |
| `findKeyInBucketSSE2` | 17.2 | 0.0 | -17.1 |
| `fbtreePrefetchAhead` | 0.0 | 12.6 | +12.6 |
| `siphash` | 11.3 | 10.0 | -1.3 |
| `zuiNext` | 3.5 | 8.8 | +5.2 |
| `__memmove_avx512_unaligned_erms` | 3.5 | 6.1 | +2.6 |
| `hashtableFindBatch` | 0.0 | 4.4 | +4.4 |
| `zunionInterDiffGenericCommand` | 1.4 | 4.0 | +2.6 |
| `unpackScore` | 1.7 | 3.4 | +1.7 |
| `sdswrite` | 1.6 | 3.3 | +1.7 |
| `zsetExtractElement` | 2.9 | 0.5 | -2.3 |
| `fbtreePrev` | 2.5 | 0.6 | -2.0 |
| `findBucket` | 2.2 | 0.0 | -2.2 |
| `isPositionFilled` | 0.0 | 1.8 | +1.8 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 96.4 | 84.8 | -11.6 |
| `[call]` | 93.8 | 92.3 | -1.5 |
| `zunionInterDiffGenericCommand` | 93.5 | 92.1 | -1.5 |
| `[processClientsCommandsBatch]` | 0.0 | 93.1 | +93.1 |
| `zuiFindBatch` | 0.0 | 57.8 | +57.8 |
| `zuiFind` | 55.6 | 0.0 | -55.6 |
| `hashtableFindBatch` | 0.0 | 44.3 | +44.3 |
| `hashtableFind` | 37.6 | 0.1 | -37.5 |
| `zuiNext` | 35.1 | 28.2 | -6.9 |
| `hashtableIncrementalFindStep` | 0.0 | 27.7 | +27.7 |
| `findBucket` | 24.8 | 0.1 | -24.7 |
| `orderedIndexItemGetElement` | 22.3 | 2.1 | -20.2 |
| `sdslen` | 21.9 | 1.8 | -20.0 |
| `findKeyInBucketSSE2` | 21.7 | 0.1 | -21.6 |
| `sdsType` | 21.3 | 0.5 | -20.9 |
