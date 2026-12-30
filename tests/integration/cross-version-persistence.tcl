# Rolling downgrade (#1108): RDB and AOF files written by the current version
# load on any release from 9.0 up, as long as no feature newer than that release
# was used. The older release needs rdb-version-check relaxed, since the file
# carries a newer RDB version.

proc write_downgrade_dataset {r} {
    createComplexDataset $r 1000
    $r set downgrade:string value
    $r hsetex downgrade:hfe ex 100000 fields 1 field value
    $r xadd downgrade:stream 1-1 field value
    $r xgroup create downgrade:stream group 0
    $r xreadgroup group group consumer count 1 streams downgrade:stream >
    $r function load {#!lua name=downgradelib
        server.register_function('downgradefunc', function() return 1 end)}
}

proc assert_downgrade_dataset {r digest dbsize} {
    assert_equal $dbsize [$r dbsize]
    assert_equal $digest [$r debug digest]
    assert_equal value [$r get downgrade:string]
    assert_equal value [$r hget downgrade:hfe field]
    assert_equal 1 [llength [$r xpending downgrade:stream group - + 10]]
    assert_equal 1 [$r fcall downgradefunc 0]
}

set other_version [server_binary_version $::other_server_path]

foreach {persistence overrides} {
    rdb {appendonly no}
    aof-preamble {appendonly yes aof-use-rdb-preamble yes}
    aof-no-preamble {appendonly yes aof-use-rdb-preamble no}
} {
    start_server [list tags {"needs:other-server external:skip"} overrides [concat $overrides {rdb-version-check relaxed}]] {
        test "Current version $persistence files load on $other_version with rdb-version-check relaxed" {
            if {![version_greater_or_equal $other_version 9.0.0]} {
                skip "Downgrade to $other_version is not supported, it must be 9.0 or newer"
            }
            write_downgrade_dataset r
            if {$persistence eq {rdb}} {
                r save
            } else {
                # The base file is written by the rewrite, the incremental file
                # gets the writes after it.
                r bgrewriteaof
                waitForBgrewriteaof r
                r set downgrade:after-rewrite value
            }
            set digest [r debug digest]
            set dbsize [r dbsize]

            restart_server 0 true false 1 sigterm $::other_server_path
            assert_equal $other_version [dict get [r hello] version]
            assert_downgrade_dataset r $digest $dbsize
        }
    }
}

# A key of a type the older version doesn't have makes it refuse the file, not
# crash or load a partial dataset silently.
start_server {tags {"needs:other-server external:skip"} overrides {save ""}} {
    set new_server [srv 0 client]
    set new_rdb [file join [lindex [$new_server config get dir] 1] dump.rdb]

    start_server {start-other-server 1 config "minimal.conf" overrides {save "" enable-debug-command yes rdb-version-check relaxed}} {
        test "$other_version refuses an RDB with a type it doesn't know without crashing" {
            if {[llength [lindex [r command info phset] 0]] > 0} {
                skip "$other_version supports Path Hash"
            }
            $new_server phset pathhash path fields 1 field value
            $new_server save
            file copy -force $new_rdb [file join [lindex [r config get dir] 1] dump.rdb]
            assert_error {*Error trying to load the RDB*} {r debug reload nosave}
            verify_log_message 0 "*Unknown*type*" 0
            assert_equal PONG [r ping]
        }
    }
}
