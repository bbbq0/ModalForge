cbuffer Frame : register(b0){
    row_major float4x4 camera, lightVP;
    row_major float4x4 model[19];
    float4 body[17];
    float4 eyeTime,finish;
};
struct Vert {float3 p:POSITION; float3 n:NORMAL; float3 local:TEXCOORD0; float3 halfSize:TEXCOORD1; float2 key:TEXCOORD2;};
struct Vary {
    float4 p:SV_Position;
    float3 w:TEXCOORD0;
    float3 n:TEXCOORD1;
    float3 local:TEXCOORD2;
    float3 halfSize:TEXCOORD3;
    nointerpolation float2 key:TEXCOORD4;
};
bool hidden(float mat){
    if(mat==23)return finish.y==0 || (finish.x!=1 && finish.x!=2);
    if(mat==24)return finish.y==0 || finish.x!=3;
    if(mat==25)return finish.y!=0;
    return false;
}
float4 depthVS(Vert v):SV_Position {if(hidden(v.key.x))return float4(0,0,-1,1);return mul(mul(float4(v.p,1),model[(uint)v.key.y]),lightVP);}
Vary mainVS(Vert v){
    Vary o;
    float4 w=mul(float4(v.p,1),model[(uint)v.key.y]);
    o.p=mul(w,camera);o.w=w.xyz;o.n=v.n;o.local=v.local;o.halfSize=v.halfSize;o.key=v.key;
    if(hidden(v.key.x))o.p=float4(0,0,-1,1);
    return o;
}
Texture2D<float> shadow:register(t0);
SamplerComparisonState comp:register(s0);
float visibility(float3 w){
    float4 s=mul(float4(w,1),lightVP);
    float2 uv=s.xy*float2(.5,-.5)+.5;
    float sum=0;
    [unroll] for(int x=-1;x<=1;x++)[unroll]for(int y=-1;y<=1;y++)
        sum+=shadow.SampleCmpLevelZero(comp,uv+float2(x,y)*.00072,s.z-.00046);
    return sum/9;
}
float hash(float2 p){
    float3 p3=frac(float3(p.xyx)*float3(.1031,.1030,.0973));
    p3+=dot(p3,p3.yzx+33.33);
    return frac((p3.x+p3.y)*p3.z);
}
float noise(float2 p){
    float2 i=floor(p), f=frac(p); f=f*f*(3-2*f);
    return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),lerp(hash(i+float2(0,1)),hash(i+1),f.x),f.y);
}
float3 brdf(float3 n,float3 v,float3 l,float3 base,float metal,float rough){
    float3 h=normalize(v+l);
    float nv=max(.015,dot(n,v)),nl=saturate(dot(n,l)),nh=saturate(dot(n,h));
    float a2=rough*rough*rough*rough;
    float d=a2/(3.14159*pow(nh*nh*(a2-1)+1,2));
    float k=(rough+1)*(rough+1)*.125;
    float g=1/(lerp(nv,1,k)*lerp(nl,1,k));
    float3 f0=lerp(float3(.044,.044,.044),base,metal);
    float3 F=lerp(f0,float3(1,1,1),pow(1-saturate(dot(v,h)),5));
    return nl*((1-F)*base*(1-metal)/3.14159+.25*d*g*F);
}
float3 sky(float3 r,float rough){
    float3 color=lerp(float3(.085,.045,.021),float3(.25,.32,.42),smoothstep(-.4,.7,r.z));
    float top=smoothstep(.3-rough,.42+rough,r.z);
    float window=pow(saturate(dot(r,normalize(float3(-.55,.64,.55)))),11.0);
    color+=float3(.6,.82,1.1)*window*2+top*.22;
    color+=float3(2.3,1.25,.48)*pow(saturate(dot(r,normalize(float3(.8,.3,.3)))),14);
    color+=float3(.7,.63,.45)*smoothstep(.83-rough*.3,.96,abs(r.x));
    return color;
}
float4 mainPS(Vary i):SV_Target{
    uint kind=(uint)i.key.x,id=(uint)i.key.y;
    float3 p=i.w,v=normalize(eyeTime.xyz-p);
    if(finish.y==0 && id==0 && p.y>.88 && kind!=25)discard;
    if(id==18 && abs(eyeTime.x)>abs(p.x)-.18 && eyeTime.x*p.x>0)discard;
    if(id==18){
        kind=finish.y==0?25:finish.x==1?28:finish.x==2?23:finish.x==3?24:finish.x==4?30:8;
    }
    float3 nn=i.n;
    float bevel=min(.0045,min(i.halfSize.x,min(i.halfSize.y,i.halfSize.z))*.45);
    if(i.halfSize.x>0){
        float3 d=abs(i.local)-i.halfSize+bevel;
        nn=normalize(sign(i.local)*max(0,d)+.00001*i.n);
    }
    float3 n=normalize(mul(float4(nn,0),model[id]).xyz);
    float2 uv=i.local.xy+i.local.z*float2(.27,.91);
    float grain=noise(uv*float2(90,1120));
    float slow=noise(uv*float2(8,55));
    float metal=.95,rough=.27;
    float3 base=float3(.69,.73,.78);
    if(kind==1) {base=float3(.34,.41,.48);rough=.235;}
    if(kind==2) {base=float3(.92,.49,.13);rough=.24;}
    if(kind==3) {base=float3(.15,.58,.62);rough=.12;metal=.61;}
    if(kind==5) {base=float3(.37,.034,.017);rough=.40;metal=0;}
    if(kind==6){base=float3(.105,.094,.084);rough=.45;metal=.82;}
    if(kind==7 || kind==4){
        metal=0;rough=.52;
        float2 u=kind==7?p.xy+float2(.2,.67)*p.z:uv;
        if(kind==7 && i.halfSize.z>.2)u=float2(p.z,p.x+p.y);
        float seed=kind==7?hash(floor(float2(0,(u.y+.81)*6.173))):.2;
        float warp=noise(u*float2(3,16)+seed*8)+.16*noise(u*float2(9,83));
        float t=u.y+warp*.009+sin(u.x*7+seed*31)*.002;
        float knot=length(float2((u.x-.59+seed*1.36)*.45,(u.y-.021+seed*.06)));
        t+=.012*sin(knot*89)*exp(-knot*24);
        float f=.4*noise(float2(u.x*3,t*96))+.35*noise(float2(u.x*9,t*357))+.25*noise(float2(u.x*33,t*812));
        float rings=sin(t*510+5*warp+seed*24);
        base=lerp(float3(.042,.013,.006),float3(.29,.125,.051),saturate(f*1.2+seed*.21-.27+.08*rings));
        if(kind==4)base*=float3(3.25,3.9,4.2);
        n=normalize(n+float3(.012*(slow-.5),.055*(grain-.5),0));
        rough+=.18*(f-.5);
    }
    if(kind==8){
        metal=0;rough=.84;float2 xy=p.xy+p.z*float2(.1,.94);
        float a=.48*noise(xy*10)+.35*noise(xy*55)+.17*noise(xy*210);
        float mineral=hash(floor(xy*float2(2.7,5.6)));
        base=lerp(float3(.088,.095,.102),float3(.32,.285,.239),mineral)*(.15+a*a);
        n=normalize(n+.19*float3(a-.5,.3-slow,noise(xy*21)-.5));
    }
    float sceneZ=p.z/max(.001,body[0].x);
    if(kind==11){
        // Turbulent emissive hearth, layered embers and a soot-dark arch.
        float2 h=float2(p.x,sceneZ);
        float edge=length(float2(p.x,max(0,sceneZ-.32)));
        if(edge>.365)discard;
        float t=eyeTime.w;
        float2 q=float2(h.x*8,h.y*5-t*2.7);
        float f=noise(q)+.50*noise(2.7*q+float2(t,-t))+.19*noise(q*5.3);
        float taper=abs(h.x+.019*sin(t*6+6*p.z))*(1.05+h.y);
        float fire=saturate(1.81+f*.80-4.16*h.y-3.9*taper);
        float ember=pow(noise(q*float2(3,2)),8)*smoothstep(.8,.5,edge);
        float3 soot=float3(.044,.018,.013)*(1+noise(h*53));
        float tongues=saturate(fire*1.46-.35+.27*noise(q*4));
        float3 burn=lerp(float3(.48,.044,.004),float3(1,.68,.26),tongues*tongues);
        return float4(soot+burn*tongues+ember*float3(.8,.24,.03),1);
    }
    if(kind==12){
        float2 u=float2(abs(p.x)-1.37,sceneZ);
        if(length(float2(u.x,max(u.y-.70,0)))>.326)discard;
        float mist=noise(u*5.8+float2(.011*eyeTime.w,0));
        float3 vista=lerp(float3(.31,.53,.66),float3(.71,.87,.93),saturate(.93-u.y*.4+mist*.27));
        float ridge=.27+.43*noise(float2(u.x*4,7))+.087*noise(u*13);
        vista=lerp(vista,float3(.25,.45,.60)+mist*.1,saturate((ridge-u.y)*40));
        if(abs(u.y-ridge)<.026)vista+=.14;
        [unroll] for(int tree=0;tree<7;tree++){
            float x=tree*.115-.34;
            float height=.18+hash(float2(tree,1))*.40;
            float v=(height-u.y);
            float width=(.085+.09*frac(13*v)+.065*noise(u*75))*v;
            if(v>0 && abs(u.x-x)<width)vista=lerp(float3(.055,.125,.15),float3(.27,.42,.47),height);
        }
        float lattice=min(abs(frac((u.y+u.x*1.6)*4.6)-.5),abs(frac((u.y-u.x*1.6)*4.6)-.5));
        return float4(vista*(.94+.06*noise(u*200))*(.46+.54*smoothstep(.01,.033,lattice)),1);
    }
    if(kind==13){
        if(abs(i.n.y)<.99)discard;
        float2 u=float2((abs(p.x)-.755)/.139,(p.z-.069)/.90);
        if(u.y<abs(u.x)*.10)discard;
        float x=abs(u.x),h=abs(u.y-.53);
        float knot=abs(x-.47+.27*cos((u.y-.52)*22));
        float motif=max(1-smoothstep(.029,.058,abs(x+h*2.8-.69)),1-smoothstep(.035,.064,knot));
        motif=max(motif,1-smoothstep(.018,.04,abs(x-.87)));
        base=lerp(float3(.22,.009,.01),float3(.87,.47,.11),motif)*(.73+.23*sin(u.x*12)+.1*grain);
        rough=.86;metal=0;
    }
    if(kind==14){base=float3(.92,.69,.39);rough=.7;metal=.04;}
    if(kind==15){base=float3(.33,.171,.062);metal=.69;rough=.46;}
    if(kind==16){base=float3(.06,.016,.006);rough=.8;metal=.04;}
    if(kind==17){
        float2 q=abs(p.y)>.762?p.xy:p.yx;
        float t=(abs(q.y)-(abs(p.y)>.762?.777:1.294))/.014;
        float knot=abs(abs(t)-.69*abs(sin(q.x*60)));
        base=lerp(float3(.068,.028,.012),float3(.64,.31,.083),max(1-smoothstep(.13,.24,knot),smoothstep(.81,.91,abs(t))));
        rough=.48;metal=.68;
    }
    if(kind==10){
        metal=0;rough=.20;base=float3(.85,.88,.86);
        float r=i.local.x;
        if(i.halfSize.x==0 && i.local.y>.74){
            float stripe=max(1-smoothstep(.006,.011,abs(r-.923)),1-smoothstep(.012,.018,abs(r-.96)));
            base=lerp(base,float3(.021,.097,.245),stripe);
            if(r>.984)base=float3(.56,.31,.08);
            // Glazed index mark fixed at the same local angle as the inset's gold tick.
            if(i.local.z>.997 && r>.86)base=float3(.72,.255,.015);
        }
        slow=.68;grain=.5;
    }
    if(kind==26){
        // A pair of small brass witness marks spin with the steel hoop.
        float a=abs(atan2(i.local.x,i.local.y));
        float stripe=1-smoothstep(.012,.024,abs(a-.044));
        base=lerp(float3(.39,.45,.51),float3(1,.59,.11),stripe);
        rough=.255;
    }
    if(kind==18 || kind==19 || kind==27){
        // Brass-colored turned highlights over a darker heat-patinated bronze.
        float2 xy=i.local.xy;
        float radius=max(.0001,length(xy)),u=radius/(kind==27 ? max(.001,i.halfSize.y) : .28);
        float2 dir=xy/radius;
        float hammer=noise(xy*102)+.3*noise(xy*241);
        float ring=.5+.5*sin(930*radius+hammer*3);
        float oxide=smoothstep(.76,.79,u)*(1-smoothstep(.947,.97,u));
        oxide=max(oxide,.69*(1-smoothstep(.22,.245,u)));
        float inlay=1-smoothstep(.003,.009,min(abs(u-.70),min(abs(u-.295),abs(u-.88))));
        float glint=.72+.28*ring+.3*(hammer-.55);
        base=lerp(float3(.78,.398,.092),float3(.152,.059,.018),oxide)*glint;
        if(kind==27){
            float lathe=.6+.4*noise(xy*float2(112,97));
            float lip=smoothstep(.925,.982,u);
            base=lerp(float3(.65,.328,.079)*(.88+.15*lathe),float3(.145,.049,.013),oxide)*glint;
            base=lerp(base,float3(.108,.039,.015)*(.76+.26*hammer),lip);
            inlay=max(inlay,1-smoothstep(.002,.005,abs(u-.937)));
        }
        base=lerp(base,float3(.94,.582,.171),inlay);
        float2 perturb=float2(noise(xy*84),noise(xy*84+19))-.5;
        float2 tilt=dir*(.046*sin(106*radius)+.037*ring+.27*(1-smoothstep(.08,.24,u)))+.16*perturb;
        if(kind==27)tilt=.08*perturb+.025*dir*ring;
        n=normalize(n+mul(float4(tilt,0,0),model[id]).xyz);
        metal=.89;rough=.285+.18*oxide+.09*(hammer-.5);
    }
    if(kind==20){metal=.12;rough=.8;base=float3(.135,.068,.029)*(.6+.35*sin(p.z*900));}
    if(kind==21){
        // Honed green stone. Multi-scale seams with a pale calcite core.
        float2 q=p.xy*2.35;
        q+=.36*float2(noise(q*1.8),noise(q*1.4+11))+.082*noise(q*7)+.025*noise(q*30);
        float quartz=abs(noise(q*1.45)-.49);
        float fleck=noise(q*8)*.4+noise(q*26)*.35+noise(p.xy*310)*.25;
        float vein=exp(-quartz*27)*.28+exp(-quartz*146)*.51;
        base=lerp(float3(.012,.047,.078),float3(.158,.342,.425),fleck*fleck+.28*noise(q*4));
        base+=float3(.42,.48,.37)*vein*fleck*1.45;
        metal=.035;rough=.125+.05*fleck;
    }
    if(kind==22){
        // Vegetable-tanned hide, pebbled grain with a hand-sewn border.
        float2 q=p.xy;
        float fiber=noise(q*211)*.7+noise(q*442)*.3;
        float wear=.5*noise(q*3)+.32*noise(q*18)+.18*fiber;
        float edge=min(min(p.x,1.32-p.x),.81-abs(p.y));
        base=lerp(float3(.152,.019,.006),float3(.63,.138,.023),wear);
        base*=.78+.39*fiber;
        base*=.58+.42*smoothstep(0,.042,edge);
        float along=(edge==.81-abs(p.y))?p.x:p.y;
        float stitch=(1-smoothstep(.0014,.0038,abs(edge-.028)))*smoothstep(.12,.24,abs(frac(along*36)-.5));
        base=lerp(base,float3(.73,.415,.159),stitch);
        n=normalize(n+float3(fiber-.5,noise(q*281)-.5,0)*.17);
        rough=.76;metal=0;
    }
    if(kind==23 || kind==24){
        float2 w=p.xz;
        metal=0;rough=.78;
        if(kind==24){
            float t=w.x*36+sin(w.y*4+w.x*3)+.3*sin(w.x*79);
            n=normalize(float3(.83*cos(t),-1,.02));
            base=float3(.215,.014,.026)*(.38+.62*smoothstep(-1,1,sin(t)))*(.8+.25*grain);
            if(abs(w.y-.06)<.012 || abs(w.y-.092)<.004)base*=float3(2.3,14,1.6);
        }else if(finish.x==1){
            float2 q=w+float2(0,.005*noise(w*11));
            float plank=floor(w.x*5);
            float wood=.57*noise(q*float2(114,5))+.26*noise(q*float2(415,9))+.17*hash(float2(plank,0));
            base=lerp(float3(.065,.018,.006),float3(.44,.178,.051),wood);
            base*=.48+.52*smoothstep(0,.026,abs(frac(w.x*5+.5)-.5));rough=.57;
        }else{
            float plaster=.38*noise(w*6)+.4*noise(w*32)+.22*noise(w*158);
            base=float3(.74,.655,.489)*(.58+.62*plaster);
            n=normalize(n+float3(.08*(plaster-.5),0,.08*(grain-.5)));
        }
    }
    if(kind==25){
        float2 q=p.xz*3.3;
        float2 cell=frac(q);
        bool turn=frac((floor(q.x)+floor(q.y))*.5)>.1;
        float u=turn?cell.y:cell.x;
        float blade=frac(u*5);
        float shade=.19+.81*(1-abs(2*blade-1));
        float edge=min(min(cell.x,1-cell.x),min(cell.y,1-cell.y));
        float side=blade>.5?.54:-.54;
        n=normalize(turn?float3(0,-1,side):float3(side,-1,0));
        base=float3(.128,.172,.205)*shade*(.25+.75*smoothstep(0,.036,edge));
        rough=.94;metal=0;
    }
    if(kind==8 && abs(p.z+.94)<.001 && finish.x==4){
        float2 q=p.xy;
        float v1=noise(q*3+noise(q*7))*.64+noise(q*21)*.31;
        base=lerp(float3(.01,.018,.028),float3(.11,.145,.17),v1);
        n=normalize(n+.18*float3(v1-.5,noise(q*9)-.5,0));rough=.31;
    }
    if(kind==28){
        float2 wood=float2(id==18?p.y:p.x,p.z/max(.01,body[0].x));
        float curl=.052*sin(wood.x*3.0+wood.y*4)+.026*noise(wood*6);
        float2 vein=wood+float2(0,curl);
        float lum=.53*noise(vein*float2(2.5,49))+.28*noise(vein*float2(11,225))+.19*noise(vein*float2(36,850));
        base=lerp(float3(.085,.023,.007),float3(.67,.291,.069),lum);
        base*=.58+.42*smoothstep(0,.175,abs(frac(wood.y/.207+.5)-.0));
        rough=.58;metal=.01;
    }
    if(kind==29){base=float3(.72,.685,.558)*(.8+.31*slow);rough=.8;metal=0;}
    if(kind==30){
        float2 rock=float2(p.x+p.y*.74,p.z+p.y*.34);
        float m=.55*noise(rock*5)+.28*noise(rock*23)+.17*noise(rock*112);
        float vein=pow(saturate(1-abs(noise(rock*5+m*.62)-.51)*14),3);
        base=lerp(float3(.022,.037,.075),float3(.185,.308,.32),m*m)+float3(.04,.092,.11)*vein;
        n=normalize(n+.27*float3(noise(rock*40)-.5,noise(rock*57)-.5,m-.45));
        metal=.11;rough=.2+.48*m;
    }
    if(kind==9)return float4(1,.88,.54,1);
    base*=.81+.24*slow+.12*grain;
    rough+=.08*(grain-.5)+.045*(slow-.5);
    float3 sun=normalize(float3(-.58,.54,1));
    float vis=visibility(p+.0012*n);
    float3 c=brdf(n,v,sun,base,metal,rough)*float3(1.18,1.65,2.29)*vis;
    float ao=1;
    if(kind==7 || kind==21 || kind==22){
        ao*=.6+.4*saturate((.81-abs(p.y))*18)*saturate((1.32-abs(p.x))*18);
        [loop]for(int j=1;j<17;++j){
            float3 d=body[j].xyz-p;
            ao*=1-body[j].w*.55*exp(-45*dot(d.xy,d.xy)-15*abs(d.z));
        }
    }
    float3 r=reflect(-v,n);
    float3 F=lerp(float3(.04,.04,.04),base,metal);
    F+= (1-F)*pow(1-saturate(dot(n,v)),5);
    c+=ao*((1-metal)*base*float3(.19,.24,.32)*(.66+.34*n.z)+sky(r,rough)*F*(.66-.36*rough));
    [unroll]for(int k=0;k<2;k++){
        float3 to=float3(k==0?1.49:-1.49,1.12,.36)-p;
        float flicker=finish.y==0?0:1+.05*sin(eyeTime.w*13+k*5)+.033*sin(eyeTime.w*19+k);
        float distToGlow=length(cross(v,to));
        if(dot(v,to)>0 || dot(to,to)<.065)c+=float3(1,.36,.069)*flicker*(.46*exp(-distToGlow*13)+.14*exp(-distToGlow*4));
        c+=ao*brdf(n,v,normalize(to),base,metal,max(.34,rough))*float3(1,.423,.128)*flicker*1.05/(.085+dot(to,to));
    }
    float3 fire=float3(0,1.077,.30*body[0].x)-p;
    fire.y+=finish.w;
    float power=(finish.x==0?finish.y:0)*(1.05+.085*sin(12*eyeTime.w)+.045*sin(30*eyeTime.w));
    c+=brdf(n,v,normalize(fire),base,metal,max(.34,rough))*float3(1,.323,.055)*power*1.85/(.05+dot(fire,fire));
    if(p.y>1.08)c+=base*float3(1,.21,.035)*power*.19/(.13+dot(fire,fire));
    float3 wick=float3(.38-abs(p.x),1.13+finish.w-p.y,1.051-sceneZ);
    c+=finish.y*float3(1,.36,.045)*.026/(.024+dot(wick,wick));
    if(kind==7 || kind==21 || kind==22)c*=ao;
    // Broad window reflection on upright metalwork. Subtle hammer marks
    // and radial tool tracks break up the bronze highlights.
    if(kind==19 || kind==27 || kind==26 || kind==18){
        float3 l=normalize(float3(.55,-1,.54));
        float band=pow(saturate(dot(r,l)),14)+.55*pow(saturate(dot(r,normalize(float3(-.63,-1,.28)))),27);
        c+=base*(.18+.55*band)*(.6+.4*abs(n.y));
        c+=brdf(n,v,normalize(float3(.42,-1,.01)),base,metal,max(.36,rough))*float3(.48,.45,.38);
    }
    if(kind==21){
        // Analytic reflection of the hearth and the leaded windows on the polished side.
        float3 at=p+r*((1.45-p.y)/max(.08,r.y));
        float2 window=abs(float2(abs(at.x)-1.37,at.z-.47));
        float mask=(1-smoothstep(.25,.43,window.x))*(1-smoothstep(.34,.64,window.y));
        if(finish.x<2 && finish.y>0)c+=float3(.028,.052,.083)*mask;
        if(finish.y>0)c+=float3(.093,.024,.004)*power*exp(-dot(at.xz-float2(0,.3),at.xz-float2(0,.3))*6);
    }
    if(p.z>-.02 && abs(p.x)<1.4 && p.y<.835){
        float2 w=p.xy-p.z*float2(-.57,.47);
        float shafts=.48+.52*smoothstep(.045,.12,abs(frac(w.x*1.9+w.y*.46)-.5));
        c*=.72+.38*shafts;
    }
    if(finish.y==0)c+=base*float3(.21,.264,.33)*(.68+.32*n.z);
    if(kind==8 || kind==23 || kind==24)c*=.65+.35*smoothstep(-.1,.35,p.z);
    if(finish.y>0){
        if(finish.x==4){
            c*=float3(.58,.77,.99);
            float shaft=pow(saturate(.45+.42*sin(p.x*4.1-p.z+p.y*.6)+.19*noise(p.xz*4)),3);
            c+=base*float3(.21,.66,.84)*(.22+shaft)*(.5+.5*abs(n.y));
            if(kind==30)c+=float3(.015,.07,.095)*shaft;
        }
        if(finish.x==2)c+=base*float3(.34,.315,.275);
        if(finish.x==1)c+=base*float3(.34,.174,.055)*(.68+.32*abs(n.y));
        if(finish.x==3)c+=base*float3(.42,.097,.046);
    }
    float2 st=i.p.xy/float2(1280,720)-.5;
    c*=1.04-1.10*dot(st,st);
    c=saturate((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14));
    return float4(pow(c,.45454),1);
}
