/* Reads the Nintendo 64 controller from the hardware and shows it: written for RetroBuddy's tests.
   0x80300000: four bytes from the pad (two of buttons, stick x, y); 0x80300010: a counter; saves the counter's low byte to the game's EEPROM when Start is held */
#define R(a) (*(volatile unsigned*)(a))
__attribute__((section(".start"))) void start(void) {
  volatile unsigned *buf = (volatile unsigned*)0xA0310000, *out = (volatile unsigned*)0xA0300000; unsigned short* fb = (unsigned short*)0xA0200000; unsigned n = 0; int i, x, y;
  R(0xBFC007FC) = 8;
  static const unsigned vi[14] = {0x0000320E, 0x200000, 320, 0x200, 0, 0x3E52239, 0x20D, 0xC15, 0xC150C15, 0x6C02EC, 0x2501FF, 0xE0204, 0x200, 0x400}; for (i = 0; i < 14; i++) R(0xA4400000 + i * 4) = vi[i];
  { volatile short* w = (volatile short*)0xA0320000; for (i = 0; i < 8000; i++) w[i] = (i >> 6 & 1) ? 6000 : -6000; } R(0xA4500010) = 1103; R(0xA4500014) = 15; R(0xA4500008) = 1;      /* a steady tone, about 44 kHz */
  for (;;) {
    if (!(R(0xA450000C) & 0x80000000)) { R(0xA4500000) = 0x320000; R(0xA4500004) = 16000; }
    for (i = 0; i < 16; i++) buf[i] = 0; buf[0] = 0xFF010401; buf[1] = 0xFFFFFFFF; buf[2] = 0xFE000000; buf[15] = 1;
    R(0xA4800000) = 0x310000; R(0xA4800010) = 0x1FC007C0; while (R(0xA4800018) & 3); R(0xA4800000) = 0x310000; R(0xA4800004) = 0x1FC007C0; while (R(0xA4800018) & 3);
    unsigned v = buf[1]; out[0] = v; out[4] = ++n;
    while (R(0xA4400010) != 0x200) ;
    for (y = 0; y < 240; y++) for (x = 0; x < 320; x++) fb[y * 320 + x] = 0x18E3;
    for (i = 0; i < 16; i++) for (y = 0; y < 14; y++) for (x = 0; x < 14; x++) fb[(40 + y) * 320 + 16 + i * 18 + x] = v >> (31 - i) & 1 ? 0xFE01 : 0x6319;
    { int sx = 160 + (signed char)(v >> 8), sy = 150 - (signed char)v; for (y = -4; y < 5; y++) for (x = -4; x < 5; x++) fb[(sy + y) * 320 + sx + x] = 0xFFFF; }
  }
}
