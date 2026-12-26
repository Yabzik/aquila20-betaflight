"""Betaflight blackbox decoder (data version 2): python bbdecode.py log.bbl -> log.N.csv, one CSV per log.
Supports encodings 0,1,3,6,7,8,9, predictors 0-6,9,11 and I/P/S/E frames. Written for this port, not a full replacement for blackbox_decode."""
import sys, re, csv

def sx(v, bits):
    m = 1 << (bits - 1)
    v &= (1 << bits) - 1
    return v - (1 << bits) if v & m else v

class R:
    def __init__(s, d, p, end): s.d, s.p, s.end = d, p, end
    def b(s):
        if s.p >= s.end: raise EOFError
        v = s.d[s.p]; s.p += 1; return v
    def uvb(s):
        r = sh = 0
        for _ in range(5):
            c = s.b(); r |= (c & 0x7F) << sh
            if c < 128: return r
            sh += 7
        raise ValueError("uvb")
    def svb(s):
        u = s.uvb(); return (u >> 1) ^ -(u & 1)

def read_tag2_3s32(r):
    lead = r.b(); sel = lead >> 6; v = [0, 0, 0]
    if sel == 0:
        v = [sx(lead >> 4, 2), sx(lead >> 2, 2), sx(lead, 2)]
    elif sel == 1:
        v[0] = sx(lead, 4); c = r.b(); v[1] = sx(c >> 4, 4); v[2] = sx(c, 4)
    elif sel == 2:
        v[0] = sx(lead, 6); v[1] = sx(r.b(), 6); v[2] = sx(r.b(), 6)
    else:
        for i in range(3):
            n = (lead & 3) + 1; lead >>= 2; x = 0
            for k in range(n): x |= r.b() << (8 * k)
            v[i] = sx(x, 8 * n)
    return v

def read_tag8_4s16(r):
    sel = r.b(); v = [0] * 4; nib = 0; buf = 0
    for i in range(4):
        t = sel & 3; sel >>= 2
        if t == 0: v[i] = 0
        elif t == 1:
            if nib == 0: buf = r.b(); v[i] = sx(buf >> 4, 4); nib = 1
            else: v[i] = sx(buf, 4); nib = 0
        elif t == 2:
            if nib == 0: v[i] = sx(r.b(), 8)
            else:
                c = (buf << 4) & 0xFF; buf = r.b(); v[i] = sx(c | (buf >> 4), 8)
        else:
            if nib == 0:
                c1 = r.b(); c2 = r.b(); v[i] = sx((c1 << 8) | c2, 16)
            else:
                c1 = r.b(); c2 = r.b(); v[i] = sx(((buf & 0xF) << 12) | (c1 << 4) | (c2 >> 4), 16); buf = c2
    return v

def read_tag8_8svb(r, n):
    if n == 1: return [r.svb()]
    h = r.b(); return [r.svb() if h & (1 << i) else 0 for i in range(n)]

def read_fields(r, enc):
    out = []; i = 0; n = len(enc)
    while i < n:
        e = enc[i]
        if e == 0: out.append(r.svb()); i += 1
        elif e == 1: out.append(r.uvb()); i += 1
        elif e == 3: out.append(-sx(r.uvb(), 14)); i += 1
        elif e == 9: out.append(0); i += 1
        elif e == 6:
            k = 1
            while i + k < n and k < 8 and enc[i + k] == 6: k += 1
            out += read_tag8_8svb(r, k); i += k
        elif e == 7:
            out += read_tag2_3s32(r)[:n - i]; i += 3
        elif e == 8:
            out += read_tag8_4s16(r)[:n - i]; i += 4
        else: raise ValueError("enc %d" % e)
    return out[:n]

def parse_log(d, a, b):
    h = {}; p = a
    while d[p:p + 2] == b"H ":
        e = d.index(b"\n", p); k, _, v = d[p + 2:e].decode("latin1").partition(":"); h[k] = v; p = e + 1
    L = lambda k: [int(x) for x in h[k].split(",")]
    names = h["Field I name"].split(","); n = len(names)
    Ipred, Ienc, Ppred, Penc = L("Field I predictor"), L("Field I encoding"), L("Field P predictor"), L("Field P encoding")
    Isig = L("Field I signed")
    Senc = L("Field S encoding"); snames = h["Field S name"].split(",")
    mo0 = int(h["motorOutput"].split(",")[0]); vref = int(h.get("vbatref", 0)); minthr = int(h.get("minthrottle", mo0))
    m0 = names.index("motor[0]") if "motor[0]" in names else -1
    rows = []; events = []; slow = [0] * len(snames); prev = prev2 = None; errors = 0
    r = R(d, p, b)
    def fix(vals, sig):
        return [v if s else v & 0xFFFFFFFF for v, s in zip(vals, sig)]
    while r.p < b:
        st = r.p; t = d[r.p]; r.p += 1
        try:
            if t == ord("I"):
                raw = read_fields(r, Ienc); cur = []
                for i, v in enumerate(raw):
                    pr = Ipred[i]
                    if pr == 9: v += vref
                    elif pr == 11: v += mo0
                    elif pr == 4: v += minthr
                    elif pr == 5: v += cur[m0]
                    cur.append(v)
                prev2 = prev = cur
            elif t == ord("P"):
                if prev is None: raise ValueError("P frame before any I frame")
                raw = read_fields(r, Penc); cur = []
                for i, v in enumerate(raw):
                    pr = Ppred[i]
                    if pr == 1: v += prev[i]
                    elif pr == 2: v += 2 * prev[i] - prev2[i]
                    elif pr == 3: v += int((prev[i] + prev2[i]) / 2)
                    elif pr == 6: v = prev[i] + 1
                    elif pr == 5: v += cur[m0]
                    elif pr == 9: v += vref
                    elif pr == 11: v += mo0
                    cur.append(v)
                prev2, prev = prev, cur
            elif t == ord("S"):
                slow = read_fields(r, Senc)
            elif t == ord("E"):
                et = r.b()
                if et == 255: events.append(("end", rows[-1][1] if rows else 0)); break
                if et == 0: r.uvb()
                elif et == 13:
                    f = r.b()
                    if f & 128: r.p += 4
                    else: r.svb()
                elif et == 14: r.uvb(); x = r.uvb(); events.append(("resume", x))
                elif et == 15: events.append(("disarm", r.uvb()))
                elif et == 30: r.uvb(); r.uvb()
                else: raise ValueError("event %d" % et)
                continue
            else:
                raise ValueError("frame %r" % chr(t))
            nx = d[r.p] if r.p < b else ord("E")
            if nx not in b"IPSEH": raise ValueError("bad next")
            if t != ord("S"): rows.append(cur + slow[:])
        except (ValueError, EOFError, IndexError):
            errors += 1; nxt = d.find(b"I", st + 1, b)
            if nxt < 0: break
            r.p = nxt; prev = None
    return h, names + snames, rows, events, errors

def split_logs(d):
    st = [m.start() for m in re.finditer(rb"H Product:Blackbox", d)] + [len(d)]
    return list(zip(st, st[1:]))

if __name__ == "__main__":
    d = open(sys.argv[1], "rb").read()
    for k, (a, b) in enumerate(split_logs(d)):
        h, names, rows, ev, err = parse_log(d, a, b)
        fn = sys.argv[1].rsplit(".", 1)[0] + ".%02d.csv" % k
        with open(fn, "w", newline="") as f:
            w = csv.writer(f); w.writerow(names); w.writerows(rows)
        dur = (rows[-1][1] - rows[0][1]) / 1e6 if rows else 0
        print(k, len(rows), "frames", round(dur, 1), "s, errors", err, ev[:4])
