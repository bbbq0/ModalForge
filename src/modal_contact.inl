// Operator-split contact correction. Bullet already supplied the low-rate
// constraint impulses. Integrate the elastic deviations on the audio clock.
// Kept separate from synthesis so microphone/monitor controls cannot do work.
namespace {
constexpr double microDt=1./rate;
struct Mechanics {
    Body* body=nullptr;
    int count=0;
    Kick c{},s{};
    B linear{0,0,0},angular{0,0,0}; // velocity corrections within this Bullet tick
    void init(Body& target,int modes){
        body=&target;
        count=std::min(modes,int(body->bank.tones.size()));
        for(int i=0;i<count;++i){
            auto& t=body->bank.tones[i];
            double damp=std::exp(-body->support[i]*microDt);
            c[i]=damp*t.c;s[i]=damp*t.s;
        }
    }
    void advance(){
        for(int i=0;i<count;++i){
            double x=body->elasticRe[i],y=body->elasticIm[i];
            body->elasticRe[i]=c[i]*x-s[i]*y;
            body->elasticIm[i]=s[i]*x+c[i]*y;
        }
    }
};
static Hit patchFace(Body& b,B x){
    auto& grid=b.modes->grid;
    V p=ev(x+b.center)/b.spec.size;
    for(const auto& patch:b.patches)if((patch.position-p).squaredNorm()<1e-9)return patch.face;
    return nearest(grid,p.cwiseQuotient(grid.extent));
}
static double elasticWeight(const Body& body){
    // FEM mass matrix uses unit density and normalized length.
    return std::sqrt(body.modes->volume/body.mass);
}
static void externalModes(Body& b,int count,B x,B impulse){
    Hit h=patchFace(b,x);
    for(int i=0;i<std::min(count,int(b.bank.tones.size()));++i){
        auto& tone=b.bank.tones[i];
        double w=2*pi*tone.hz*.00016;
        b.elasticRe[i]+=elasticWeight(b)*sample(*b.modes,tone.column,h).dot(ev(impulse))*(b.bank.gong?tone.filter:std::exp(-.5*w*w));
    }
}
static double contactModulus(const Body* a,const Body* b,const BenchFinish* surface){
    if(surface)return 1/(compliance((a?a:b)->spec.material)+surface->compliance);
    return 1/(compliance(a?a->spec.material:4)+compliance(b?b->spec.material:4));
}
static double effectiveRadius(const Body* a,B x,const Body* b,B y){
    double r=curvatureRadius(a,x),s=curvatureRadius(b,y);
    return r && s?r*s/(r+s):r+s>0?r+s:.006;
}
struct Side {
    Mechanics* m=nullptr;
    B arm{0,0,0},axis[3],torque[3],invTorque[3];
    Kick jac[3]{};
    int audio[3]{-1,-1,-1};
    void init(Mechanics& data,const ContactState& pose,B local,B point,const B* basis,float sign,
              int drive=-1,double gain=1.,double width=0.,bool transient=false){
        m=&data;
        auto& body=*m->body;
        auto& rb=*body.rigid;
        arm=point-rb.getCenterOfMassPosition();
        auto h=patchFace(body,local);
        for(int d=0;d<(transient?1:3);++d){
            axis[d]=basis[d]*sign;
            torque[d]=arm.cross(axis[d]);
            invTorque[d]=rb.getInvInertiaTensorWorld()*torque[d];
            h.direction=ev(pose.pose.getBasis().transpose()*axis[d]).normalized();
            for(int i=0;i<m->count;++i){
                auto& tone=body.bank.tones[i];
                double freq=width*(2*pi*tone.hz);
                jac[d][i]=elasticWeight(body)*sample(*body.modes,tone.column,h).dot(h.direction)
                         *std::exp(-.5*freq*freq);
            }
            if(transient)continue;
            if(d==0 && drive>=0){audio[d]=drive;continue;}
            audio[d]=int(body.forces.size());
            body.forces.emplace_back();
            auto& f=body.forces.back();
            f.begin=f.end=excite(*body.modes,body.bank,h,body.bank.gong?std::sqrt(body.mass):gain);
        }
    }
    double speed(int d,bool rigid=true)const{
        if(!m)return 0;
        const auto& body=*m->body;
        double v=rigid?m->linear.dot(axis[d])+m->angular.dot(torque[d]):0.;
        for(int i=0;i<m->count;++i)
            v+=jac[d][i]*(body.elasticRe[i]-body.bank.tones[i].ratio*body.elasticIm[i]);
        return v;
    }
    double inverseMass(int d)const{
        if(!m)return 0;
        double w=m->body->rigid->getInvMass()+torque[d].dot(invTorque[d]);
        for(int i=0;i<m->count;++i)w+=jac[d][i]*jac[d][i];
        return w;
    }
    void kick(int d,double j,bool rigid=true){
        if(!m || j==0)return;
        auto& b=*m->body;
        for(int i=0;i<m->count;++i)b.elasticRe[i]+=jac[d][i]*j;
        if(rigid){
            m->linear+=axis[d]*float(j/b.mass);
            m->angular+=invTorque[d]*float(j);
        }
    }
    void listen(int d,int k,double j){
        if(m && j!=0)m->body->forces[audio[d]].dv[k]+=float(j/m->body->mass);
    }
    void commit(B impulse){
        if(!m || impulse.length2()<1.e-24f)return;
        auto& rb=*m->body->rigid;
        if(impulse.length2()>1.e-14f)rb.activate(true);
        rb.applyImpulse(impulse,arm);
    }
};
// Project an isolated strike with a reciprocal Gaussian contact window.
// Use the correction alone on Bullet, and the shared impulse once on the modes.
static float impactExchange(Sim& sim,const ContactState* state,int a,int b,B p,B q,B n,
                            float impulse,float closing,double& duration){
    Body* A=a<0?nullptr:sim.bodies[a].get();
    Body* Bdy=b<0?nullptr:sim.bodies[b].get();
    B point=(p+q)*.5f;
    B x=A?state[a].pose.invXform(p):p,y=Bdy?state[b].pose.invXform(q):q;
    double wr=(A?A->rigid->computeImpulseDenominator(point,n):0)
             +(Bdy?Bdy->rigid->computeImpulseDenominator(point,n):0);
    if(wr<=0)return impulse;
    double H=(4./3)*contactModulus(A,Bdy,top(sim.script.splitDesk,std::min(a,b),a<0?p:q))*std::sqrt(effectiveRadius(A,x,Bdy,y));
    duration=2.94*std::pow(1.25/(wr*H),.4)*std::pow(double(closing),-.2);
    if(!sim.coupledModes || sim.rigidControl)return impulse;
    Mechanics ma,mb; Side u,v;
    if(A){ma.init(*A,sim.coupledModes);u.init(ma,state[a],x,point,&n,1,-1,1,duration*.19,true);}
    if(Bdy){mb.init(*Bdy,sim.coupledModes);v.init(mb,state[b],y,point,&n,-1,-1,1,duration*.19,true);}
    double vm=u.speed(0,false)+v.speed(0,false);
    double w=u.inverseMass(0)+v.inverseMass(0);
    double shared=std::max(0.,(wr*impulse-vm)/w);
    // A single row cannot be allowed to do positive net work in an impact.
    shared=std::min(shared,2*std::max(0.,closing-vm)/w);
    double change=shared-impulse;
    u.kick(0,shared,false);v.kick(0,shared,false);
    u.commit(n*float(change));v.commit(-n*float(change));
    if(sim.trace)sim.exchange.push_back({a,b,true,impulse,0,change,0,0,std::abs(vm),shared});
    return float(shared);
}
struct ReactivePatch {
    int a,b,drive;
    double* carried=nullptr;
    Side u,v;
    B basis[3],point;
    double preload,mu,drag[2],stiff,visc,w[3],gap=0.;
    double total[3]{},texture=0,square=0,peak=0,minImpulse=1.e100;
    void init(Sim& sim,Mechanics* mech,const ContactState* state,int ia,int ib,const LoadedPatch& c){
        a=ia;b=ib;drive=c.driveA;
        Body& A=*sim.bodies[a]; Body* Bdy=b>=0?sim.bodies[b].get():nullptr;
        B x=drive>=0?c.localA:state[a].pose.invXform(c.p);
        B y=drive>=0?c.localB:Bdy?state[b].pose.invXform(c.q):c.q;
        point=(c.p+c.q)*.5f;
        basis[0]=drive>=0?c.normal:c.n;
        btPlaneSpace1(basis[0],basis[1],basis[2]);
        double gain=drive>=0?c.listen:1.;
        u.init(mech[a],state[a],x,point,basis,1,c.driveA,gain);
        if(Bdy)v.init(mech[b],state[b],y,point,basis,-1,c.driveB,gain);
        for(int i=0;i<3;++i)w[i]=u.inverseMass(i)+v.inverseMass(i);
        preload=double(c.impulse)/frames;mu=c.mu;
        for(int i=0;i<2;++i)drag[i]=double(c.friction.dot(basis[i+1]))/frames;
        double norm=std::hypot(drag[0],drag[1]);
        if(norm>mu*preload)for(auto& j:drag)j*=mu*preload/norm;
        double E=contactModulus(&A,Bdy,top(sim.script.splitDesk,b,c.q));
        stiff=c.stiffness>0?c.stiffness:2*E*std::cbrt(.75*c.impulse*hz*effectiveRadius(&A,x,Bdy,y)/E);
        visc=.16*std::sqrt(stiff/w[0]);
        carried=c.residual;
        if(carried)gap=*carried;
    }
    double velocity(int d)const{return u.speed(d)+v.speed(d);}
    void apply(int d,double j){u.kick(d,j);v.kick(d,j);total[d]+=j;}
    void step(int k){
        // The raw texture term is already in the sound buffer. It is a prescribed
        // normal load fluctuation, independent of listening gain.
        double j0=drive>=0?u.m->body->forces[drive].dv[k]*u.m->body->mass:0;
        j0=std::max(-preload,j0);
        texture+=j0;
        apply(0,j0);
        // Backward Euler linearized Hertz spring about the Bullet preload.
        // Linked moving patches retain their elastic offset across ticks.
        double vn=velocity(0),z=visc+stiff*microDt;
        peak=std::max(peak,std::abs(u.speed(0,false)+v.speed(0,false)));
        double dj=-microDt*(stiff*gap+z*vn)/(1+microDt*z*w[0]);
        dj=std::max(-preload-j0,dj);
        apply(0,dj);
        double jn=std::max(0.,preload+j0+dj);
        minImpulse=std::min(minImpulse,jn);
        // Project the tangential trial impulse onto the local Coulomb disk.
        // The stored drag is the impulse already resolved by Bullet.
        double tang[2];
        for(int d=1;d<3;++d){
            double eta=microDt*.7*visc;
            tang[d-1]=drag[d-1]-eta*velocity(d)/(1+eta*w[d]);
        }
        double mag=std::sqrt(tang[0]*tang[0]+tang[1]*tang[1]);
        if(mag>mu*jn)for(auto& j:tang)j*=mu*jn/mag;
        for(int d=1;d<3;++d){
            double j=tang[d-1]-drag[d-1];apply(d,j);u.listen(d,k,j);v.listen(d,k,j);
        }
        gap+=microDt*velocity(0);
        // Replace the uncorrected normal sample, including any unloading clip.
        double j=j0+dj;
        for(auto side:{&u,&v})if(side->m){
            auto& body=*side->m->body;
            body.forces[side->audio[0]].dv[k]=float(j/body.mass);
        }
        square+=dj*dj;
    }
    void finish(Sim& sim){
        B change=basis[0]*float(total[0])+basis[1]*float(total[1])+basis[2]*float(total[2]);
        if(carried)*carried=gap;
        u.commit(change);v.commit(-change);
        if(sim.trace)sim.exchange.push_back({a,b,false,preload*frames,texture,total[0]-texture,
            std::hypot(total[1],total[2]),rate*std::sqrt(square/frames),peak,minImpulse});
    }
};
static void advanceElastic(Sim& sim,const ContactState* state,const PatchMap& patches){
    std::array<Mechanics,16> mech;
    int count=int(sim.bodies.size());
    bool awake[16]{};
    for(int i=0;i<count;++i){
        auto& body=*sim.bodies[i];
        mech[i].init(body,sim.rigidControl?0:sim.coupledModes);
        for(int j=0;j<mech[i].count;++j)
            if(std::abs(body.elasticRe[j])+std::abs(body.elasticIm[j])>1.e-9)awake[i]=true;
    }
    // Include all bodies connected to an excited mode or moving patch. Only
    // entirely quiet contact components can skip reciprocal projection.
    for(auto& [pair,group]:patches)for(auto& row:group)if(row.driveA>=0)awake[pair.second]=true;
    for(int pass=0;pass<count;++pass){
        bool changed=false;
        for(auto& [pair,group]:patches){
            int a=pair.first,b=pair.second;
            if(a>=0 && awake[a]!=awake[b]){awake[a]=awake[b]=true;changed=true;}
        }
        if(!changed)break;
    }
    std::vector<ReactivePatch> links;
    links.reserve(patches.size()*3);
    for(auto& [pair,group]:patches){
        if(!awake[pair.second])continue;
        auto it=sim.last.find(pair);
        if(it!=sim.last.end() && it->second==sim.tick)continue; // impact handled separately
        int supports=0;
        for(auto& row:group){
            // Preserve all moving tracks and at most three stationary supports
            // per pair. Bullet still integrates every manifold point.
            if(row.driveA<0 && ++supports>3)continue;
            links.emplace_back();
            links.back().init(sim,mech.data(),state,pair.second,pair.first,row);
        }
    }
    for(int k=0;k<frames;++k){
        // Alternating sweep direction avoids consistently favoring one patch.
        if(k&1){for(auto it=links.rbegin();it!=links.rend();++it)it->step(k);}
        else for(auto& link:links)link.step(k);
        for(int i=0;i<count;++i)if(awake[i])mech[i].advance();
    }
    for(auto& link:links)link.finish(sim);
    for(int i=0;i<count;++i)if(!awake[i]){
        sim.bodies[i]->elasticRe={};sim.bodies[i]->elasticIm={};
    }
}
} // namespace
