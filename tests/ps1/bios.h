#define R32(a) (*(volatile unsigned*)(a))
#define R16(a) (*(volatile unsigned short*)(a))
#define R8(a) (*(volatile unsigned char*)(a))
#define BC(t,n) __asm__(".set noreorder\n.set noat\n.globl b_" #t #n "\nb_" #t #n ": li $10,0x" #t "0\n jr $10\n li $9,0x" #n "\n")
BC(A,43); BC(A,44); BC(A,42); BC(A,51); BC(B,00); BC(A,54); BC(A,71);BC(A,72); BC(B,32); BC(B,34); BC(B,36); BC(B,08); BC(B,0C); BC(B,0B); BC(B,07); BC(A,70);BC(A,3E);BC(B,4A);BC(B,4B);
__asm__(".globl enter\nenter: li $4,1\n syscall\n jr $31\n nop\n.globl leave\nleave: li $4,2\n syscall\n jr $31\n nop\n");
int b_A43(void*,int,void*); void b_A44(void); int b_A42(const char*,void*); int b_A51(const char*,unsigned,unsigned); void b_A54(void); void b_A71(void); void b_A72(void); int b_B32(const char*,int); int b_B34(int,void*,int); int b_B36(int); int enter(void); void leave(void);
static void colour(int r,int g,int b){ R32(0x1F801814)=0; R32(0x1F801814)=0x03000000; R32(0x1F801814)=0x08000001; R32(0x1F801814)=0x06C60260; R32(0x1F801814)=0x07040010; R32(0x1F801810)=0x02000000|b<<16|g<<8|r; R32(0x1F801810)=0; R32(0x1F801810)=512<<16>>1|320; }
