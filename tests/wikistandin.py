import json,sys,http.server,urllib.parse as u,os
P={"pokemon":[("Pokémon Yellow","Pokémon Yellow Version: Special Pikachu Edition (Japanese: ポケットモンスター ピカチュウ) is a stand-in description of a role-playing video game for the Game Boy. "+"This sentence only fills space so that the length of a real article can be tried out here. "*18+"\nA second paragraph is here."),("Pokémon","Pokémon is a media franchise. It has many video games on Game Boy."),("Pokémon Red, Blue, and Yellow","Pokémon Red and Blue are video games in the Pokémon video game series for the Game Boy.")],
"tetris":[("Tetris","Tetris (Russian: Тетрис) is a puzzle video game."),("Tetris (Game Boy video game)","Tetris is a stand-in description of a puzzle video game for the Game Boy.")],
"metroid":[("Metroid","Metroid is an action-adventure game franchise. Game Boy Advance."),("Metroid Fusion","Metroid Fusion is a stand-in description of an action game for the Game Boy Advance.")],
"sonic":[("Sonic the Hedgehog","Sonic the Hedgehog is a video game series and media franchise. Genesis."),("Sonic the Hedgehog (film)","A film based on the game."),("Sonic the Hedgehog (1991 video game)","Sonic the Hedgehog is a stand-in description of a platform game for the Sega Genesis.")],
"zelda":[("The Legend of Zelda","The Legend of Zelda is a video game series. Game Boy."),("The Legend of Zelda: Link's Awakening","The Legend of Zelda: Link's Awakening is a stand-in description of an adventure game for the Game Boy.")]}
class H(http.server.BaseHTTPRequestHandler):
    def log_message(s,*a): pass
    def do_GET(s):
        m=open('/tmp/wikimode').read().strip(); q=u.parse_qs(u.urlparse(s.path).query).get('gsrsearch',[''])[0].lower(); open('/tmp/wiki.log','a').write(q+" | "+s.headers.get('User-Agent','')+"\n")
        code=200; pages=[dict(pageid=i,ns=0,title=t,index=i+1,extract=x) for k,v in P.items() if k in q for i,(t,x) in enumerate(v)]
        b=json.dumps({"batchcomplete":True,"query":{"pages":pages[::-1]}} if pages else {"batchcomplete":True}).encode()
        if m=='429': code=429; b=b'slow down'
        if m=='junk': b=b[:len(b)//2]
        if m=='html': b=b'<html>sign in to wifi</html>'
        if m=='slow': import time; time.sleep(20)
        s.send_response(code); s.send_header('Content-Length',str(len(b))); s.end_headers()
        try: s.wfile.write(b)
        except OSError: pass
http.server.ThreadingHTTPServer(('127.0.0.1',8099),H).serve_forever()
