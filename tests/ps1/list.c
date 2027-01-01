#include "bios.h"
/* A drawing list that ends in slow work. As soon as its last entry has been taken, the channel is switched off, as Sony's start-up code does; then wait for it to report that it's done. */
static unsigned l[64];
__attribute__((section(".start"))) void start(void){ int i,k=0; unsigned n; colour(0,0,255); R32(0x1F801810)=0xE3000000; R32(0x1F801810)=0xE4000000|511<<10|1023; R32(0x1F801810)=0xE5000000; R32(0x1F801814)=0x04000002;
  for(i=0;i<8;i++){ l[k]=5<<24|((unsigned)&l[k+6]&0xFFFFFF); l[k+1]=0x2A804020; l[k+2]=0; l[k+3]=640; l[k+4]=400<<16; l[k+5]=400<<16|640; k+=6; } l[k-6]=5<<24|0xFFFFFF;
  R32(0x1F8010F0)=0x33333B33; R32(0x1F8010A0)=(unsigned)l; R32(0x1F8010A4)=0; R32(0x1F8010A8)=0x01000401;
  for(n=0;n<2000000&&(R32(0x1F8010A0)&0xFFFFFF)!=0xFFFFFF;n++); for(i=0;i<WAIT;i++) __asm__("nop"); R32(0x1F8010F0)=0x33333333;
  for(n=0;n<3000000&&(R32(0x1F8010A8)&0x1000000);n++); while(!(R32(0x1F801814)&0x4000000)); R32(0x801FE000)=n<3000000?0x600D:0xBAD; if(n<3000000) colour(0,255,0); else colour(255,0,0); for(;;); }
