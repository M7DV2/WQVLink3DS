from pathlib import Path
import os, subprocess, tempfile, argparse, sys
root = Path(__file__).resolve().parent.parent
sys.path.insert(0,str(root))
from recover_log import read_log, recover, data_body
cc = os.environ.get('CC','cc')
p=argparse.ArgumentParser();p.add_argument('--run004',type=Path,help='Optional original real log supplied by owner; not bundled for privacy');args=p.parse_args()
with tempfile.TemporaryDirectory() as d:
    extra_replay=[]
    if args.run004:
        groups,count=read_log(args.run004)
        data,estimate=recover(args.run004,True)
        assert count==2 and len(groups)==11 and len(data)==1280 and estimate is not None and len(estimate)==128
        assert [len(g) for g in groups]==[2,1,2,1,1,2,1,1,1,1,3]
        assert not any(data_body(x,10) for x in groups[-1])
        def arr(items): return '{'+','.join(str(x) for x in items)+'}'
        h='static const u8 replay_truth[]='+arr(data+estimate)+';\n'
        h+='static const unsigned replay_counts[]='+arr(map(len,groups))+';\n'
        h+='static const unsigned replay_sizes[11][3]={'+','.join(arr(map(len,g)) for g in groups)+'};\n'
        h+='static const u8 replay_raw[11][3][135]={'+','.join('{'+','.join(arr(x) for x in g)+'}' for g in groups)+'};\n'
        (Path(d)/'real_replay.h').write_text(h)
        extra_replay=['-DREAL_REPLAY','-I'+d]
        print('PASS original log: 11 groups, 1280 validated bytes, 128 separately estimated bytes',flush=True)
    for name, extra in [('test', []), ('test_transfer', ['-I'+str(root/'tests/mock'),*extra_replay])]:
        exe = Path(d)/name
        subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O2','-fsanitize=undefined',*extra,str(root/'tests'/f'{name}.c'),str(root/'source/wqv.c'),*([str(root/'source/photo.c'),str(root/'source/ui.c')] if name=='test_transfer' else []),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],cwd=d,check=True)

    # Independent PNG parser verifies chunk CRC, DEFLATE and all source pixels.
    import struct,zlib
    for file in (Path(d)/'sdmc:/3ds/WQVLink3DS/photos').glob('*.png'):
        low=True; raw=(file.parent.parent/'captures'/(file.stem+'.wqv')).read_bytes(); png=file.read_bytes(); assert png[:8]==b'\x89PNG\r\n\x1a\n'; pos=8; idat=b''
        while pos<len(png):
            n=struct.unpack_from('>I',png,pos)[0]; kind=png[pos+4:pos+8]; data=png[pos+8:pos+8+n]; assert zlib.crc32(kind+data)==struct.unpack_from('>I',png,pos+8+n)[0]; pos+=12+n
            if kind==b'IHDR': assert struct.unpack('>IIBBBBB',data)==(120,120,8,0,0,0,0)
            if kind==b'IDAT': idat+=data
        rows=zlib.decompress(idat); assert len(rows)==14520 and all(rows[i]==0 for i in range(0,len(rows),121))
        pixels=b''.join(rows[i+1:i+121] for i in range(0,len(rows),121)); expected=bytes(v for b in raw[29:] for v in ((255-17*(b&15),255-17*(b>>4)) if low else (255-17*(b>>4),255-17*(b&15)))); assert pixels==expected
    assert len(list((Path(d)/'sdmc:/3ds/WQVLink3DS/photos').glob('*.png')))==2
    print('PASS two lossless PNG exports, independent CRC/DEFLATE/dimension and pixel validation')
