# Makes book.html from words.txt. Then "node print.js" makes MSG-Catalogue.pdf. See README.md in this folder.
import json,re,os,html
from PIL import Image
from check import load
P=os.environ['MSG_PICTURES']+'/'   # the folder with the window pictures and catalogue.json
def pic(n): return next(x for x in (P+f'window {n} 1.png',P+f'window {n}.png') if os.path.exists(x))
D={p['name']:p for p in json.load(open(P+'catalogue.json'))}; T=load()
def b(s): return re.sub(r'\*([^*]+)\*',r'<b>\1</b>',html.escape(s,quote=False))
def slug(n): return re.sub(r'[^a-z0-9]+','-',n.lower())
def img(path,name):
    o=f'img/{slug(name)}.jpg'; im=Image.open(path).convert('RGB'); 
    im.save(o,quality=80,optimize=True); return o
groups=[]; g=None
for l in open('../../README.md').read().split('\n')[:215]:
    m=re.match(r'^\*\*(.+?)\*\*',l)
    if m: g=[m[1],[]]; groups.append(g)
    m=re.match(r'^\| \*\*(.+?)\*\* \|',l)
    if m and g: g[1].append(m[1])
groups=[x for x in groups if x[1]]; assert sum(len(x[1]) for x in groups)==135,[ (x[0],len(x[1])) for x in groups]
ORDER=['Your voice','Sampling and writing','Effects','Modulators','Mixing and mastering','Our brains']; G=dict(groups); assert set(G)==set(ORDER)
SAY={'Your voice':('teal','Clean it, tune it, shrink it, scream it, or turn it into nine people shouting. This is where your vocal goes to get famous.'),
'Sampling and writing':('pink','No idea? No band? No problem. These ones make the sounds and write the tunes. Most of them go on an instrument track, because you play them.'),
'Effects':('yellow','Put one on a sound and the sound becomes a different person. Start with the big knob. Stop when you are laughing.'),
'Modulators':('teal','These ones move knobs for you, or wobble your sound until it feels alive. Your hands get the day off.'),
'Mixing and mastering':('yellow','The part where people usually try to charge you a lot of money. Here it is in normal words, with big buttons.'),
'Our brains':('pink','Thirty plugins about being neurodivergent. Fidgets, big feelings, too many tabs and safe places. Nothing here needs fixing. It just sounds good.')}
SHOW={'Your voice':['ezempic','msg-1','note-surgeon'],'Sampling and writing':['sample-lab','drum-lab','monster-growl'],'Effects':['doodle','glitter','split-personality'],'Modulators':['puppet-strings','chaos-goblin','lava-lamp'],'Mixing and mastering':['song-map','master-1','mix-buddy'],'Our brains':['body-double','stim-toy','line-them-up']}
pages=[]; where={}
def page(cls,body): pages.append((cls,body)); return len(pages)
os.makedirs('img',exist_ok=True); LOGO='img/logo.png'; im=Image.open('../../assets/logo.png').convert('RGBA'); im.thumbnail((1500,900)); im.save(LOGO)
def chips(names): return '<div class="chips"><span class="lab">Presets</span>'+''.join(f'<span class="chip">{html.escape(n,quote=False)}</span>' for n in names)+'</div>'
def steps(s): return '<ol>'+''.join(f'<li><i>{k+1}</i><span>{b(x)}</span></li>' for k,x in enumerate(s))+'</ol>'
def card(n):
    p,t=D[n],T[n]; knob=p['params'][0]
    return f'''<section class="card" id="{slug(n)}"><header><h2>{n}</h2><span class="tag {'play' if p['instrument'] else ''}">{'Play it with keys' if p['instrument'] else 'Put it on a sound'}</span></header>
<div class="grid"><div class="l"><img src="{img(pic(n),n)}" alt="The {n} window"></div><div class="r"><h3>What it does</h3><p class="what">{b(t['w'])}</p><div class="knob"><span class="dial"></span><p><b>Big knob: {html.escape(knob['name'],quote=False)}.</b> {html.escape(knob['does'],quote=False)}</p></div></div>
<div class="l"><h3>Do this</h3>{steps(t['s'])}</div><div class="r"><div class="secret"><h3>Secret move</h3><p>{b(t['t'])}</p></div></div></div>{chips([q['name'] for q in p['presets']])}</section>'''
def notes(title,body): return f'<section class="card filler"><header><h2 class="nx">{title}</h2></header>{body}</section>'
LINES='<p class="fl">Page left over. It is yours. Write down the three plugins you want to try first, or draw a frog.</p><div class="lines">'+'<hr>'*7+'</div>'
STR='''<div class="str"><p>This is the trick that makes Puppet Strings, Copycat, Chaos Goblin and One Finger work.</p>'''+steps(['Put Puppet Strings on any track. It holds the *Pink* string.','Open another small MSG plugin, like Dream Verb. Every knob now has a little dot under it.','Click the dot and pick *Pink*. The knob now follows the string.','Drag the dot up or down to choose how far the string pulls.','Had enough? Click the dot and pick *None*.'])+'''<p><b>Good to know.</b> There are 8 colours. Give each modulator its own. One colour can move as many knobs as you like. Strings move knobs, but not lists or on and off buttons. They do not reach MSG, MSG Doubler, Bass Enhancer or Master Enhancer yet.</p></div>'''

page('cover',f'<img class="logo" src="{LOGO}"><h1>MSG</h1><p class="sub">The big book of 135 plugins</p><p class="tiny">What they do. How to use them. Which knob to turn first.</p><svg class="blobs" viewBox="0 0 210 297"><g stroke="#1c0a19" stroke-width="1.2"><circle cx="15" cy="20" r="60" fill="#ff3d9a"/><circle cx="194" cy="277" r="48" fill="#fff13b"/><circle cx="177" cy="37" r="17" fill="#fff"/></g></svg>')
page('plain roomy teal',f'''<h1>Hello. Read this bit first.</h1><p class="lead">You made it to page two, so you are already doing better than most people with a manual. Every plugin in this book works the same way.</p>
<div class="panel"><h3>The only three steps you ever need</h3>{steps(['Put the plugin on a track and pick a preset at the top.','Turn the big knob until you like it.','Bored? Click *Surprise me*. Keep clicking until something makes you go oh.'])}</div>
<div class="two"><div class="panel y"><h3>What the tags mean</h3><p><span class="tag">Put it on a sound</span></p><p>It is an effect. It goes on a track that already has sound on it, like your vocal.</p><p><span class="tag play">Play it with keys</span></p><p>It makes sound. Add it to an instrument track, then play notes or press play.</p></div>
<div class="panel p"><h3>Too bright today?</h3><p>Click <b>Calm</b> at the top of any MSG plugin. The colours go soft, moving things slow down, and the smaller plugins only show the most important controls.</p><p>It remembers for all of them. The sound stays exactly the same.</p></div></div>
<div class="panel"><h3>How to read a plugin card</h3><p><b>What it does</b> is the short answer. <b>Do this</b> is three steps. <b>Big knob</b> is the one to turn first. <b>Secret move</b> is the thing we would tell you at a party, if we went to parties. <b>Presets</b> are ready made sounds, so you never start from nothing.</p></div>
<div class="panel"><h3>A few words you will see</h3><p><b>DAW:</b> the program you make music in, like FL Studio, Ableton or Logic. <b>Preset:</b> a sound somebody set up for you. <b>Master:</b> the last track, where the whole song goes through. <b>Stem:</b> one part of a song, like only the drums. <b>MIDI:</b> the notes, without the sound. <b>Automate:</b> draw a line so a knob moves by itself.</p></div>''')
contents=page('plain roomy pinkbg','@@CONTENTS@@')
NEED=[('My room sounds like a room','Room Cleaner'),('I recorded it too loud','Click Fixer'),('My voice is too wide and thick','Ezempic'),('I want the hard robot voice','MSG'),('One word is out of tune','Note Surgeon'),('I want more of me','Harmony Squad'),('The S sounds hurt','Ouch Remover'),('I forgot to press record','Oops'),('I have no ideas at all','Hook Machine'),('I have a song and want to chop it','Sample Lab'),('I have a tune in my head','Hum to Synth'),('I need drums right now','Drum Lab'),('I want a singer but there is no singer','Robot Popstar'),('My loop is boring','Flip It'),('The drop does not hit','Build Up'),('My 8 bars will not become a song','Song Map'),('My kick is too polite','Hard Kick'),('It needs sparkle','Glitter'),('It sounds flat and quiet','Maxxer'),('The music covers my voice','Make Room'),('I do not know the key of my beat','Key Buddy'),('My autotune picks wrong notes','MSG'),('I do not know what is wrong with my mix','Mix Buddy'),('Is it ready to put out?','Ready To Upload'),('Everything is too much','Safe Place'),('I can not get started','Body Double'),('I just want to click something','Stim Toy')]
need=page('plain yellowbg','@@NEED@@'); orders=page('plain roomy teal','@@ORDERS@@')
def big(n,picname,path,body,cls=''): return f'<section class="card big {cls}"><header><h2{"" if picname else " class=nx"}>{n}</h2><span class="tag">{picname or ""}</span></header>{body}</section>'
def tabs(rows): return '<div class="tabs">'+''.join(f'<div><b>{a}</b><p>{b(c)}</p></div>' for a,c in rows)+'</div>'
M=P
MAIN={}
MAIN['MSG']=[big('MSG','Put it on your vocal',None,f'''<div class="heroimg"><img src="{img(M+'window MSG 1 Autotune.png','msg-1')}"></div><p class="what">The one that makes everything taste better. Your whole vocal sound lives in here: autotune, EQ, a full vocal chain, effects and glitch. If you only open one plugin today, open this one.</p>
<div class="two"><div><h3>Do this</h3>{steps(['Put MSG on your vocal track and open the *Autotune* tab.','Pick the *Key* and *Scale* of your song. Not sure? Press *Find my key*.','Pick a preset at the top. *Crush* and *Glitch Pop* are good places to start.','Turn the big *MSG* knob. 0 is off, 100 is the full preset.'])}</div><div class="secret"><h3>Secret move</h3><p><b>Cronk</b> is how robotic it sounds. Set <b>Retune speed</b> to <b>Instant</b>, turn Cronk up, and sing a slide between two notes. That is the sound. You know the one.</p></div></div>
{tabs([('Autotune','Key, scale, Cronk, Formant, Transpose, Retune speed, Ezempic boost, Melody boost and 4 harmony voices.'),('EQ','Six points you can drag, with your voice drawn live. Tone match gently pushes you towards a style.'),('Vocal','Clean, Body, Presence, Punch, De-ess, Air, Grit and friends. The studio bit.'),('Effects','Doubles, Width, Chorus, Phaser, Echo and Space.'),('More FX','Vocoder, Sub voice, Shimmer, Megaphone, Whisper and more. All at 0 until you say so.'),('Glitch','Stutter, Reverse, Tape stop, Scramble, Half speed and Roll up.')])}'''),
big('MSG, the fun part','',None,f'''<div class="two pics"><img src="{img(M+'window MSG 6 Glitch.png','msg-6')}"><img src="{img(M+'window MSG 5 More FX.png','msg-5')}"></div>
<div class="two"><div><h3>Three ways to glitch</h3>{steps(['Hold the big *HOLD* button. It glitches while you hold it.','Click *Stay on* and it keeps going until you stop it.','Draw the *Glitch* switch as automation in your DAW. Then it glitches on the same word every time.'])}</div><div><h3>Ezempic boost</h3>{steps(['Put Ezempic before MSG on your vocal.','In Ezempic, pick *Before The Autotune*.','In MSG, turn up *Ezempic boost*. Start at 50.'])}<p class="small">It keeps your voice small on every note, even when autotune pulls it down low. It works without Ezempic too.</p></div></div>
<div class="secret"><h3>Secret move</h3><p>Turn up <b>Vocoder</b> on the More FX tab. Your voice becomes a singing synth, and it plays the note the autotune picked, so it stays in key. <b>Sub voice</b> adds a deep tone one octave under you. Turn on <b>Auto glitch</b> and it glitches at random moments, always on the beat.</p></div>
{tabs([('Vocoder','Your voice becomes a synth that sings in key.'),('Shimmer','An octave of angels in the reverb.'),('Megaphone','Thin, loud and rude.'),('Whisper','Breathy air that follows your words.'),('Ring mod','A metal robot, tuned to your note.'),('Filter sweep','Opens and closes in time, like a wah.')])}
<h3>What the screen is telling you</h3><p>The yellow box shows the note you are being tuned to. The bar under it shows how hard the autotune is pulling. Green means you were nearly there. Red means it had to carry you.</p>
{chips(['Shine','Natural Tune','Crush','Dream','Phone','Robot Max','Pitched Up','Scenecore Sparkle','Glitch Pop','Ravecore Chop','Rage','Tape Dream','Vocoder Bot','Shimmer Angel','Megaphone Rage','Sub Monster','Whisper Wah','Clean Rap','Live Wire'])}<p class="small">There are also six presets inspired by artists we like. They are our own guesses. The artists did not make them or approve them. Presets never change your key, scale or EQ.</p>'''),
big('MSG, the clever part','',None,f'''<div class="heroimg"><img src="{img(M+'window MSG key 2 beat.png','msg-key')}"></div>
<div class="two"><div><h3>Find my key</h3>{steps(['Press *Find my key* in the Key box.','Drop your beat on the pink box. MP3 and WAV both work.','No beat? Press *Listen to me*, press play and sing for 15 seconds.','Read the answer, then press *Use*. Nothing changes until you do.'])}</div><div><h3>Melody boost</h3>{steps(['Leave it on 0 first. That is the smoothest.','Notes wobbling on the way? Turn it up to 40. It skips the little ones.','Want big robot jumps? Go over 70.','Sounds choppy? Turn it back down.'])}</div></div>
<div class="secret"><h3>Secret move</h3><p>If the autotune picks strange notes, it is nearly always the <b>Key</b>. Fix that before you touch any knob. If the first answer sounds wrong, press <b>Try</b> for the next best one.</p></div>
{tabs([('It says if it is sure','Or it tells you it is a best guess. No pretending.'),('It never uploads your beat','It reads the file on your own computer. That is all.'),('It talks to Key Buddy','Key Buddy on your beat? Its answer shows up here too.')])}
<h3>Bright and electric</h3><p>Pick the preset <b>Live Wire</b>. It is the snappy, wide awake one, for when a song needs to feel like it is plugged into the wall.</p>''')]
MAIN['MSG Doubler']=[big('MSG Doubler','Put it on your vocal',None,f'''<div class="heroimg"><img src="{img(M+'window MSG Doubler.png','doubler')}"></div><p class="what">It makes a second you. A bit late, a bit off, sitting right behind your main vocal so it sounds huge. The second you never asks for a cut.</p>
<div class="two"><div><h3>Way 1: on a copy</h3>{steps(['Copy your vocal track and put MSG Doubler on the copy.','Leave *Listen* on *Double only*.','Turn the copy down until it hides behind your main vocal.'])}</div><div><h3>Way 2: save it as a file</h3>{steps(['Put it on your vocal track. Set *Listen* to *Mix with voice*.','Click *Record* and play your song from the start.','Drag the yellow tile onto a new track at bar 1. It lines up.'])}</div></div>
<div class="secret"><h3>Secret move</h3><p>Click <b>New take</b> and the double drifts in a new way, like you sang it again. Put two copies on two tracks, pan one left and one right, and give each its own take. Now you are a wall.</p></div>
{tabs([('Tightness','How close it sits to your real timing.'),('Pitch drift','How far it wanders from your note.'),('Whisper','Turns the double into air.')])}{chips(['Tight double','Loose double','Wide stack','Whisper double','Octave up','Octave down','Hyperpop stack','Adlib double'])}''')]
MAIN['Master Enhancer']=[big('Master Enhancer','Put it last on your master',None,f'''<div class="heroimg"><img src="{img(M+'window Master Enhancer 0 Quick setup.png','master-0')}"></div><p class="what">It asks you two questions, then does the magic. Auto EQ, loudness, glue and shine for your whole song, in normal words. No man in a studio needed.</p>
<div class="two"><div><h3>Do this</h3>{steps(['Put it last on your master track.','It asks: what genre is your song? Pick one.','It asks: what am I on? Pick *Master track*.','Click *Do the magic* and play your song.'])}</div><div class="secret"><h3>Secret move</h3><p>When the Auto EQ sounds right for the whole song, press <b>Hold EQ</b> so it stops moving. Changed your mix a lot? Press <b>Learn again</b>.</p></div></div>
{tabs([('Auto EQ','It listens, then gently pushes your song towards the genre. Pink is your song, dashed teal is the target.'),('EQ','The same EQ as MSG, with tips for the kind of track it is on.'),('Stem tools','Punch, Phone bass, Clarity, Vocal lift, Bass level, Air and Make room.'),('Finish','Low end, Glue, Hype, Width, Warmth and Loudness. Watch the meter on the left.'),('Link','See every linked copy, how loud it is, and balance them.'),('Good to know','Streaming sites turn songs down to about -14 LUFS. Louder is not always better.')])}'''),
big('Master Enhancer, the group chat','',None,f'''<div class="two pics"><img src="{img(M+'window Master Enhancer 1 Auto EQ.png','master-1')}"><img src="{img(M+'window Master Enhancer link master.png','master-5')}"></div>
<p class="what">Put one on every part of your song and one on the master. They find each other and start talking. You do not have to set anything up.</p>
<div class="two"><div><h3>Do this</h3>{steps(['Put one on each part: vocals, drums, 808, music, adlibs.','Tell each one what it is on. Click *Do the magic*.','Put one last on the master and do the same.','On the master copy, open *Link*. Play the whole song, then click *Balance my stems*.'])}</div><div><h3>What they do for each other</h3><p>The parts copy the genre from the master.</p><p>The music ducks when you sing.</p><p>The 808 ducks when the kick hits.</p><p>Balance my stems sets a volume for each part, next to your vocal. You can change any of them after.</p></div></div>
<div class="secret"><h3>Secret move</h3><p>Got two songs open? Put the second song on <b>Group 2</b>, so they do not listen to the wrong conversation.</p></div>
<h3>Not working?</h3><p>All the copies have to be in the same DAW and the same plugin type. Some DAWs can run each plugin in its own little room. Turn that off, or they can not hear each other.</p>''')]
MAIN['Bass Enhancer']=[big('Bass Enhancer','Put it on your 808 or bass',None,f'''<div class="heroimg"><img src="{img(M+'window Bass Enhancer 1 Bass.png','bass-1')}"></div><p class="what">For 808s and basses that need to be felt in the next town, and still work on a phone. It even tells you if your 808 is out of tune. Politely.</p>
<div class="two"><div><h3>Do this</h3>{steps(['Put it on your 808 or bass track.','Pick *Hyperpop 808* or *Ravecore Pump*.','Turn up the big *MSG* knob.','Look at *Can a phone play it?* If the bar is short, turn up *Phone bass*.'])}</div><div class="secret"><h3>Secret move</h3><p><b>Pump</b> dips the bass on every beat all by itself. <b>Kick duck</b> listens to your real kick instead, but you have to send the kick to its sidechain input first.</p></div></div>
{tabs([('Bass','Weight, Sub octave, Phone bass, Growl, Clip, Punch, Length and more.'),('EQ','The same EQ as MSG, with tips for bass.'),('Kick and pump','Make space for the kick. Phone check lets you hear what a phone plays. Turn it off after.')])}
{chips(['Bass goodiser','Hyperpop 808','Scenecore Synth','Ravecore Pump','Digicore Crunch','Trap 808','Rage 808','Clean Sub','Phone Ready','Short and Punchy','Under the Kick','Lo-fi Bass'])}''')]
gp={}
FILL={'Modulators':('How strings work',STR)}
for g in ORDER:
    col,say=SAY[g]; gp[g]=page('divider '+col,f'@@DIV {g}@@')
    small=[]
    for n in G[g]:
        if n in MAIN:
            for k,x in enumerate(MAIN[n]):
                q=page('cards '+col,f'<div id="{slug(n)}">{x}</div>' if k==0 else x)
                if k==0: where[n]=q
        else: small.append(n)
    if g=='Modulators': pass
    for k in range(0,len(small),2):
        two=small[k:k+2]; q=len(pages)+1
        for n in two: where[n]=q
        page('cards '+col,''.join(card(n) for n in two)+(notes(*FILL.get(g,('Your notes',LINES))) if len(two)==1 else ''))
assert len(where)==135
idx=page('plain pinkbg','@@INDEX@@')
page('plain roomy yellowbg',f'''<h1>Small print, but big</h1><div class="panel"><h3>Recording?</h3><p>Some of these plugins need a tiny moment to think, like MSG, Room Cleaner, Ouch Remover, Nightcore Machine and Ezempic. Your DAW lines everything up for you when you play the song. While you record, turn them off, so you do not hear yourself late.</p></div>
<div class="panel p"><h3>Using somebody else's sound?</h3><p>Sample Lab, Flip It, Anything Keys, Stardust and Special Interest all let you drop sounds in. If somebody else made the sound, get their permission before you put the song out. That counts even if you make no money. Playing around at home is different.</p></div>
<div class="panel"><h3>Turn these off before you export</h3><p>The <b>Guide</b> in Pitch Mirror. The <b>Hum</b> in Key Buddy. The <b>Click</b> in Lyric Pad. <b>Phone check</b> in Bass Enhancer. <b>Check in mono</b> in Wide Eyes. <b>Mono check</b> in Master Enhancer. Every button that starts with <b>Hear</b>, like Hear removed and Hear the ouch.</p></div>
<div class="panel t"><h3>Nothing leaves your computer</h3><p>When you drop a song into Sample Lab it stays with you. Nothing is sent anywhere.</p></div>
<div class="panel"><h3>Your computer says it is scared</h3><p>The installers are not signed yet, so Mac and Windows show a warning. That is why. The step by step is on the download page. On Linux there is no warning, only a file to run.</p></div>
<div class="panel y"><h3>The most important rule</h3><p>If it sounds good, it is good. If it sounds bad and you like it, that is called hyperpop.</p></div>''')
page('cover back',f'<img class="logo" src="{LOGO}"><p class="sub">Now close this and go make something weird.</p><svg class="blobs" viewBox="0 0 210 297"><g stroke="#1c0a19" stroke-width="1.2"><circle cx="15" cy="20" r="60" fill="#ff3d9a"/><circle cx="194" cy="277" r="48" fill="#fff13b"/><circle cx="177" cy="37" r="17" fill="#fff"/></g></svg>')
def link(n): return f'<a href="#{slug(n)}"><span>{n}</span><em>{where[n]}</em></a>'
def fill(s):
    if s=='@@CONTENTS@@': return '<h1>What is in here</h1><p class="lead">135 plugins in six piles. Click a name to jump there. The A to Z is on page %d.</p>'%idx+''.join(f'<a class="pile {SAY[g][0]}" href="#g-{slug(g)}"><b>{g}</b><span>{len(G[g])} plugins</span><p>{SAY[g][1]}</p><em>{gp[g]}</em></a>' for g in ORDER)+f'<div class="two"><a class="pile w" href="#need"><b>What do you need today?</b><em>{need}</em></a><a class="pile w" href="#orders"><b>What goes where</b><em>{orders}</em></a></div>'
    if s=='@@NEED@@': return '<h1 id="need">What do you need today?</h1><p class="lead">Find your problem on the left. Click the name on the right.</p><div class="need">'+''.join(f'<a href="#{slug(n)}"><span>{q}</span><b>{n}</b><em>{where[n]}</em></a>' for q,n in NEED)+'</div>'
    if s=='@@ORDERS@@':
        def chain(ns): return '<div class="chain">'+'<i>then</i>'.join(f'<a href="#{slug(n)}">{n}</a>' if n in where else f'<span>{n}</span>' for n in ns)+'</div>'
        return '<h1 id="orders">What goes where</h1><p class="lead">The order matters a bit. Top of the list goes first. You do not need all of them. Start with one, and add another only if you need it.</p>'+f'''<div class="panel"><h3>Your vocal track</h3>{chain(['Click Fixer','Room Cleaner','Note Surgeon','Ezempic','MSG','Level Buddy','Any effects'])}<p>Clean first, then tune, then make it silly.</p></div>
<div class="panel y"><h3>Your master track</h3>{chain(['Master Enhancer','Mix Buddy','Ready To Upload','Side By Side','Car Test'])}<p>Car Test goes last, because it changes what you hear. It turns itself off when you export.</p></div>
<div class="panel p"><h3>A whole song from nothing</h3>{chain(['Hook Machine','Drum Lab','808 Idol','Drop Maker','Song Map'])}<p>Get a hook, get a beat, get a bass, get a big noise. Song Map tells you what comes next.</p></div>
<div class="panel"><h3>Very hyperpop vocal</h3>{chain(['Ezempic','MSG','Voice Crack','Glitter','Echo Idol'])}<p>Small, shiny, robotic, and it falls over at the end of every line.</p></div>
<div class="panel t"><h3>Which compressor?</h3><p>A compressor holds the loud bits so the quiet bits can be heard. For a voice, try <b>Inside Voice</b> or <b>Weighted Blanket</b>. For drums, try <b>Fidget</b> or <b>Parallel Play</b>. For the whole song, try <b>Routine</b>. For synths and drops, try <b>Everything At Once</b>. They all live in Our brains, from page {gp['Our brains']}.</p></div>'''
    if s.startswith('@@DIV'):
        g=s[6:-2]; ns=sorted(G[g],key=lambda n:where[n]); return f'<div class="dhead"><h1 id="g-{slug(g)}">{g}</h1><p>{SAY[g][1]}</p></div><div class="dlist'+(' long' if len(ns)>20 else '')+'">'+''.join(link(n) for n in ns)+'</div>'+('<div class="collage">'+''.join(f'<img src="img/{x}.jpg">' for x in SHOW[g])+'</div>' if len(ns)<=20 else '')
    if s=='@@INDEX@@':
        return '<h1>A to Z</h1><p class="lead">For when you know the name and not much else.</p><div class="index">'+''.join(link(n) for n in sorted(where,key=lambda x:(not x[0].isdigit(),x.lower())))+'</div>'
    return s
css=open('book.css').read()
out='<!doctype html><html lang="en"><meta charset="utf-8"><title>MSG: the big book of 135 plugins</title><style>'+css+'</style><body>'
for k,(c,s) in enumerate(pages):
    s=fill(s); foot='' if 'cover' in c else f'<footer><span>MSG by autism idol</span><b>{k+1}</b></footer>'
    out+=f'<div class="page {c}">{s}{foot}</div>'
open('book.html','w').write(out+'</body></html>'); print(len(pages),'pages')
assert not re.search('[—–]',out)
