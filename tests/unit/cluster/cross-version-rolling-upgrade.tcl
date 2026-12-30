# Rolling upgrade, then rolling downgrade (#1108), of a cluster created by the
# --other-server-path version, following "Upgrade nodes in a Valkey Cluster" in
# the cluster tutorial: per shard, restart the replica on the target version,
# fail over to it, then restart the old primary. The cluster runs with mixed
# versions in between. rdb-version-check relaxed lets the older version load
# the AOF the newer one wrote.

proc node_version {j} {
    dict get [R $j hello] version
}

proc write_rolling_dataset {cluster prefix count} {
    for {set k 0} {$k < $count} {incr k} {
        $cluster set $prefix:key.$k value.$k
        $cluster hset $prefix:hash.$k field value.$k
    }
}

proc assert_rolling_dataset {cluster prefix count} {
    for {set k 0} {$k < $count} {incr k} {
        assert_equal value.$k [$cluster get $prefix:key.$k]
        assert_equal value.$k [$cluster hget $prefix:hash.$k field]
    }
}

# Move one shard to 'executable', replica first.
proc rolling_restart_shard {primary replica executable version} {
    restart_server -$replica true false 1 sigterm $executable
    assert_equal $version [node_version $replica]
    wait_for_condition 1000 50 {
        [s -$replica master_link_status] eq {up}
    } else {
        fail "Replica $replica did not sync after the restart"
    }
    wait_for_ofs_sync [srv -$primary client] [srv -$replica client]
    wait_for_cluster_propagation

    R $replica cluster failover
    wait_for_condition 1000 50 {
        [s -$replica role] eq {master} && [s -$primary role] eq {slave}
    } else {
        fail "Failover to replica $replica did not complete"
    }

    restart_server -$primary true false 1 sigterm $executable
    assert_equal $version [node_version $primary]
    wait_for_condition 1000 50 {
        [s -$primary master_link_status] eq {up}
    } else {
        fail "Old primary $primary did not sync after the restart"
    }
    wait_for_ofs_sync [srv -$replica client] [srv -$primary client]
    assert_equal [R $replica debug digest] [R $primary debug digest]
    wait_for_cluster_propagation
    wait_for_cluster_state ok
}

set other_version [server_binary_version $::other_server_path]

tags {external:skip needs:other-server cluster singledb} {
    if {![version_greater_or_equal $other_version 9.0.0]} {
        test "Rolling upgrade and downgrade between $other_version and the current version" {
            skip "Downgrade to $other_version is not supported, it must be 9.0 or newer"
        }
    } else {
        start_cluster 3 3 {start-other-server 1 overrides {appendonly yes rdb-version-check relaxed}} {
            set other_version [server_binary_version $::other_server_path]
            set current_version [server_binary_version $::VALKEY_SERVER_BIN]
            set count 200

            test "Rolling upgrade from $other_version to the current version" {
                set cluster [valkey_cluster 127.0.0.1:[srv 0 port]]
                write_rolling_dataset $cluster old $count
                foreach {primary replica} {0 3 1 4 2 5} {
                    rolling_restart_shard $primary $replica $::VALKEY_SERVER_BIN $current_version
                    $cluster refresh_nodes_map
                    assert_rolling_dataset $cluster old $count
                }
                $cluster close
            }

            test "Rolling downgrade from the current version to $other_version" {
                set cluster [valkey_cluster 127.0.0.1:[srv 0 port]]
                write_rolling_dataset $cluster new $count
                foreach {primary replica} {3 0 4 1 5 2} {
                    rolling_restart_shard $primary $replica $::other_server_path $other_version
                    $cluster refresh_nodes_map
                    assert_rolling_dataset $cluster old $count
                    assert_rolling_dataset $cluster new $count
                }
                $cluster close
            }
        }
    }
}
