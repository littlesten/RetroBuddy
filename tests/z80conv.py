import json,sys,struct,glob,os
o=open(sys.argv[2],'wb'); R=['pc','sp','a','b','c','d','e','f','h','l','i','r','ei','wz','ix','iy','af_','bc_','de_','hl_','im','q','iff1','iff2']
for f in sorted(glob.glob(sys.argv[1]+'/*.json')):
    d=json.load(open(f))[:200]; n=os.path.basename(f)[:-5].encode(); o.write(struct.pack('<II',len(n),len(d))+n)
    for t in d:
        for k in('initial','final'):
            s=t[k]; o.write(struct.pack('<24I',*[s[r] for r in R])); o.write(struct.pack('<I',len(s['ram']))); [o.write(struct.pack('<II',*x)) for x in s['ram']]
        p=t.get('ports',[]); o.write(struct.pack('<II',len(t['cycles']),len(p))); [o.write(struct.pack('<III',x[0],x[1],x[2]=='r')) for x in p]
