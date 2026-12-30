#!/usr/bin/env python3
"""python3 tools/cut_toval.py subc01.jpg toval.png : dessin de Toval du site de Cold Steel II, pour make_images.py."""
# Cuts Toval out of the dark page picture: rough outline by hand, then the dark background is
# flooded from outside; trousers and shirt (dark too) are protected by hand.
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageChops
src,dst=sys.argv[1:3]; K=3; X0=345
im=Image.open(src).convert('RGB').crop((X0,0,694,668)).resize((349*K,668*K),Image.LANCZOS)
W,H=im.size; s=lambda pts:[(x*K/2,y*K/2) for x,y in pts]   # points read on the picture enlarged twice
rough=[(309,118),(300,108),(318,92),(330,84),(395,66),(440,70),(462,110),(462,150),(480,165),(478,110),(440,70),(436,0),(530,0),(560,80),(580,95),(655,215),(680,262),(672,285),(640,305),(600,340),(530,440),(505,510),(640,520),(672,570),(660,580),(640,575),(656,588),(672,640),(683,700),(687,760),(682,820),(668,900),(590,900),(560,820),(545,790),(545,1110),(545,1340),(390,1340),(385,1150),(330,1070),(120,1045),(170,860),(190,750),(175,740),(225,600),(118,702),(60,704),(48,683),(14,692),(8,684),(40,652),(100,580),(180,520),(180,480),(290,310),(330,260),(355,215),(325,200),(312,170),(320,140)]
keep=[
 [(444,16),(462,6),(505,10),(520,30),(536,60),(540,96),(505,100),(470,90),(464,75),(450,62)],   # orbment in the hand
 [(330,262),(368,266),(372,274),(340,280),(326,274)], [(186,470),(200,462),(210,480),(290,500),(284,520),(190,505)],
 [(232,565),(262,560),(262,600),(235,604)],[(186,705),(225,690),(222,715),(188,740)],
 [(470,610),(545,600),(568,690),(530,725),(480,722)],[(415,700),(350,860),(320,900),(395,860),(425,860),(440,760)],  # dark parts of the drawing
 [(268,680),(380,690),(410,700),(520,720),(522,800),(530,900),(524,1000),(520,1130),(460,1130),(446,1000),(436,900),(415,760),(380,690),(330,800),(300,870),(300,900),(330,950),(410,1020),(360,1060),(340,1050),(230,940),(222,900),(232,830),(230,790),(262,700)],
 [(375,310),(420,300),(440,400),(500,540),(540,600),(540,700),(400,690),(275,660),(290,560),(330,440),(360,340)]]
m=Image.new('L',(W,H),0); ImageDraw.Draw(m).polygon(s(rough),fill=255)
lum=im.convert('L')
# 0 = background candidate, 255 = drawing
hard=lum.point(lambda v:255 if v>88 else 0)
right=lum.point(lambda v:255 if v>46 else 0)      # nearly black behind the right side
zone=Image.new('L',(W,H),0); ImageDraw.Draw(zone).polygon(s([(440,0),(698,0),(698,1336),(440,1336),(440,760),(450,700),(450,300),(440,200)]),fill=255)
ImageDraw.Draw(zone).polygon(s([(300,700),(440,700),(440,960),(330,930),(300,860)]),fill=255)
hard.paste(right,(0,0),zone)
d=ImageDraw.Draw(hard)
for p in keep: d.polygon(s(p),fill=255)
for p in ([(470,102),(512,103),(524,114),(552,150),(545,162),(500,182),(476,180)],[(572,82),(604,98),(604,124),(582,130),(570,106)],[(0,688),(36,688),(30,704),(0,704)]):
    d.polygon(s(p),fill=0)   # bits of the cord, of the text box
hard=ImageChops.multiply(hard,m)
fl=Image.new('L',(W+2,H+2),0); fl.paste(hard,(1,1)); ImageDraw.floodfill(fl,(0,0),128)
out=fl.crop((1,1,W+1,H+1)).point(lambda v:255 if v==128 else 0)   # outside
if len(sys.argv)>3: out.save(sys.argv[3])
inside=ImageChops.invert(out)
a=inside.filter(ImageFilter.GaussianBlur(1.1)).point(lambda v:max(0,min(255,int((v-70)*1.6))))
# colour of the edge: spread the inside colour outwards, so that no dark fringe remains
core=inside.filter(ImageFilter.MinFilter(5))
col=im.copy()
prem=Image.composite(im,Image.new('RGB',im.size),core)
bl=prem.filter(ImageFilter.GaussianBlur(3)); wt=core.filter(ImageFilter.GaussianBlur(3))
P=bl.load();Q=wt.load();C=col.load();I=core.load();A=a.load();L=lum.load()
for y in range(H):
    for x in range(W):
        if A[x,y] and not I[x,y] and Q[x,y]>12 and L[x,y]<150:
            q=Q[x,y]; r=tuple(min(255,c*255//q) for c in P[x,y]); t=0.6
            C[x,y]=tuple(int(c*(1-t)+e*t) for c,e in zip(C[x,y],r))
o=col.convert('RGBA'); o.putalpha(a); o.save(dst)
