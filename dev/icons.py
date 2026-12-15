# Turns Lucide SVG shapes into the plain M/L/C/Z strings icons.h uses. Usage: python dev/icons.py
import re, math
def arc(x1,y1,rx,ry,phi,fa,fs,x2,y2):
    if rx==0 or ry==0: return [('L',x2,y2)]
    p=math.radians(phi); c,s=math.cos(p),math.sin(p); dx,dy=(x1-x2)/2,(y1-y2)/2; a=c*dx+s*dy; b=-s*dx+c*dy
    l=a*a/rx/rx+b*b/ry/ry
    if l>1: rx*=math.sqrt(l); ry*=math.sqrt(l)
    n=max(0,rx*rx*ry*ry-rx*rx*b*b-ry*ry*a*a); k=math.sqrt(n/(rx*rx*b*b+ry*ry*a*a)) if (a or b) else 0
    if fa==fs: k=-k
    cx_=k*rx*b/ry; cy_=-k*ry*a/rx; cx=c*cx_-s*cy_+(x1+x2)/2; cy=s*cx_+c*cy_+(y1+y2)/2
    t1=math.atan2((b-cy_)/ry,(a-cx_)/rx); t2=math.atan2((-b-cy_)/ry,(-a-cx_)/rx); d=t2-t1
    if fs and d<0: d+=2*math.pi
    if not fs and d>0: d-=2*math.pi
    m=max(1,math.ceil(abs(d)/(math.pi/2)-1e-6)); o=[]; h=4/3*math.tan(d/m/4)
    f=lambda u,v:(c*rx*u-s*ry*v+cx, s*rx*u+c*ry*v+cy)
    for i in range(m):
        q=t1+d*i/m; r=t1+d*(i+1)/m
        o.append(('C',*f(math.cos(q)-h*math.sin(q),math.sin(q)+h*math.cos(q)),*f(math.cos(r)+h*math.sin(r),math.sin(r)-h*math.cos(r)),*f(math.cos(r),math.sin(r))))
    return o
def conv(d):
    tk=re.findall(r'[a-zA-Z]|-?(?:\d+\.?\d*|\.\d+)',d); i=0; x=y=sx=sy=0; out=[]; cmd=''
    # flags in arcs are written apart in the strings below, so plain number splitting is enough
    def n():
        nonlocal i; i+=1; return float(tk[i-1])
    while i<len(tk):
        if tk[i].isalpha(): cmd=tk[i]; i+=1
        r=cmd.islower(); C=cmd.upper(); bx,by=(x,y) if r else (0,0)
        if C=='M': x,y=n()+bx,n()+by; sx,sy=x,y; out.append(('M',x,y)); cmd='l' if r else 'L'
        elif C=='L': x,y=n()+bx,n()+by; out.append(('L',x,y))
        elif C=='H': x=n()+bx; out.append(('L',x,y))
        elif C=='V': y=n()+by; out.append(('L',x,y))
        elif C=='C': v=[n()+(bx,by)[j%2] for j in range(6)]; x,y=v[4],v[5]; out.append(('C',*v))
        elif C=='A': rx,ry,p,fa,fs=n(),n(),n(),n(),n(); X,Y=n()+bx,n()+by; out+=arc(x,y,rx,ry,p,int(fa),int(fs),X,Y); x,y=X,Y
        elif C=='Z': out.append(('Z',)); x,y=sx,sy
    g=lambda v:('%.2f'%v).rstrip('0').rstrip('.').replace('-0','0') if abs(v)<.005 else ('%.2f'%v).rstrip('0').rstrip('.')
    return ''.join(c[0]+' '.join(g(v) for v in c[1:]) for c in out)
def circle(x,y,r): return f'M{x-r} {y}a{r} {r} 0 1 0 {2*r} 0a{r} {r} 0 1 0 {-2*r} 0'
def rect(x,y,w,h,r): return f'M{x+r} {y}h{w-2*r}a{r} {r} 0 0 1 {r} {r}v{h-2*r}a{r} {r} 0 0 1 {-r} {r}h{-(w-2*r)}a{r} {r} 0 0 1 {-r} {-r}v{-(h-2*r)}a{r} {r} 0 0 1 {r} {-r}Z'
I=[('IHome','house','M15 21v-8a1 1 0 0 0 -1 -1h-4a1 1 0 0 0 -1 1v8M3 10a2 2 0 0 1 .709 -1.528l7 -6a2 2 0 0 1 2.582 0l7 6A2 2 0 0 1 21 10v9a2 2 0 0 1 -2 2H5a2 2 0 0 1 -2 -2Z'),
('IStar','star','M12 2L15.09 8.26L22 9.27L17 14.14L18.18 21.02L12 17.77L5.82 21.02L7 14.14L2 9.27L8.91 8.26Z'),
('IVideo','video','M16 13L21.22 16.48a.5 .5 0 0 0 .78 -.41V7.87a.5 .5 0 0 0 -.75 -.43L16 10.5'+rect(2,6,14,12,2)),
('ICamera','camera','M14.5 4h-5L7 7H4a2 2 0 0 0 -2 2v9a2 2 0 0 0 2 2h16a2 2 0 0 0 2 -2V9a2 2 0 0 0 -2 -2h-3Z'+circle(12,13,3)),
('ISliders','sliders-horizontal','M21 4H14M10 4H3M21 12H12M8 12H3M21 20H16M12 20H3M14 2V6M8 10V14M16 18V22'),
('ITarget','target',circle(12,12,10)+circle(12,12,6)+circle(12,12,2)),
('ISearch','search',circle(11,11,8)+'M21 21L16.7 16.7'),
('ISort','arrow-up-down','M21 16L17 20L13 16M17 20V4M3 8L7 4L11 8M7 4V20'),
('IMore','ellipsis',circle(5,12,1)+circle(12,12,1)+circle(19,12,1)),
('IImage','image',rect(3,3,18,18,2)+circle(9,9,2)+'M21 15l-3.086 -3.086a2 2 0 0 0 -2.828 0L6 21')]
s=open('icons.h',encoding='utf-8').read()
if 'IHome' not in s:
    s=re.sub(r'(enum Icon \{[^}]*?)\s*\}',lambda m:m.group(1)+', '+', '.join(i[0] for i in I)+' }',s,1)
    e=s.rindex('};'); s=s[:e]+''.join(f'  "{conv(d)}",   // {n}\n' for _,n,d in I)+s[e:]
    open('icons.h','w',encoding='utf-8',newline='').write(s)
