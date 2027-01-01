/* Plays a music track, then compressed sound from the disc, then reads data as fast as the drive goes and adds it up.
   0x80100000: stage, 4: sum of what was read, 8: scanlines the reading took, 12: errors. The 64 sectors read start at the program's own sectors */
#define R8(a) (*(volatile unsigned char*)(a))
#define R16(a) (*(volatile unsigned short*)(a))
#define R32(a) (*(volatile unsigned*)(a))
#define CD(n) R8(0x1F801800 + (n))
static volatile unsigned* out = (volatile unsigned*)0x80100000; static unsigned lines, last;
static void tick(void) { unsigned t = R16(0x1F801110); lines += (t - last) & 0xFFFF; last = t; }
static int irq(void) { int k, i; do { tick(); CD(0) = 1; k = CD(3) & 7; } while (!k); (void)i; return k; }
static void ack(void) { CD(0) = 1; CD(3) = 0x1F; CD(3) = 0x40; }
static int cmd(int c, int n, int a, int b, int d) { int k; while (CD(0) & 0x80) ; ack(); CD(0) = 0; if (n > 0) CD(2) = a; if (n > 1) CD(2) = b; if (n > 2) CD(2) = d; CD(1) = c; k = irq(); if (k != 3) out[3]++; ack(); return k; }
static void waitLines(unsigned n) { unsigned e = lines + n; while (lines < e) tick(); }
static int bcd(int v) { return v / 10 * 16 + v % 10; }
static void at(int lba) { lba += 150; cmd(2, 3, bcd(lba / 4500), bcd(lba / 75 % 60), bcd(lba % 75)); }
__attribute__((section(".start"))) void start(void) {
  int i, k; unsigned sum = 0, t; R32(0x1F801074) = 0; for (i = 0; i < 16; i++) out[i] = 0; R16(0x1F801114) = 0x100; last = 0; R32(0x1F801814) = 0; R32(0x1F801814) = 0x03000000; R32(0x1F801814) = 0x08000001; R32(0x1F801814) = 0x06C60260; R32(0x1F801814) = 0x07040010;
  R32(0x1F801020) = 0x31125; R32(0x1F801018) = 0x20843; R32(0x1F8010F0) = 0x0000B000; R16(0x1F801DAA) = 0; waitLines(20); R16(0x1F801DAA) = 0xC001; R16(0x1F801D80) = 0x3FFF; R16(0x1F801D82) = 0x3FFF; R16(0x1F801DB0) = 0x7FFF; R16(0x1F801DB2) = 0x7FFF; for (i = 0; i < 24; i++) R32(0x1F801C00 + i * 16) = 0;
  CD(0) = 1; CD(2) = 0x1F; CD(0) = 2; CD(2) = 0x80; CD(3) = 0; CD(0) = 3; CD(1) = 0x80; CD(2) = 0; CD(3) = 0x20; cmd(1, 0, 0, 0, 0); cmd(10, 0, 0, 0, 0); irq(); ack(); cmd(12, 0, 0, 0, 0);
  out[0] = 1; cmd(14, 1, 0x01, 0, 0); cmd(3, 1, 2, 0, 0); waitLines(15700 * 3); cmd(9, 0, 0, 0, 0); irq(); ack();
  out[0] = 2; cmd(14, 1, 0xC8, 0, 0); cmd(13, 2, 1, 2, 0); at(XALBA); cmd(0x1B, 0, 0, 0, 0); waitLines(15700 * 3); cmd(9, 0, 0, 0, 0); irq(); ack();
  out[0] = 3; cmd(14, 1, 0x80, 0, 0); at(XALBA); t = lines; cmd(6, 0, 0, 0, 0);
  for (i = 0; i < 256; i++) { k = irq(); if (k != 1) { out[3]++; break; } CD(0) = 0; CD(3) = 0x80; while (!(CD(0) & 0x40)) ; R32(0x1F8010B0) = 0x80110000; R32(0x1F8010B4) = 1 << 16 | 512; R32(0x1F8010B8) = 0x11000000; while (R32(0x1F8010B8) & 0x1000000) ; for (k = 0; k < 512; k++) sum = (sum << 1 | sum >> 31) ^ ((volatile unsigned*)0x80110000)[k]; CD(0) = 0; CD(3) = 0; ack(); }
  out[2] = lines - t; out[1] = sum; cmd(9, 0, 0, 0, 0); irq(); ack(); out[0] = 4; for (;;) ;
}
