#!/usr/bin/env python3
"""Satu Layar DS's icon: two screens becoming one (an original drawing)."""
import sys
from PIL import Image, ImageDraw
S=1024; im=Image.new('RGB',(S,S)); d=ImageDraw.Draw(im)
for y in range(S):
    t=y/S; d.line([(0,y),(S,y)],fill=(int(22+20*t),int(30+44*t),int(66+70*t)))
d.rounded_rectangle((170,300,854,724),56,fill=(236,240,250))
d.rounded_rectangle((202,332,822,692),34,fill=(58,150,214))
d.polygon([(202,692),(202,600),(360,470),(500,600),(620,520),(822,692)],fill=(52,168,110))
d.ellipse((640,382,724,466),fill=(255,214,92))
d.rounded_rectangle((556,560,800,672),24,fill=(20,28,56))
for i,c in enumerate([(240,96,96),(250,190,80),(110,200,130)]): d.rounded_rectangle((576+i*74,584,634+i*74,648),14,fill=c)
im.save(sys.argv[1])
