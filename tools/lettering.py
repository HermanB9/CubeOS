"""Original pointed-pen outlines. Coordinates use a 100-unit capital height.
Pressure is specified independently on each cubic, before the copperplate slant.
"""
from math import sin,pi,ceil

def write(start,dot,glyphs,S):
    def stroke(x,y,*parts):
        for a,b,c,d,u,v,pressure in parts:
            count=max(20,ceil((abs(u-x)+abs(v-y)+abs(c-a)+abs(d-b))*.72))
            for i in range(count+1):
                t=i/count
                s=1-t
                m,n,q=3*s*s*t,3*s*t*t,t**3
                px=x*s**3+a*m+c*n+u*q
                py=y*s**3+b*m+d*n+v*q
                r=thin+pressure*sin(pi*t)**.72
                dot(offset+px+lean*(100-py),py+6,r)
            x,y=u,v

    for size in (9,10,12,13,14):
        scale=.098*size
        lean=.285
        offset=11
        thin=max(.92,1.03/scale)
        def num(n):
            start('Pen%d_%d'%(size,n),int(114*scale+1),1,scale)
        num(0)
        stroke(26,1,(1,1,-6,99,24,99,5),(52,99,56,1,26,1,3.1))
        num(1)
        stroke(0,22,(15,20,23,8,30,1,0),(28,31,27,73,26,97,5.7))
        stroke(2,100,(14,92,32,98,44,98,1.3))
        num(2)
        stroke(10,30,(-4,19,10,1,26,1,1.9),(47,1,53,33,30,51,5.2),
               (11,66,3,82,2,98,0),(12,74,43,116,52,80,4.2))
        num(3)
        stroke(7,20,(1,9,15,1,25,1,1),(52,1,45,42,14,48,5.2),
               (57,39,51,99,19,99,5.6),(4,99,-6,83,6,78,2.2))
        num(4)
        stroke(37,0,(29,18,10,43,-1,67,.6),(12,65,34,68,54,64,.5))
        stroke(40,24,(39,44,38,82,38,99,5))
        num(5)
        stroke(8,6,(21,3,36,16,47,1,3.8))
        stroke(10,7,(9,21,8,31,6,46,.3),(56,9,58,100,17,99,5.7),
               (1,99,-3,85,4,79,2.7))
        num(6)
        stroke(44,4,(28,-10,1,27,3,66,4.8),(4,110,43,108,46,64,3.8),
               (47,34,18,28,4,60,1))
        num(7)
        stroke(-1,23,(5,-12,31,23,49,2,4.2),(37,29,16,63,14,99,4))
        num(8)
        stroke(27,47,(-9,27,6,1,25,1,3.8),(53,1,52,30,27,47,1.1),
               (-7,68,-2,99,20,99,1.6),(50,99,52,64,27,47,5))
        num(9)
        stroke(5,94,(23,113,47,68,46,32,4.8),(44,-9,6,-10,4,36,4.1),
               (4,69,32,70,46,39,.8))

    # Lowercase strokes share a common exit point for joined letters.
    thin=1.25
    lean=.47
    def letter(c):
        if c=='S':
            stroke(43,30,(73,17,55,-2,39,1,.4),(5,7,5,30,34,52,4.6),
                   (80,88,28,113,-2,95,4.3),(-23,79,11,53,29,71,.15))
            stroke(34,94,(51,105,57,85,67,80,0))
            return 67
        if c=='M':
            stroke(-19,33,(-24,12,-1,5,9,0,.2),(5,40,9,104,-15,103,.3),(-28,100,-24,92,-19,89,.5))
            stroke(9,0,(15,32,24,80,27,99,4.9),(34,63,44,33,58,0,0),
                   (54,40,49,105,63,100,5.3),(68,99,71,91,78,80,.1))
            return 78
        if c in 'TF':
            stroke(-22,27,(-22,-16,42,19,68,0,3))
            stroke(23,13,(20,49,23,103,-2,100,5.3),(-25,99,-14,81,-5,84,.4))
            if c=='F':
                stroke(1,61,(8,43,35,57,41,44,.7))
            return 37
        if c=='W':
            stroke(-17,31,(-27,17,-8,-1,1,2,.2),(3,35,10,78,16,98,5.4),
                   (25,75,34,24,34,9,0),(33,30,42,77,47,99,5.2),
                   (64,67,80,-10,60,3,.5),(51,12,60,32,73,30,.6))
            return 71
        if c in 'aod':
            stroke(30,65,(17,32,-14,98,10,99,4),(20,99,27,78,30,62,0))
            if c=='o':
                stroke(30,64,(27,54,23,60,25,70,1),(27,82,34,84,41,80,0))
                return 41
            stroke(31 if c=='a' else 35,56 if c=='a' else 1,(31,72,24,106,35,99,4.3),
                   (40,96,44,87,49,80,0))
            return 49
        if c=='e':
            stroke(0,80,(21,84,33,51,18,56,.1),(-1,62,-2,128,37,80,3.3))
            return 37
        if c=='s':
            stroke(0,80,(9,71,16,64,20,53,0),(20,67,33,94,12,99,3.6),
                   (2,102,-1,90,6,91,.7),(18,92,23,105,39,80,0))
            return 39
        if c=='i':
            dot(offset+13+lean*59,47,4.6)
            stroke(0,80,(7,70,11,61,12,56,0),(11,74,2,126,31,80,3.9))
            return 31
        if c in 'nrh':
            if c=='h':
                stroke(0,80,(29,37,30,-3,18,1,.1),(6,7,11,81,9,99,4.1))
            else:
                stroke(0,80,(16,49,19,40,11,99,3.3))
            if c=='r':
                stroke(11,99,(15,64,26,54,31,57,.2),(26,68,28,89,42,80,2.3))
                return 42
            stroke(10,99,(17,73,27,52,36,57,0),(45,61,21,128,56,80,3.8))
            return 56
        if c in 'uy':
            stroke(0,80,(5,75,12,60,13,56,0),(12,75,3,135,38,65,3.9))
            if c=='u':
                stroke(38,56,(36,79,28,128,56,80,4))
                return 56
            stroke(39,55,(36,91,39,150,17,144,4.2),(-2,135,48,86,78,74,0))
            return 77
        if c=='t':
            stroke(0,80,(17,58,18,37,17,29,0),(16,62,0,132,36,80,3.8))
            stroke(1,57,(13,57,19,57,30,57,.1))
            return 36
        raise ValueError(c)

    for i,day in enumerate(('Sunday','Monday','Tuesday','Wednesday','Thursday','Friday','Saturday')):
        scale=.42 if day=='Wednesday' else .45
        start('Day%d'%i,252,1,scale)
        offset=36
        for ch in day:
            offset+=letter(ch)
        # Only the drawn bounding box is used. Center it in a 252 pixel advance.
        pixels=glyphs['Day%d'%i]
        left=min(row.index(1) for row in pixels if any(row))
        right=max(len(row)-row[::-1].index(1) for row in pixels if any(row))
        assert left>0 and right<252*S,(day,left,right)
        pad=(252*S-right+left)//2
        for n,row in enumerate(pixels):
            pixels[n]=bytearray(pad)+row[left:right]+bytearray(len(row)-pad-right+left)
