struct Light {
    row_major float4x4 vp;
    float4 origin,energy,tile;
};
cbuffer Frame : register(b0){
    row_major float4x4 camera, depthVP;
    row_major float4x4 model[19], inverseCamera;
    float4 body[17];
    float4 eyeTime,finish,renderPass,viewport;
    Light lights[16];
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
bool cutaway(float3 w,float mat,float id){
    // Hide the two decorative lanterns in the dry room. Keep the floor
    // continuous past the table as the rear wall moves outward.
    if(finish.y==0 && id==0 && w.y>.88 && w.z>0 && abs(abs(w.x)-1.49)<.12)return true;
    return id==18 && abs(eyeTime.x)>abs(w.x)-.18 && eyeTime.x*w.x>0;
}
float4 depthVS(Vert v):SV_Position {
    float4 w=mul(float4(v.p,1),model[(uint)v.key.y]);
    float mat=v.key.x;
    bool cameraPass=renderPass.y>0;
    if(hidden(mat) || (cameraPass && cutaway(w.xyz,mat,v.key.y)) ||
       (!cameraPass && (mat==9 || mat==11 || mat==12 || mat==32)))
        return float4(0,0,-1,1);
    return mul(w,depthVP);
}
Vary mainVS(Vert v){
    Vary o;
    float4 w=mul(float4(v.p,1),model[(uint)v.key.y]);
    o.p=mul(w,camera);o.w=w.xyz;o.n=v.n;o.local=v.local;o.halfSize=v.halfSize;o.key=v.key;
    if(hidden(v.key.x))o.p=float4(0,0,-1,1);
    return o;
}
Texture2D<float> shadow:register(t0);
SamplerComparisonState comp:register(s0);
Texture2D<float> viewDepth:register(t1);
// Reconstruct visible surfaces in metres. Sample a tangent hemisphere at
// two useful scales, with a smooth range gate at depth discontinuities.
static const float2 spiral[]={
    float2(0.05200,0.00000),
    float2(-0.04700,0.04305),
    float2(0.00755,-0.08604),
    float2(0.07085,0.09241),
    float2(-0.15031,-0.02659),
    float2(0.16389,-0.10425),
    float2(-0.06248,0.23244),
    float2(-0.13441,-0.25879),
    float2(0.32568,0.11894),
    float2(-0.37505,0.15481),
    float2(0.19857,-0.42433),
    float2(0.16006,0.51029),
    float2(-0.52303,-0.30311),
    float2(0.66169,-0.14547),
    float2(-0.43344,0.61652),
    float2(-0.10703,-0.82592),
    float2(0.69964,0.58965),
    float2(-0.99915,0.04132)
};
float occlusion(float4 pixel,float3 p,float3 n){
    float radius=clamp(.225*viewport.z*pixel.w,8,.197*viewport.y);
    float occ=0;
    [unroll]for(int i=0;i<18;i++){
        int2 q=int2(pixel.xy+spiral[i]*radius);
        float d=viewDepth.Load(int3(q,0));
        if(d<=0 || d>=1)continue;
        float2 uv=(float2(q)+.5)/viewport.xy;
        float4 w=mul(float4(2*uv.x-1,1-2*uv.y,d,1),inverseCamera);
        float3 delta=w.xyz/w.w-p;
        float d2=dot(delta,delta);
        float elev=saturate((dot(n,delta)-.0013)*rsqrt(d2+.000002)-.043);
        occ+=elev*saturate(1-d2/.072);
    }
    return max(.23,1-2.12*occ/18);
}
float visibility(Light light,float3 p,float3 normal,float nl){
    float3 to=light.origin.xyz-p;
    float bias=.00055+length(to)*(.00048+.00073*(1-nl));
    float4 clip=mul(float4(p+bias*normal,1),light.vp);
    if(clip.w<=0 || clip.z<=0 || clip.z>=clip.w)return 0;
    float3 ndc=clip.xyz/clip.w;
    float cone=1-smoothstep(.76,1,max(abs(ndc.x),abs(ndc.y)));
    if(cone<=0)return 0;
    float2 uv=(ndc.xy*float2(.5,-.5)+.5)*light.tile.z+light.tile.xy;
    float texel=renderPass.z;
    uv=clamp(uv,light.tile.xy+texel*3,light.tile.xy+light.tile.z-texel*3);
    float spread=texel*(.72+light.origin.w*2.5);
    // Correct depth independently for each shadow tap on a sloping
    // receiver. Otherwise low lanterns leave stripes across flat wood.
    float incidence=dot(normal,to);
    if(incidence<=.0001)return 0;
    float2 slope=mul(float4(normal,0),light.vp).xy*float2(2,-2)
        *light.tile.w/(light.tile.z*incidence);
    float z=ndc.z-.000002-.78*texel*(abs(slope.x)+abs(slope.y));
    float sum=shadow.SampleCmpLevelZero(comp,uv,z);
    [unroll]for(int i=0;i<4;i++){
        float2 offset=float2(i&1?1:-1,i&2?1:-1)*spread;
        sum+=shadow.SampleCmpLevelZero(comp,uv+offset,z+dot(offset,slope));
    }
    return cone*sum*.2;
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
    return color+top*.12;
}
float4 mainPS(Vary i):SV_Target{
    uint kind=(uint)i.key.x,id=(uint)i.key.y;
    float3 p=i.w,v=normalize(eyeTime.xyz-p);
    if(cutaway(p,kind,id))discard;
    if(id==18){
        kind=finish.y==0?25:finish.x==1?28:finish.x==2?23:finish.x==3?24:finish.x==4?30:8;
    }
    float3 nn=i.n;
    float bevel=min(.0045,min(i.halfSize.x,min(i.halfSize.y,i.halfSize.z))*.45);
    if(i.halfSize.x>0){
        float3 d=abs(i.local)-i.halfSize+bevel;
        nn=normalize(sign(i.local)*max(0,d)+.00001*i.n);
    }
    // Back wall scales vertically. Use its inverse transpose for normals.
    if(id==17)nn.z/=body[0].x*body[0].x;
    float3 n=normalize(mul(float4(nn,0),model[id]).xyz);
    float3 geometric=normalize(mul(float4(id==17?nn:i.n,0),model[id]).xyz);
    float2 uv=i.local.xy+i.local.z*float2(.27,.91);
    float grain=noise(uv*float2(90,1120));
    float slow=noise(uv*float2(8,55));
    float metal=.95,rough=.27;
    float3 base=float3(.69,.73,.78);
    if(kind==1) {base=float3(.34,.41,.48);rough=.235;}
    if(kind==2) {base=float3(.92,.49,.13);rough=.24;}
    if(kind==3) {base=float3(.08,.43,.53);rough=.065;metal=0;}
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
        metal=0;rough=.84;float2 xy=id==18?p.yz:p.xy+p.z*float2(.1,.94);
        if(id==18)xy.x+=.19*fmod(floor(xy.y*5.6),2);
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
        float2 w=id==18?p.yz:p.xz;
        metal=0;rough=.78;
        if(kind==24){
            float t=w.x*36+sin(w.y*4+w.x*3)+.3*sin(w.x*79);
            n=normalize(geometric+(id==18?float3(0,.83*cos(t),.02):float3(.83*cos(t),0,.02)));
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
        float3 along=id==18?float3(0,1,0):float3(1,0,0);
        float2 q=float2(dot(p,along),p.z)*3.3;
        float2 cell=frac(q);
        bool turn=frac((floor(q.x)+floor(q.y))*.5)>.1;
        float u=turn?cell.y:cell.x;
        float blade=frac(u*5);
        float shade=.19+.81*(1-abs(2*blade-1));
        float edge=min(min(cell.x,1-cell.x),min(cell.y,1-cell.y));
        float side=blade>.5?.54:-.54;
        n=normalize(geometric+side*(turn?float3(0,0,1):along));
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
    if(kind==9)return float4(1,.84+.06*sin(eyeTime.w*18+p.x*22),.42,1);
    if(kind==32)return float4(1,.96,.85,1);
    base*=.81+.24*slow+.12*grain;
    rough+=.08*(grain-.5)+.045*(slow-.5);
    float ao=occlusion(i.p,p,geometric);
    float3 r=reflect(-v,n);
    float3 F=lerp(float3(.04,.04,.04),base,metal);
    F+=(1-F)*pow(1-saturate(dot(n,v)),5);
    // Diffuse bounce tint depends on the enclosure. Only indirect lighting
    // is occluded here. The direct part has a shadow test per fixture.
    float3 bounce=float3(.152,.172,.206);
    if(finish.y==0)bounce=float3(.22,.256,.32);
    else if(finish.x==1)bounce=float3(.31,.162,.077);
    else if(finish.x==2)bounce=float3(.38,.359,.314);
    else if(finish.x==3)bounce=float3(.25,.084,.071);
    else if(finish.x==4)bounce=float3(.074,.17,.23);
    float3 c=ao*((1-metal)*base*bounce*(.77+.23*n.z)+sky(r,rough)*F*(.58-.34*rough));
    [loop]for(int k=0;k<int(renderPass.x);k++){
        Light src=lights[k];
        float3 to=src.origin.xyz-p;
        float d2=dot(to,to);
        if(src.origin.w<.05 && d2>1.21)continue;
        float3 l=to*rsqrt(d2+.0000001);
        float nl=dot(n,l);
        if(nl<=0)continue;
        float vis=visibility(src,p,geometric,nl);
        if(vis<=0)continue;
        float radius=src.origin.w;
        float flux=vis/(d2+radius*radius);
        if(radius<.05)flux*=1-smoothstep(.50,1.21,d2);
        float spread=radius*rsqrt(d2+radius*radius);
        float gloss=sqrt(rough*rough+.24*spread);
        c+=brdf(n,v,l,base,metal,gloss)*src.energy.rgb*flux;
    }
    if(kind==3){
        // Approximate a polished glass bead with a tinted transmitted lobe.
        float3 through=refract(-v,n,1/1.52);
        float edge=1-saturate(dot(n,v));
        c+=ao*((1-F)*base*(.17+.75*saturate(-through.z))+F*sky(r,.035)*2.4);
        c+=float3(.37,.8,1)*pow(edge,3);
    }
    float2 st=i.p.xy/viewport.xy-.5;
    c*=1.04-1.10*dot(st,st);
    c=saturate((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14));
    return float4(pow(c,.45454),1);
}

// A single full-screen triangle covers the client without a diagonal seam.
Texture2D<float4> resolvedScene:register(t2);
SamplerState smoothScene:register(s1);
float4 scaleVS(uint id:SV_VertexID,out float2 uv:TEXCOORD0):SV_Position{
    uv=float2((id<<1)&2,id&2);
    return float4(uv*float2(2,-2)+float2(-1,1),0,1);
}
float4 scalePS(float4 pixel:SV_Position,float2 uv:TEXCOORD0):SV_Target{
    // Smooth the interpolation weights while preserving contrast at texel centers.
    float2 p=uv*viewport.xy-.5;
    float2 w=frac(p);
    float2 at=(floor(p)+.5+lerp(w,w*w*(3-2*w),.56))/viewport.xy;
    return resolvedScene.SampleLevel(smoothScene,at,0);
}
