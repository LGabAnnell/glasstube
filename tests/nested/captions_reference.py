# The same frames laid out by Chromium with youtube.com's caption styles.
import re,html,subprocess,glob,sys
S='/tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad'
F='/home/musab/Projects/glasstube/data/fonts/'
chrome=[c for c in glob.glob('/home/musab/.cache/ms-playwright/chromium_headless_shell-*/*/*') if c.endswith('/headless_shell') or c.endswith('/chrome-headless-shell')][-1]
for lang in ('en','en-US','en-GB'):
    s=open(f'{S}/subs/8Oos6D4_Bjo.{lang}.srv3',encoding='utf8').read()
    pens={m[1]:m[0] for m in re.finditer(r'<pen id="(\d+)"[^>]*>',s)}
    pens={k:v for k,v in ((m[1],m[0]) for m in re.finditer(r'<pen id="(\d+)"[^>]*>',s))}
    ps=re.findall(r'<p ([^>]*?)>(.*?)</p>',s[s.index('<body>'):],re.S)
    for t in (1.1,5.1,12.1,30.1):
        for a,c in ps:
            st=int(re.search(r't="(\d+)"',a)[1])/1000;d=int(re.search(r'd="(\d+)"',a)[1])/1000
            if st<=t<st+d:break
        pp=re.search(r' p="(\d+)"',' '+a)
        lines=[[]]
        for m in re.finditer(r'<s(?: p="(\d+)")?>(.*?)</s>',c,re.S):
            pid=m[1]; css=''
            fc='#fff';bo=.75
            for q in (pp and pp[1],pid):
                if not q: continue
                x=pens[q]
                if (k:=re.search(r'fc="(#\w+)"',x)): fc=k[1]
                if (k:=re.search(r'bo="(\d+)"',x)): bo=int(k[1])/254
            for n,part in enumerate(html.unescape(m[2]).split('\n')):
                if n: lines.append([])
                if part: lines[-1].append(f'<span class=g style="color:{fc};fill:{fc};background:rgba(8,8,8,{bo})">{html.escape(part)}</span>')
        body=''.join('<span class=l>'+''.join(l)+'</span>' for l in lines)
        open(f'{S}/shots/r.html','w').write(f'''<meta charset=utf8><style>@font-face{{font-family:Roboto;src:url(file://{F}Roboto-Regular.ttf)}}
body{{margin:0;background:rgb(40,60,90);width:1920px;height:1080px;position:relative;overflow:hidden}}
.w{{position:absolute;left:50%;bottom:2%;transform:translateX(-50%);text-align:center;font-family:"YouTube Noto",Roboto,Arial,Helvetica,Verdana,"PT Sans Caption",sans-serif;font-size:48px;line-height:normal;white-space:pre-wrap;width:max-content}}
.l{{display:block}}.g{{display:inline-block;white-space:pre-wrap}}</style><div class=w>{body}</div>''')
        subprocess.run([chrome,'--no-sandbox','--allow-file-access-from-files','--hide-scrollbars','--window-size=1920,1080','--virtual-time-budget=2000',f'--screenshot={S}/shots/ref_{lang}_{int(t)}.png',f'file://{S}/shots/r.html'],capture_output=True,timeout=60)
