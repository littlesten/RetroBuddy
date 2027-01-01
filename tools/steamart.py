# Draws RetroBuddy's Steam library pictures. Original artwork only: no real games, consoles or logos.
import cairocffi as C, math, random, sys
FONT='Fredoka'; INK='26284A'; NIGHT='14152A'; BERRY='9C1F55'; CREAM='ECE9E2'
rgb=lambda h:[int(h[i:i+2],16)/255 for i in(0,2,4)]
CART=['9C1F55','4B3F8F','3E5C9A','2F6B4A','C2792B','6D6961','5A4A8C','2C7F86']
def rr(x,a,b,w,h,r,col,al=1):
    x.new_path();x.arc(a+w-r,b+r,r,-math.pi/2,0);x.arc(a+w-r,b+h-r,r,0,math.pi/2);x.arc(a+r,b+h-r,r,math.pi/2,math.pi);x.arc(a+r,b+r,r,math.pi,1.5*math.pi);x.close_path();x.set_source_rgba(*rgb(col),al);x.fill()
def scene(k):   # small pixel pictures, 20 x 18
    g=[[None]*20 for _ in range(18)]
    def box(a,b,w,h,c):
        for y in range(b,b+h):
            for z in range(a,a+w):
                if 0<=y<18 and 0<=z<20: g[y][z]=c
    def disc(cx,cy,r,c):
        for y in range(18):
            for z in range(20):
                if (z-cx)**2+(y-cy)**2<=r*r: g[y][z]=c
    if k==0:   # hills at sunset
        box(0,0,20,18,'F2B25C');box(0,0,20,4,'E88A5A');disc(14,7,3.2,'FFF3DC')
        for z in range(20): h=int(11+2*math.sin(z/3));box(z,h,1,18-h,'3F8156');h=int(14+1.6*math.sin(z/2.2+2));box(z,h,1,18-h,'1F4A3A')
    if k==1:   # ship in space
        box(0,0,20,18,'14152A')
        for a,b in((2,3),(16,2),(6,13),(18,11),(12,5),(3,9),(10,16)): box(a,b,1,1,'E4E6F6')
        disc(16,14,4,'8088B8');disc(15,13,2.2,'A6ACD6');box(5,8,6,2,'ECE9E2');box(11,8,2,2,'5FC3D6');box(3,7,2,1,'9C1F55');box(3,10,2,1,'9C1F55');box(1,8,3,2,'F2B25C')
    if k==2:   # castle
        box(0,0,20,18,'86C3C4');disc(4,4,2,'ECE9E2');box(3,8,14,10,'8A867D')
        for a in(3,7,12,16): box(a,6,2,3,'6D6961')
        box(8,12,4,6,'3B1622');box(5,10,1,2,'26284A');box(14,10,1,2,'26284A');box(9,1,1,6,'26284A');box(10,1,4,3,'9C1F55')
    if k==3:   # treasure
        box(0,0,20,18,'33708F');box(0,13,20,5,'C9A66B');box(5,8,10,7,'8A4B22');box(5,8,10,2,'B8662A');box(9,9,2,3,'F0C060')
        for a,b in((3,4),(16,5),(11,2)): box(a,b,1,1,'E8F3F1')
        box(7,6,2,2,'F0C060');box(11,6,2,2,'F0C060')
    if k==4:   # night road
        box(0,0,20,18,'3B1642');disc(10,8,4,'F2B25C')
        for y in range(9,18): box(0,y,20,1,'241038');w=(y-8);box(10-w,y,2*w,1,'5B5A6C');box(10,y,1,1,'ECE9E2' if y%3 else '5B5A6C')
    if k==5:   # garden
        box(0,0,20,18,'A6CF7A')
        for a,b,c in((3,3,'9C1F55'),(12,2,'F0C060'),(16,9,'9C1F55'),(5,11,'ECE9E2'),(11,13,'F0C060')): box(a,b,2,2,c);box(a,b+2,1,2,'3F8156')
        box(7,6,4,4,'ECE9E2');box(8,7,1,1,INK);box(10,7,1,1,INK);box(7,10,1,1,BERRY);box(10,10,1,1,BERRY)
    return g
def cart(x,cx,cy,s,ang,col,k):
    x.save();x.translate(cx,cy);x.rotate(math.radians(ang));x.scale(s,s)
    for i in range(6): rr(x,-100+4,-112+10+i*2,200,224,18,'05060F',.07)
    rr(x,-100,-112,200,224,16,col);rr(x,-100,-112,200,60,16,'FFFFFF',.05)
    for i in range(5): rr(x,-50+i*21,-102,12,8,2,'000000',.28)
    rr(x,-86,-82,172,158,10,'000000',.25);g=scene(k);w=160/20;h=146/18
    x.save();x.new_path();x.rectangle(-80,-76,160,146);x.clip()
    for b in range(18):
        for a in range(20): x.set_source_rgb(*rgb(g[b][a]));x.rectangle(-80+a*w,-76+b*h,w+.6,h+.6);x.fill()
    x.restore();rr(x,-26,86,52,10,5,'000000',.22);x.restore()
def field(x,W,H,s,ang,ox,oy,seed,keep=lambda a,b:True):
    r=random.Random(seed);pw,ph=236*s,262*s;c,q=math.cos(math.radians(ang)),math.sin(math.radians(ang));n=0
    for j in range(-9,10):
        for i in range(-9,10):
            u=i*pw+(j%2)*pw/2;v=j*ph;a,b=ox+u*c-v*q,oy+u*q+v*c
            if -200*s<a<W+200*s and -200*s<b<H+200*s and keep(a,b): cart(x,a,b,s,ang,CART[(i*3+j*5)%8],(i+j*2)%6)
def word(x,cx,y,size,align='c',shadow=True):
    x.select_font_face(FONT,C.FONT_SLANT_NORMAL,C.FONT_WEIGHT_BOLD);x.set_font_size(size);a='Retro';b='Buddy';ea=x.text_extents(a)[4];eb=x.text_extents(b)[4];X=cx-(ea+eb)/2 if align=='c' else cx
    if shadow:
        for i in range(1,int(size*.07)+1): x.set_source_rgb(*rgb('0A0B18'));x.move_to(X,y+i);x.show_text(a+b)
    x.set_source_rgb(*rgb(CREAM));x.move_to(X,y);x.show_text(a);x.set_source_rgb(*rgb('E0527F'));x.move_to(X+ea,y);x.show_text(b);return ea+eb
def fade(x,W,H,x0,y0,x1,y1,stops):
    g=C.LinearGradient(x0,y0,x1,y1)
    for p,al in stops: g.add_color_stop_rgba(p,*rgb(NIGHT),al)
    x.set_source(g);x.rectangle(0,0,W,H);x.fill()
def new(W,H,bg=NIGHT):
    s=C.ImageSurface(C.FORMAT_ARGB32,W,H);x=C.Context(s)
    if bg: x.set_source_rgb(*rgb(bg));x.paint()
    return s,x
O=sys.argv[1]+'/'
s,x=new(600,900);field(x,600,900,1.12,-12,300,250,1);fade(x,600,900,0,0,0,900,[(0,.0),(.45,.05),(.72,.93),(1,1)]);word(x,300,800,104);s.write_to_png(O+'portrait.png')
s,x=new(920,430);field(x,920,430,.86,-12,700,215,2);fade(x,920,430,0,0,920,0,[(0,1),(.5,.96),(.78,.08),(1,0)]);word(x,44,246,84,'l');s.write_to_png(O+'wide.png')
s,x=new(1920,620);field(x,1920,620,1.25,-12,1400,300,3);fade(x,1920,620,0,0,1920,0,[(0,1),(.32,.94),(.62,.12),(1,0)]);fade(x,1920,620,0,0,0,620,[(0,0),(.7,0),(1,.55)]);s.write_to_png(O+'hero.png')
s,x=new(1000,230,None);w=word(x,500,165,170);s.write_to_png(O+'logo.png')
s,x=new(256,256,None);rr(x,4,4,248,248,54,INK);cart(x,128,126,.86,-8,BERRY,1);s.write_to_png(O+'icon.png')
