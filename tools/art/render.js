// Ray-marches every weapon / hand / target sprite to PNG. Usage: node render.js <outdir> [name...]
const {chromium}=require('playwright'),fs=require('fs'),path=require('path');
const out=process.argv[2]||'raw',only=process.argv.slice(3);fs.mkdirSync(out,{recursive:true});
const poly=(n,pts)=>{const N=pts.length;return `float ${n}(vec2 p){vec2 v[${N}]=vec2[${N}](${pts.map(a=>`vec2(${a[0].toFixed(1)},${a[1].toFixed(1)})`).join(',')});
float d=dot(p-v[0],p-v[0]);float s=1.;for(int i=0,j=${N-1};i<${N};j=i,i++){vec2 e=v[j]-v[i],w=p-v[i];vec2 b=w-e*clamp(dot(w,e)/dot(e,e),0.,1.);d=min(d,dot(b,b));
bvec3 c=bvec3(p.y>=v[i].y,p.y<v[j].y,e.x*w.y>e.y*w.x);if(all(c)||all(not(c)))s=-s;}return s*sqrt(d);}\n`};
const P=[
poly('pFrame',[[6,0],[6,-10],[14,-15],[74,-16],[78,-17],[116,-17],[121,-30],[126,-62],[137,-106],[187,-104],[184,-86],[185,-70],[178,-52],[172,-34],[173,-24],[182,-18],[192,-10],[190,0]]),
poly('pGuard',[[72,-14],[67,-20],[66,-42],[71,-47],[112,-48],[124,-40],[124,-14]]),
poly('pGuardIn',[[78,-17],[74,-22],[73,-39],[76,-42],[108,-42],[116,-36],[117,-17]]),
poly('pTrig',[[97,-14],[107,-14],[104,-24],[106,-33],[103,-37],[98,-30],[95,-22]]),
poly('pMagB',[[0,0],[34,0],[56,-100],[21,-100]]),
poly('pLower',[[118,0],[232,0],[250,4],[250,-14],[238,-22],[222,-26],[206,-28],[196,-26],[150,-26],[148,-34],[116,-34],[114,-20]]),
poly('pGripR',[[206,-24],[228,-24],[238,-40],[256,-88],[232,-92],[216,-52]]),
poly('pRMag',[[0,0],[31,0],[30,-40],[24,-80],[13,-116],[-18,-108],[-8,-76],[-1,-40]]),
poly('pStock',[[262,24],[330,24],[338,14],[338,-46],[322,-46],[314,-16],[262,2]])].join('');
const COMMON=`#version 300 es
precision highp float;out vec4 o;uniform vec2 R;
float smin(float a,float b,float k){float h=max(k-abs(a-b),0.)/k;return min(a,b)-h*h*k*.25;}
float box(vec3 p,vec3 b,float r){vec3 q=abs(p)-b+r;return length(max(q,0.))+min(max(q.x,max(q.y,q.z)),0.)-r;}
float box2(vec2 p,vec2 b){vec2 q=abs(p)-b;return length(max(q,0.))+min(max(q.x,q.y),0.);}
float cap(vec3 p,vec3 a,vec3 b,float r1,float r2){vec3 pa=p-a,ba=b-a;float h=clamp(dot(pa,ba)/dot(ba,ba),0.,1.);return length(pa-ba*h)-mix(r1,r2,h);}
float ell(vec3 p,vec3 r){float k0=length(p/r),k1=length(p/(r*r));return k0*(k0-1.)/k1;}
float ext(float d,float z,float h,float r){vec2 w=vec2(d+r,abs(z)-h+r);return min(max(w.x,w.y),0.)+length(max(w,0.))-r;}
float cylz(vec3 p,float r,float h){return ext(length(p.xy)-r,p.z,h,.5);}
float cylx(vec3 p,float r,float h){return ext(length(p.yz)-r,p.x,h,.5);}
vec2 U(vec2 a,vec2 b){return a.x<b.x?a:b;}
float hash(vec2 p){return fract(sin(dot(p,vec2(12.9,78.2)))*43758.5);}
`+P;
// materials: 1 polymer 2 slide 3 brass 4 glove 5 navy sleeve 6 white 7 skin 8 hair 9 cloth A 10 cloth B 11 jeans 12 hi-vis 13 dark detail 14 copper 15 steel 16 boots
const MAT=`uniform vec3 cA,cB,cC;
vec4 mat(float m){ // rgb, spec
 if(m<1.5)return vec4(.115,.12,.13,.25);if(m<2.5)return vec4(.17,.18,.2,.8);if(m<3.5)return vec4(.85,.6,.2,.9);if(m<4.5)return vec4(.1,.105,.115,.2);
 if(m<5.5)return vec4(.06,.1,.21,.05);if(m<6.5)return vec4(1.,1.,.95,0.);if(m<7.5)return vec4(.72,.47,.34,.08);if(m<8.5)return vec4(.09,.06,.04,.1);
 if(m<9.5)return vec4(cA,.03);if(m<10.5)return vec4(cB,.03);if(m<11.5)return vec4(cC,.03);if(m<12.5)return vec4(.8,.95,.1,.1);if(m<13.5)return vec4(.03,.03,.035,.3);
 if(m<14.5)return vec4(.75,.36,.2,.9);if(m<15.5)return vec4(.5,.52,.55,1.);if(m<16.5)return vec4(.05,.045,.04,.1);
 if(m<17.5)return vec4(.85,.55,.1,1.);if(m<18.5)return vec4(.92,.7,.08,.2);if(m<19.5)return vec4(.22,.13,.05,.1);if(m<20.5)return vec4(.7,.07,.05,.9);if(m<21.5)return vec4(.08,.5,.5,.9);
 if(m<22.5)return vec4(.25,1.,.35,.6);if(m<23.5)return vec4(.045,.047,.052,.12);if(m<24.5)return vec4(.75,.76,.78,.6);if(m<25.5)return vec4(.93,.86,.62,.1);if(m<26.5)return vec4(.2,.5,.14,.15);if(m<27.5)return vec4(.03,.06,.09,.9);return vec4(.14,.2,.09,.02);}
`;
const MAIN=(cam)=>`
vec3 nor(vec3 p){vec2 e=vec2(${cam.e||.15},0);return normalize(vec3(map(p+e.xyy).x-map(p-e.xyy).x,map(p+e.yxy).x-map(p-e.yxy).x,map(p+e.yyx).x-map(p-e.yyx).x));}
void main(){vec2 u=gl_FragCoord.xy;u.y=R.y-u.y;vec3 ro,rd;${cam.ray}
 float t=0.,m=0.;bool hit=false;for(int i=0;i<150;i++){vec2 h=map(ro+rd*t);if(h.x<.04){hit=true;m=h.y;break;}t+=h.x*.8;if(t>${cam.far}.)break;}
 if(!hit){o=vec4(0);return;}
 vec3 p=ro+rd*t,n=nor(p);vec4 a=mat(m);vec3 L=normalize(vec3(-.45,.8,.55)),V=-rd,H=normalize(L+V);
 float ao=1.;for(int i=1;i<5;i++){float q=float(i)*${cam.ao||3}.;ao-=max(0.,(q-map(p+n*q).x)/q)*.16;}ao=clamp(ao,.15,1.);
 float df=max(dot(n,L),0.),sp=pow(max(dot(n,H),0.),28.),rim=pow(1.-max(dot(n,V),0.),3.)*max(n.y*.6+.4,0.);
 vec3 c=a.rgb*(.26*ao+1.0*df*ao+.25*max(dot(n,vec3(.7,.1,.6)),0.))+a.w*(sp*.5+rim*.3)*ao;
 if(m>5.5&&m<6.5)c=a.rgb;
 o=vec4(pow(c,vec3(1./1.75)),1);}`;
// side view: px -> mm; ortho. ox,oy = mm at texture origin, s = mm/px
const side=(ox,oy,s)=>({ray:`ro=vec3(${ox.toFixed(1)}+u.x/SS*${s},${oy.toFixed(1)}-u.y/SS*${s},120.);rd=vec3(0,0,-1);`,far:260});
const fp=(cx,cy,s,d)=>({ray:`ro=vec3(0,0,${d}.);rd=normalize(vec3((u.x/SS-${cx}.)/${s},-(u.y/SS-${cy}.)/${s},-${d}.));`,far:1000});
const S={};
const GS=1.36;
S.g17_slide={w:142,h:24,cam:side(-3,29,GS),map:`vec2 map(vec3 p){float d=ext(box2(p.xy-vec2(93,13),vec2(93,13)),p.z,12.7,2.);
 float bev=(p.y-26.+ (abs(p.z)-8.)*.9)*.74;d=max(d,bev);
 if(p.x>146.&&p.x<181.)d=max(d,-box(vec3(mod(p.x-146.,5.)-2.5,p.y-13.,p.z-13.),vec3(1.1,10.,1.4),.2));
 if(p.x>8.&&p.x<26.)d=max(d,-box(vec3(mod(p.x-8.,5.)-2.5,p.y-13.,p.z-13.),vec3(1.1,10.,1.4),.2));
 d=max(d,-(p.y-3.+max(0.,-(p.x-10.))*.7)*step(p.x,3.)-9.);
 vec2 r=vec2(d,2.);r=U(r,vec2(box(p-vec3(177,28,0),vec3(6,3,9),.5),13.));r=U(r,vec2(box(p-vec3(9,28,0),vec3(3.2,3,2.),.5),13.));return r;}`};
S.g17_barrel={w:96,h:14,cam:side(-3,20,GS),map:`vec2 map(vec3 p){float d=cylx(p-vec3(56,11,0),6.6,56.);float h=box(p-vec3(96,12,0),vec3(16,8,9),1.);vec2 r=vec2(min(d,h),15.);return U(r,vec2(cylx(p-vec3(50,1.5,0),3.2,50.),1.));}`};
S.g17_frame={w:146,h:84,cam:side(-3,3,GS),map:`vec2 map(vec3 p){float f=pFrame(p.xy);float w=mix(13.2,15.2,smoothstep(-20.,-40.,p.y));float d=ext(f,p.z,w,3.5);
 float g=ext(max(pGuard(p.xy),-pGuardIn(p.xy)),p.z,6.,2.);d=min(d,g);
 if(p.y<-48.&&f<-5.&&p.y>-101.){vec2 q=mod(p.xy*mat2(.7,.7,-.7,.7),4.2)-2.1;d+=.7*smoothstep(1.5,.7,length(q));}
 if(p.x>14.&&p.x<60.)d=max(d,-box(vec3(mod(p.x,11.)-5.5,p.y+16.,p.z),vec3(1.6,2.4,20),.3)); 
 vec2 r=vec2(d,1.);r=U(r,vec2(ext(pTrig(p.xy),p.z,4.,1.5),13.));
 r=U(r,vec2(box(p-vec3(127,-3.5,15.),vec3(14,2.6,1.6),1.),2.));r=U(r,vec2(box(p-vec3(82,-6,14.),vec3(4,2.2,1.6),1.),2.));
 r=U(r,vec2(box(p-vec3(129,-34,15.6),vec3(4.5,5.5,2.2),1.2),2.));r=U(r,vec2(cylz(p-vec3(104,-7,0),2.2,14.2),15.));r=U(r,vec2(cylz(p-vec3(160,-14,0),1.8,14.6),15.));return r;}`};
S.g17_mag={w:44,h:84,cam:side(-3,9,GS),map:`vec2 map(vec3 p){float d=ext(pMagB(p.xy),p.z,10.5,2.);
 vec2 k=p.xy-vec2(38,-101);k=mat2(.97,-.0,.0,1.)*k;d=min(d,box(vec3(k,p.z),vec3(20,4,13),1.5));
 vec2 r=vec2(d,1.);float y=-p.y;float xc=17.+y*.21;if(y>12.&&y<92.)r=U(r,vec2(length(vec3(p.x-xc-7.,mod(y-12.,10.)-5.,p.z-10.8))-1.5,13.));
 r=U(r,vec2(cap(p,vec3(11,3,0),vec3(26,2.,0),4.6,4.6),3.));r=U(r,vec2(cap(p,vec3(4,3.5,0),vec3(11,3,0),1.8,4.4),14.));return r;}`};
const AS=1.3;
S.acar_body={w:256,h:104,cam:side(4,46,AS),map:`vec2 map(vec3 p){
 float up=box(p-vec3(184,14,0),vec3(68,14,14),4.);up=min(up,box(p-vec3(170,31,0),vec3(166,3.5,10),1.));
 if(p.x<338.)up=max(up,-box(vec3(mod(p.x,10.)-5.,p.y-34.5,p.z),vec3(2.4,2.6,30),.3));
 float hg=box(p-vec3(56,13,0),vec3(59,17,17),7.);hg=max(hg,-box(vec3(mod(p.x+2.,30.)-15.,p.y-13.,p.z-17.),vec3(10.,3.2,5),2.5));
 float d=min(up,hg);float lo=ext(pLower(p.xy),p.z,12.5,2.);lo=min(lo,ext(pGripR(p.xy),p.z,13.,4.));
 float gd=ext(max(box2(p.xy-vec2(180,-34),vec2(30,15)),-box2(p.xy-vec2(181,-32),vec2(26,12.5))),p.z,5.,1.5);lo=min(lo,gd);
 float tube=cylx(p-vec3(290,13,0),14.5,45.);float st=ext(pStock(p.xy),p.z,16.,4.);
 vec2 r=vec2(d,2.);r=U(r,vec2(lo,2.));r=U(r,vec2(tube,1.));r=U(r,vec2(st,1.));
 r=U(r,vec2(ext(pTrig(vec2(p.x+78.,p.y+13.)-vec2(156,0)+vec2(0,0)+vec2(0,0)+vec2(0,0)),p.z,4.,1.5),13.));
 r=U(r,vec2(box(p-vec3(152,-3,14),vec3(5,9,2.6),1.5),15.));r=U(r,vec2(box(p-vec3(152,8,14),vec3(3,5,2),1.),2.));
 r=U(r,vec2(cylz(p-vec3(208,-9,0),4.5,14.),1.));r=U(r,vec2(box(p-vec3(202,-9,14),vec3(8,2.2,2.),1.),15.));
 r=U(r,vec2(cylz(p-vec3(130,-7,0),3.,13.6),15.));r=U(r,vec2(cylz(p-vec3(232,-6,0),3.,13.6),15.));
 r=U(r,vec2(ext(length(p.xy-vec2(142,-18))-4.2,p.z,14.5,1.),1.));
 r=U(r,vec2(box(p-vec3(178,41,0),vec3(26,6,12),2.),1.));return r;}`};
S.acar_optic={w:48,h:30,cam:side(147,76,AS),map:`vec2 map(vec3 p){float d=box(p-vec3(178,54,0),vec3(26,16,17),4.);d=max(d,-box(p-vec3(178,56,17),vec3(18,8,3),3.));vec2 r=vec2(d,1.);r=U(r,vec2(cylz(p-vec3(178,56,0),6.,18.5),2.));return r;}`};
S.acar_ch={w:44,h:12,cam:side(238,29,AS),map:`vec2 map(vec3 p){float d=box(p-vec3(256,22,0),vec3(16,3.6,7),1.);d=min(d,box(p-vec3(265,22,8),vec3(6,5.4,9),2.));if(p.x>258.)d=max(d,-box(vec3(mod(p.x,3.4)-1.7,p.y-22.,p.z-17.),vec3(.7,6,1.2),.2));return vec2(d,15.);}`};
S.acar_mag={w:46,h:100,cam:side(-22,10,AS),map:`vec2 map(vec3 p){float d=ext(pRMag(p.xy),p.z,11.,2.5);if(p.y<-34.&&p.y>-100.)d=max(d,-box(vec3(p.x,mod(p.y,9.)-4.5,p.z-11.),vec3(40,1.6,1.),.3));
 d=min(d,box(vec3((p.xy-vec2(-2,-113))*mat2(.97,.24,-.24,.97),p.z),vec3(18,4,13),1.5));vec2 r=vec2(d,1.);
 r=U(r,vec2(cap(p,vec3(8,3,0),vec3(28,3,0),4.4,4.7),3.));r=U(r,vec2(cap(p,vec3(-4,3.2,0),vec3(7,3,0),.9,2.8),14.));return r;}`};
S.round9={w:22,h:9,cam:side(-1,6,1.4),map:`vec2 map(vec3 p){vec2 r=vec2(cylx(p-vec3(19,0,0),4.9,9.5),3.);r=U(r,vec2(cap(p,vec3(6,0,0),vec3(12,0,0),2.4,4.5),14.));return U(r,vec2(cylx(p-vec3(28,0,0),4.2,1.),15.));}`};
// hands
const hands=`float handR(vec3 p){float d=ell(p-vec3(15,-70,4),vec3(19,29,30));d=smin(d,cap(p,vec3(4,-50,20),vec3(-13,-47,-42),11.,8.),12.);
 for(int i=0;i<3;i++){float f=float(i);d=smin(d,cap(p,vec3(34.-f*2.,-58.-f*18.,-4),vec3(10,-60.-f*18.,-54),9.4,8.5),2.5);}return smin(d,cap(p,vec3(20,-88,18),vec3(36,-112,70),22.,21.),16.);}
float handL(vec3 p){float d=ell(p-vec3(-25,-80,-8),vec3(15,31,31));d=smin(d,cap(p,vec3(-26,-60,8),vec3(-18,-42,-72),11.,7.5),12.);
 for(int i=0;i<4;i++){float f=float(i);d=smin(d,cap(p,vec3(-36,-62.-f*17.,-14),vec3(24,-64.-f*17.,-66),9.2,9.),2.5);}return smin(d,cap(p,vec3(-30,-98,10),vec3(-48,-122,66),21.,21.),16.);}
vec2 arms(vec3 p){vec2 r=vec2(1e3,0);float fold=1.6*sin(p.z*.16+p.x*.09)+1.2*sin(p.z*.07-p.x*.15);
 r=U(r,vec2(cap(p,vec3(38,-112,74),vec3(150,-172,330),26.,40.)+fold,5.));r=U(r,vec2(cap(p,vec3(-50,-122,72),vec3(-165,-180,330),26.,40.)+fold,5.));
 r=U(r,vec2(cap(p,vec3(35,-110,62),vec3(41,-117,82),24.5,26.),13.));return U(r,vec2(cap(p,vec3(-47,-120,60),vec3(-54,-127,80),24.5,26.),13.));}
vec2 glove(vec3 p){float d=min(handR(p),handL(p));float seam=abs(fract((p.y+p.z*.35)*.03)-.5);d+=1.1*smoothstep(.06,.0,seam);return vec2(d,4.);}
`;
const glockfp=z=>`${hands}vec2 map(vec3 p){vec3 s=p-vec3(0,0,${z}.);float d=box(s-vec3(0,-17,-93),vec3(12.7,12,93),1.6);d=max(d,(s.y+5.+(abs(s.x)-8.)*.9)*.74);
 vec2 r=vec2(d,2.);r=U(r,vec2(box(s-vec3(0,-17,0),vec3(8,8.5,1.2),.8),13.));
 float rs=box(s-vec3(0,-3.2,-9),vec3(9.5,3.2,5),.6);rs=max(rs,-box(s-vec3(0,1.2,-9),vec3(2.7,4.6,9),.2));r=U(r,vec2(rs,13.));
 float ol=max(box2(s.xy-vec2(0,-1.),vec2(3.9,3.1)),-box2(s.xy-vec2(0,1.2),vec2(2.9,4.5)));r=U(r,vec2(ext(ol,s.z+4.,.6,.1),6.));
 r=U(r,vec2(box(p-vec3(0,-37,-80),vec3(13.2,8.5,88),4.),1.));r=U(r,vec2(box(p-vec3(0,-80,-10),vec3(14.5,45,24),8.),1.));
 r=U(r,vec2(box(p-vec3(-14.5,-31.5,-66),vec3(1.8,2.5,14),1.),2.));return U(U(r,glove(p)),arms(p));}`;
S.fp_g17={w:256,h:128,cam:fp(128,8,1.4,550),map:glockfp(0)};
S.fp_g17b={w:256,h:128,cam:fp(128,8,1.4,550),map:glockfp(38)};
S.fp_acar={w:256,h:128,cam:fp(128,30,1.32,350),map:`${hands}vec2 map(vec3 p){vec3 q=p-vec3(0,-1,-70);float f=box(q,vec3(21,19,18),6.);f=max(f,-box(q,vec3(16.5,14.5,40),5.));
 f=min(f,box(p-vec3(0,-29,-70),vec3(9,10,22),2.));vec2 r=vec2(f,1.);r=U(r,vec2(ext(length(p.yz-vec2(1,-70))-5.,abs(p.x)-22.,3.5,1.),2.));
 float rl=box(p-vec3(0,-39,-190),vec3(10.5,3,230),1.);rl=max(rl,-box(vec3(p.x,p.y+36.,mod(p.z,10.)-5.),vec3(20,2.4,2.4),.2));r=U(r,vec2(rl,2.));
 r=U(r,vec2(box(p-vec3(0,-54,-90),vec3(14.5,13,80),4.),2.));r=U(r,vec2(box(p-vec3(0,-54,-300),vec3(18,16,130),7.),2.));
 r=U(r,vec2(box(p-vec3(0,-47,-2),vec3(21,4,6),1.5),15.));r=U(r,vec2(ext(length(p.xy-vec2(0,-60))-15.,p.z-25.,40.,3.),1.));
 r=U(r,vec2(box(p-vec3(0,-82,45),vec3(17,26,35),7.),1.));
 vec3 l=p-vec3(-14,-10,-250);float h=ell(l-vec3(-8,-58,0),vec3(20,26,42));h=smin(h,cap(l,vec3(-16,-52,25),vec3(-7,-24,-22),11.,9.),10.);
 h=smin(h,cap(l,vec3(-14,-76,30),vec3(-44,-100,95),22.,22.),14.);
 float g=ell(p-vec3(20,-104,0),vec3(23,28,32));g=smin(g,cap(p,vec3(22,-88,18),vec3(6,-86,-22),12.,9.),10.);g=smin(g,cap(p,vec3(26,-110,14),vec3(52,-128,56),22.,22.),14.);
 r=U(r,vec2(min(h,g),4.));float fold=1.6*sin(p.z*.16+p.x*.09)+1.2*sin(p.z*.07-p.x*.15);
 r=U(r,vec2(cap(l,vec3(-46,-101,98),vec3(-130,-118,400),25.,38.)+fold,5.));r=U(r,vec2(cap(p,vec3(54,-128,58),vec3(130,-140,190),26.,36.)+fold,5.));return r;}`};
// people. cm, feet at 0, 96cm x 192cm
const person=(o)=>({w:64,h:128,u:o.c,cam:{ray:`ro=vec3((u.x/SS-32.)*1.5,190.-u.y/SS*1.5,150);rd=vec3(0,0,-1);`,far:320,ao:4,e:.3},map:`vec2 map(vec3 p){
 float f=.5*sin(p.y*.55+p.x*.4)+.4*sin(p.y*.23-p.x*.6);
 float leg=smin(cap(p,vec3(-9,90,0),vec3(-13,10,0),10.,6.),cap(p,vec3(9,90,0),vec3(14,10,2),10.,6.),5.)+f*.5;
 float to=smin(ell(p-vec3(0,128,0),vec3(21,26,13)),ell(p-vec3(0,103,0),vec3(17,18,12)),14.);to=smin(to,cap(p,vec3(-17,143,0),vec3(17,143,0),8.,8.),8.);
 float ar=min(cap(p,vec3(-21,143,0),vec3(${o.le}),7.,5.8),cap(p,vec3(${o.le}),vec3(${o.lh}),5.8,4.4));ar=min(ar,min(cap(p,vec3(21,143,0),vec3(${o.re}),7.,5.8),cap(p,vec3(${o.re}),vec3(${o.rh}),5.8,4.4)));
 vec2 r=vec2(smin(to,ar,4.)+f*.6,${o.top||9}.);r=U(r,vec2(leg,11.));
 r=U(r,vec2(min(box(p-vec3(-14,5,5),vec3(6,5.5,13),4.),box(p-vec3(15,5,7),vec3(6,5.5,13),4.)),16.));
 float hd=ell(p-vec3(0,168,1),vec3(9.3,12.5,11));hd=smin(hd,cap(p,vec3(0,150,0),vec3(0,158,0),6.5,6.),3.);hd=smin(hd,length(p-vec3(0,166,12))-1.6,2.);r=U(r,vec2(hd,7.));
 r=U(r,vec2(min(length(p-vec3(-3.6,170,11.2)),length(p-vec3(3.6,170,11.2)))-1.5,13.));
 ${o.hair!==0?'r=U(r,vec2(max(ell(p-vec3(0,170.5,-1),vec3(10.6,13,12)),-(p.y-169.-abs(p.x)*-.3+ (p.z<4.?8.:-4.))),8.));':''}
 r=U(r,vec2(min(length(p-vec3(${o.lh}))-5.,length(p-vec3(${o.rh}))-5.),7.));
 ${o.x||''} return r;}`});
const gun='r=U(r,vec2(min(box(p-vec3(0,140.5,52),vec3(2.6,3.6,14),.6),box(p-vec3(0,133,44),vec3(2.4,7,4),1.)),2.));r=U(r,vec2(length(p.xy-vec2(0,140.8))-1.+step(p.z,60.)*9.,13.));';
S.p_pistol=person({le:'-22,128,20',lh:'-3,136,44',re:'22,128,20',rh:'3,136,44',c:[[.13,.13,.15],[.4,.1,.1],[.12,.17,.3]],x:gun+'r=U(r,vec2(max(ell(p-vec3(0,168,-1),vec3(12.5,15.5,13)),p.z-6.),9.));'});
S.p_knife=person({le:'-31,120,4',lh:'-33,99,16',re:'36,142,6',rh:'33,167,16',c:[[.45,.09,.08],[.4,.1,.1],[.16,.15,.14]],x:'r=U(r,vec2(max(box((p-vec3(28,183,20))*mat3(.94,.34,0,-.34,.94,0,0,0,1),vec3(1.8,14,.6),.2),0.-1e3),15.));r=U(r,vec2(cap(p,vec3(34,163,18),vec3(32,172,19),2.,2.),13.));'});
S.p_onehand=person({le:'-32,120,0',lh:'-34,98,6',re:'27,134,18',rh:'17,140,46',c:[[.33,.36,.24],[.1,.1,.1],[.1,.1,.12]],x:'r=U(r,vec2(min(box(p-vec3(16,145,54),vec3(2.8,3.8,14),.6),box(p-vec3(16,137,47),vec3(2.4,6,4),1.)),2.));r=U(r,vec2(max(ell(p-vec3(0,174,0),vec3(11.5,10,13)),-(p.y-172.)),13.));r=U(r,vec2(box(p-vec3(0,173,13),vec3(8,1.2,7),1.),13.));'});
S.p_phone=person({le:'-32,120,0',lh:'-34,98,6',re:'29,126,12',rh:'17,140,32',c:[[.25,.5,.75],[.1,.1,.1],[.55,.5,.38]],x:'r=U(r,vec2(box(p-vec3(15,146,37),vec3(4.2,8.2,.9),.6),13.));r=U(r,vec2(box(p-vec3(15,146,37.6),vec3(3.4,7,.9),.3),6.));'});
S.p_handsup=person({le:'-35,140,4',lh:'-33,166,12',re:'35,140,4',rh:'33,166,12',c:[[.8,.78,.7],[.1,.1,.1],[.14,.2,.36]],x:'for(int i=0;i<4;i++){float f=float(i)*2.4-3.6;r=U(r,vec2(min(cap(p,vec3(-33.+f,169,13),vec3(-33.+f*1.5,178,13),1.4,1.2),cap(p,vec3(33.+f,169,13),vec3(33.+f*1.5,178,13),1.4,1.2)),7.));}'});
S.p_police=person({le:'-31,122,4',lh:'-24,104,18',re:'31,122,4',rh:'24,104,18',top:5,c:[[.07,.1,.2],[.1,.1,.1],[.05,.075,.15]],x:`float ve=ell(p-vec3(0,126,0),vec3(23.5,31,17.5));r=U(r,vec2(ve,12.));if(abs(p.y-118.)<3.||abs(abs(p.x)-10.)<1.8&&p.y>118.)r=U(r,vec2(ve-.4,6.));if(abs(p.y-128.)<5.)r=U(r,vec2(ve-.4,5.));
 r=U(r,vec2(box(p-vec3(0,98,0),vec3(18,3.5,13.5),3.),13.));r=U(r,vec2(ell(p-vec3(0,178,0),vec3(13,5,14)),5.));r=U(r,vec2(box(p-vec3(0,174.6,1),vec3(9.8,1.8,11.6),1.),6.));r=U(r,vec2(box(p-vec3(0,173,13),vec3(7,1.,6),1.),13.));`});
S.p_hidden=person({le:'-32,122,-3',lh:'-19,104,-14',re:'32,122,-3',rh:'19,104,-14',c:[[.3,.32,.36],[.1,.1,.1],[.13,.14,.17]],x:'r=U(r,vec2(cap(p,vec3(-9,152,6),vec3(9,152,6),4.6,4.6),9.));'});

// ---- Colt M4: same receiver geometry family, round ribbed handguard, collapsible stock
S.m4_body={w:256,h:104,cam:side(4,46,AS),map:S.acar_body.map.replace("float hg=box(p-vec3(56,13,0),vec3(59,17,17),7.);hg=max(hg,-box(vec3(mod(p.x+2.,30.)-15.,p.y-13.,p.z-17.),vec3(10.,3.2,5),2.5));",
 "float hg=cylx(p-vec3(56,12,0),17.5-1.3*step(.5,fract(p.x/9.)),59.);").replace("vec3(166,3.5,10)","vec3(72,3.5,10)").replace("vec3(170,31,0)","vec3(184,31,0)")
 .replace("ext(pStock(p.xy),p.z,16.,4.)","min(box(p-vec3(300,8,0),vec3(26,17,14),7.),box(p-vec3(325,-6,0),vec3(6,33,14),3.))")};
S.fp_m4={w:256,h:128,cam:S.fp_acar.cam,map:S.fp_acar.map.replace("float f=box(q,vec3(21,19,18),6.);f=max(f,-box(q,vec3(16.5,14.5,40),5.));","float f=abs(length(q.xy)-19.5)-2.4;f=max(f,abs(q.z)-26.);").replace("box(p-vec3(0,-54,-300),vec3(18,16,130),7.)","cylz(p-vec3(0,-54,-300),19.-1.5*step(.5,fract(p.z/14.)),130.)")};
// ---- evidence locker
const regild=(m,f)=>m.replace(/vec2 map\(vec3 p\)/,'vec2 mapB(vec3 p)')+`vec2 map(vec3 p){vec2 r=mapB(p);${f}return r;}`;
const gild='if(r.y<2.5||(r.y>12.5&&r.y<15.5&&false))r.y=17.;';
for(const k of['slide','barrel','frame','mag'])S['gold_'+k]={...S['g17_'+k],map:regild(S['g17_'+k].map,k=='barrel'?'r.y=17.;':gild)};
S.fp_gold={...S.fp_g17,map:regild(S.fp_g17.map,'if(r.y<2.5)r.y=17.;')};
S.nana_slide={...S.g17_slide,map:`vec2 map(vec3 p){float y=12.-pow((p.x-95.)/95.,2.)*5.;float d=cap(vec3(p.x,p.y-y,p.z),vec3(10,0,0),vec3(176,0,0),9.,12.);d+=.8*smoothstep(1.2,.0,abs(p.z-3.));vec2 r=vec2(d,18.);r=U(r,vec2(cap(p,vec3(2,7,0),vec3(9,8,0),5.,8.),19.));return U(r,vec2(cap(p,vec3(92,16,8),vec3(99,15,8),4.,3.),19.));}`};
S.nana_barrel={...S.g17_barrel,map:`vec2 map(vec3 p){return vec2(cap(p,vec3(8,9,0),vec3(110,10,0),6.,8.),25.);}`};
S.nana_frame={...S.g17_frame,map:`vec2 map(vec3 p){float d=cap(p,vec3(14,-4,0),vec3(120,-7,0),5.,12.);d=smin(d,cap(p,vec3(120,-8,0),vec3(166,-38,0),12.,16.),10.);d=smin(d,cap(p,vec3(160,-34,0),vec3(168,-92,0),15.,10.),10.);d+=.8*smoothstep(1.3,.0,abs(p.z-5.));
 float g=max(pGuard(p.xy),-pGuardIn(p.xy));vec2 r=vec2(d,18.);r=U(r,vec2(ext(g,p.z,4.,1.5),18.));r=U(r,vec2(ext(pTrig(p.xy),p.z,4.,1.5),19.));r=U(r,vec2(cap(p,vec3(168,-93,0),vec3(169,-104,0),7.,5.),19.));return U(r,vec2(length(p-vec3(129,-34,14))-4.,19.));}`};
S.nana_mag={...S.g17_mag,map:`vec2 map(vec3 p){float t=clamp(-p.y/100.,0.,1.);vec3 q=p-vec3(16.+t*24.-sin(t*3.14)*12.,0,0);float d=cap(q,vec3(0,-6,0),vec3(0,-92,0),9.,10.);d+=.7*smoothstep(1.2,.0,abs(q.z-3.));vec2 r=vec2(d,18.);r=U(r,vec2(cap(p,vec3(14,-2,0),vec3(16,6,0),5.,4.),26.));return U(r,vec2(length(p-vec3(40,-101,0))-6.,19.));}`};
S.fp_nana={...S.fp_g17,map:hands+`vec2 map(vec3 p){float d=cap(p,vec3(0,-17,-8),vec3(0,-12,-170),15.,9.);d=smin(d,cap(p,vec3(0,-22,-14),vec3(0,-90,6),16.,14.),10.);d+=1.*smoothstep(1.4,.0,abs(p.x-4.));d+=1.*smoothstep(1.4,.0,abs(p.x+6.));vec2 r=vec2(d,18.);r=U(r,vec2(cap(p,vec3(0,-14,4),vec3(2,-6,16),5.,3.6),26.));return U(U(r,glove(p)),arms(p));}`};
S.zap_slide={...S.g17_slide,map:`vec2 map(vec3 p){float d=ell(p-vec3(120,13,0),vec3(62,13,14));vec2 r=vec2(d,20.);r=U(r,vec2(cylx(p-vec3(45,13,0),4.,42.),24.));for(int i=0;i<4;i++){float f=float(i);r=U(r,vec2(cylx(p-vec3(26.+f*13.,13,0),9.+f*.9,1.8),21.));}r=U(r,vec2(length(p-vec3(4,13,0))-6.,22.));r=U(r,vec2(box(p-vec3(150,24,0),vec3(18,2.5,2),1.),21.));return U(r,vec2(length(p-vec3(120,13,12))-5.,22.));}`};
S.zap_barrel={...S.g17_barrel,map:`vec2 map(vec3 p){return vec2(cap(p,vec3(8,9,0),vec3(108,10,0),4.,5.),22.);}`};
S.zap_frame={...S.g17_frame,map:regild(S.g17_frame.map,'if(r.y<1.5)r.y=p.y>-20.?24.:20.;else if(r.y<2.5)r.y=21.;')};
S.zap_mag={...S.g17_mag,map:`vec2 map(vec3 p){vec2 q=p.xy-vec2(17.-p.y*.215,-50);float d=ext(box2(q,vec2(12,42)),p.z,11.,6.);vec2 r=vec2(d,22.);r=U(r,vec2(ext(box2(q-vec2(0,45),vec2(15,5)),p.z,12.,2.),24.));r=U(r,vec2(ext(box2(q+vec2(0,48),vec2(16,6)),p.z,13.,2.),24.));return U(r,vec2(ext(box2(q,vec2(14,2)),p.z,12.,1.),21.));}`};
S.fp_zap={...S.fp_g17,map:hands+`vec2 map(vec3 p){vec2 r=vec2(ell(p-vec3(0,-22,-60),vec3(21,18,62)),20.);for(int i=0;i<3;i++)r=U(r,vec2(ext(length(p.xy-vec2(0,-20))-(24.-float(i)*3.),p.z+82.+float(i)*28.,3.,1.),21.));r=U(r,vec2(box(p-vec3(0,-5,-30),vec3(2.4,4,24),1.),24.));r=U(r,vec2(length(p-vec3(0,-22,3))-7.,22.));r=U(r,vec2(box(p-vec3(0,-80,-10),vec3(14.5,45,24),8.),20.));return U(U(r,glove(p)),arms(p));}`};
S.p_dino=person({le:'-20,134,14',lh:'-14,128,30',re:'20,134,14',rh:'14,128,30',hair:0,c:[[.2,.42,.14],[.1,.1,.1],[.2,.42,.14]],x:`float g=smin(ell(p-vec3(0,112,0),vec3(27,42,22)),ell(p-vec3(0,166,0),vec3(17,18,16)),16.);g=smin(g,ell(p-vec3(0,164,18),vec3(14,9,16)),6.);r=U(r,vec2(g,26.));r=U(r,vec2(ell(p-vec3(0,108,6),vec3(18,34,18.5)),25.));
 r=U(r,vec2(box(p-vec3(0,158,30),vec3(10,2,4),1.),6.));r=U(r,vec2(min(length(p-vec3(-7,174,12)),length(p-vec3(7,174,12)))-4.,6.));r=U(r,vec2(min(length(p-vec3(-7,174,15.5)),length(p-vec3(7,174,15.5)))-2.,13.));r=U(r,vec2(ext(box2(p.xy-vec2(0,136),vec2(8,6)),p.z-20.,3.,1.),27.));`});
// ---- patrol car interior. px space, right-hand drive
S.fp_dash={w:256,h:112,cam:{ray:`ro=vec3(u.x/SS,-u.y/SS,200);rd=vec3(0,0,-1);`,far:420},map:`vec2 map(vec3 p){
 float top=-46.-pow((p.x-128.)/128.,2.)*5.;float d=ext(max(p.y-top,-160.-p.y),p.z,30.,8.);d=smin(d,ell(p-vec3(128,-52,20),vec3(60,17,40)),8.);vec2 r=vec2(d,23.);
 r=U(r,vec2(box(p-vec3(128,-60,56),vec3(43,13,6),3.),27.));r=U(r,vec2(box(p-vec3(128,-45,60),vec3(50,2.5,16),2.),23.));
 r=U(r,vec2(box(p-vec3(34,-58,44),vec3(31,17,4),2.),23.));r=U(r,vec2(box(p-vec3(34,-58,47),vec3(28,14,3),1.),27.));
 r=U(r,vec2(box(p-vec3(80,-72,34),vec3(8,4,8),2.),13.));r=U(r,vec2(box(p-vec3(200,-72,34),vec3(12,4,8),2.),13.));
 r=U(r,vec2(cap(p,vec3(-6,20,0),vec3(-1,-60,0),7.,9.),23.));r=U(r,vec2(cap(p,vec3(270,20,0),vec3(255,-60,0),9.,12.),23.));
 return r;}`};
S.wheel={w:128,h:128,cam:{ray:`ro=vec3(u.x/SS-64.,64.-u.y/SS,120);rd=vec3(0,0,-1);`,far:260},map:`vec2 map(vec3 p){vec2 q=vec2(length(p.xy)-54.,p.z);float d=length(q)-7.;d+=.35*sin(atan(p.y,p.x)*70.)*step(.55,abs(p.x)/60.);vec2 r=vec2(d,23.);
 r=U(r,vec2(box(p-vec3(0,2,2),vec3(50,6.5,4),3.),23.));r=U(r,vec2(box(p-vec3(0,-28,2),vec3(6,26,4),3.),23.));r=U(r,vec2(ell(p-vec3(0,-1,4),vec3(21,18,10)),23.));
 r=U(r,vec2(box(p-vec3(-31,2,7),vec3(8,3.6,2),1.),13.));r=U(r,vec2(box(p-vec3(31,2,7),vec3(8,3.6,2),1.),13.));r=U(r,vec2(max(abs(length(p.xy-vec2(0,0))-6.)-1.,abs(p.z-14.)-2.),15.));
 return U(r,vec2(box(p-vec3(0,54,6.),vec3(3,5,3),1.),6.));}`};
S.t_tree={w:64,h:64,cam:{ray:`ro=vec3(u.x/SS-32.,64.-u.y/SS,60);rd=vec3(0,0,-1);`,far:140},map:`vec2 map(vec3 p){vec2 r=vec2(min(cap(p,vec3(0,0,0),vec3(-2,34,0),2.6,1.6),min(cap(p,vec3(-2,28,0),vec3(-14,46,0),1.4,.8),cap(p,vec3(-1,24,0),vec3(13,44,0),1.4,.8))),25.);
 float n=2.4*sin(p.x*.9+p.z)*sin(p.y*1.1)+1.6*sin(p.x*2.1)*sin(p.y*1.9+p.x);float l=min(ell(p-vec3(-15,49,0),vec3(13,9,9)),min(ell(p-vec3(12,48,2),vec3(15,9,9)),ell(p-vec3(-1,55,1),vec3(14,8,9))));return U(r,vec2(l+n*.8,28.));}`};
(async()=>{const b=await chromium.launch({args:['--use-angle=swiftshader','--enable-unsafe-swiftshader']});
 const names=Object.keys(S).filter(n=>!only.length||only.includes(n));
 await Promise.all(names.map(async n=>{const s=S[n],SS=4,pg=await b.newPage();
  const fs_=COMMON+`const float SS=${SS}.;\n`+MAT+s.map+MAIN(s.cam);
  const r=await pg.evaluate(({fs_,w,h,u})=>{const c=document.createElement('canvas');c.width=w;c.height=h;const g=c.getContext('webgl2',{premultipliedAlpha:false,preserveDrawingBuffer:true});
   const pr=g.createProgram();for(const[t,x]of[[g.VERTEX_SHADER,'#version 300 es\nin vec2 a;void main(){gl_Position=vec4(a,0,1);}'],[g.FRAGMENT_SHADER,fs_]]){const s=g.createShader(t);g.shaderSource(s,x);g.compileShader(s);if(!g.getShaderParameter(s,g.COMPILE_STATUS))return 'ERR '+g.getShaderInfoLog(s);g.attachShader(pr,s);}
   g.linkProgram(pr);g.useProgram(pr);g.bindBuffer(g.ARRAY_BUFFER,g.createBuffer());g.bufferData(g.ARRAY_BUFFER,new Float32Array([-1,-1,3,-1,-1,3]),g.STATIC_DRAW);g.enableVertexAttribArray(0);g.vertexAttribPointer(0,2,g.FLOAT,false,0,0);
   g.uniform2f(g.getUniformLocation(pr,'R'),w,h);['cA','cB','cC'].forEach((k,i)=>u&&g.uniform3fv(g.getUniformLocation(pr,k),u[i]));g.viewport(0,0,w,h);g.drawArrays(g.TRIANGLES,0,3);return c.toDataURL();},{fs_,w:s.w*SS,h:s.h*SS,u:s.u});
  if(r.startsWith('ERR'))console.log(n,r);else fs.writeFileSync(path.join(out,n+'.png'),Buffer.from(r.split(',')[1],'base64'));}));
 await b.close();})();
