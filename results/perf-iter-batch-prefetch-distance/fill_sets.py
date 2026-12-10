import random, sys
rnd = random.Random(1)
out = sys.stdout.buffer
def resp(*a):
    s = [b"*%d\r\n" % len(a)]
    for x in a:
        x = x.encode(); s.append(b"$%d\r\n%s\r\n" % (len(x), x))
    return b"".join(s)
for i in range(4000):
    m = rnd.sample(range(20000), 1000)
    for j in range(0, 1000, 100):
        out.write(resp("SADD", "s:%012d" % i, *["m:%d" % k for k in m[j:j+100]]))
