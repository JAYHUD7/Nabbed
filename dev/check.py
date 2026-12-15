# Opens clips with a separate decoder (pip install av) and checks that pictures and sound are whole and line up. Usage: python dev/check.py files...
import av, sys, glob
for p in sys.argv[1:]:
    c=av.open(p); print(p.split('\\')[-1].split('/')[-1]); ends=[]
    for s in c.streams:
        c.seek(0); t=[]; n=0; k=0
        for f in c.decode(s): t.append(float(f.pts*f.time_base)); n+=1
        d=[b-a for a,b in zip(t,t[1:])]; ends.append(t[-1]); print(f'  {s.type} {s.codec_context.name} {n} frames, {t[0]:.3f} to {t[-1]:.3f} s, step {min(d):.4f} to {max(d):.4f}', 'OUT OF ORDER' if min(d)<=0 else '')
    print('  ends apart by %.3f s'%(max(ends)-min(ends)))
