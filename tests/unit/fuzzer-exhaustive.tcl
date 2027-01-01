# Each test sends about 110,000 cases to one server, too many for valgrind.
tags {"slow" "external:skip" "needs:debug" "valgrind:skip"} {
    run_solo {fuzzer-exhaustive} {
        # The test client that runs this block may not have sourced this file, so load everything here.
        source tests/support/benchmark.tcl

        # Runs every case of valkey-benchmark --fuzz-exhaustive. The exit code is not zero when any case
        # fails, and the output names each one.
        proc assert_exhaustive_fuzzer_passes {} {
            set opts {--fuzz-exhaustive}
            # XREADGROUP with an ID instead of > updates the delivery time and count of the entries it returns,
            # but doesn't propagate it, so these cases find a difference with the replica.
            foreach id {integer-0 integer-1 integer-leading-space integer-plus-sign double-0} {
                lappend opts --fuzz-skip XREADGROUP/streams/id/$id@*
            }
            if {[catch {exec {*}[valkeybenchmark [srv 0 host] [srv 0 port] $opts] 2>@1} output]} {
                fail $output
            }
            assert_match "*with a replica, 0 failures*" $output
            if {$::verbose} {puts $output}
        }

        start_server {} {
            set replica [srv 0 client]
            start_server {} {
                test {Exhaustive fuzzer on a primary and a replica} {
                    $replica replicaof [srv 0 host] [srv 0 port]
                    wait_replica_online [srv 0 client]
                    assert_exhaustive_fuzzer_passes
                }
            }
        }

        start_cluster 1 1 {} {
            test {Exhaustive fuzzer on a cluster primary and its replica} {
                wait_replica_online [srv 0 client]
                assert_exhaustive_fuzzer_passes
            }
        }
    }
}
