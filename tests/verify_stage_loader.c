#include "../analysis/src/stage_loader.h"
#include "../src/original_layout.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv) {
    FILE *file;
    long size;
    uint8_t *data;
    Block130Stage stage;
    unsigned i,j;
    if(argc!=2) return 2;
    file=fopen(argv[1],"rb");
    if(!file) return 3;
    fseek(file,0,SEEK_END);size=ftell(file);rewind(file);
    if(size<0) { fclose(file);return 4; }
    data=(uint8_t *)malloc((size_t)size);
    if(!data || fread(data,1,(size_t)size,file)!=(size_t)size) { fclose(file);free(data);return 5; }
    fclose(file);
    puts("stage,occupied,clear_target_count,type_checksum,mask_checksum");
    for(i=0;i<50;i++) {
        unsigned occupied=0;
        uint32_t types=2166136261u,masks=2166136261u;
        if(!block130_load_stage(data,(size_t)size,i,&stage)) { free(data);return 6; }
        for(j=0;j<390;j++) {
            occupied+=stage.cells[j].state==2;
            types=(types^(unsigned)(stage.cells[j].state==1 ? 255 : stage.cells[j].type))*16777619u;
            masks=(masks^stage.cells[j].collision_mask)*16777619u;
        }
        printf("%u,%u,%d,%u,%u\n",i+1,occupied,stage.clear_target_count,types,masks);
    }
    if(block130_load_stage(data,(size_t)size,50,&stage) || block130_load_stage(data,10,0,&stage)) {
        free(data);return 7;
    }
    free(data);return 0;
}
