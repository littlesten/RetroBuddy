#include "bios.h"
static int hdr[512];
__attribute__((section(".start"))) void start(void){ volatile int i; int k,f; colour(0,0,255); for(k=0;k<60;k++) for(i=0;i<60000;i++); R32(0x1F801814)=0x03000001; b_A72(); leave(); b_A71(); f=b_B32("cdrom:\\PAD.BIN;1",1); for(k=0;k<290;k++) b_B34(f,(void*)0x80120000,2048); b_B36(f); colour(0,255,0); for(;;); }
