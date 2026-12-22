"""Makes the list that Robot Popstar uses: assets/words/sounds.txt.gz. It says how every word sounds.

You only need this if you want to remake the list.

    python tools/make_sounds.py <cmudict.dict> assets/words/words.txt.gz assets/words/sounds.txt.gz

CMUdict: https://github.com/cmusphinx/cmudict (BSD style licence)

Each line is: word, then one letter for each sound, in the order of ALL below.
"""
import gzip, re, sys
cmu, words, target = sys.argv[1:4]
ALL = 'AA AE AH AO AW AY B CH D DH EH ER EY F G HH IH IY JH K L M N NG OW OY P R S SH T TH UH UW V W Y Z ZH AX'.split()
want = {l.split()[0] for l in gzip.open(words, 'rt')}
out = {}
for l in open(cmu, encoding='utf-8'):
    p = l.split('#')[0].split()
    w = re.sub(r'\(\d\)$', '', p[0])
    if w not in want or w in out: continue
    s = ''
    for q in p[1:]:
        q = 'AX' if q == 'AH0' else re.sub(r'\d', '', q)
        i = ALL.index(q)
        s += chr(65 + i) if i < 26 else chr(97 + i - 26)
    out[w] = s
with gzip.GzipFile(target, 'wb', mtime=0) as f:
    for w, s in sorted(out.items()): f.write(f'{w} {s}\n'.encode())
print(len(out), 'words', file=sys.stderr)
