/* Stage initialization recovered from original block130.exe 0x4012d0..0x4018f7. */
#include "stage_loader.h"
#include <string.h>

static uint32_t read32(const uint8_t *p) {
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}

static int original_type(uint32_t color) {
    switch(color) {
    case 0x008080: return 0; case 0x00ffff: return 1;
    case 0xff0000: return 2; case 0x808080: return 5;
    case 0x0000ff: return 6; case 0xff00ff: return 7;
    case 0xffff00: return 9; case 0x000000: return 10;
    case 0x000080: return 12; case 0x800000: return 13;
    case 0x008000: return 14; case 0x00ff00: return 15;
    case 0xc0c0c0: return 16; case 0xffffff: return -1;
    default: return -2;
    }
}

static int pass_through(int type) { return type>=12 && type<=15; }

int block130_load_stage(const uint8_t *dib,size_t size,unsigned stage_index,
                       Block130Stage *stage) {
    unsigned x,y,offset,stride,palette_count;
    if(!dib || !stage || size<104 || stage_index>=50) return 0;
    if(read32(dib)!=40 || read32(dib+4)!=161 || read32(dib+8)!=136 ||
       dib[12]!=1 || dib[13]!=0 || dib[14]!=4 || dib[15]!=0 || read32(dib+16)!=0)
        return 0;
    palette_count=read32(dib+32);
    if(palette_count==0) palette_count=16;
    if(palette_count!=16) return 0;
    offset=40+palette_count*4;
    stride=((161*4+31)/32)*4;
    if(size<offset+stride*136) return 0;
    memset(stage,0,sizeof(*stage));
    for(y=0;y<26;y++) for(x=0;x<15;x++) {
        unsigned px=(stage_index%10)*16+x+1;
        unsigned py=(stage_index/10)*27+y+1;
        unsigned sample=dib[offset+(135-py)*stride+px/2];
        unsigned index=(sample>>(px%2==0 ? 4 : 0))&15;
        const uint8_t *rgb=dib+40+index*4;
        uint32_t color=(uint32_t)rgb[2]|(uint32_t)rgb[1]<<8|(uint32_t)rgb[0]<<16;
        int type=original_type(color);
        Block130Cell *cell=&stage->cells[y*15+x];
        cell->state=1;
        cell->type=9999;
        if(type==-2) return 0;
        if(type==-1) continue;
        cell->state=2;
        cell->type=type;
        cell->x=18.0+32.0*x;
        cell->y=18.0+16.0*y;
        if(type!=5 && !pass_through(type)) stage->clear_target_count++;
        if(pass_through(type)) continue;
        if(x==0) cell->collision_mask|=1;
        else {
            Block130Cell *left=cell-1;
            if(left->state!=1 && !pass_through(left->type)) {
                cell->collision_mask|=1;
                left->collision_mask|=4;
            }
            if(x==14) cell->collision_mask|=4;
        }
        if(y==0) cell->collision_mask|=2;
        else {
            Block130Cell *above=cell-15;
            if(above->state!=1 && !pass_through(above->type)) {
                cell->collision_mask|=2;
                above->collision_mask|=8;
            }
        }
    }
    return 1;
}
