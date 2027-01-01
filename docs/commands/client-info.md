The command returns information and statistics about the current client connection in a mostly human readable format.

The reply format is identical to that of [`CLIENT LIST`](client-list.md), and the content consists only of information about the current client.

The optional `FIELDS field[,field...]` argument selects the fields to return, as described for [`CLIENT LIST`](client-list.md). Use it to see fields that are not in the default output, such as `tls`.

## Reply

Verbatim string: a unique string for the current client, as described at the `CLIENT LIST` page.

## Examples

```
127.0.0.1:6379> CLIENT INFO
id=2875 addr=127.0.0.1:38610 laddr=127.0.0.1:6379 fd=10 name= age=0 idle=0 flags=N capa= db=0 sub=0 psub=0 ssub=0 multi=-1 watch=0 qbuf=26 qbuf-free=20448 argv-mem=10 multi-mem=0 rbs=16384 rbp=16384 obl=0 oll=0 omem=0 tot-mem=37786 events=r cmd=client|info user=default redir=-1 resp=2 lib-name= lib-ver= tot-net-in=26 tot-net-out=0 tot-cmds=0
127.0.0.1:6379> CLIENT INFO FIELDS id,tls
id=2875 tls=X25519MLKEM768/TLS_AES_256_GCM_SHA384/TLSv1.3
```
