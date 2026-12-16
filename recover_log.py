"""Offline recovery from WQV Link 3DS logs (v0.2–0.4). No hardware access.
Never promotes reconstructed data into the ordinary capture directory.
"""
import argparse
from pathlib import Path
import re
from collections import Counter
from convert_png import png

RECORD = 7229

def decode(raw):
    if len(raw) < 6 or raw[0] != 0xc0 or raw[-1] != 0xc1:
        return None
    out = bytearray()
    i = 1
    while i < len(raw)-1:
        b = raw[i]; i += 1
        if b == 0x7d:
            if i >= len(raw)-1: return None
            b = raw[i] ^ 0x20; i += 1
            if b not in (0x7d,0xc0,0xc1): return None
        elif b in (0xc0,0xc1): return None
        out.append(b)
    if len(out) < 4 or sum(out[:-2]) & 0xffff != int.from_bytes(out[-2:], 'big'):
        return None
    return bytes(out[:-2])

def responses(raw):
    start = None
    for i,b in enumerate(raw):
        if b == 0xc0: start = i
        elif b == 0xc1 and start is not None:
            yield raw[start:i+1]; start = None

def data_body(raw, seq):
    d = decode(raw)
    expected = bytes((0x20, 0x40+2*((seq+1)%8), 5))
    return d[3:] if d and d.startswith(expected) and 1 <= len(d)-3 <= 128 else None

def recover_candidate(copies, seq):
    # Strict majority for each bit, same raw length and wire checksum.
    # Distinct captures only; no inference about lost bytes or escapes.
    eligible = [x for x in copies if len(x)==135 and x[:1]==b'\xc0' and x[-1:]==b'\xc1' and 0x7d not in x]
    if len(eligible)<3: return None
    checks = Counter(x[-3:-1] for x in eligible)
    checksum, count = checks.most_common(1)[0]
    if count < 3 or 2*count <= len(eligible): return None
    eligible = list(dict.fromkeys(x for x in eligible if x[-3:-1]==checksum))
    if len(eligible)<3: return None
    result = bytearray()
    for values in zip(*eligible):
        b=0
        for j in range(8):
            ones=sum((v>>j)&1 for v in values)
            if 2*ones==len(values): return None
            if 2*ones>len(values): b |= 1<<j
        result.append(b)
    return data_body(result,seq)

def read_log(path):
    """Return sequential request groups. Never skip over an unvalidated packet."""
    groups=[]; started=False; armed=False; count=None
    for line in Path(path).read_text(errors='replace').splitlines():
        m=re.match(r'Watch reports (\d+) photos',line)
        if m: count=int(m[1])
        m=re.match(r'(TX|RX) \[(\d+)\]:\s*(.*)$',line)
        if not m: continue
        try: raw=bytes.fromhex(m[3])
        except ValueError: continue
        if len(raw)!=int(m[2]): continue
        if m[1]=='TX':
            d=decode(raw); armed=False
            if d==b'\x20\x32\x06': started=True; continue
            if not started: continue
            if d in (b'\x20\x54\x06',b'\x20\x53'): break
            if not d or len(d)!=2 or d[0]!=0x20: continue
            if not groups: groups.append([])
            seq=len(groups)-1
            current=(0x31+0x20*(seq%8))&255
            nxt=(0x31+0x20*((seq+1)%8))&255
            if d[1]==current: armed=True
            elif d[1]==nxt and any(data_body(x,seq) is not None for x in groups[-1]):
                groups.append([]); armed=True
            else: break
        elif started and armed:
            groups[-1].extend(responses(raw)); armed=False
    return groups,count

def recover(path, allow_estimate=False):
    groups,count=read_log(path); data=bytearray(); estimated=None
    for seq,copies in enumerate(groups):
        valid=[b for x in copies if (b:=data_body(x,seq)) is not None]
        if valid:
            if any(b!=valid[0] for b in valid): break
            data.extend(valid[0]); continue
        if allow_estimate and seq==len(groups)-1:
            estimated=recover_candidate(copies,seq)
        break
    if count is not None: data=data[:count*RECORD]
    return bytes(data),estimated

def write_records(data,dest,prefix):
    for i in range(0,len(data),RECORD):
        r=data[i:i+RECORD]; base=dest/f'{prefix}_{i//RECORD+1:03d}'
        complete=len(r)==RECORD
        base.with_suffix('.wqv' if complete and prefix=='verified' else '.partial').write_bytes(r)
        # Display unknown pixels in white, but never pad the saved raw record.
        if len(r)>29:
            for low in (True,False):
                base.with_name(base.name+('_low' if low else '_high')+'.png').write_bytes(png(r.ljust(RECORD,b'\0'),low))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('log',type=Path); p.add_argument('--estimate',action='store_true',help='Also create a separately labelled, uncertain majority-bit reconstruction')
    p.add_argument('--out',type=Path); a=p.parse_args()
    dest=a.out or a.log.with_name(a.log.stem+'_recovered'); dest.mkdir(parents=True,exist_ok=True)
    data,estimate=recover(a.log,a.estimate); write_records(data,dest,'verified')
    print(f'{len(data)} checksum-validated bytes ({len(data)//RECORD} complete records)')
    if estimate is not None:
        write_records(data+estimate,dest,'estimated'); print(f'{len(estimate)} additional estimated bytes; not a verified original')
    print(dest)
if __name__=='__main__': main()
