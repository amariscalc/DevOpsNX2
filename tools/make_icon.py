"""Generate the DevOpsNX2 HBMenu icon from original geometry."""
from pathlib import Path
from PIL import Image, ImageDraw

im=Image.new("RGB",(256,256),(11,17,28))
d=ImageDraw.Draw(im)
d.rounded_rectangle((24,36,232,218),radius=23,fill=(20,31,48),outline=(88,230,176),width=5)
d.rounded_rectangle((36,48,220,82),radius=8,fill=(40,69,90))
for x,c in [(51,(255,120,130)),(70,(255,173,82)),(89,(88,230,176))]:
    d.ellipse((x,59,x+9,68),fill=c)
d.line([(76,105),(120,142),(76,179)],fill=(88,230,176),width=15,joint="curve")
d.rounded_rectangle((135,170,184,184),radius=4,fill=(224,232,244))
im.save(Path(__file__).resolve().parents[1]/"icon.jpg",quality=92,optimize=True)
