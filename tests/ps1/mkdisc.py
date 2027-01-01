import pycdlib,io,sys,struct
EF=[];EB=[0]*256;ET=[]
for i in range(256):
    j=(i<<1)^(0x11D if i&0x80 else 0); EF.append(j&255); EB[i^(j&255)]=i
    e=i
    for _ in range(8): e=(e>>1)^(0xD8018001 if e&1 else 0)
    ET.append(e)
def eccb(src,mc,mn,mm,mi,dst,o):
    sz=mc*mn
    for M in range(mc):
        ix=(M>>1)*mm+(M&1);a=b=0
        for _ in range(mn):
            t=src[ix];ix+=mi
            if ix>=sz: ix-=sz
            a=EF[a^t];b^=t
        a=EB[EF[a]^b]; dst[o+M]=a; dst[o+M+mc]=a^b
def sec(lba,data):
    bcd=lambda v:(v//10)<<4|v%10; l=lba+150; r=bytearray(2352); r[1:11]=b'\xff'*10; r[12:16]=bytes([bcd(l//4500),bcd(l//75%60),bcd(l%75),2]); r[18]=r[22]=8; r[24:2072]=data; e=0
    for x in r[16:2072]: e=(e>>8)^ET[(e^x)&255]
    r[2072:2076]=e.to_bytes(4,'little'); ad=bytes(r[12:16]); r[12:16]=b'\0'*4
    p=memoryview(r)[12:]; eccb(p,86,24,2,86,r,2076); eccb(memoryview(r)[12:],52,43,86,88,r,2248); r[12:16]=ad; return r
def disc(exe,out,cooked=False,name='SLES_999.01'):
    iso=pycdlib.PyCdlib(); iso.new(interchange_level=1,sys_ident='PLAYSTATION',vol_ident='TEST')
    e=open(exe,'rb').read(); e+=b'\0'*(-len(e)%2048)
    c=('BOOT = cdrom:\\'+name+';1\r\nTCB = 4\r\nEVENT = 10\r\nSTACK = 801FFF00\r\n').encode()
    iso.add_fp(io.BytesIO(c),len(c),'/SYSTEM.CNF;1'); iso.add_fp(io.BytesIO(e),len(e),'/'+name+';1'); f=io.BytesIO(); iso.write_fp(f); d=f.getvalue(); d+=b'\0'*(300*2048)
    if cooked: open(out,'wb').write(d); return
    o=bytearray()
    for i in range(len(d)//2048): o+=sec(i,d[i*2048:i*2048+2048])
    open(out,'wb').write(o)
D='/home/claude/ps1/ref/lemon/'
import os; g='/tmp/d/g'; os.makedirs(g,exist_ok=True)
for n,x in ((1,'Demo/hit-greensrc/hit-green.exe'),(2,'Cube/Cube.exe')):
    disc(D+x,f'{g}/Twin Quest (Europe) (Disc {n}).bin',name=f'SLES_999.0{n}'); open(f'{g}/Twin Quest (Europe) (Disc {n}).cue','w').write(f'FILE "Twin Quest (Europe) (Disc {n}).bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n')
disc(D+'Demo/PSXNICCC/PSXNICCC.exe',g+'/Nic Demo.bin',name='SLUS_999.03'); disc(D+'Cube/Cube.exe',g+'/Cube Game.iso',True,'SLUS_999.04')
