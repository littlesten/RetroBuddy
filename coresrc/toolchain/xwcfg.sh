# the Xbox core for Windows, with MinGW and the libraries built in xw/out
cd /home/claude/next/b-xw; export PATH=/home/claude/next/xw/bin:$PATH AR=x86_64-w64-mingw32-gcc-ar-posix PKG_CONFIG=/home/claude/next/xw/bin/x86_64-w64-mingw32-pkg-config
../xemu-libretro/configure --disable-download --cross-prefix=x86_64-w64-mingw32- --static --disable-libusb --disable-curl --disable-slirp --extra-cflags="-DXBOX=1 -Wno-error -I/home/claude/next/xw/out/include" --extra-ldflags="-L/home/claude/next/xw/out/lib" --target-list=i386-softmmu -Dlibretro=true
