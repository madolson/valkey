import socket, threading, time, sys
port=int(sys.argv[1]); stop=time.time()+20
def worker():
    while time.time()<stop:
        try:
            s=socket.create_connection(('127.0.0.1',port)); s.settimeout(0.5)
            for _ in range(200):
                s.sendall(b"*2\r\n$3\r\nGET\r\n$1\r\nk\r\n"*4); s.recv(65536)
        except Exception: pass
        finally: s.close()
def killer():
    while time.time()<stop:
        try:
            s=socket.create_connection(('127.0.0.1',port)); s.settimeout(0.5)
            for _ in range(500):
                s.sendall(b"*5\r\n$6\r\nCLIENT\r\n$4\r\nKILL\r\n$4\r\nTYPE\r\n$6\r\nnormal\r\n"[:0]+b"*6\r\n$6\r\nCLIENT\r\n$4\r\nKILL\r\n$4\r\nTYPE\r\n$6\r\nnormal\r\n$6\r\nSKIPME\r\n$3\r\nyes\r\n"); s.recv(65536)
        except Exception: pass
        finally: s.close()
ts=[threading.Thread(target=worker) for _ in range(16)]+[threading.Thread(target=killer) for _ in range(2)]
[t.start() for t in ts]; [t.join() for t in ts]
