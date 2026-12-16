# With appendfsync always, a reply that can only reveal data whose last change
# was already fsynced is written before the AOF fsync of its event loop
# iteration. DEBUG aof-flush-sleep holds the server before it writes the AOF,
# so a test can look at which replies arrived and that the AOF is unchanged.

source tests/support/aofmanifest.tcl

start_server {tags {"aof external:skip"} overrides {appendonly yes appendfsync always}} {
    test {AOF fsync always replies to a read of an unchanged key before the fsync} {
        r set k1 old
        r set k2 clean
        set aof [get_last_incr_aof_path r]
        set size [file size $aof]
        r debug aof-flush-sleep 2000000
        test_defer {r debug aof-flush-sleep 0}
        set writer [valkey_deferring_client]
        set clean [valkey_deferring_client]
        set dirty [valkey_deferring_client]
        send_in_one_event_loop_iteration {
            $writer set k1 new
            $writer flush
            $clean get k2
            $clean flush
            $dirty get k1
            $dirty flush
        }
        assert_equal clean [$clean read]
        # The server is still sleeping before it writes the SET to the AOF.
        assert_equal $size [file size $aof]
        assert_no_reply_yet $writer
        assert_no_reply_yet $dirty
        assert_equal OK [$writer read]
        assert_equal new [$dirty read]
        assert_morethan [file size $aof] $size
        foreach rd [list $writer $clean $dirty] { $rd close }
        r debug aof-flush-sleep 0
        r del k1 k2
    }

    test {AOF fsync always holds every reply that may reveal unsynced data until the fsync} {
        r set k1 old
        r set k2 clean
        set aof [get_last_incr_aof_path r]
        set size [file size $aof]
        set monitor [valkey_deferring_client]
        $monitor monitor
        assert_equal OK [$monitor read]
        set subscriber [valkey_deferring_client]
        $subscriber hello 3
        $subscriber read
        $subscriber subscribe ch
        $subscriber read
        set tracker [valkey_deferring_client]
        $tracker hello 3
        $tracker read
        $tracker client tracking on
        $tracker read
        $tracker get k1
        assert_equal old [$tracker read]
        r debug aof-flush-sleep 2000000
        test_defer {r debug aof-flush-sleep 0}
        set writer [valkey_deferring_client]
        set clean [valkey_deferring_client]
        set later_dirty [valkey_deferring_client]
        set earlier_write [valkey_deferring_client]
        set dbsize [valkey_deferring_client]
        set keys [valkey_deferring_client]
        set multi [valkey_deferring_client]
        set memory [valkey_deferring_client]
        send_in_one_event_loop_iteration {
            $writer set k1 new
            $writer publish ch msg
            $writer flush
            $clean get k2
            $clean flush
            $later_dirty get k2
            $later_dirty get k1
            $later_dirty flush
            $earlier_write set k3 v3
            $earlier_write get k2
            $earlier_write flush
            $dbsize dbsize
            $dbsize flush
            $keys keys k2
            $keys flush
            $multi multi
            $multi get k2
            $multi exec
            $multi flush
            $subscriber get k2
            $subscriber flush
            $memory memory usage k1
            $memory flush
            $tracker get k2
            $tracker flush
        }
        assert_equal clean [$clean read]
        assert_equal $size [file size $aof]
        foreach rd [list $writer $later_dirty $earlier_write $dbsize $keys $multi $subscriber $memory $tracker] {
            assert_no_reply_yet $rd
        }
        # MONITOR output from earlier iterations may arrive, this iteration's may not.
        set fd [$monitor channel]
        fconfigure $fd -blocking 0
        set seen [read $fd]
        fconfigure $fd -blocking 1
        assert_no_match {*"k1" "new"*} $seen
        assert_equal {OK 1} [list [$writer read] [$writer read]]
        assert_equal {clean new} [list [$later_dirty read] [$later_dirty read]]
        assert_equal {OK clean} [list [$earlier_write read] [$earlier_write read]]
        assert_equal 3 [$dbsize read]
        assert_equal k2 [$keys read]
        assert_equal {OK QUEUED clean} [list [$multi read] [$multi read] [$multi read]]
        assert_equal {{message ch msg} clean} [list [$subscriber read] [$subscriber read]]
        assert_morethan [$memory read] 0
        assert_equal {{invalidate k1} clean} [list [$tracker read] [$tracker read]]
        foreach rd [list $writer $clean $later_dirty $earlier_write $dbsize $keys $multi $subscriber $memory $tracker $monitor] {
            $rd close
        }
        r debug aof-flush-sleep 0
        r del k1 k2 k3
    }
}
