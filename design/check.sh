#!/bin/zsh
# Screenshots exact moments of the prototype, one headless Chrome per case, in parallel. usage: check.sh 'name|js' ...
cd "$(dirname "$0")"; mkdir -p .work/shots .work/chrome
for a in "$@"; do n=${a%%|*}; js=${a#*|}
 ( python3 - "$n" "$js" <<'P'
import sys
n,js=sys.argv[1:]; s=open('prototype/index.html').read()
s=s.replace('</body>','<script>window.__hold=1;Promise.all(Object.values(window.__img||{}).map(i=>i.decode().catch(()=>0))).then(()=>0);addEventListener("load",()=>setTimeout(()=>{let r;try{r=JSON.stringify(eval(%r))}catch(e){r="ERR "+e.stack}document.body.insertAdjacentHTML("beforeend","<i id=dbg>"+r+"</i>")},600))</script></body>'%js)
open(f'prototype/_t_{n}.html','w').write(s)
P
 perl -e 'alarm 45; exec @ARGV' "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --disable-gpu --no-first-run --user-data-dir="$PWD/.work/chrome/$n" --allow-file-access-from-files --window-size=${WSZ:-960,680} --virtual-time-budget=3000 --screenshot="$PWD/.work/shots/$n.png" "file://$PWD/prototype/_t_$n.html" >.work/chrome/$n.log 2>&1; rm -f "prototype/_t_$n.html" ) &
done; wait
