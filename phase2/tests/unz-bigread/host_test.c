#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "unzip.h"
void *openjk_minizip_malloc(int size){ return malloc(size); }
int openjk_minizip_free(void *p){ free(p); return 0; }
int main(int argc,char**argv){
  unzFile z=unzOpen(argv[1]); if(!z){printf("open fail\n");return 1;}
  int n=0,bad=0; char name[512]; unz_file_info info;
  for(int r=unzGoToFirstFile(z); r==UNZ_OK; r=unzGoToNextFile(z)){
    unzGetCurrentFileInfo(z,&info,name,sizeof name,0,0,0,0);
    if(unzOpenCurrentFile(z)!=UNZ_OK){printf("openfile fail %s\n",name);bad++;continue;}
    unsigned char *buf=malloc(info.uncompressed_size+1); long got=0; int k;
    /* read in odd-sized pieces to exercise buffer edges */
    int step=atoi(argv[2]);
    while((k=unzReadCurrentFile(z,buf+got,step))>0) got+=k;
    uLong crc=crc32(0L,buf,got);
    int cr=unzCloseCurrentFile(z);
    if(got!=(long)info.uncompressed_size||crc!=info.crc||cr!=UNZ_OK){printf("BAD %s got=%ld size=%lu crc %lx vs %lx close=%d\n",name,got,info.uncompressed_size,crc,info.crc,cr);bad++;}
    n++; free(buf);
  }
  printf("files=%d bad=%d\n",n,bad); unzClose(z); return bad!=0;
}
