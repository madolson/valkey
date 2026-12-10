main-thread samples: base 97545614141, cand 96743394391

Self

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `sdsType` | 12.5 | 0.6 | -12.0 |
| `fbtreePrefetchAhead` | 0.0 | 7.8 | +7.8 |
| `__memcmp_evex_movbe` | 7.0 | 1.2 | -5.8 |
| `__memmove_avx512_unaligned_erms` | 4.0 | 6.7 | +2.7 |
| `orderedIndexSortItems` | 0.0 | 6.2 | +6.2 |
| `sdslen` | 6.2 | 3.3 | -2.9 |
| `siphash` | 5.5 | 6.1 | +0.6 |
| `leafNodeBinarySearch` | 5.7 | 0.0 | -5.7 |
| `smp_call_function_many_cond` | 1.5 | 4.6 | +3.1 |
| `zuiNext` | 1.4 | 3.9 | +2.5 |
| `findBucketForInsert` | 3.1 | 3.8 | +0.8 |
| `zunionInterDiffGenericCommand` | 0.9 | 3.2 | +2.3 |
| `hashtableNext` | 2.5 | 2.8 | +0.3 |
| `subtreeInsert` | 2.7 | 0.0 | -2.7 |
| `featureSearchSIMD_avx2` | 2.6 | 0.0 | -2.6 |

Inclusive (frames under call(); [x] = top-level buckets)

| frame | base % | cand % | delta pts |
|---|---|---|---|
| `[readQueryFromClient]` | 97.0 | 78.3 | -18.7 |
| `[call]` | 96.3 | 80.6 | -15.7 |
| `zunionInterDiffGenericCommand` | 96.3 | 80.5 | -15.8 |
| `[processClientsCommandsBatch]` | 0.0 | 80.9 | +80.9 |
| `orderedIndexInsertItem` | 35.3 | 0.0 | -35.3 |
| `fbtreeInsert` | 35.2 | 0.0 | -35.2 |
| `subtreeInsert` | 30.6 | 0.0 | -30.6 |
| `hashtableFindPositionForInsert` | 21.4 | 25.7 | +4.3 |
| `leafNodeInsert` | 21.9 | 0.0 | -21.9 |
| `leafNodeBinarySearch` | 19.8 | 0.0 | -19.8 |
| `sdslen` | 18.7 | 3.2 | -15.5 |
| `sdscmp` | 17.5 | 0.0 | -17.5 |
| `[kernel leaf]` | 6.8 | 13.6 | +6.8 |
| `zuiNext` | 11.5 | 13.2 | +1.6 |
| `sdsType` | 12.5 | 0.4 | -12.1 |
