"""Run from any directory with Python 3, Pillow and a C++ compiler."""
from pathlib import Path
from subprocess import run, check_output
from tempfile import TemporaryDirectory
from PIL import Image, ImageDraw

here = Path(__file__).resolve().parent
source = (here.parent / 'firmware/src/plugins/BambuPlugin.cpp').read_text()
# Compile the actual icon routines, omitting the device clock.
cpp = """
#include <cmath>
#include <cstdint>
#include <cstdio>
#define PROGMEM
#define pgm_read_word(p) (*(p))
int windDirection = 270;
unsigned char frame[256];
void effectPixel(int x,int y) { frame[y*16+x] = 1; }
"""
cpp += source[source.index('void weatherPixel'):source.index('unsigned long weatherFrame')]
cpp += source[source.index('int travelX'):source.index('void movingRain')]
cpp += """
int main(){
    for(int i=0;i<162;i++){
        for(auto &p:frame) p=0;
        if(i<81) outlineClouds(i);
        else outlineSun(8,4,i-81);
        fwrite(frame,1,256,stdout);
    }
}
"""
with TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'icons'
    run(['c++','-std=c++11','-x','c++','-','-o',exe],input=cpp.encode(),check=True)
    data = check_output([exe])
for index, name in enumerate(['clouds','sun']):
    frames = []
    for i in range(index*81,(index+1)*81):
        image = Image.new('RGB',(288,288),'#0c141c')
        draw = ImageDraw.Draw(image)
        for j, lit in enumerate(data[i*256:i*256+256]):
            x, y = j%16*18, j//16*18
            draw.rounded_rectangle((x+2,y+2,x+15,y+15),3,
                                   '#ffdf91' if lit else '#20303d')
        frames.append(image)
    frames[0].save(here / (name+'.gif'),save_all=True,
                   append_images=frames[1:],duration=130,loop=0)
