set testmodule [file normalize tests/modules/test_lazyfree.so]

# With the RDB preamble the base calls the type's rdb_save callback, which
# VALKEYMODULE_OPTIONS_HANDLE_FORKLESS declares thread-safe. A RESP base would
# call aof_rewrite, which it does not, so the rewrite falls back to fork.
foreach {rdbpre rewrite_type} {yes forkless no fork} {
    start_server [list tags {"modules aof external:skip"} overrides [list loadmodule "$testmodule forkless" forkless-infrastructure-enabled yes aof-rewrite-forkless yes appendonly yes appendfsync always auto-aof-rewrite-percentage 0 aof-use-rdb-preamble $rdbpre save {}]] {
        test "AOF rewrite with a module data type: RDB preamble=$rdbpre" {
            for {set i 0} {$i < 100} {incr i} {
                r lazyfreelink.insert mkey $i
            }
            r set skey v
            r bgrewriteaof
            assert_equal $rewrite_type [s aof_last_rewrite_type]
            waitForBgrewriteaof r
            assert_equal ok [s aof_last_bgrewrite_status]
            r debug loadaof
            assert_equal 100 [r lazyfreelink.len mkey]
            assert_equal v [r get skey]
        } {} {needs:debug}

        if {$rdbpre} {
            test "Crash while a forkless AOF rewrite closes its base file" {
                # Block the lazyfree BIO worker, so the job that fsyncs and
                # closes the finished base cannot run yet.
                for {set i 0} {$i < 100} {incr i} {
                    r lazyfreelink.insert lazykey $i
                }
                r lazyfreelink.holdfree 1
                r unlink lazykey

                set loglines [count_log_lines 0]
                r bgrewriteaof
                wait_for_log_messages 0 {"*Forkless AOF rewrite wrote all keys, closing the base file*"} $loglines 100 10
                assert_equal 1 [s aof_rewrite_in_progress]
                r lazyfreelink.insert mkey 100
                r set skey v2

                set digest [debug_digest]
                mark_sigkilled_server
                catch {exec kill -9 [srv 0 pid]}
                wait_for_condition 100 50 {
                    ![process_is_alive [srv 0 pid]]
                } else {
                    fail "the server did not die"
                }
                restart_server 0 true false
                assert_equal $digest [debug_digest]
                assert_equal 101 [r lazyfreelink.len mkey]
                assert_equal 0 [r exists lazykey]
            } {} {needs:debug}
        }
    }
}

start_server {tags {"modules aof external:skip"} overrides {forkless-infrastructure-enabled yes aof-rewrite-forkless yes appendonly yes auto-aof-rewrite-percentage 0 save {}}} {
    test "MODULE LOAD is refused during a forkless AOF rewrite" {
        # datatype does not declare VALKEYMODULE_OPTIONS_HANDLE_FORKLESS.
        set datatype [file normalize tests/modules/datatype.so]
        r debug populate 1000
        r config set rdb-key-save-delay 100000
        r bgrewriteaof
        assert_equal forkless [s aof_last_rewrite_type]
        assert_error {*cannot load module during forkless save*} {r module load $datatype}
        r config set rdb-key-save-delay 0
        waitForBgrewriteaof r
        assert_equal OK [r module load $datatype]
    } {} {needs:debug}
}
