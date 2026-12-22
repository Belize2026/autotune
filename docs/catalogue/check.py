# Reads words.txt. Run on its own, it checks that every knob, preset and button named in the book is real.
import re,json,glob,sys,os
d={p['name']:p for p in json.load(open(os.environ['MSG_PICTURES']+'/catalogue.json'))}
def load():
    out={}; cur=None
    for f in ('words.txt',):
        for l in open(f).read().split('\n'):
            if l.startswith('@'): cur=l[1:]; assert cur not in out,cur; out[cur]={'s':[]}
            elif l[:2]=='w:': out[cur]['w']=l[3:]
            elif l[:2]=='t:': out[cur]['t']=l[3:]
            elif re.match(r'\d:',l): out[cur]['s'].append(l[3:])
            elif l.strip(): sys.exit('bad '+l)
    return out
if __name__=='__main__':
    o=load(); print(len(o)); print('missing',set(d)-set(o),'extra',set(o)-set(d))
    rd=open('../../README.md').read(); src={f:open(f).read() for f in glob.glob('../../source/**/*.h',recursive=True)}
    for n,e in o.items():
        if len(e['s'])!=3 or 'w' not in e or 't' not in e: print('SHAPE',n)
        p=d[n]; ok={q['name'] for q in p['params']+p['presets']}; own=[t for f,t in src.items() if f'"{n}"' in t and '/plugins/' in f and not f.endswith('All.h')]
        for k in ('w','t'): pass
        full=' '.join([e['w'],e['t']]+e['s'])
        for b in re.findall(r'\*([^*]+)\*',full):
            if b in ok: continue
            hit=any(f'"{b}"' in t for t in own); print('  not a knob/preset:' if hit else '!! UNKNOWN',n,'>',b)
        for c in '—–':
            if c in full: print('DASH',n)
        print('LONG',n,len(full)) if len(full)>720 else 0
