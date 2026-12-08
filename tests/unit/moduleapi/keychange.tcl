set testmodule [file normalize tests/modules/keychange.so]

tags "modules" {
    start_server [list overrides [list loadmodule "$testmodule"]] {
        test {Key changes: writes, deletes and overwrites by another type} {
            r keychange.log
            r hset h f v
            r set h str
            r del h
            r hdel nosuchkey f
            r keychange.log
        } {{key 9 h set} {key 9 h set} {key 9 h gone}}

        test {Key changes: RENAME and MOVE are one change naming the source} {
            r select 9
            r set a 1
            r rename a b
            r move b 10
            r keychange.log
        } {{key 9 a set} {key 9 b set from 9 a} {key 10 b set from 9 b}}

        test {Key changes: COPY, RESTORE and EXPIRE} {
            r select 9
            r set a 1
            r copy a c
            set dump [r dump a]
            r restore d 0 $dump
            r pexpire a 1
            wait_for_condition 50 100 {[r exists a] == 0} else { fail "a not expired" }
            r keychange.log
        } {{key 9 a set} {key 9 c set} {key 9 d set} {key 9 a set} {key 9 a gone}}

        test {Key changes: FLUSHDB, FLUSHALL and SWAPDB} {
            r select 9
            r swapdb 9 10
            r flushdb
            r flushall
            r keychange.log
        } {{swapdb 9 10} {flushdb 9} {flushdb -1}}

        test {Key changes: a module's own key API writes are not reported to it} {
            r keychange.ownwrite k v
            r set k v2
            r keychange.log
        } {{key 9 k set}}

        test {Key changes: MULTI and Lua report each write} {
            r multi
            r set m 1
            r incr m
            r exec
            r eval {redis.call('set', 'l', 1) redis.call('del', 'l')} 0
            r keychange.log
        } {{key 9 m set} {key 9 m set} {key 9 l set} {key 9 l gone}}
    }
}
