#!/usr/bin/env python3
"""ipi_share.py FOLDED.gz...: per thread, share of samples; for the main thread (comm valkey-server),
share of samples in TLB-shootdown sending (smp_call_function_many_cond / flush_tlb_mm_range) split by
trigger (madvise, munmap, page fault COW, other) and receiving (flush_tlb_func / sysvec_call_function*)."""
import gzip, sys, collections
for fn in sys.argv[1:]:
    th = collections.Counter(); main = 0; send = collections.Counter(); recv = 0; mad = collections.Counter()
    for line in gzip.open(fn, 'rt'):
        stack, n = line.rsplit(' ', 1); n = int(n); fr = stack.split(';')
        th[fr[0]] += n
        if fr[0] != 'valkey-server': continue
        main += n
        if any(f.startswith('smp_call_function_many_cond') or f.startswith('flush_tlb_mm_range') for f in fr):
            if any('madvise' in f for f in fr):
                why = 'madvise'
                j = next((i for i, f in enumerate(fr) if f.startswith('je_')), None)
                if j is None: mad['no jemalloc frame'] += n
                else:
                    k = j - 1
                    while k > 0 and fr[k].startswith(('z', 'valkey_')): k -= 1
                    mad[f"{fr[j]} from {fr[k]}"] += n
            elif any('munmap' in f for f in fr): why = 'munmap'
            elif any('wp_page_copy' in f or 'do_wp_page' in f for f in fr): why = 'cow-fault'
            elif any('page_fault' in f for f in fr): why = 'other-fault'
            else: why = 'other'
            send[why] += n
        elif any(f.startswith(('flush_tlb_func', 'sysvec_call_function', '__sysvec_call_function')) for f in fr):
            recv += n
    tot = sum(th.values())
    print(f"== {fn.split('/')[-1]}  samples {tot}")
    print('  threads: ' + ', '.join(f"{k} {100*v/tot:.1f}%" for k, v in th.most_common(6)))
    print(f"  main thread: send {100*sum(send.values())/main:.2f}% " + ' '.join(f"[{k} {100*v/main:.2f}%]" for k, v in send.most_common())
          + f"; receive {100*recv/main:.2f}%")
    for k, v in mad.most_common(4): print(f"    madvise via {k}: {100*v/main:.2f}%")
