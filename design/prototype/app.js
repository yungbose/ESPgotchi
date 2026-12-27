'use strict';{
const $=i=>document.getElementById(i),g=$('c').getContext('2d'),W=480,R=Math.random,calm=matchMedia('(prefers-reduced-motion:reduce)').matches,I3=[0,1,2];
const lim=(v,b)=>Math.max(-b,Math.min(b,v)),cl=v=>lim(v,1),ease=t=>{t=Math.max(0,Math.min(1,t));return t*t*(3-2*t)},mix=(a,b,t)=>a+(b-a)*t,RAD=Math.PI/180;
/* camera: the same numbers the Blender renders use, so blocks and fur line up */
const Q=11.6,FOC=826.7,TY=17.9,PITCH=6*RAD;
const LCD={o:84,w:312,p:8,x:96,y:138}; /* opening, its size, pixel size, sprite origin */
const YAW=[];for(let y=-24;y<=24;y+=3)YAW.push(y);const WAG=[-24,-16,-8,0,8,16,24],TILT=[0,4,8,12,16];
const FN=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]],COL=[[38,35,44],[240,232,222],[128,66,30],[12,10,14],[8,6,9],[255,255,255],[50,38,40]],ART=DATA.sprite;
/* ---------- maths ---------- */
const rot=([x,y,z],r)=>{let c=Math.cos(r[0]),s=Math.sin(r[0]);[y,z]=[y*c-z*s,y*s+z*c];c=Math.cos(r[1]);s=Math.sin(r[1]);[x,z]=[x*c+z*s,-x*s+z*c];c=Math.cos(r[2]);s=Math.sin(r[2]);return[x*c-y*s,x*s+y*c,z]};
const unrot=([x,y,z],r)=>{let c=Math.cos(-r[2]),s=Math.sin(-r[2]);[x,y]=[x*c-y*s,x*s+y*c];c=Math.cos(-r[1]);s=Math.sin(-r[1]);[x,z]=[x*c+z*s,-x*s+z*c];c=Math.cos(-r[0]);s=Math.sin(-r[0]);return[x,y*c-z*s,y*s+z*c]};
const pr=p=>{const k=FOC/(FOC-p[2]);return[240+p[0]*k,240-p[1]*k]};
const view=(p,yaw)=>rot(rot(p,[0,-yaw*RAD,0]),[PITCH,0,0]);
const seen=(x,y,z,yaw)=>view([x*Q,(y-TY)*Q,z*Q],yaw);
/* ---------- two versions of Lebu ---------- */
const DIR=[[0,1,0],[0,.95,.3],[.6,.2,0],[-.6,.2,0],[.6,.8,0],[0,-1,.1],[0,-1,.1],[.3,-.5,.8],[-.3,-.5,.8]],STIFF=[0,170,120,120,90,220,220,220,220],BENDY=[0,0,11,11,13,0,0,0,0];
const LIMB=DIR.map((d,i)=>({d,k:STIFF[i],b:BENDY[i],a:[0,0,0],w:[0,0,0]}));
const VER={};for(const n in DATA.models){const m=DATA.models[n],V=m.blocks.map(b=>({x:b[0],y:b[1]+.5,z:b[2],k:b[3],l:b[4],f:b[5],sh:.9+R()*.2,o:[0,0,0],w:[0,0,0]})),SP=[],used=new Set;
 for(const v of V)v.dl=Math.hypot(v.x*.8,v.y-19,(v.z-9)*.7)/30+R()*.16;
 ART.forEach((l,cy)=>[...l].forEach((ch,cx)=>{if(ch!=='#')return;const x=(cx-17.5)*.86,y=(30.5-cy)*1.02;let b,q=1e9;for(const v of V){if(used.has(v))continue;const d=(v.x-x)**2+(v.y-y)**2-v.z*.12;if(d<q){q=d;b=v}}used.add(b);const c={cx,cy,v:b,p:[0,0,0],q:[0,0,0],r:[0,0,0],t:[0,0,0],s:8,d:0};b.px=c;SP.push(c)}));
 const H=m.hairs.map(h=>{const p=[0,1,2,3].map(i=>[h[i*3],h[i*3+1],h[i*3+2]]),seg=[0,1,2].map(i=>Math.hypot(...I3.map(j=>p[i+1][j]-p[i][j])));return{p,seg,len:seg[0]+seg[1]+seg[2],n:[h[12],h[13],h[14]],c:h[15],col:[h[16],h[17],h[18]],o:[0,0,0],u:[0,0,0],kids:Array.from({length:7},()=>[(R()-.5)*.8,(R()-.5)*.8,(R()-.5)*.3,.78+R()*.42])}});
 const img={};const load=f=>{const i=new Image;if(FRAMES[n+'_'+f])i.src=FRAMES[n+'_'+f];img[f]=i};for(const y of YAW)load('body_'+y);for(const a of WAG)load('tail_'+a);for(const a of TILT)if(a)load('tilt_'+a);for(const u of[-3,-2,-1,0,1,2,3])for(const h of[-1,0,1])load(`pose_${u}_${h}`);load('shadow');
 VER[n]={V,SP,H,img,piv:m.pivots}}
let who='toy',me=VER.toy;const ok=i=>i&&i.complete&&i.naturalWidth;
/* ---------- state ---------- */
let mode='pet',T=0,tilt=[0,0],aim=[0,0],hearts=2,act='',actT=0,still=0,glow=0,fly=0,rv=0,closing=false,press=null,push=0,pushing=false,joy=0,wagP=0,clip=null,nextIdle=5,pop=0,love=0,dizzy=0;
/* lean: side and height she wants to press towards, with springy followers and how much she is enjoying it */
const lean={gx:0,gy:0,x:0,y:0,vx:0,vy:0,on:0,sq:0,vs:0};let handT=9;
const floaters=[],L={p:[0,0,0],v:[0,0,0],r:[0,0,0],w:[0,0,0],sq:[1,1,1],sv:[0,0,0]};
const MODES=[['pet','Pixel pet','Tilt her by dragging. Shake to knock her loose.'],['spill','Spill','The pixels follow gravity. Tilt to pour them.'],['blocks','Blocks','Shake again to send her tumbling. Let her settle and she turns furry.'],['free','Out of the frame','Stroke her, call her, or shake her back into blocks. Press and hold on her to push her back into the pixel world.']];
$('jump').innerHTML=MODES.map(m=>`<button id="j-${m[0]}">${m[1]}</button>`).join('');
const home=c=>[LCD.x+c.cx*8+4-240,236-LCD.y-c.cy*8,0];
function go(m){mode=m;T=0;still=0;closing=false;press=null;pushing=false;push=0;clip=null;for(const x of MODES){$('j-'+x[0]).setAttribute('aria-pressed',x[0]===m);if(x[0]===m)$('say').textContent=x[2]}$('care').hidden=m!=='pet';$('out').hidden=m!=='free';
 if(m==='spill')for(const c of me.SP){c.p=home(c);c.q=[(R()-.5)*260,R()*170,(R()-.2)*220];c.r=[0,0,0];c.t=I3.map(()=>(R()-.5)*14);c.s=8;c.d=R()*.3+c.cy*.006}
 if(m==='blocks'){for(const k of['p','v','r','w','sv'])L[k]=[0,0,0];L.sq=[1,1,1];fly=0;for(const v of me.V){v.from=v.px?[...v.px.p]:null;v.sd=R()*.42+v.y*.011;v.o=[0,0,0];v.w=[0,0,0]}}
 if(m==='free'){Object.assign(lean,{gx:0,gy:0,x:0,y:0,vx:0,vy:0,on:0,sq:0,vs:0});rv=0;nextIdle=4;for(const h of me.H){h.o=[0,0,0];h.u=[0,0,0]}for(const l of LIMB){l.a=[0,0,0];l.w=[0,0,0]}}
 if(m==='pet')pop=1}
function launch(){L.v[0]+=(R()<.5?-1:1)*(320+R()*300);L.v[1]=520+R()*260;L.v[2]+=(R()-.5)*300;L.w=[(R()-.5)*5,(R()-.5)*6,(R()<.5?-1:1)*(3.5+R()*4)];fly=Math.max(fly,.5);still=0}
function shake(){if(mode==='pet')return go('spill');if(mode==='spill'){for(const c of me.SP){c.q[0]+=(R()-.5)*900;c.q[1]+=300+R()*500}return}if(mode==='free'){if(!push)closing=true;return}if(T>1.4)launch()}
function call(){if(mode==='free'&&rv>=1&&!clip){clip={t:0};joy=Math.max(joy,.75)}else if(mode==='pet')joy=1}
/* ---------- physics: spill ---------- */
const corner=c=>{const e=180,x=Math.abs(c.p[0])-e,y=Math.abs(c.p[1])-e,m=53;if(x>0&&y>0){const l=Math.hypot(x,y);if(l>m){c.p[0]=Math.sign(c.p[0])*(e+x/l*m);c.p[1]=Math.sign(c.p[1])*(e+y/l*m);c.q[0]*=.8;c.q[1]*=.8}}};
function spill(dt,gx,gy){const SP=me.SP,grid=new Map;for(const c of SP){if(T<c.d)continue;c.s+=(10-c.s)*dt*3;c.q[0]+=gx*dt;c.q[1]+=gy*dt;c.q[2]-=c.p[2]*4*dt;
  for(const i of I3){c.p[i]+=c.q[i]*dt;const b=(i===2?46:232)-c.s/2;if(Math.abs(c.p[i])>b){c.p[i]=lim(c.p[i],b);c.q[i]*=-.38;for(const j of I3){c.t[j]*=.6;if(j!==i)c.q[j]*=.86}}c.r[i]+=c.t[i]*dt}
  c.k=Math.floor(c.p[0]/12)+99+(Math.floor(c.p[1]/12)+99)*300+(Math.floor(c.p[2]/12)+9)*90000;(grid.get(c.k)||grid.set(c.k,[]).get(c.k)).push(c)}
 for(let it=0;it<6;it++)for(const c of SP){if(T<c.d)continue;for(const a of[-1,0,1])for(const b of[-300,0,300])for(const e of[-90000,0,90000])for(const o of grid.get(c.k+a+b+e)||[]){if(o===c)continue;const d=I3.map(i=>c.p[i]-o.p[i]),l=Math.hypot(...d)||1;if(l>=11.5)continue;const m=(11.5-l)/l*.5;
   for(const i of I3){const u=d[i]*m,b=(i===2?46:232)-c.s/2;c.p[i]=lim(c.p[i]+u,b);o.p[i]=lim(o.p[i]-u,b);c.q[i]=lim((c.q[i]+u*14)*.985,900);o.q[i]=lim((o.q[i]-u*14)*.985,900);c.t[i]*=.98}corner(c);corner(o)}}
 if(T>2.5)go('blocks')}
/* ---------- physics: ragdoll. In the air she paddles, flaps and helicopters; on landing the limbs firm up ---------- */
let pv=[0,0,0];const WAVE=t=>[null,[.3*Math.sin(t*9),.25*Math.sin(t*6),.38*Math.sin(t*7.5)],[.5*Math.sin(t*13),0,.95*Math.sin(t*15)],[.5*Math.sin(t*13+1),0,-.95*Math.sin(t*15+.6)],[.8*Math.sin(t*17),.5*Math.cos(t*17),.95*Math.cos(t*17)],
 [1.25*Math.sin(t*14),0,.55+.6*Math.sin(t*11)],[1.25*Math.sin(t*14+3.1),0,-.55-.6*Math.sin(t*11+1.4)],[1.0*Math.sin(t*14+1.6),0,.4+.45*Math.sin(t*12)],[1.0*Math.sin(t*14+4.7),0,-.4-.45*Math.sin(t*12+2)]];
function ragdoll(dt,gx,gy){L.v[0]+=gx*.6*dt;L.v[1]+=gy*.62*dt;L.v[2]-=L.p[2]*3*dt;const lo=[-112,0,-60],hi=[112,165,60];
 for(const i of I3){const s=Math.abs(L.v[i]);L.p[i]+=L.v[i]*dt;if(L.p[i]<lo[i]||L.p[i]>hi[i]){L.p[i]=Math.max(lo[i],Math.min(hi[i],L.p[i]));L.v[i]*=s>90?-.72:0;for(const j of I3)if(j!==i)L.v[j]*=.95;
   if(s>140){glow=1;dizzy=Math.min(1,dizzy+.35);L.sv[i]-=Math.min(8,s/95);L.sv[(i+1)%3]+=Math.min(4.5,s/180);L.w[2]+=(R()-.5)*s*.008;if(s>260)for(const v of me.V)if(R()<.1)for(const j of I3)v.w[j]+=(R()-(j===1?.3:.5))*s*.045}}}
 const sp=Math.hypot(...L.v);fly+=((sp>200?1:0)-fly)*Math.min(1,dt*6);dizzy*=1-dt*.8;
 for(const i of I3){if(sp<200){L.r[i]-=Math.round(L.r[i]/6.2832)*6.2832;L.w[i]+=(-L.r[i]*46-L.w[i]*7)*dt}else L.w[i]*=1-.3*dt;L.r[i]+=L.w[i]*dt;L.sv[i]+=((1-L.sq[i])*330-L.sv[i]*13)*dt;L.sq[i]=Math.max(.55,Math.min(1.4,L.sq[i]+L.sv[i]*dt))}
 const acc=I3.map(i=>lim((L.v[i]-pv[i])/dt,9000));pv=[...L.v];const f=unrot(I3.map(i=>-acc[i]*.02),L.r),wave=WAVE(T);
 LIMB.forEach((l,n)=>{if(!n)return;const d=l.d,t=[d[1]*f[2]-d[2]*f[1],d[2]*f[0]-d[0]*f[2],d[0]*f[1]-d[1]*f[0]];for(const i of I3){const goal=wave[n][i]*(fly+(n===1?dizzy*.8*(1-fly):0)),k=mix(l.k,190,fly);l.w[i]+=(t[i]+(goal-l.a[i])*k-mix(14,9,fly)*l.w[i])*dt;l.a[i]=lim(l.a[i]+l.w[i]*dt,n===1?.8:1.7)}});
 for(const v of me.V)for(const i of I3){v.w[i]+=(-v.o[i]*60-v.w[i]*6)*dt;v.o[i]+=v.w[i]*dt}
 still=sp<60&&Math.abs(L.r[2])<.12?still+dt:0;if(still>.7&&ok(me.img.body_0))go('free')}
const bend=v=>{let q=[v.x,v.y,v.z];const one=n=>{const l=LIMB[n],pv=me.piv[n],e=q.map((c,i)=>c-pv[i]),t=l.b?Math.min(1.25,Math.hypot(...e)/l.b):1;q=rot(e,l.a.map(a=>a*t)).map((c,i)=>c+pv[i])};if(v.l)one(v.l);if(v.l===2||v.l===3)one(1);return q};
/* ---------- physics: hair. Each guide hair from Blender is a damped 3D spring; the finger drags and parts it ---------- */
let pt=[0,0];const yawNow=()=>YAW[Math.round((cl(-tilt[0]*(clip?1-ease(Math.min(clip.t,2.1-clip.t)/.25):1)*(1-ease(lean.on)))+1)*8)];
function hair(dt){const a=[(tilt[0]-pt[0])/dt,(tilt[1]-pt[1])/dt];pt=[...tilt];for(const h of me.H){const k=h.len>3?46:95,sw=h.c===2?h.len*3.2:h.len*.5;h.u[0]-=a[0]*sw*dt*9;h.u[1]-=a[1]*sw*dt*7;let m=0;for(const i of I3){h.u[i]+=(-h.o[i]*k-h.u[i]*6.5)*dt;h.o[i]+=h.u[i]*dt;m+=h.o[i]**2}
  const d=I3.reduce((s,i)=>s+h.o[i]*h.n[i],0);if(d<0)for(const i of I3)h.o[i]-=h.n[i]*d*.8;m=Math.sqrt(m);const mx=h.len*.95;if(m>mx)for(const i of I3)h.o[i]*=mx/m}}
function stroke(x,y,dx,dy){handT=0;lean.gx=cl((x-240)/95+dx*.045);lean.gy=cl((235-y)/105-dy*.04);lean.vx+=dx*.05;lean.vy-=dy*.05;lean.vs+=Math.min(6,Math.hypot(dx,dy))*.012;const yaw=yawNow(),rad=44;for(const h of me.H){if(!faces(h,yaw))continue;const m=carry(h.p[1]),s=pr(seen(m[0],m[1],m[2],yaw)),ex=s[0]-x,ey=s[1]-y,d=Math.hypot(ex,ey);if(d>rad)continue;const w=(1-d/rad)**.7,gain=16*Math.min(1.6,.5+h.len*.35),part=2.6*w;
   const f=unrot([dx*gain/Q*w+ex/(d+6)*part*Math.min(1,Math.hypot(dx,dy)/3),-dy*gain/Q*w-ey/(d+6)*part*Math.min(1,Math.hypot(dx,dy)/3),1.2*w],[0,-yaw*RAD,0]);if(m[1]<me.piv[1][1]+.8&&f[1]>0)f[1]*=.3;for(const i of I3)h.u[i]+=f[i]}
 const s=Math.hypot(dx,dy);joy=Math.min(1,joy+s*.006);love+=s;if(love>200){love=0;floaters.push({x:x+(R()-.5)*30,y:y-20,t:0,s:3+R()*2})}}
/* light on a hair depends on its direction (Kajiya-Kay), so the sheen moves as hairs are pushed around */
const KEY=[-.42,.62,.66],dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],lit=(a,b)=>{const t=I3.map(j=>b[j]-a[j]),l=Math.hypot(...t)||1,d=dot(t,KEY)/l,s=Math.sqrt(Math.max(0,1-d*d));return[s,s**22]};
for(const n in VER)for(const h of VER[n].H)h.lit=lit(h.p[1],h.p[3]);
function carry(p){const on=lean.on>.5?1:0;if(!on)return p;const u=Math.round(lim(lean.x,1)*3)/3,h=Math.round(lim(lean.y,1)),y=p[1],zp=(q,c,rz,ry,rx)=>{let[a,b,d]=[q[0]-c[0],q[1]-c[1],q[2]-c[2]],k=Math.cos(rx),s=Math.sin(rx);[b,d]=[b*k-d*s,b*s+d*k];k=Math.cos(ry);s=Math.sin(ry);[a,d]=[a*k+d*s,-a*s+d*k];k=Math.cos(rz);s=Math.sin(rz);[a,b]=[a*k+b*s,-a*s+b*k];return[a+c[0],b+c[1],d+c[2]]};
 const nk=me.piv[1],e=v=>{v=Math.max(0,Math.min(1,v));return v*v*(3-2*v)},wh=e((y-nk[1]+1.5)/4),ws=e((y-3.5)/8),full=zp(p,[0,3.5,-1],8*u*RAD,7*u*RAD,(2-3*h)*RAD);let q=I3.map(i=>mix(p[i],full[i],Math.max(ws,wh)));if(wh>0){const n2=zp(nk,[0,3.5,-1],8*u*RAD,7*u*RAD,(2-3*h)*RAD),hd=zp(q,n2,9*u*RAD,15*u*RAD,(2-13*h)*RAD);q=I3.map(i=>mix(q[i],hd[i],wh))}return q}
/* is this patch of coat still towards the viewer once she has turned into the hand? */
function faces(h,yaw){const u=lean.on>.5?Math.round(lim(lean.x,1)*3)/3:0,t=((h.p[0][1]>me.piv[1][1]+.7?22:7)*u-yaw)*RAD;return h.n[2]*Math.cos(t)-h.n[0]*Math.sin(t)>.12}
/* the bib stays behind her chin, however it is brushed */
const chinAt=yaw=>{const p=carry([0,me.piv[1][1]-.6,6.5]);return pr(seen(p[0],p[1],p[2],yaw))};
function drawHair(){const yaw=yawNow(),chin=chinAt(yaw),c=Math.cos(-yaw*RAD),s=Math.sin(-yaw*RAD);g.lineCap='round';let n=0;for(const h of me.H){const b=Math.hypot(...h.o)/h.len;if(b<.09||!faces(h,yaw))continue;const al=ease((b-.09)/.3);
  /* bend towards the tip, then restore segment lengths so hairs swing instead of stretching */
  const q=[h.p[0]];for(let i=1;i<4;i++){const e=(i/3)**1.4,t=I3.map(j=>h.p[i][j]+h.o[j]*e-q[i-1][j]),l=Math.hypot(...t)||1;q.push(I3.map(j=>q[i-1][j]+t[j]/l*h.seg[i-1]))}
  const mv=carry(h.p[0]),mt=carry(h.p[3]),root=I3.map(i=>mv[i]-h.p[0][i]),tipd=I3.map(i=>mt[i]-h.p[3][i]);for(let i=0;i<4;i++)q[i]=I3.map(j=>q[i][j]+mix(root[j],tipd[j],i/3));if(h.p[0][1]<me.piv[1][1]+.8&&q.some(e=>{const a=pr(seen(e[0],e[1],e[2],yaw));return a[1]<chin[1]&&Math.abs(a[0]-chin[0])<58}))continue;const L2=lit(q[1],q[3]),pale=h.col[0]>120,gain=Math.max(pale?.93:.8,Math.min(1.4,1+(L2[0]-h.lit[0])*(pale?.3:.75))),spec=(L2[1]-h.lit[1])*(h.c===1?26:58),lift=dot(h.o,h.n)/h.len;
  for(const k of h.kids){const m=gain*(pale?.62+k[3]*.4:k[3])*(1+lift*.12);for(let i=0;i<3;i++){const e=m*(pale?.93+i*.05:.74+i*.16),f=1-i*.14,v=1-(i+1)*.14,A=pr(seen(q[i][0]+k[0]*f,q[i][1]+k[1]*f,q[i][2]+k[2]*f,yaw)),B=pr(seen(q[i+1][0]+k[0]*v,q[i+1][1]+k[1]*v,q[i+1][2]+k[2]*v,yaw));
    g.strokeStyle=`rgba(${h.col[0]*e+spec|0},${h.col[1]*e+spec*.96|0},${h.col[2]*e+spec*.92|0},${al*(.62-i*.1)})`;g.lineWidth=1.9-i*.45;g.beginPath();g.moveTo(A[0],A[1]);g.lineTo(B[0],B[1]);g.stroke()}n++}}return n}
/* ---------- step ---------- */
function step(dt){T+=dt;for(const i of[0,1])tilt[i]+=(aim[i]-tilt[i])*Math.min(1,dt*9);const gx=tilt[0]*1500,gy=-1100+tilt[1]*500;glow*=.88;pop*=.9;joy=Math.max(0,joy-dt*.42);wagP+=dt*(9+joy*11);
 for(const h of floaters)h.t+=dt;while(floaters.length&&floaters[0].t>1.6)floaters.shift();
 if(act){actT+=dt;if(act==='feed'&&actT>2.4){act='';hearts=Math.min(3,hearts+1);joy=1}}
 if(mode==='spill')spill(dt,gx,gy);else if(mode==='blocks'){if(T>1.4)ragdoll(dt,gx,gy)}
 else if(mode==='free'){hair(dt);handT+=dt;const held=(press&&press.moved&&!pushing)||handT<.18;if(!held){lean.gx=0;lean.gy=0}lean.vx+=((lean.gx-lean.x)*95-lean.vx*9)*dt;lean.vy+=((lean.gy-lean.y)*95-lean.vy*9)*dt;lean.vs+=(-lean.sq*170-lean.vs*9)*dt;lean.x+=lean.vx*dt;lean.y+=lean.vy*dt;lean.sq+=lean.vs*dt;const calmed=!held&&Math.abs(lean.x)+Math.abs(lean.y)<.12;lean.on=calmed||clip||closing||pushing?Math.max(0,lean.on-dt*7):held?Math.min(1,lean.on+dt*7):lean.on;rv=closing?rv-dt*3.4:Math.min(1,rv+dt*.72);if(closing&&rv<=0){go('blocks');T=9;launch();return}
  if(clip){clip.t+=dt;if(clip.t>2.1)clip=null}
  if(rv>=1&&!press&&!clip&&(nextIdle-=dt)<0){nextIdle=6+R()*5;R()<.45?call():joy=Math.max(joy,.7)}
  if(press&&!press.moved&&T-press.t>.28)pushing=true;
  if(pushing){if(press||push>.5)push+=dt*(push>.5?1.5:.95);else{push-=dt*4;if(push<=0){push=0;pushing=false}}if(push>=1){go('pet');joy=1}}}}
/* ---------- drawing ---------- */
const FC=FN.map(n=>{const i=n.findIndex(Boolean),u=[0,0,0],w=[0,0,0];u[(i+1)%3]=1;w[(i+2)%3]=1;return[[1,1],[1,-1],[-1,-1],[-1,1]].map(([a,b])=>n.map((e,j)=>e+u[j]*a+w[j]*b))});
const shade=(n,c,m,x)=>{const k=Math.max(0,-n[0]*.35+n[1]*.55+n[2]*.72),rim=Math.max(0,n[0]*.9+n[1]*.25-n[2]*.1)*x,cool=Math.max(0,-n[0]*.9-n[2]*.1)*x,b=(.35+k*.8)*m;return`rgb(${c[0]*b+rim*96+k*10*x|0},${c[1]*b+rim*42+cool*26+k*10*x|0},${c[2]*b+rim*14+cool*74+k*13*x|0})`};
function cubes(list){list.sort((a,b)=>a.p[2]-b.p[2]);g.lineWidth=.7;for(const c of list){const h=c.s/2;for(let i=0;i<6;i++){if(c.f>>i&1)continue;const n=rot(FN[i],c.r);if(n[2]<-.12)continue;g.fillStyle=g.strokeStyle=shade(n,c.c,c.m,c.x??1);g.beginPath();FC[i].forEach((e,j)=>{const t=rot([e[0]*h,e[1]*h,e[2]*h],c.r),a=pr([c.p[0]+t[0],c.p[1]+t[1],c.p[2]+t[2]]);j?g.lineTo(...a):g.moveTo(...a)});g.closePath();g.fill();g.stroke()}}}
const rr=(x,y,w,h,r)=>{g.beginPath();g.roundRect(x,y,w,h,r)},HEART=[[[1,0],[3,0],[0,1],[2,1],[4,1],[1,2],[3,2],[2,3]],[[1,0],[3,0],[0,1],[1,1],[2,1],[3,1],[4,1],[1,2],[2,2],[3,2],[2,3]]],eyeBox=(x,y)=>y>=8&&y<=11&&(x>=11&&x<=14||x>=21&&x<=24);
/* the black frame has depth: the LCD sits below it, so tilting slides it and reveals the inner walls */
function lcd(pet,shadow=0,ghost=0){const nt=act==='sleep'&&pet,{o,w,p,x:X,y:Y}=LCD,dx=-tilt[0]*9,dy=tilt[1]*9;g.save();rr(o,o,w,w,26);g.clip();const wl=g.createLinearGradient(o,o,o+w,o+w);wl.addColorStop(0,'#2c2c2f');wl.addColorStop(.5,'#141416');wl.addColorStop(1,'#3a3a3e');g.fillStyle=wl;g.fillRect(o,o,w,w);
 rr(o+7+dx,o+7+dy,w-14,w-14,21);g.clip();g.save();g.translate(dx,dy);g.fillStyle=nt?'#59624a':'#a7b28b';g.fillRect(o-9,o-9,w+18,w+18);g.fillStyle='#0000000b';for(let x=X-16;x<o+w;x+=p)g.fillRect(x-1,o,1,w);for(let y=Y-64;y<o+w;y+=p)g.fillRect(o,y-1,w,1);
 if(ghost){g.fillStyle=`rgba(60,70,44,${ghost})`;ART.forEach((l,cy)=>[...l].forEach((ch,cx)=>{if(ch==='#')g.fillRect(X+cx*p,Y+cy*p,7,7)}))}
 if(pet){const px=[],hop=joy>.3&&!nt?Math.max(0,Math.sin(T*16))*1.99|0:0,bob=!calm&&!nt&&Math.sin(T*3.4)>.25?1:0,bl=nt||T%3.7<.14,wag=!calm&&!nt&&Math.sin(T*(joy>.3?22:9))>0;
  ART.forEach((l,cy)=>[...l].forEach((ch,cx)=>{if(bl&&eyeBox(cx,cy)?cy===10:ch!=='#')return;px.push([cx+(cx>=28&&cy>=19&&cy<24&&wag?-1:0),cy+(cy<19?bob:0)-hop])}));
  for(let h=0;h<3;h++)for(const[a,b]of HEART[h<hearts?1:0])px.push([a+1+h*6,b-5]);
  if(act==='feed'&&actT<2){const y=Math.min(18,-5+actT*26|0);for(const[a,b]of[[0,0],[0,2],[1,1],[2,1],[3,1],[4,1],[5,1],[6,0],[6,2]])if(a<7-Math.max(0,actT-1.1)*8)px.push([3+a,y+b])}
  if(nt)for(const[i,z]of[[0,3],[1,4]]){const x=26+i*4,y=-2-i*2+((T*2+i*3)%6|0)%2;for(let a=0;a<z;a++)px.push([x+a,y],[x+a,y+z-1],[x+a,y+z-1-a])}
  const sx=3-tilt[0]*10,sy=4+tilt[1]*10,pp=pop*10;g.fillStyle=nt?'#434b3699':'#7f8a66aa';for(const[x,y]of px)g.fillRect(X+x*p+sx+pp,Y+y*p+sy+pp,7,7);g.fillStyle=nt?'#141810':'#242a1c';for(const[x,y]of px)g.fillRect(X+x*p,Y+y*p,7,7)}
 g.restore();if(shadow&&ok(me.img.shadow)){g.globalAlpha=shadow*.6;g.drawImage(me.img.shadow,30-tilt[0]*24+L.p[0],14+tilt[1]*14-L.p[1],W,W);g.globalAlpha=1}
 const top=g.createLinearGradient(0,o,0,o+46);top.addColorStop(0,'#0000006b');top.addColorStop(1,'#0000');g.fillStyle=top;g.fillRect(o,o,w,46);const l=g.createLinearGradient(o+tilt[0]*150,o,o+w*.8+tilt[0]*150,o+w);l.addColorStop(.3,'#ffffff00');l.addColorStop(.42,`rgba(255,255,255,${.17+pop*.5})`);l.addColorStop(.5,'#ffffff00');g.fillStyle=l;g.fillRect(o-20,o-20,w+40,w+40);g.restore()}
const pool=(a,x=0)=>{const s=g.createRadialGradient(240+x,476,4,240+x,476,170);s.addColorStop(0,`rgba(238,122,34,${a})`);s.addColorStop(1,'rgba(238,122,34,0)');g.fillStyle=s;g.fillRect(0,306,W,174)};
/* rv: how much fur is uncovered. s: how far she has been pushed back towards the pixels */
function drawBlocks(rv,s=0){const q=Q*(1-.27*fly),out=[],a=mode==='blocks'?T:9,yaw=mode==='free'?yawNow():-tilt[0]*24,back=ease((s-.35)/.6),tr=clip?headTilt():0;if(mode==='free')LIMB[1].a[2]=-tr*RAD;
 for(const v of me.V){const fl=rv>0?ease((rv*1.45-v.dl)/.3):0;if(fl>=1)continue;const b=bend(v);let p=rot(I3.map(i=>(b[i]-(i===1?11:0)+v.o[i])*q*L.sq[i]),L.r);p=[p[0]+L.p[0],p[1]+L.p[1]+(11-TY)*Q,p[2]+L.p[2]];let sz=q,r=v.l?L.r.map((e,i)=>e+LIMB[v.l].a[i]):L.r,f=v.f,c=COL[v.k],m=v.sh,x=1;
  p=view(p,yaw);r=[r[0]+PITCH,r[1]-yaw*RAD,r[2]];
  if(a<1.4){f=0;if(v.from){const t=ease((a-v.sd)/.8),w=(1-t)*Math.sin(t*3.14)*140,k=v.x+v.y+a*7,e=v.from;p=[mix(e[0],p[0],t)+Math.cos(k)*w,mix(e[1],p[1],t)+Math.sin(k)*w*.6,mix(e[2],p[2],t)+Math.sin(k)*w*.6];r=r.map((n,i)=>mix([5,4,0][i],n,t));sz=mix(10,q,t)}else{const t=ease((a-v.sd-.5)/.35);if(!t)continue;sz=q*t}}
  if(fl>0){f=0;p=[p[0]+v.x*fl*2.4,p[1]+fl*(8+v.sh*14),p[2]+fl*28];r=[r[0]+fl*1.6,r[1]+fl*1.3,r[2]];sz*=1-fl}
  if(back>0){f=0;const t=ease(back*1.5-v.dl*.5);if(v.px){const h=home(v.px),d=[-tilt[0]*9,-tilt[1]*9];p=[mix(p[0],h[0]+d[0],t),mix(p[1],h[1]+d[1],t),mix(p[2],0,t)];r=r.map(n=>n*(1-t));sz=mix(sz,7,t);c=c.map((n,i)=>mix(n,[36,42,28][i],t));x=1-t;m=mix(m,1.05,t)}else{sz*=1-ease(t*1.7);p[2]*=1-t;if(sz<.4)continue}}
  if(Math.abs(v.o[0])+Math.abs(v.o[1])>.08)f=0;out.push({p,r,s:sz*1.03,c,m,x,f})}cubes(out)}
const headTilt=()=>{const t=clip.t;return 16*ease(Math.min(t/.32,(2.1-t)/.38))};
let shown={};function fur(alpha){const yaw=yawNow(),I=me.img,amp=calm?0:Math.min(1,joy*1.5),wa=WAG.reduce((b,a)=>Math.abs(a-24*amp*Math.sin(wagP))<Math.abs(b-24*amp*Math.sin(wagP))?a:b),t=clip&&Math.abs(yaw)<3?TILT[Math.round(headTilt()/4)]:0,b0=t?I['tilt_'+t]:I['body_'+yaw];let b=b0;if(lean.on>.5&&!t){const p=I[`pose_${Math.round(lim(lean.x,1)*3)}_${Math.round(lim(lean.y,1))}`];if(ok(p))b=p}if(ok(b))shown[who]=b;
 /* between rendered poses a small live shear and squash keeps the movement continuous */
 const on=ease(lean.on),fx=on*(lean.x-Math.round(lim(lean.x,1)*3)/3)*.17,fy=on*(lean.y-Math.round(lim(lean.y,1)))*.035-lean.sq;g.save();g.translate(240,446);g.transform(1-fy*.5,0,-fx,1+fy,0,0);g.translate(-240,-446);
 g.globalAlpha=alpha;const a=yaw*RAD;if(ok(I['tail_'+wa]))g.drawImage(I['tail_'+wa],Q*.93*(9*(Math.cos(a)-1)+5.4*Math.sin(a)),0);if(shown[who])g.drawImage(shown[who],0,0);if(rv>=1&&!t)drawHair();g.restore();g.globalAlpha=1}
function draw(){g.fillStyle='#000';g.fillRect(0,0,W,W);
 if(mode==='pet')lcd(true);
 if(mode==='spill'){lcd(false,0,.1);cubes(me.SP.map(c=>({p:c.p,r:c.r,s:c.s,c:T<c.d?[36,42,28]:COL[0],m:1.25,f:0})))}
 if(mode==='blocks'){lcd(false,ease(T/1.4)*(1-fly*.4),.1);pool(.2+glow*.45,L.p[0]);drawBlocks(0)}
 if(mode==='free'){const cover=ease(push/.32),r=Math.min(rv,1-cover),j=push>0&&push<.4?Math.sin(T*70)*push*5:0,z=1-.13*ease(push/.35)*(1-ease((push-.55)/.35));lcd(false,1-ease((push-.4)/.5),.1+push*.35);pool(.2*(1-push));g.save();g.translate(240+j,250);g.scale(z,z);g.translate(-240,-250);if(r>0)fur(Math.min(1,r/.16));if(r<1)drawBlocks(r,push);g.restore()}
 for(const h of floaters){g.globalAlpha=Math.max(0,1-Math.max(0,h.t-1)/.6);for(const[a,b]of HEART[1]){g.fillStyle='#0008';g.fillRect(h.x+a*h.s+2,h.y+b*h.s-h.t*60+2,h.s,h.s);g.fillStyle='#ffd9b0';g.fillRect(h.x+a*h.s,h.y+b*h.s-h.t*60,h.s-.5,h.s-.5)}g.globalAlpha=1}
 $('dev').style.transform=`rotateY(${tilt[0]*24}deg) rotateX(${-tilt[1]*20}deg)`}
/* ---------- input ---------- */
let dr=null;const st=$('stage'),spot=e=>{const b=$('c').getBoundingClientRect();return[(e.clientX-b.left)/b.width*W,(e.clientY-b.top)/b.height*W]};
const onHer=(x,y)=>Math.hypot((x-240)/118,(y-285)/185)<1;
st.addEventListener('pointerdown',e=>{st.setPointerCapture(e.pointerId);const p=spot(e);if(mode==='free'&&rv>=1&&onHer(...p)&&!pushing){press={x:p[0],y:p[1],sx:p[0],sy:p[1],t:T,moved:false};return}dr=[e.clientX,e.clientY,...aim]});
st.addEventListener('pointermove',e=>{if(press){const p=spot(e);if(!press.moved&&Math.hypot(p[0]-press.sx,p[1]-press.sy)>9&&!pushing)press.moved=true;if(press.moved)stroke(p[0],p[1],p[0]-press.x,p[1]-press.y);press.x=p[0];press.y=p[1];return}if(dr)aim=[cl(dr[2]+(e.clientX-dr[0])/170),cl(dr[3]-(e.clientY-dr[1])/170)]});
for(const t of['pointerup','pointercancel'])st.addEventListener(t,()=>{press=null;dr=null;aim=[0,0]});
const kick=()=>{shake();aim=[(R()-.5)*1.4,(R()-.5)*.8];setTimeout(()=>{if(!dr)aim=[0,0]},220)};
$('shake').onclick=kick;$('call').onclick=call;$('push').onclick=()=>{if(mode==='free'&&rv>=1){clip=null;pushing=true;push=.51}};$('feed').onclick=()=>{act='feed';actT=0};$('sleep').onclick=()=>{act=act==='sleep'?'':'sleep';$('sleep').textContent=act?'Wake':'Sleep'};
const pick=n=>{who=n;me=VER[n];for(const x of['toy','real'])$('v-'+x).setAttribute('aria-pressed',x===n);if(mode==='spill')go('spill');if(mode==='blocks'){const t=T;go('blocks');T=Math.max(t,1.5)}if(mode==='free'){go('free');rv=.999}};for(const n of['toy','real'])$('v-'+n).onclick=()=>pick(n);
for(const m of MODES)$('j-'+m[0]).onclick=()=>{act='';$('sleep').textContent='Sleep';L.p=[0,0,0];L.r=[0,0,0];L.sq=[1,1,1];fly=0;for(const c of me.SP)c.p=home(c);go(m[0])};
addEventListener('keydown',e=>{const k={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,1],ArrowDown:[0,-1]}[e.key];if(k){aim=[cl(aim[0]+k[0]*.25),cl(aim[1]+k[1]*.25)];e.preventDefault()}if(e.key===' '&&e.target.tagName!=='BUTTON'){kick();e.preventDefault()}});
pick('real');go('pet');pop=0;let last=performance.now();const loop=n=>{let d=Math.min(.05,(n-last)/1000);last=n;if(!window.__hold){for(;d>.001;d-=1/60)step(Math.min(d,1/60));draw()}requestAnimationFrame(loop)};requestAnimationFrame(loop);
/* used by check.sh to step to an exact moment */
window.__pick=pick;window.__sim=(n,s,x,y)=>{aim=[x||0,y||0];if(s)shake();for(let i=0;i<n;i++)step(1/60);draw();return{mode,T:+T.toFixed(2),rv:+rv.toFixed(2),push:+push.toFixed(2),bad:me.SP.some(c=>c.p.some(isNaN))||L.p.some(isNaN)||me.H.some(h=>h.o.some(isNaN))||LIMB.some(l=>l.a.some(isNaN))}};
window.__stroke=(x,y,dx,dy,n)=>{for(let i=0;i<n;i++){stroke(x+dx*i,y+dy*i,dx,dy);step(1/60)}draw();return{lean:[+lean.x.toFixed(2),+lean.y.toFixed(2),+lean.on.toFixed(2)],joy:+joy.toFixed(2),lines:drawHair()}};
window.__hold_push=n=>{press={x:240,y:250,sx:240,sy:250,t:T,moved:false};const r=__sim(n);press=null;return r};
}
