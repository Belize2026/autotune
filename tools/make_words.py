"""Makes the word list that Lyric Pad uses: assets/words/words.txt.gz.

You only need this if you want to remake the list.

    python tools/make_words.py <cmudict.dict> <scowl folder> assets/words/words.txt.gz

CMUdict: https://github.com/cmusphinx/cmudict (BSD style licence)
SCOWL:   http://wordlist.aspell.net, the folder that holds files such as english-words.10

Each line is: word, how common it is (0 to 6, or 9 for never suggest), syllables, then the sounds it rhymes on.
"""
import gzip
import re,sys,collections
cmu,base,target=sys.argv[1:4]
tier={}
for t,n in enumerate([10,20,35,40,50,55,60]):
    for kind in ['english-words','american-words','british-words','english-contractions','american-upper','english-upper']:
        try: lines=open(f'{base}/{kind}.{n}',encoding='latin-1')
        except FileNotFoundError: continue
        for w in lines:
            w=w.strip().lower()
            if re.fullmatch(r"[a-z']+",w): tier.setdefault(w,t)
extra="gonna wanna gotta kinda finna lemme gimme dunno yeah nah okay ok baby bestie vibe vibes vibing discord hoodie emo selfie blog online offline screen laptop y'all ain't i'ma cuz bro bruh".split()
for w in extra: tier.setdefault(w,1)
VOW='AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW'.split()
code={}
out={}
sounds=collections.Counter()
for l in open(cmu,encoding='utf-8'):
    l=l.split('#')[0].split(); w=re.sub(r'\(\d\)$','',l[0]); ph=l[1:]
    if w not in tier or w in out: continue
    v=[i for i,p in enumerate(ph) if p[-1].isdigit()]
    if not v: continue
    s=[i for i in v if ph[i][-1]=='1'] or [i for i in v if ph[i][-1]=='2'] or v
    tail=[re.sub(r'\d','',p) for p in ph[s[-1]:]]
    out[w]=(tier[w],len(v),tail,[p for p in tail if p in VOW])
def ch(p): return chr(65+ALL.index(p)) if ALL.index(p)<26 else chr(97+ALL.index(p)-26)
ALL=sorted({p for o in out.values() for p in o[2]}); print(len(ALL),ALL,file=sys.stderr)
bad=set("""nigger niggers nigga niggas faggot faggots fag fags kike kikes spic spics chink chinks gook gooks coon coons retard retards retarded tranny trannies wetback wetbacks raghead dyke dykes darky darkie paki pakis wop wops dago cripple cripples spastic spastics negro negroes rape rapes raped raper rapist rapists raping""".split())
with gzip.GzipFile(target,'wb',mtime=0) as f:
    for w,(t,n,tail,vs) in sorted(out.items()):
        if w in bad: t=9          # still counted, never suggested
        f.write(f"{w} {t}{n}{''.join(map(ch,tail))}\n".encode())
print(len(out),file=sys.stderr)
