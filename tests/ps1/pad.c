/* Reads the controller straight from the hardware, sixty times a second, and shows it: written for RetroBuddy's tests.
   0x80100000: what the pad answered (id, buttons, right x, y, left x, y); 0x80100010: a counter; 0x80100020: which disc (from the name it was built with) */
#define R8(a) (*(volatile unsigned char*)(a))
#define R16(a) (*(volatile unsigned short*)(a))
#define R32(a) (*(volatile unsigned*)(a))
__attribute__((section(".start"))) void start(void) {
  volatile unsigned char* out = (volatile unsigned char*)0x80100000; unsigned n = 0; int i, t;
  R32(0x1F801074) = 0; R32(0x1F801814) = 0; R32(0x1F801814) = 0x03000000; R32(0x1F801814) = 0x08000001; R32(0x1F801814) = 0x06C60260; R32(0x1F801814) = 0x07040010; R32(0x1F801814) = 0x05000000;
  R32(0x1F801810) = 0xE1000400; R32(0x1F801810) = 0xE3000000; R32(0x1F801810) = 0xE4000000 | 239 << 10 | 319; R32(0x1F801810) = 0xE5000000;
  R16(0x1F80104A) = 0x40; R16(0x1F801048) = 0x0D; R16(0x1F80104E) = 0x88; R32(0x80100020) = DISC;
  for (;;) {
    static const unsigned char q[9] = {1, 0x42, 0, 0, 0, 0, 0, 0, 0}; unsigned char a[9];
    R16(0x1F80104A) = 0x1003; for (t = 0; t < 400; t++) (void)R32(0x1F801070);
    for (i = 0; i < 9; i++) { R8(0x1F801040) = q[i]; for (t = 0; t < 4000 && !(R16(0x1F801044) & 2); t++) ; a[i] = R8(0x1F801040); for (t = 0; t < 1500 && !(R32(0x1F801070) & 0x80); t++) ; R16(0x1F80104A) = 0x1013; R32(0x1F801070) = ~0x80u; }
    R16(0x1F80104A) = 0; for (i = 0; i < 9; i++) out[i] = a[i]; R32(0x80100010) = ++n;
    R32(0x1F801810) = DISC == 1 ? 0x02803010 : 0x02105080; R32(0x1F801810) = 0; R32(0x1F801810) = 240 << 16 | 320;
    { unsigned b = ~(a[3] | a[4] << 8); for (i = 0; i < 16; i++) { R32(0x1F801810) = b >> i & 1 ? 0x0240C0FF : 0x02606060; R32(0x1F801810) = 40 << 16 | (16 + i * 18); R32(0x1F801810) = 14 << 16 | 14; } }
    R32(0x1F801810) = 0x02FFFFFF; R32(0x1F801810) = (90 + a[8] / 2) << 16 | (20 + a[7] / 2); R32(0x1F801810) = 8 << 16 | 8; R32(0x1F801810) = 0x0200FFFF; R32(0x1F801810) = (90 + a[6] / 2) << 16 | (170 + a[5] / 2); R32(0x1F801810) = 8 << 16 | 8;
    for (t = 0; t < 40000; t++) (void)R32(0x1F801070);
  }
}
