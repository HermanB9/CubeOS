"""Compile original stroke outlines to constant coverage runs for the ESP32.
Coordinates are in a 48-unit square (icons) or a 6 x 12 em (numbers).
The board only copies runs, with no vector parser, font file or heap allocation.
"""
import math
from pathlib import Path

S = 4
glyphs = {}
here = Path(__file__).resolve().parents[1]/'firmware/main/cube'


def start(name, size=48, width=3.25, scale=1):
    global rows, radius, unit
    unit = scale*S
    radius = width*unit/2
    rows = [bytearray(size*S) for y in range(int(size*S))]
    glyphs[name] = rows


def line(*points, r=None):
    R = radius if r is None else r*unit
    p = list(zip(points[::2],points[1::2]))
    for (x,y),(u,v) in zip(p,p[1:]):
        a,b,c,d = (q*unit-.5 for q in (x,y,u,v))
        length = max(1,math.ceil(max(abs(a-c),abs(b-d))))
        # Union rounded strokes in the compiler, including curved joins.
        for i in range(length+1):
            cx,cy=a+(c-a)*i/length,b+(d-b)*i/length
            for j in range(max(0,math.ceil(cy-R)),min(len(rows),int(cy+R)+1)):
                dx=math.sqrt(max(0,R*R-(j-cy)**2))
                l,k=max(0,math.ceil(cx-dx)),min(len(rows),int(cx+dx)+1)
                if k>l:
                    rows[j][l:k]=b'\1'*(k-l)


def arc(x,y,rx,ry=None,begin=0,end=360):
    p=[]
    for n in range(49):
        a=math.radians(begin+(end-begin)*n/48)
        p.extend([x+rx*math.cos(a),y+(ry or rx)*math.sin(a)])
    line(*p)


def curve(x,y,a,b,c,d,u,v):
    p=[]
    for i in range(49):
        t=i/48
        s=1-t
        p.extend([s**3*x+3*s*s*t*a+3*s*t*t*c+t**3*u,
                  s**3*y+3*s*s*t*b+3*s*t*t*d+t**3*v])
    line(*p)


def dot(x,y,r=2.3):
    line(x,y,x,y,r=r)


def box(x,y,w,h,r=5):
    line(x+r,y,x+w-r,y)
    line(x+r,y+h,x+w-r,y+h)
    line(x,y+r,x,y+h-r)
    line(x+w,y+r,x+w,y+h-r)
    for a,b,k in [(x+r,y+r,180),(x+w-r,y+r,270),(x+w-r,y+h-r,0),(x+r,y+h-r,90)]:
        arc(a,b,r,r,k,k+90)


def icons():
    start('Focus')
    arc(24,26,16);line(20,4,28,4);line(38,10,41,13);line(24,26,31,19);dot(24,26)
    start('Weather')
    arc(29,17,10,10,185,385)
    curve(13,40,1,40,1,24,10,23)
    curve(10,23,11,11,29,10,32,24)
    curve(32,24,46,21,48,40,36,40)
    line(13,40,36,40)
    start('Calendar')
    box(6,9,36,33,6);line(15,5,15,13);line(33,5,33,13);line(6,19,42,19)
    for x in (15,24,33):
        for y in (26,34):
            dot(x,y,1.8)
    start('Park')
    box(6,6,36,36,9)
    for x,y in ((16,16),(32,16),(24,24),(16,32),(32,32)):
        dot(x,y,2.55)
    start('Tank')
    curve(4,24,12,11,24,10,34,24);curve(4,24,12,37,24,38,34,24)
    line(34,24,43,15,43,33,34,24);dot(13,23)
    start('Pet')
    line(6,28,7,8,17,15);line(42,28,41,8,31,15)
    curve(17,15,19,14,29,14,31,15);curve(6,28,6,44,42,44,42,28)
    dot(16,25);dot(32,25);line(22,30,24,32,26,30)
    start('Computer')
    box(4,7,40,28);line(24,35,24,41);line(16,41,32,41)
    line(11,22,17,22,21,16,27,27,31,21,37,21)
    start('Busy')
    arc(24,24,18);line(16,24,32,24)
    start('Preferences')
    for y,k in ((10,17),(24,31),(38,20)):
        line(5,y,k-5,y);arc(k,y,5);line(k+5,y,43,y)
    start('Dates')
    for y in (6,42):
        line(10,y,38,y)
    line(13,6,13,14,35,34,35,42);line(35,6,35,14,13,34,13,42)
    start('Alarm')
    arc(24,26,15);line(24,18,24,26,29,29)
    line(5,13,12,6);line(43,13,36,6);line(11,42,14,38);line(37,42,34,38)
    start('Calculator')
    box(8,5,32,38);line(15,14,33,14)
    for x in (16,24,32):
        for y in (24,33):
            dot(x,y,2)
    start('Sound')
    for i,h in enumerate((6,12,19,10,15,7)):
        line(6+i*7,24-h,6+i*7,24+h)
    start('Album')
    box(6,6,36,36,8);arc(17,17,4)
    line(7,36,17,26,23,32,33,22,42,31)
    start('Video')
    box(4,11,28,26);line(32,20,44,13,44,35,32,28)
    start('Music')
    line(19,34,19,11,39,6,39,29);arc(13,34,6);arc(33,29,6)
    start('Record')
    box(17,4,14,25,7);arc(24,21,14,15,0,180);line(24,36,24,43);line(17,43,31,43)
    start('Reader')
    line(24,12,24,40)
    for x in (5,43):
        line(24,12,x,8,x,36,24,40)
    start('Market')
    line(6,36,18,22,25,29,41,11);line(29,11,41,11,41,23)
    start('News')
    box(6,6,36,36);box(13,14,9,9,1);line(29,15,35,15);line(29,23,35,23);line(13,32,35,32)
    start('Chat')
    box(5,8,38,30,12)
    for x in (15,24,33):
        dot(x,23)
    start('Draw')
    line(7,41,10,30,34,6,42,14,18,38,7,41);line(28,12,36,20);line(26,41,42,41)
    start('Spectrum')
    for x,h in ((6,1),(15,3),(24,5),(33,4),(42,2)):
        for i in range(h):
            dot(x,39-8*i,2.5)
    start('Motion')
    arc(24,24,17);arc(24,24,7)
    for x,y in ((1,0),(0,1),(-1,0),(0,-1)):
        line(24+x*13,24+y*13,24+x*21,24+y*21)
    start('Files')
    line(5,16,5,10,18,10,23,15,42,15,42,39,5,39,5,16);line(6,22,41,22)
    start('CardReader')
    box(11,18,26,25);line(15,18,15,5,33,5,33,18);dot(24,31)
    start('Themes')
    arc(18,18,12);arc(30,18,12);arc(24,29,12)
    for name in ('Mute','Quieter','Louder'):
        start(name)
        line(5,18,13,18,23,9,23,39,13,30,5,30,5,18)
        if name=='Mute':
            line(32,19,42,29);line(32,29,42,19)
        else:
            line(31,24,43,24)
            if name=='Louder':
                line(37,18,37,30)
    for name,sign in (('Previous',-1),('Next',1)):
        start(name)
        line(24-13*sign,11,24+6*sign,24,24-13*sign,37,24-13*sign,11)
        line(24+13*sign,11,24+13*sign,37)
    start('Play')
    line(9,10,9,38,27,24,9,10);line(36,11,36,37)
    start('Capture')
    for i in (-1,1):
        for j in (-1,1):
            line(24+i*8,24+j*16,24+i*18,24+j*16,24+i*18,24+j*7)
    arc(24,24,6)
    start('Desktop')
    box(5,8,38,32);line(5,18,43,18);line(18,18,18,40)
    start('Launch')
    line(9,9,9,39,39,39);line(17,31,39,9);line(23,9,39,9,39,25)
    start('Rotate',32,2.4)
    arc(16,16,11,11,-60,87);arc(16,16,11,11,120,267)
    line(15,5,11,2);line(15,5,12,9);line(17,27,21,30);line(17,27,20,23)
    start('Lock',32,2.4)
    box(6,14,20,15,4);arc(16,13,6,8,180,360);line(16,20,16,23)


def numerals(s):
    # Tall rounded figures with open counters and a uniform stroke weight.
    def num(n):
        start('N%d_%d'%(s,n),s*12,1.03,s)
    num(0)
    box(.57,.59,4.86,10.82,2.43)
    num(1)
    line(1.05,2.68,3.52,.61,3.52,11.42)
    num(2)
    curve(.64,3.04,.64,-.28,5.36,-.22,5.36,2.96)
    curve(5.36,2.96,5.36,5.86,.62,7.62,.62,11.35);line(.62,11.35,5.4,11.35)
    num(3)
    line(.8,.64,5.19,.64,2.08,5.64)
    curve(2.08,5.64,4.2,5,5.33,6.12,5.33,8.07)
    curve(5.33,8.07,5.45,12.33,.63,12.32,.63,9)
    num(4)
    line(3.65,.63,.53,8.42,5.46,8.42);line(4.4,5.02,4.4,11.43)
    num(5)
    line(5.12,.64,1.05,.64,.72,5.82)
    curve(.72,5.82,2,4.27,5.29,4.27,5.29,7.36)
    curve(5.29,7.36,5.68,12.6,.59,12.24,.59,9.03)
    num(6)
    arc(3,8.25,2.4,3.16)
    curve(.6,8.25,.61,5.98,2.26,2.63,3.8,.6)
    num(7)
    line(.6,.66,5.39,.66,1.8,11.35)
    num(8)
    arc(3,3.22,2.22,2.64);arc(3,8.64,2.43,2.78)
    num(9)
    arc(3,3.75,2.4,3.16)
    curve(5.4,3.75,5.39,6.02,3.74,9.37,2.2,11.4)


def compile_glyphs():
    data=[]
    header=['// Generated by tools/glyphs.py. No run-time vector rasterization.',
            '#pragma once', '#include <cstdint>', 'namespace cube::glyph {']
    offsets=[]
    for name,lines in glyphs.items():
        offsets.append(len(data))
        for y in range(0,len(lines),S):
            prev=0
            for x in range(0,len(lines)+1,S):
                alpha=sum(sum(row[x:x+S]) for row in lines[y:y+S])
                if alpha!=prev:
                    if prev:
                        data.extend((first//S,y//S,(x-first)//S,prev))
                    prev,first=alpha,x
    offsets.append(len(data))
    header.append('enum Id { '+', '.join(glyphs)+' };')
    header.append('inline constexpr unsigned offset[] = {'+', '.join(map(str,offsets))+'};')
    header.append('inline constexpr uint8_t runs[] = {')
    for i in range(0,len(data),40):
        header.append(','.join(map(str,data[i:i+40]))+',')
    header.append('};\n}')
    (here/'glyphs.hpp').write_text('\n'.join(header)+'\n',encoding='ascii')
    print(len(glyphs),'glyphs',len(data),'bytes')


if __name__=='__main__':
    import sys
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    import lettering
    icons()
    for size in (9,10,12,13,14):
        numerals(size)
    lettering.write(start,dot,glyphs,S)
    compile_glyphs()
