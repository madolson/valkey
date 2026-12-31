# Forkless AOF rewrite (aof-rewrite-forkless). The module data type cases are
# in tests/unit/moduleapi/aof-forkless-rewrite.tcl.

proc assert_forkless_rewrite_started {} {
    assert_equal 1 [s aof_rewrite_in_progress]
    assert_equal forkless [s aof_last_rewrite_type]
}

proc kill_and_restart_server {} {
    mark_sigkilled_server
    catch {exec kill -9 [srv 0 pid]}
    wait_for_condition 100 50 {
        ![process_is_alive [srv 0 pid]]
    } else {
        fail "the server did not die"
    }
    restart_server 0 true false
}

proc forkless_temp_files {} {
    glob -nocomplain -directory [lindex [r config get dir] 1] temp-rewriteaof-forkless-*
}

set forkless_overrides {forkless-infrastructure-enabled yes aof-rewrite-forkless yes appendonly yes auto-aof-rewrite-percentage 0 save {}}

foreach rdbpre {yes no} {
    start_server [list tags {"aof external:skip"} overrides [concat $forkless_overrides aof-use-rdb-preamble $rdbpre]] {
        test "Forkless AOF rewrite under concurrent writes: RDB preamble=$rdbpre" {
            createComplexDataset r 10000
            set keys [r dbsize]
            set load [start_write_load [srv 0 host] [srv 0 port] 10]
            wait_for_condition 50 100 {
                [r dbsize] > $keys
            } else {
                fail "No write load detected."
            }

            # Slow the scan down so the writes below reach keys it has not
            # written yet.
            r config set rdb-key-save-delay 200
            r bgrewriteaof
            assert_forkless_rewrite_started
            createComplexDataset r 2000
            r config set rdb-key-save-delay 0
            waitForBgrewriteaof r

            stop_write_load $load
            wait_load_handlers_disconnected
            assert_equal ok [s aof_last_bgrewrite_status]

            set digest [debug_digest]
            r debug loadaof
            assert_equal $digest [debug_digest]
            assert_equal {} [forkless_temp_files]
        }

        test "Forkless AOF rewrite keeps hashes whose fields expire during the scan: RDB preamble=$rdbpre" {
            r flushall
            set kv {}
            for {set i 0} {$i < 20000} {incr i} { lappend kv fill:$i v }
            r mset {*}$kv
            for {set i 0} {$i < 200} {incr i} {
                r hset hfe:$i keep 1
                r hsetex hfe:$i PX 300 FIELDS 1 gone 1
            }
            r config set rdb-key-save-delay 200
            r bgrewriteaof
            assert_forkless_rewrite_started
            # Active expiry reclaims the volatile fields while the scan runs.
            after 1500
            r config set rdb-key-save-delay 0
            waitForBgrewriteaof r
            assert_equal ok [s aof_last_bgrewrite_status]
            r debug loadaof
            set missing 0
            for {set i 0} {$i < 200} {incr i} {
                if {[r hget hfe:$i keep] ne 1} { incr missing }
            }
            assert_equal 0 $missing
        } {} {needs:debug}
    }

    start_server [list tags {"aof external:skip"} overrides [concat $forkless_overrides appendfsync always aof-use-rdb-preamble $rdbpre]] {
        set dir [lindex [r config get dir] 1]
        set manifest [file join $dir [lindex [r config get appenddirname] 1] [lindex [r config get appendfilename] 1].manifest]

        test "Crash during the scan of a forkless AOF rewrite: RDB preamble=$rdbpre" {
            # A real write, not DEBUG POPULATE: the old base and INCR files must
            # hold it after the crash.
            set kv {}
            for {set i 0} {$i < 1000} {incr i} {
                lappend kv key:$i $i
            }
            r mset {*}$kv
            r rpush list a b c
            r hset hash f v
            set base [get_cur_base_aof_name $manifest]

            r config set rdb-key-save-delay 100000
            r bgrewriteaof
            assert_forkless_rewrite_started
            # A new key, a key the scan has not reached, and a deletion.
            r set new v
            r rpush list d
            r del key:1

            set digest [debug_digest]
            kill_and_restart_server
            assert_equal $digest [debug_digest]
            assert_equal $base [get_cur_base_aof_name $manifest]
        }

        test "Crash after a forkless AOF rewrite switched to the new base: RDB preamble=$rdbpre" {
            set base [get_cur_base_aof_name $manifest]
            r bgrewriteaof
            assert_equal forkless [s aof_last_rewrite_type]
            waitForBgrewriteaof r
            assert_equal ok [s aof_last_bgrewrite_status]
            assert {[get_cur_base_aof_name $manifest] ne $base}
            assert_equal [expr {$rdbpre ? ".rdb" : ".aof"}] [file extension [get_cur_base_aof_name $manifest]]
            r set after_switch v

            set digest [debug_digest]
            kill_and_restart_server
            assert_equal $digest [debug_digest]
        }
    }
}

start_server [list tags {"aof external:skip"} overrides $forkless_overrides] {
    test "Turning off AOF cancels a forkless AOF rewrite" {
        r debug populate 1000
        r config set rdb-key-save-delay 100000
        r bgrewriteaof
        assert_forkless_rewrite_started
        set loglines [count_log_lines 0]
        r config set appendonly no
        wait_for_log_messages 0 {"*Cancelling the forkless AOF rewrite*"} $loglines 100 10
        assert_equal 0 [s aof_rewrite_in_progress]
        assert_equal {} [forkless_temp_files]

        # Turning AOF back on starts a new forkless rewrite right away.
        r config set rdb-key-save-delay 0
        r config set appendonly yes
        assert_equal forkless [s aof_last_rewrite_type]
        waitForBgrewriteaof r
        assert_equal ok [s aof_last_bgrewrite_status]
        set digest [debug_digest]
        r debug loadaof
        assert_equal $digest [debug_digest]
    }

    test "FLUSHALL stops a forkless AOF rewrite without failing it, and it runs again" {
        r config set rdb-key-save-delay 100000
        r bgrewriteaof
        assert_forkless_rewrite_started
        set rewrites [s aof_rewrites]
        set loglines [count_log_lines 0]
        r flushall
        wait_for_log_messages 0 {"*stopped by a flush of the keyspace*"} $loglines 100 100
        r config set rdb-key-save-delay 0
        wait_for_condition 50 100 {
            [s aof_rewrites] > $rewrites && [s aof_rewrite_in_progress] == 0
        } else {
            fail "the stopped forkless AOF rewrite did not run again"
        }
        assert_equal ok [s aof_last_bgrewrite_status]
        assert_equal 0 [s aof_rewrites_consecutive_failures]
        r set k v
        r debug loadaof
        assert_equal 1 [r dbsize]
    }

    test "BGSAVE waits for a forkless AOF rewrite" {
        r debug populate 1000
        r config set rdb-key-save-delay 100000
        r bgrewriteaof
        assert_forkless_rewrite_started
        assert_error "*Another child process is active*" {r bgsave}
        assert_equal {Background saving scheduled} [r bgsave schedule]
        r config set rdb-key-save-delay 0
        waitForBgrewriteaof r
        wait_for_condition 50 100 {
            [s rdb_bgsave_in_progress] == 0 && [s rdb_changes_since_last_save] == 0
        } else {
            fail "the scheduled BGSAVE did not run"
        }
    }
}

start_server [list tags {"aof external:skip"} overrides $forkless_overrides] {
    test "FLUSHDB of an empty or a scanned DB does not stop a forkless AOF rewrite" {
        r select 0
        r mset a 1 b 2 c 3
        r select 9
        r debug populate 20000
        r config set rdb-key-save-delay 1000
        set loglines [count_log_lines 0]
        r bgrewriteaof
        assert_forkless_rewrite_started
        # The scan is past DB 0 and in DB 9 by now.
        after 200
        r select 15
        r flushdb
        r select 0
        r flushdb
        r select 9
        r config set rdb-key-save-delay 0
        waitForBgrewriteaof r
        assert_equal ok [s aof_last_bgrewrite_status]
        assert_equal 0 [count_log_message 0 "stopped by a flush"]
        set digest [debug_digest]
        r debug loadaof
        assert_equal $digest [debug_digest]
    } {} {needs:debug}

    test "Lazy hash field expiry on read during a forkless AOF rewrite keeps the hash" {
        r flushall
        r debug set-active-expire 0
        set kv {}
        for {set i 0} {$i < 20000} {incr i} { lappend kv fill:$i v }
        r mset {*}$kv
        for {set i 0} {$i < 200} {incr i} {
            r hset hfe:$i keep 1
            r hsetex hfe:$i PX 300 FIELDS 1 gone 1
        }
        r config set rdb-key-save-delay 200
        r bgrewriteaof
        assert_forkless_rewrite_started
        after 500
        for {set i 0} {$i < 200} {incr i} { r hgetall hfe:$i }
        r config set rdb-key-save-delay 0
        waitForBgrewriteaof r
        r debug loadaof
        set missing 0
        for {set i 0} {$i < 200} {incr i} {
            if {[r hget hfe:$i keep] ne 1} { incr missing }
        }
        assert_equal 0 $missing
        assert_equal OK [r debug set-active-expire 1]
    } {} {needs:debug}
}

start_server [list tags {"aof external:skip"} overrides $forkless_overrides] {
    test "A second SIGINT removes the forkless AOF rewrite temp file" {
        r debug populate 1000
        r config set rdb-key-save-delay 100000
        r bgrewriteaof
        assert_forkless_rewrite_started
        set dir [lindex [r config get dir] 1]
        assert_equal 1 [llength [forkless_temp_files]]
        set pid [srv 0 pid]
        exec kill -INT $pid
        exec kill -INT $pid
        wait_for_condition 100 50 {
            [catch {exec kill -0 $pid}]
        } else {
            fail "the server did not exit"
        }
        set left [glob -nocomplain -directory $dir temp-rewriteaof-forkless-*]
        mark_sigkilled_server
        restart_server 0 true false
        assert_equal {} $left
    } {} {needs:debug}
}

start_server {tags {"aof external:skip"}} {
    test "aof-rewrite-forkless needs forkless-infrastructure-enabled" {
        assert_error "*forkless-infrastructure-enabled*" {r config set aof-rewrite-forkless yes}
    }
}
