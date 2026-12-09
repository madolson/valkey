import socket, sys, time
port=int(sys.argv[1]); victim_blocked = len(sys.argv) > 2
def c():
    s=socket.create_connection(('127.0.0.1',port)); s.settimeout(10); return s
rd0=c(); rd1=c(); rd2=c()
rd1.sendall(b"CLIENT ID\r\n"); cid=rd1.recv(100).strip()[1:].decode()
rd2.sendall(b"DEBUG SLEEP 1\r\n"); time.sleep(0.3)
rd0.sendall(f"CLIENT KILL ID {cid}\r\n".encode()); time.sleep(0.1)
rd1.sendall(b"*1\r\n$4\r\nPING\r\n"*2)
print("rd2:", rd2.recv(100), "rd0:", rd0.recv(100)); time.sleep(0.5)
try: print("rd1:", rd1.recv(100))
except Exception as e: print("rd1 err", e)
