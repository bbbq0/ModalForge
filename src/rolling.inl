// Included in scene.cpp inside namespace scene. All lengths and impulses are SI.
// The solver's point set is transient. Match localized patches in both material
// frames, independent of manifold order, triangle id, or the identity of the desk.
namespace {
using Pair=std::pair<int,int>;
struct LoadedPatch {
    B p,q,n;
    float impulse;
    B friction{0,0,0};
    float mu=0;
    int driveA=-1,driveB=-1;
    float stiffness=0,listen=1;
    B deskStart{0,0,0};
    float rollShare=0;
    double* residual=nullptr;
    B localA{0,0,0},localB{0,0,0},normal{0,0,0};
};
using PatchMap=std::map<Pair,std::vector<LoadedPatch>>;
static void collectLoad(PatchMap& out,int a,int b,B p,B q,B n,float j,B friction,float mu){
    if(j<1.e-5f || (a<0 && b<0))return;
    if(a<b){std::swap(a,b);std::swap(p,q);n=-n;friction=-friction;}
    auto& list=out[{b,a}];
    // Combine duplicate seam contacts, keep spatially separated supports distinct.
    for(auto& x:list){
        if((p-x.p).length2()>.012f*.012f || n.dot(x.n)<.94f)continue;
        float w=j/(x.impulse+j);
        x.p=x.p.lerp(p,w);x.q=x.q.lerp(q,w);
        x.n=x.n.lerp(n,w).normalized();x.impulse+=j;x.friction+=friction;return;
    }
    list.push_back({p,q,n,j,friction,mu});
}
static B smoothPoint(const Body& b,B point,B inward){
    if(b.sphere)return inward*(-.5f*b.spec.size);
    if(b.spec.hoop && std::abs(inward.z())<.65f){
        B radial(-inward.x(),-inward.y(),0);
        if(radial.dot(point)>.43f*b.spec.size)
            return radial.normalized()*(.5f*b.spec.size)+B(0,0,point.z());
    }
    if(b.profile.empty())return point;
    // For a revolved lip, reconstruct the support azimuth from the opposing
    // surface normal. Retain the measured radial/axial section and feature.
    B axis(.5f*b.spec.size,.5f*b.spec.size,0);
    B d=point+b.center-axis;
    B u(-inward.x(),-inward.y(),0);
    B radial(d.x(),d.y(),0);
    if(radial.length()<.24f*b.spec.size || u.length2()<.0025f)return point;
    u.normalize();
    if(u.dot(radial.normalized())<.974f)return point;
    return axis+u*radial.length()+B(0,0,d.z())-b.center;
}
// Smooth the interior of a revolved profile for spherical support. Minimize
// the center-to-profile distance, independent of gravity or world orientation.
// Only replace a solver normal if both the feature and the gap are consistent.
static bool sphereOnDish(const Body& dish,const ContactState& sd,const ContactState& ball,
                         float radius,B& inward,B& local){
    B c=sd.pose.invXform(ball.c)+dish.center-B(.5f*dish.spec.size,.5f*dish.spec.size,0);
    float unit=dish.spec.size/280;
    float r=std::hypot(c.x(),c.y())/unit,z=c.z()/unit;
    if(r>132 || z<15 || !std::isfinite(r))return false;
    auto& p=dish.profile;
    auto height=[&](float u){
        int i=0;
        while(i<13 && u>p[i+1].first)++i;
        auto slope=[&](int j){
            if(j==0 || j==14)return 0.f;
            return (p[j+1].second-p[j-1].second)/(p[j+1].first-p[j-1].first);
        };
        auto [a,y]=p[i];auto [b,w]=p[i+1];float t=(u-a)/(b-a);
        return y+(w-y)*t*t*(3-2*t)+(b-a)*t*(1-t)*((1-t)*slope(i)-t*slope(i+1));
    };
    auto d2=[&](float u){float v=height(u)-z;return (u-r)*(u-r)+v*v;};
    float lo=0,hi=p[14].first;
    for(int it=0;it<28;++it){
        float l=(2*lo+hi)/3,h=(lo+2*hi)/3;
        if(d2(l)<d2(h))hi=h;else lo=l;
    }
    float u=r<=75?r:(lo+hi)*.5f;
    B radial=r>1.e-5f?B(c.x(),c.y(),0)/(r*unit):B(1,0,0);
    B pt=unit*(radial*u+B(0,0,height(u)));
    B delta=c-pt;
    if(std::abs(delta.length()-radius)>.20f*radius || delta.length2()<1.e-10f)return false;
    B normal=sd.pose.getBasis()*delta.normalized();
    if(normal.dot(inward)<.82f)return false;
    inward=normal;
    local=pt+B(.5f*dish.spec.size,.5f*dish.spec.size,0)-dish.center;
    return true;
}
static float curvatureRadius(const Body* b,B x){
    if(!b)return 0;
    if(b->spec.hoop && std::hypot(x.x(),x.y())>.46f*b->spec.size)return .012f;
    if(b->sphere)return b->spec.size*.5f;
    if(!b->profile.empty()){
        B d=x+b->center;
        float r=std::hypot(d.x()-.5f*b->spec.size,d.y()-.5f*b->spec.size);
        // Local roundover of the lip or foot, in metres. The broad well is flat.
        if(r>.46f*b->spec.size)return b->spec.size*.013f;
        if(d.z()<.02f*b->spec.size)return b->spec.size*.007f;
    }
    return 0;
}
static double compliance(int material){
    auto& m=presets[material];
    return (1-m.poisson*m.poisson)/m.young;
}
// Fixed broadband surface height in each body's material coordinates. Smooth
// the spectrum by the contact footprint, then taper before temporal Nyquist.
using Wave=std::array<double,frames>;
static void texture(Wave& dst,int id,int mat,B start,B end,float radius,const BenchFinish* surface=nullptr){
    constexpr double heightUm[]={.52,.40,.55,.15,2.2,1.25,.28,.58};
    static const B dirs[]={{.8f,.5f,.34f},{-.26f,.7f,.66f},{.13f,-.89f,.44f},
        {.95f,.18f,-.23f},{-.74f,.57f,.36f},{-.35f,-.81f,.47f},{.6f,-.11f,.79f},
        {.36f,.84f,.4f},{-.82f,-.54f,-.19f},{.12f,.64f,-.76f},
        {.77f,.42f,-.48f},{-.5f,.28f,.82f}};
    double wavelength=.011;
    for(int j=0;j<12;++j,wavelength*=.695){
        B dir=dirs[j].normalized();
        double k=2*pi/wavelength,step=k*dir.dot(end-start)/frames;
        double band=std::clamp((.97-std::abs(step)/pi)/.25,0.,1.);
        double blur=.45*radius*k;
        double amp=(surface?surface->microns:heightUm[mat])*1.e-6*.60*std::exp(-.5*blur*blur)*band/(1+.16*j);
        if(amp<1e-12)continue;
        double phase=k*dir.dot(start)+.5*step+1.91*j+2.17*id;
        double prev=amp*std::sin(phase-step),cur=amp*std::sin(phase),c=2*std::cos(step);
        for(auto& sample:dst){
            sample+=cur;
            double next=c*cur-prev;prev=cur;cur=next;
        }
    }
}
static Kick coupling(Body& body,B local,B n){
    auto& g=body.modes->grid;
    Hit h=nearest(g,(ev(local+body.center)/body.spec.size).cwiseQuotient(g.extent));
    h.direction=ev(n).normalized();
    return excite(*body.modes,body.bank,h,1.);
}
static void rollingPatches(Sim& sim,const ContactState* state,PatchMap& patches){
    static_assert(frames==200);
    for(auto& [key,loads]:patches){
        auto& pair=sim.history[key];
        int a=key.second,b=key.first;
        Body& A=*sim.bodies[a];Body* Bdy=b>=0?sim.bodies[b].get():nullptr;
        auto& tracks=pair.tracks;
        tracks.erase(std::remove_if(tracks.begin(),tracks.end(),
            [&](const PatchTrack& p){return sim.tick-p.stamp>2;}),tracks.end());
        // LoadedPatch may retain an address into this vector until the micro solve.
        if(sim.coupledModes)tracks.reserve(tracks.size()+loads.size());
        int last=pair.loaded;pair.loaded=sim.tick;
        if(!sim.rollingEnabled)continue;
        auto& sa=state[a];
        B zero(0,0,0);
        auto& sb=state[b>=0?b:a];
        std::sort(loads.begin(),loads.end(),[](const auto& x,const auto& y){return x.impulse>y.impulse;});
        for(auto& contact:loads){
            B n=contact.n;
            B na=sa.pose.getBasis().transpose()*n,nb=b>=0?sb.pose.getBasis().transpose()*-n:-n;
            B x=sa.pose.invXform(contact.p),y=b>=0?sb.pose.invXform(contact.q):contact.q;
            // Reconstruct a point on the smooth primitive and put the opposite
            // point at its tangential projection, including on a moving partner.
            B ax=smoothPoint(A,x,na);
            B by=Bdy?smoothPoint(*Bdy,y,nb):y;
            B correction=sa.pose.getBasis()*(ax-x);
            if(Bdy && (Bdy->sphere || (!A.sphere && !Bdy->profile.empty())))
                correction=sb.pose.getBasis()*(by-y);
            correction-=n*correction.dot(n);
            x+=sa.pose.getBasis().transpose()*correction;
            y+=Bdy?sb.pose.getBasis().transpose()*correction:correction;
            if(Bdy && A.sphere && !Bdy->profile.empty() && sphereOnDish(*Bdy,sb,sa,.5f*A.spec.size,n,y)){
                na=sa.pose.getBasis().transpose()*n;nb=sb.pose.getBasis().transpose()*-n;
                x=na*(-.5f*A.spec.size);
            }else if(Bdy && Bdy->sphere && !A.profile.empty()){
                B m=-n;
                if(sphereOnDish(A,sa,sb,.5f*Bdy->spec.size,m,x)){
                    n=-m;na=sa.pose.getBasis().transpose()*n;nb=sb.pose.getBasis().transpose()*m;
                    y=nb*(-.5f*Bdy->spec.size);
                }
            }
            B va=sa.v+sa.w.cross(contact.p-sa.c);
            B vb=Bdy?sb.v+sb.w.cross(contact.q-sb.c):zero;
            B dw=sa.w-(Bdy?sb.w:zero);
            float slip=(va-vb).cross(n).length();
            // Friction work is distinct from rolling roughness. Aggregate
            // active contact patches before synthesis to avoid seam impulses.
            if(b==-1 && last==sim.tick-1 && slip>.012f &&
               (!sim.last.count(key) || sim.tick-sim.last.at(key)>2)){
                float work=std::max(0.f,-contact.friction.dot(va-vb))*hz;
                work=std::min(work,contact.mu*contact.impulse*hz*slip);
                work*=std::min(1.f,(slip-.012f)/.055f);
                A.rub+=work; A.speedRub+=work*slip; A.rubPoint+=contact.q*work;
                if(sim.script.splitDesk && contact.q.x()>=0)A.hideRub+=work;
            }
            float spin=dw.cross(n).length();
            float lever=(contact.p-sa.c).length();
            if(Bdy)lever=std::min(lever,(contact.q-sb.c).length());
            float motion=slip+spin*lever;
            // A moving observer, common rigid motion, static resting pressure,
            // or spin about a fixed point alone must not create rolling sound.
            float reach=std::clamp(.014f+motion*2.f/hz,.018f,.060f);
            PatchTrack* prev=nullptr;
            float best=2*reach*reach;
            for(auto& tr:tracks){
                int gap=sim.tick-tr.stamp;
                if(gap<1 || gap>2 || tr.n.dot(n)<.78f)continue;
                float d=((tr.a-x).length2()+(tr.b-y).length2())/(gap*gap);
                if(d<best){best=d;prev=&tr;}
            }
            if(!prev){tracks.emplace_back();prev=&tracks.back();}
            auto& tr=*prev;
            bool linked=sim.tick-tr.stamp==1;
            float raw=contact.impulse*hz;
            bool strike=sim.last.count(key) && sim.last.at(key)==sim.tick;
            // Exclude the initial impact impulse from the steady pressure estimate.
            float load=strike?0.f:(linked?tr.load+.27f*(raw-tr.load):raw);
            float distance=linked?std::max((x-tr.a).cross(na).length(),(y-tr.b).cross(nb).length()):0;
            float travel=distance*hz;
            float activity=std::clamp((std::min(motion,travel)-.003f)/.036f,0.f,1.f);
            if(!linked || strike || last!=sim.tick-1 || load<=0 || (activity==0 && tr.activity==0)){
                tr.stamp=sim.tick;tr.a=x;tr.b=y;tr.n=n;tr.load=load;tr.activity=0;tr.residual=0;continue;
            }
            // Hertz tangent stiffness at the filtered support load. The contact
            // area also acts as a spatial low pass. Approximate unknown edge radii.
            int ma=A.spec.material,mb=Bdy?Bdy->spec.material:4;
            auto surface=top(sim.script.splitDesk,b,contact.q);
            double E=1/(compliance(ma)+(surface?surface->compliance:compliance(mb)));
            double r1=curvatureRadius(&A,x),r2=curvatureRadius(Bdy,y);
            double R=r1 && r2?r1*r2/(r1+r2):r1+r2;
            if(!R)R=.006;
            float radius=float(std::cbrt(3*load*R/(4*E)));
            double K=2*E*radius;
            Wave h{};
            texture(h,a,ma,tr.a,x,radius);
            texture(h,b,mb,tr.b,y,radius,surface);
            // Amplify quiet rolling pairs only on the synthesis path.
            // Limit the extra gain when a hand presses down on the marble.
            contact.listen=sim.script.rollingGain;
            if(auto it=sim.script.pairGain.find(key);Bdy && it!=sim.script.pairGain.end()){
                float weight=9.81f*std::min(A.mass,Bdy->mass);
                contact.listen*=it->second.roll*std::min(1.f,weight/std::max(load,raw));
            }
            auto attach=[&](Body& body,B pos,B normal,Kick& map){
                MovingForce f;
                f.end=coupling(body,pos,normal);
                // Listening gain only. Do not rescale force or Bullet impulses.
                for(double& v:f.end)v*=body.bank.gong?std::sqrt(body.mass):contact.listen;
                f.begin=tr.activity>0?map:f.end;
                map=f.end;
                body.forces.push_back(f);
            };
            // The soundboard needs the force history in both coupling modes.
            contact.driveA=int(A.forces.size());
            contact.driveB=Bdy?int(Bdy->forces.size()):-1;
            contact.normal=n;
            if(b==-1 && sim.script.splitDesk){
                contact.deskStart=tr.b;
                // Translation without rotation is a slide. The orthogonal
                // spin component carries the load along a rolling footprint.
                float roll=sa.w.cross(contact.p-sa.c).cross(n).length();
                contact.rollShare=std::clamp((roll-slip)/std::max(.012f,roll),0.f,1.f);
            }
            if(sim.coupledModes){
                contact.stiffness=float(K);
                contact.residual=&tr.residual;
                contact.localA=x;contact.localB=y;
            }
            attach(A,x,na,tr.mapA);
            if(Bdy)attach(*Bdy,y,nb,tr.mapB);
            double square=0;
            for(int k=0;k<frames;++k){
                double t=(k+.5)/frames;
                double gate=tr.activity+t*(activity-tr.activity);
                double force=(tr.load+t*(load-tr.load))*gate*std::tanh(K*h[k]/load);
                square+=force*force;
                A.forces.back().dv[k]=float(force/(rate*A.mass));
                if(Bdy)Bdy->forces.back().dv[k]=float(force/(rate*Bdy->mass));
            }
            if(sim.trace)sim.rolling.push_back({a,b,x,y,n,load,travel,slip,radius,float(std::sqrt(square/frames))});
            tr.stamp=sim.tick;tr.a=x;tr.b=y;tr.n=n;tr.load=load;tr.activity=activity;
        }
    }
}
} // namespace
