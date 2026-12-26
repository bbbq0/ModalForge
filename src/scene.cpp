#include "scene.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <set>
namespace scene {
static B bv(V v){return B(float(v.x()),float(v.y()),float(v.z()));}
static V ev(B v){return {v.x(),v.y(),v.z()};}
Finish finishFromName(const std::string& name){
    for(int i=0;i<int(std::size(finishes));++i)if(name==finishes[i])return Finish(i);
    throw std::runtime_error("Expected Stone, Timber, Plaster, Drapes or Cave");
}
Script::Script(const fs::path& path){
    std::ifstream f(path);
    if(!f)throw std::runtime_error("Cannot open scene");
    std::string line;
    int n=0;
    std::map<std::string,int> ids;
    while(std::getline(f,line)){
        ++n;
        std::istringstream in(line.substr(0,line.find('#')));
        std::string tag;
        if(!(in>>tag))continue;
        auto check=[&](bool pass){if(!pass)throw std::runtime_error("Invalid scene line "+std::to_string(n));};
        auto read=[&](){float v=0;check(bool(in>>v) && std::isfinite(v));return v;};
        auto vec=[&](float low,float high){
            B v;for(int i=0;i<3;++i){v[i]=read();check(v[i]>=low && v[i]<=high);}return v;};
        if(tag=="duration"){float d=read();check(d>=.1f && d<=120); ticks=int(std::round(hz*d));}
        else if(tag=="acceleration"){int on;check(bool(in>>on) && (on==0 || on==1));acceleration=on!=0;}
        else if(tag=="desk_sound"){int on;check(bool(in>>on) && (on==0 || on==1));deskSound=on!=0;}
        else if(tag=="low_hz"){lowHz=read();check(lowHz>=0 && lowHz<=20);}
        else if(tag=="gong_modes"){check(bool(in>>gongModes) && gongModes>=16 && gongModes<=maxModes);}
        else if(tag=="gong_low_hz"){gongFloor=read();check(gongFloor>=0 && gongFloor<=20);}
        else if(tag=="mallet_ms"){malletMs=read();check(malletMs>=.03f && malletMs<=1);}
        else if(tag=="split_desk")splitDesk=true;
        else if(tag=="suspend" || tag=="round_hoop"){
            std::string id;in>>id;check(ids.count(id)!=0);
            auto& spec=objects[ids.at(id)];
            if(tag=="suspend")spec.suspended=true;
            else {check(spec.mesh.filename()==L"ring.obj");spec.hoop=true;}
        }else if(tag=="room"){
            room.size=vec(2.5f,20);
            std::string wall,floor,ceiling;
            check(bool(in>>wall>>floor>>ceiling));
            room.walls=finishFromName(wall);room.floor=finishFromName(floor);room.ceiling=finishFromName(ceiling);
        }else if(tag=="pressure_gain"){
            pressureGain=read();check(pressureGain>=0 && pressureGain<=100);
        }else if(tag=="rolling_gain"){
            rollingGain=read();check(rollingGain>=0 && rollingGain<=1000);
        }else if(tag=="pair_gain"){
            std::string a,b;check(bool(in>>a>>b) && a!=b && ids.count(a) && ids.count(b));
            float hit=read(),roll=read();
            check(hit>=0 && hit<=32 && roll>=0 && roll<=4096);
            pairGain[std::minmax(ids.at(a),ids.at(b))]={hit,roll};
        }else if(tag=="listener"){
            listener.position=vec(-5,5);
            listener.yaw=read();listener.pitch=read();listener.radius=read();listener.pinna=read();
            check(listener.radius>=.055 && listener.radius<=.125 && listener.pinna>=.04 && listener.pinna<=.095 &&
                std::abs(listener.pitch)<=90 && std::abs(listener.yaw)<36000);
        }else if(tag=="body"){
            Spec s{};std::string obj,mat;
            check(bool(in>>s.name>>obj>>mat) && !ids.count(s.name) && objects.size()<16);
            s.mesh=path.parent_path()/obj;
            while(s.material<int(std::size(presets)) && mat!=presets[s.material].name)++s.material;
            check(s.material<int(std::size(presets)));
            s.size=read();check(s.size>=.03f && s.size<=2.3 && bool(in>>s.grid));
            s.position=vec(-5,5);s.yaw=read();check(std::abs(s.yaw)<36000);
            ids[s.name]=int(objects.size());objects.push_back(s);
        }else if(tag=="tune_key"){
            std::string id;in>>id;check(ids.count(id)!=0);
            auto& key=objects[ids.at(id)];
            check(key.mesh.filename()==L"xylophone.obj" && key.material==4);
            check(bool(in>>key.keyNote) && key.keyNote>=60 && key.keyNote<=96);
            key.suspended=true;
        }else if(tag=="launch"){
            std::string id;in>>id;check(ids.count(id)!=0);
            auto& spec=objects[ids.at(id)];
            spec.roll=read();spec.pitch=read();spec.velocity=vec(-6,6);
            check(std::abs(spec.roll)<=360 && std::abs(spec.pitch)<=360);
        }else if(tag=="dish_bands"){
            std::string id;in>>id;check(ids.count(id)!=0);
            objects[ids.at(id)].dishBands=true;
        }else if(tag=="spin"){
            std::string id;in>>id;check(ids.count(id)!=0);
            auto& spec=objects[ids.at(id)];
            spec.verticalSpin=read();spec.axialSpin=read();
            check(std::abs(spec.verticalSpin)<=24 && std::abs(spec.axialSpin)<=24);
        }else if(tag=="at"){
            Command c;
            float t=read();check(t>=0 && t<120);c.time=int(std::round(t*hz));
            in>>c.type;
            if(c.type=="grab" || c.type=="impulse"){
                std::string id;in>>id;check(ids.count(id)!=0);c.object=ids.at(id);c.a=vec(0,1);c.b=vec(-100,100);
            }else if(c.type=="orbit"){c.a.setX(read());check(std::abs(c.a.x())<=48);}
            else if(c.type=="look"){c.b=vec(-360,360);check(std::abs(c.b.y())<=90);}
            else if(c.type=="finish"){
                std::string name;check(bool(in>>name));
                c.object=name=="Dry"?-1:int(finishFromName(name));
            }
            else if(c.type=="move") c.b=vec(-5,5);
            else check(c.type=="release" || c.type=="roll");
            events.push_back(c);
        }else check(false);
        std::string extra;check(!(in>>extra));
    }
    std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.time<b.time;});
    if(objects.empty() || ticks==0 || (!events.empty() && events.back().time>=ticks))
        throw std::runtime_error("Scene needs bodies and a duration covering all events.");
}

// Coalesce occupied cells into disjoint rectangular collision parts. Cavities stay hollow.
#include "bench.inl"
// Roll the two physical skins around the same meridian as the FEM.
// Use convex bands to keep the concavity and the return behind the rim.
static void shellContact(Body& b){
    auto& g=b.modes->grid;
    auto& s=g.section;
    b.center=bv(g.centroid*b.spec.size);
    double r=std::hypot(.18,.419);
    for(size_t k=1;k<s.size();++k)if(s[k].x()>=r){
        V a=s[k-1],d=s[k]-a;
        b.spec.pinOffset=float(a.y()+d.y()*(r-a.x())/d.x()-g.centroid.z());
        break;
    }
    int stop=int(s.size())-1;
    for(int start=0;start<stop;){
        int end=std::min(stop,start+(s[start].x()<.455?5:2));
        for(int j=0;j<32;++j){
            auto hull=std::make_unique<btConvexHullShape>();
            for(int k=start;k<=end;k++){
                V p=s[k],t=(s[std::min(stop,k+1)]-s[std::max(0,k-1)]);
                t.z()=0;t.normalize();
                for(int sign:{-1,1}){
                    V q=p+V(-t.y(),t.x(),0)*(.5*sign*p.z());
                    if(k==0)q.x()=0;
                    for(int l:{j,j+1}){
                        double a=2*pi*l/32;
                        V v(.5+q.x()*cos(a),.5+q.x()*sin(a),q.y());
                        hull->addPoint(bv(v*b.spec.size)-b.center,false);
                    }
                }
            }
            hull->setMargin(.00005f);hull->recalcLocalAabb();
            b.compound.addChildShape(btTransform::getIdentity(),hull.get());
            b.parts.push_back(std::move(hull));
        }
        start=end;
    }
}
static void geometry(Body& body){
    if(!body.modes->grid.section.empty()){shellContact(body);return;}
    auto& g=body.modes->grid;
    using I=std::array<int,3>;
    std::set<I> cells;
    V centroid=V::Zero();
    for(auto& c:g.cells){
        V p=g.nodes[c[0]];
        centroid+=p+.5*g.step;
        auto q=p.cwiseQuotient(g.step).array().round().cast<int>().eval();
        cells.insert({q.x(),q.y(),q.z()});
    }
    body.center=bv(centroid*(body.spec.size/g.cells.size()));
    B step=bv(g.step*body.spec.size);
    // The provided dish includes a section in millimetres that also generated its OBJ.
    // Preserve the annular support and hollow well in the collision model.
    std::ifstream mesh(body.spec.mesh);
    std::string line;
    std::getline(mesh,line);
    body.sphere=line=="# ModalForge sphere v1";
    if(body.sphere && !g.extent.isApprox(V::Ones(),1.e-5))throw std::runtime_error("Sphere must have equal dimensions");
    if(line=="# ModalForge dinner plate v1. Metres, Z up."){
        while(std::getline(mesh,line) && line.rfind("# section_mm ",0)==0){
            float r,z;
            if(!(std::istringstream(line.substr(13))>>r>>z) || r<0 || r>140 || z<0 || z>35 || body.profile.size()>100)
                throw std::runtime_error("Bad plate profile.");
            body.profile.emplace_back(r,z);
        }
        if(body.profile.size()!=45)throw std::runtime_error("Incomplete plate section.");
    }
    while(!cells.empty()){
        I a=*cells.begin(),b=a;
        auto visit=[&](I lo,I hi,bool erase){
            for(int x=lo[0];x<=hi[0];++x)for(int y=lo[1];y<=hi[1];++y)for(int z=lo[2];z<=hi[2];++z){
                if(erase)cells.erase({x,y,z});
                else if(!cells.count({x,y,z}))return false;
            }return true;
        };
        for(int dim=0;dim<3;++dim){
            for(;;){I lo=a,hi=b;lo[dim]=++hi[dim];if(!visit(lo,hi,false))break;++b[dim];}
        }
        visit(a,b,true);
        Box box;
        for(int j=0;j<3;++j){
            box.half[j]=.5f*(b[j]+1-a[j])*step[j];
            box.center[j]=a[j]*step[j]+box.half[j]-body.center[j];
        }
        body.boxes.push_back(box);
        if(body.spec.hoop || body.sphere || !body.profile.empty())continue;
        auto part=std::make_unique<btBoxShape>(box.half);
        part->setMargin(std::min(.001f,.1f*box.half[box.half.minAxis()]));
        btTransform local;local.setIdentity();local.setOrigin(box.center);
        body.compound.addChildShape(local,part.get());body.parts.push_back(std::move(part));
    }
    if(body.spec.hoop)hoopGeometry(body);
    if(body.spec.dishBands && body.profile.empty())throw std::runtime_error("dish_bands requires a revolved dish");
    if(body.sphere){
        auto sphere=std::make_unique<btSphereShape>(.5f*body.spec.size);
        body.compound.addChildShape(btTransform::getIdentity(),sphere.get());
        body.parts.push_back(std::move(sphere));
    }
    if(!body.profile.empty()){
        const float unit=body.spec.size/280;
        auto addPart=[&](std::unique_ptr<btCollisionShape> part,float height){
            btTransform pose;pose.setIdentity();
            pose.setOrigin(unit*B(140,140,height)-body.center);
            body.compound.addChildShape(pose,part.get());
            body.parts.push_back(std::move(part));
        };
        auto well=std::make_unique<btCylinderShapeZ>(unit*B(70,70,5));
        well->setMargin(.08f*unit);
        addPart(std::move(well),10);
        constexpr int sectors=48;
        // A convex hull across the full section bridges a concave well.
        // Clip it into annuli for scenes with objects inside the dish.
        constexpr float cuts[]={69,81,86,91,96,101,106,111,116,126,140};
        int bands=body.spec.dishBands?int(std::size(cuts))-1:1;
        for(int i=0;i<sectors;++i)for(int band=0;band<bands;++band){
            auto wedge=std::make_unique<btConvexHullShape>();
            for(int j:{i,i+1}){
                float angle=float(j*2*pi/sectors);
                auto vertex=[&](float r,float z){
                    wedge->addPoint(unit*B(r*std::cos(angle),r*std::sin(angle),z),false);
                };
                if(bands==1){
                    vertex(69,5);vertex(69,15);
                    for(auto [r,z]:body.profile)if(r>=70)vertex(r,z);
                }else{
                    float lo=cuts[band],hi=cuts[band+1];
                    for(size_t k=1;k<body.profile.size();++k){
                        auto [r0,z0]=body.profile[k-1];
                        auto [r1,z1]=body.profile[k];
                        if(r0>=lo && r0<=hi)vertex(r0,z0);
                        for(float cut:{lo,hi})if((r0-cut)*(r1-cut)<0)
                            vertex(cut,z0+(z1-z0)*(cut-r0)/(r1-r0));
                    }
                }
            }
            wedge->setMargin(.08f*unit);wedge->recalcLocalAabb();
            addPart(std::move(wedge),0);
        }
    }
}
Sim::Sim(const Script& input,std::shared_ptr<Modes> existing):script(input){
    world.split=input.splitDesk;
    world.setGravity(B(0,0,-9.81f));
    world.getSolverInfo().m_numIterations=16;
    world.getSolverInfo().m_restitutionVelocityThreshold=.12f;
    auto wall=[&](B center,B half,btQuaternion orientation=btQuaternion::getIdentity()){
        boundaries.push_back(std::make_unique<btBoxShape>(half));
        auto obj=std::make_unique<btRigidBody>(0,nullptr,boundaries.back().get());
        obj->setWorldTransform(btTransform(orientation,center));
        obj->setFriction(.72f);obj->setRestitution(.70f);
        obj->setUserIndex(-1-int(walls.size()));
        world.addRigidBody(obj.get());walls.push_back(std::move(obj));
    };
    wall(B(0,0,-.08f),B(1.36f,.85f,.08f));
    // The inside face passes through the desk edge at z=0. A thrown
    // body has extra room higher up and slides back toward the desk.
    for(float side:{-1.f,1.f}){
        float angle=side*std::atan(.80f);
        btQuaternion qx(B(0,1,0),angle),qy(B(1,0,0),-angle);
        wall(B(side*1.32f,0,0)+quatRotate(qx,B(side*.045f,0,1.9f)),B(.045f,5,2.25f),qx);
        wall(B(0,side*.81f,0)+quatRotate(qy,B(0,side*.045f,1.9f)),B(5,.045f,2.25f),qy);
    }
    std::map<std::tuple<fs::path,int,int>,std::shared_ptr<Modes>> cache;
    for(auto& spec:script.objects){
        auto item=std::make_unique<Body>();auto& b=*item;
        b.spec=spec;
        Controls cfg;cfg.mat=presets[spec.material];cfg.length=spec.size;
        constexpr double softness[]={.037,.027,.032,.024,.096,.17,.031,.038};
        cfg.softness=softness[spec.material];
        auto& m=cache[{spec.mesh,spec.grid,spec.material}];
        if(existing && script.objects.size()==1)m=existing;
        cfg.lowHz=script.lowHz;
        bool shell=spec.mesh.extension()==L".shell";
        bool disc=shell || spec.mesh.filename()==L"gong.obj";
        if(disc){
            if(gong<0)gong=int(bodies.size());
            cfg.gain=2.8;cfg.lowHz=script.gongFloor;cfg.softness=script.malletMs;
            if(!m && shell)m=std::make_shared<Modes>(solveShell(shellGrid(spec.mesh,spec.grid),cfg.mat.poisson,script.gongModes));
            if(!m)m=std::make_shared<Modes>(solveGong(voxelize(spec.mesh,spec.grid),cfg.mat.poisson,script.gongModes));
        }
        if(!m)m=std::make_shared<Modes>(solve(voxelize(spec.mesh,spec.grid),cfg.mat.poisson,40));
        // Geometrically similar bars share one free-body FEM solve. Scale all
        // dimensions before constructing collision, inertia and acoustic transfer.
        if(spec.keyNote){
            double pitchHz=440.*std::exp2((spec.keyNote-69)/12.);
            double w=std::sqrt(m->lambda[0]*cfg.mat.young/cfg.mat.density);
            cfg.length=w/(2*pi*pitchHz);
            // Similar felt contact patch relative to each key thickness.
            cfg.softness=.38*cfg.length;
            cfg.gain=4.3*keyTrim;
            auto trial=tune(*m,cfg);
            if(trial.tones.empty())throw std::runtime_error("Cannot tune bar");
            cfg.length*=trial.tones.front().hz/pitchHz;
            if(cfg.length<.03 || cfg.length>2.3)throw std::runtime_error("Key size outside scene limits");
            spec.size=b.spec.size=float(cfg.length);
        }
        b.modes=m;
        b.bank=tune(*m,cfg);
        // A small solid marble can have its entire spectrum above 20 kHz.
        // Keep its mass and contacts without folding modes back into audio.
        geometry(b);
        if(b.sphere && spec.material==3 && marble<0)marble=int(bodies.size());
        if(spec.dishBands && dish<0)dish=int(bodies.size());
        if(b.bank.tones.empty() && !b.sphere)throw std::runtime_error("No audible modes on "+spec.name);
        if(spec.keyNote)std::cout<<spec.name<<" fundamental "<<b.bank.tones.front().hz<<" Hz, length "<<spec.size<<" m\n";
        if(b.bank.gong){
            std::cout<<"Gong "<<(script.nonlinear?"nonlinear":"linear")<<" | bending "<<b.bank.tones.size()
                     <<" | coupled bending "<<Gong::order<<" | stress fraction "<<m->gong->retained<<" | residual "<<m->maxResidual
                     <<" | band Hz "<<b.bank.tones.front().hz<<" to "<<b.bank.tones.back().hz<<" | lowest Hz";
            for(int j=0;j<6;++j)std::cout<<" "<<std::sqrt(m->lambda[j]*cfg.mat.young/cfg.mat.density)/(2*pi*cfg.length);
            std::cout<<"\n";
        }
        b.synth=std::make_unique<Synth>(b.bank);
        b.mass=float(m->volume*std::pow(cfg.length,3)*cfg.mat.density);
        // Diagonal of inertia about the voxel center of mass, including offset terms.
        B inertia(0,0,0);
        for(auto& box:b.boxes){
            float mass=8*float(cfg.mat.density)*box.half.x()*box.half.y()*box.half.z();
            B u=box.half*box.half/3+box.center*box.center;
            inertia+=mass*(B(1,1,1)*(u.x()+u.y()+u.z())-u);
        }
        if(b.sphere && spec.material==3){
            float radius=.5f*spec.size;
            b.mass=float(4*pi*cfg.mat.density*radius*radius*radius/3.);
            inertia=B(1,1,1)*(.4f*b.mass*radius*radius);
        }
        if(shell)inertia=bv(m->grid.inertia*(cfg.mat.density*std::pow(cfg.length,5)));
        // Match Bullet's diagonal inertia with the second central moment
        // of a constant-density cloud: C = (tr(I)/2 * Id - I) / mass.
        B moment=inertia/b.mass;
        b.variance=B(1,1,1)*(.5f*(moment.x()+moment.y()+moment.z()))-moment;
        b.variance.setMax(B(0,0,0));
        b.volumeRadius=b.sphere?.5*spec.size:std::cbrt(3*b.mass/(4*pi*cfg.mat.density));
        b.strikeWidth=.001*(disc || spec.keyNote?cfg.softness:std::max(.16,cfg.softness));
        b.pulses.reserve(8);
        btCollisionShape* shape=&b.compound;
        if(b.sphere && spec.material==3)shape=b.parts.front().get(); // Bullet CCD requires convex shapes.
        b.rigid=std::make_unique<btRigidBody>(b.mass,nullptr,shape,inertia);
        constexpr float bounce[]={.58f,.66f,.48f,.62f,.39f,.34f,.42f,.53f};
        constexpr float friction[]={.42f,.36f,.45f,.32f,.65f,.72f,.46f,.44f};
        if(b.sphere){
            b.rigid->setRollingFriction(spec.material==3?.000055f:.00016f);
            if(spec.material==3){
                b.rigid->setCcdMotionThreshold(.25f*spec.size);
                b.rigid->setCcdSweptSphereRadius(.45f*spec.size);
            }
        }
        if(spec.keyNote)for(size_t j=1;j<walls.size();++j)
            b.rigid->setIgnoreCollisionCheck(walls[j].get(),true);
        b.rigid->setUserIndex(int(bodies.size()));b.rigid->setFriction(friction[spec.material]);
        bool ceramicDish=spec.material==6 && !b.profile.empty();
        b.rigid->setRestitution(ceramicDish?.65f:bounce[spec.material]);
        b.rigid->setDamping(ceramicDish?.016f:.03f,ceramicDish?.026f:.08f);
        std::cout<<spec.name<<" "<<cfg.mat.name<<" "<<b.mass<<" kg, "<<b.parts.size()<<" parts, "<<b.bank.tones.size()<<" tones\n";
        if(!b.profile.empty() && (spec.verticalSpin || spec.axialSpin))rim.id=int(bodies.size());
        bodies.push_back(std::move(item));
    }
    for(auto& c:script.events)if(c.type=="roll" && (marble<0 || dish<0))
        throw std::runtime_error("roll needs a glass sphere and a dish_bands plate");
    if(bodies.size()==1 && !bodies.front()->profile.empty() && bodies.front()->spec.size<=.35f){
        camera.eye=B(.06f,-.71f,.66f);
        camera.target=B(.06f,0,.083f);
        if(rim.id>=0){
            camera.eye=B(.043f,-.55f,.50f);
            camera.target=B(.043f,.04f,.128f);
        }
    }
    if(bodies.size()==2 && (bodies[0]->sphere || bodies[1]->sphere)
       && (!bodies[0]->profile.empty() || !bodies[1]->profile.empty())){
        camera.target=B(0,0,.02f);camera.eye=B(0,-.315f,.381f);
    }
    if(marble==0 && bodies.size()==1 && script.splitDesk){
        const auto& s=bodies.front()->spec;
        // Frame a single tabletop roll using its initial direction of travel.
        B travel(s.velocity.x(),s.velocity.y(),0);
        if(travel.length2()>1.e-6f){
            camera.target=s.position+travel.normalized()*.16f;
            camera.eye=camera.target+B(-.20f,-.28f,.41f);
        }
    }
    if(gong>=0 && bodies.size()==1){
        camera.target=bodies.front()->spec.position;
        bool shell=!bodies[0]->modes->grid.section.empty();
        camera.eye=camera.target+(shell?B(.405f,-.79f,.134f):B(0,-.855f,.085f))*bodies.front()->spec.size/.56f;
    }
    B offset=camera.eye-camera.target;
    camera.home=std::atan2(offset.z(),std::hypot(offset.x(),offset.y()));
    // Stop before crossing the desktop or the camera pole.
    camera.minPitch=std::max(-90.f,script.listener.pitch+(camera.home-1.46f)*float(180/pi));
    camera.maxPitch=std::min(90.f,script.listener.pitch+(camera.home-.025f)*float(180/pi));
    reset();
    for(auto& b:bodies)if(b->spec.suspended){
        for(float side:{-1.f,1.f}){
            auto pin=std::make_unique<btPoint2PointConstraint>(*b->rigid,b->spec.pin(side));
            world.addConstraint(pin.get());
            pins.push_back(std::move(pin));
        }
    }
}
Sim::~Sim(){
    for(auto& pin:pins)world.removeConstraint(pin.get());
    for(auto& b:bodies)world.removeRigidBody(b->rigid.get());
    for(auto& w:walls)world.removeRigidBody(w.get());
}
void Sim::reset(bool play,int modes){
    std::lock_guard guard(mutex);
    if(field)field->resetDesk();
    if(modes>=0)coupledModes=modes;
    orbit=desiredOrbit=lookOffset=0;walking=0;slide=false;marbleDelay=0;
    listener=script.listener;scripted=play;tick=0;event=0;last.clear();history.clear();collisions=mutual=0;dragged=selected=-1;
    // Rebuild broadphase insertion order as well as transforms. Retaining
    // old dynamic-tree pairs can change the order of simultaneous impulses
    // on R, making an acoustic A/B diverge on the next plate bounce.
    for(auto& b:bodies)if(b->rigid->isInWorld())world.removeRigidBody(b->rigid.get());
    for(auto& w:walls)world.removeRigidBody(w.get());
    broad.resetPool(&dispatcher);
    solver.reset();
    for(auto& w:walls)world.addRigidBody(w.get());
    for(int id=0;id<int(bodies.size());++id)place(id);
}
void Sim::respin(){
    std::lock_guard guard(mutex);
    if(rim.id<0)return;
    selected=rim.id;dragged=-1;paused=false;marbleDelay=0;scripted=false;
    // Reset a marble inside the bowl before the near-vertical launch.
    if(selected==dish && marble>=0)place(marble);
    for(auto i=last.begin();i!=last.end();){
        if(i->first.first==selected || i->first.second==selected ||
           (selected==dish && marble>=0 && (i->first.first==marble || i->first.second==marble)))i=last.erase(i);
        else ++i;
    }
    for(auto i=history.begin();i!=history.end();){
        if(i->first.first==selected || i->first.second==selected ||
           (selected==dish && marble>=0 && (i->first.first==marble || i->first.second==marble)))i=history.erase(i);
        else ++i;
    }
    place(selected);
}
void Sim::place(int id){
        auto& b=bodies[id];
        auto& r=*b->rigid;
        if(r.isInWorld())world.removeRigidBody(&r);
        auto& spec=b->spec;
        btQuaternion orientation;
        orientation.setEulerZYX(float(spec.yaw*pi/180),float(spec.pitch*pi/180),float(spec.roll*pi/180));
        btTransform t(orientation,spec.position);
        r.setCenterOfMassTransform(t);r.setInterpolationWorldTransform(t);
        r.setLinearVelocity(spec.velocity);
        r.setAngularVelocity(B(0,0,spec.verticalSpin)+t.getBasis().getColumn(2)*spec.axialSpin);
        r.clearForces();r.setHitFraction(1);r.setDeactivationTime(0);
        if(id==rim.id){
            bool visible=rim.visible;
            rim=RimTrace{};rim.id=id;rim.start=tick;rim.visible=visible;
            rim.tilt=float(std::acos(std::clamp(t.getBasis()[2][2],-1.f,1.f))*180/pi);
        }
        r.activate(true);world.addRigidBody(&r);
        b->synth=std::make_unique<Synth>(b->bank);b->synth->nonlinear=script.nonlinear;b->lastKick={};b->lastTick=-1;b->patches.clear();b->forces.clear();
        b->pulses.clear();b->accelerationHits=0;++b->generation;b->elasticRe={};b->elasticIm={};b->support.fill(0);b->spatial=Spatial{};b->level=b->flash=0;b->contacts=b->impulses=0;
}
void Sim::sound(int id,B local,B direction,float strength,double width){
    auto& b=*bodies[id];
    auto& g=b.modes->grid;
    Hit h=nearest(g,(ev(local+b.center)/b.spec.size).cwiseQuotient(g.extent));
    h.direction=ev(direction).normalized();
    double amplitude=b.bank.gong?strength:2.*std::tanh(strength/2.);
    if(!b.bank.gong && !width)width=.000046;
    if(trace)drives.push_back({id,h,float(amplitude)});
    b.lastKick=excite(*b.modes,b.bank,h,amplitude);
    // Soft surfaces spread an impulse in time, attenuating high modes.
    if(width>0)for(size_t i=0;i<b.bank.tones.size();++i){
        double w=2*pi*b.bank.tones[i].hz*width;
        b.lastKick[i]*=std::exp(-.5*w*w);
    }
    b.lastTick=tick;b.lastHit=h;
    b.synth->add(b.lastKick);
    b.flash=std::min(1.f,strength);
}
namespace { static void externalModes(Body&,int,B,B); }
void Sim::push(int id,B local,B impulse,bool strike){
    auto& b=*bodies[id];auto& r=*b.rigid;
    float mag=impulse.length();if(mag<1e-7f)return;
    if(mag>6*b.mass)impulse*=6*b.mass/mag;
    if(strike && script.acceleration)b.accelerate(r.getWorldTransform().getBasis(),local,impulse,b.strikeWidth);
    r.activate(true);r.applyImpulse(impulse,r.getWorldTransform().getBasis()*local);
    if(coupledModes && !rigidControl)externalModes(b,coupledModes,local,r.getWorldTransform().getBasis().transpose()*impulse);
    sound(id,local,r.getWorldTransform().getBasis().transpose()*impulse,b.bank.gong?impulse.length()/std::sqrt(b.mass):std::sqrt(impulse.length()/b.mass)*1.5f);
    ++b.impulses;
}
void Sim::setPitch(float degrees){
    listener.pitch=std::clamp(degrees,camera.minPitch,camera.maxPitch);
}
void Sim::command(const Command& c){
    if(c.type=="finish"){
        script.room.reflections=c.object>=0;
        if(c.object>=0)script.room.walls=Finish(c.object);
        return;
    }
    if(c.type=="orbit"){desiredOrbit=c.a.x();return;}
    if(c.type=="look"){lookOffset=c.b.x()-script.listener.yaw;listener.yaw=c.b.x();setPitch(c.b.y());listener.roll=c.b.z();return;}
    if(c.type=="roll"){marbleDelay=3*hz;return;}
    if(c.type=="release"){slide=false;dragged=-1;return;}
    if(c.type=="move"){target=c.b;return;}
    auto& b=*bodies[c.object];
    B local=c.a*bv(b.modes->grid.extent)*b.spec.size-b.center;
    if(!b.modes->grid.section.empty()){
        auto h=nearest(b.modes->grid,ev(c.a));
        local=bv(h.point*b.spec.size)-b.center;
    }
    if(c.type=="impulse")push(c.object,local,c.b);
    else {anchor=local;target=c.b;dragged=c.object;}
}
// The camera travels along the same azimuth as the listener. A gradual
// change of path length keeps Doppler and the HRTF interpolation continuous.
void Sim::moveListener(){
    desiredOrbit=std::clamp(desiredOrbit+walking*32.f/hz,-48.f,48.f);
    orbit+=std::clamp(desiredOrbit-orbit,-38.f/hz,38.f/hz);
    float a=orbit*float(pi/180),c=cosf(a),u=sinf(a);
    auto ref=script.listener.position;
    float reach=std::min(.65f,std::max(0.f,script.room.size.x()*.5f-1.22f));
    listener.position=B(ref.x()*c-(ref.y()-reach*u*u)*u,ref.x()*u+(ref.y()-reach*u*u)*c,ref.z());
    listener.yaw=script.listener.yaw+lookOffset-orbit;
}
void Sim::pointer(B eye,B dir,int action,float wheel,bool planar){
    std::lock_guard guard(mutex);
    if(action==0){slide=false;dragged=-1;return;}
    if(action==4 && dragged>=0){
        auto& b=*bodies[dragged];auto& r=*b.rigid;
        scripted=false;dragged=-1;slide=false;marbleDelay=0;
        if(b.spec.suspended)return;
        // Release the spring before a smooth hand toss. Carry the measured
        // velocity and aim along the pointer, with enough lift for a short arc.
        B forward(dir.x(),dir.y(),0);
        if(forward.length2()<1.e-7f)forward=B(0,1,0);else forward.normalize();
        float speed=std::clamp(.8f+.46f*malletImpulse,.9f,3.6f);
        B desired=r.getLinearVelocity()*.68f+speed*(forward+B(0,0,.63f+.33f*dir.z()));
        if(desired.length()>5.5f)desired=desired.normalized()*5.5f;
        r.activate(true);r.applyCentralImpulse(b.mass*(desired-r.getLinearVelocity()));
        return;
    }
    if(action==4)return;
    if(action==2){
        if(dragged>=0){
            if(slide && !wheel){
                if(dir.z()<-.025f)target=eye+dir*((slideZ-eye.z())/dir.z());
                target.setX(std::clamp(target.x(),-1.23f,1.23f));target.setY(std::clamp(target.y(),-.74f,.74f));
                return;
            }
            slide=false;
            depth=std::clamp(depth-wheel*.13f,.45f,5.f);
            target=eye+dir*depth;
            target.setZ(std::clamp(target.z(),.02f,1.08f));
            target.setX(std::clamp(target.x(),-1.21f,1.21f));target.setY(std::clamp(target.y(),-.73f,.73f));
        }return;
    }
    struct Pick:btCollisionWorld::ClosestRayResultCallback{
        using ClosestRayResultCallback::ClosestRayResultCallback;
        bool needsCollision(btBroadphaseProxy* p)const override {
            return static_cast<btCollisionObject*>(p->m_clientObject)->getUserIndex()>=0;
        }
    } result(eye,eye+dir*20);
    world.rayTest(eye,eye+dir*20,result);
    if(!result.hasHit())return;
    scripted=false;marbleDelay=0;
    selected=result.m_collisionObject->getUserIndex();
    target=result.m_hitPointWorld;
    anchor=result.m_collisionObject->getWorldTransform().invXform(target);
    depth=(target-eye).length();
    if(action==1){
        dragged=selected;slide=planar;slideZ=target.z();
    }
    else {
        // A lightweight xylophone beater transmits less momentum than a gong mallet.
        auto& b=*bodies[selected];
        push(selected,anchor,dir*(b.spec.keyNote?.28f*b.mass:1.f)*malletImpulse);
    }
}
void Sim::tap(int id,const Hit& hit){
    std::lock_guard guard(mutex);
    auto& b=*bodies.at(id);
    selected=id;scripted=false;
    push(id,bv(hit.point)*b.spec.size-b.center,
         b.rigid->getWorldTransform().getBasis()*bv(hit.direction)*(b.spec.keyNote?.28f*b.mass:1.f)*malletImpulse);
}
void Sim::rollMarble(){
    std::lock_guard guard(mutex);
    if(marble<0 || dish<0)return;
    paused=false;scripted=false;marbleDelay=5*hz;dragged=-1;slide=false;
}
void Sim::releaseMarble(){
    auto& plate=*bodies[dish];auto& ball=*bodies[marble];
    auto& base=*plate.rigid;
    auto t=base.getWorldTransform();
    // Wait for a face-up, nearly settled dish. Reset the marble only.
    --marbleDelay;
    if(t.getBasis()[2][2]<.998f || base.getAngularVelocity().length()>.8f ||
       base.getLinearVelocity().length()>.15f)return;
    float d=plate.spec.size,r=.5f*ball.spec.size;
    B local=B(.5f*d,.5f*d,d*(15.f/280)+r+.006f)-plate.center;
    // Release close to the flat well with rolling velocity below the rim escape speed.
    B offset=t.getBasis()*local+B(.226f*d,0,0);
    B v(0,.36f,0);
    auto& rb=*ball.rigid;
    btTransform pose(btQuaternion::getIdentity(),t.getOrigin()+offset);
    rb.setCenterOfMassTransform(pose);rb.setInterpolationWorldTransform(pose);
    rb.setLinearVelocity(base.getVelocityInLocalPoint(offset)+v);
    rb.setAngularVelocity(B(-v.y()/r,0,0));
    rb.clearForces();rb.activate(true);
    world.getBroadphase()->getOverlappingPairCache()->cleanProxyFromPairs(rb.getBroadphaseHandle(),&dispatcher);
    world.updateSingleAabb(&rb);
    for(auto it=history.begin();it!=history.end();)
        if(it->first.first==marble || it->first.second==marble)it=history.erase(it);else ++it;
    for(auto it=last.begin();it!=last.end();)
        if(it->first.first==marble || it->first.second==marble)it=last.erase(it);else ++it;
    ball.elasticRe={};ball.elasticIm={};ball.support.fill(0);
    ball.rub=ball.level=ball.flash=0;ball.pulses.clear();ball.accelerationHits=0;++ball.generation;
    selected=dish;marbleDelay=0;
}
void Sim::playKey(int index){
    std::lock_guard guard(mutex);
    for(auto& item:bodies){
        auto& b=*item;
        if(!b.spec.keyNote || index--!=0)continue;
        scripted=false;selected=b.rigid->getUserIndex();
        // Strike the middle of the front face along its moving normal.
        B dir=-b.rigid->getWorldTransform().getBasis().getColumn(2);
        push(selected,B(0,0,b.center.z()),dir*(.28f*b.mass*malletImpulse));
        return;
    }
}
void Sim::lift(int id){
    std::lock_guard guard(mutex);
    if(id<0 || id>=int(bodies.size()))return;
    scripted=false;selected=id;
    auto& b=*bodies[id];
    push(id,bv(b.modes->grid.extent.cwiseProduct(V(.64,.41,.3))*b.spec.size)-b.center,B(.15f,0,1.95f)*b.mass,false);
}
// Estimate periods from interpolated positive crossings of the simulated
// modal displacement. Suppress numerical leakage at a modal node.
void Sim::measureGong(){
    auto& b=*bodies[gong];
    auto& view=meter;
    view.visible=bodies.size()==1;
    view.nonlinear=script.nonlinear;view.shell=!b.modes->grid.section.empty();
    view.count=int(b.bank.tones.size());
    view.strength=malletImpulse;
    if(tick==b.lastTick || tick==0){
        std::fill_n(cycles,5,0);
        view.focus=-1;
        view.glide.fill(0);
        for(int j=0;j<5;++j)view.level[j]=view.hz[j]=0;
    }
    double peak=0;
    for(int j=0;j<5;++j){
        double f=std::sqrt(b.modes->lambda[j]*presets[b.spec.material].young/presets[b.spec.material].density)/(2*pi*b.spec.size);
        view.base[j]=float(f);
        double energy=0;
        for(int k=0;k<frames/8;++k){
            double z=probes[k][j];
            energy+=z*z;
            if(z>0 && prior[j]<=0){
                double time=tick/double(hz)+(k-z/(z-prior[j]))*8/rate;
                double* t=crossing[j];
                int n=cycles[j];
                t[n%6]=time;
                if(n>=5)view.hz[j]=float(5/(time-t[(n+1)%6]));
                cycles[j]++;
            }
            prior[j]=z;
        }
        view.level[j]=std::max(view.level[j]*.96f,float(std::sqrt(energy)*f));
        peak=std::max(peak,double(view.level[j]));
    }
    if(view.focus<0 && peak>1.e-7 && tick-b.lastTick>=6)
        view.focus=int(std::max_element(view.level,view.level+5)-view.level);
    for(int j=0;j<5;j++)if(view.level[j]<std::max(1.e-8,peak*.01) || view.hz[j]<.65*view.base[j] || view.hz[j]>1.6*view.base[j])view.hz[j]=0;
    if(tick%4==0){
        std::move(view.glide.begin()+1,view.glide.end(),view.glide.begin());
        view.glide.back()=view.focus<0?0:view.hz[view.focus];
    }
}
Snapshot Sim::snapshot(){
    std::lock_guard guard(mutex);
    Snapshot s;s.gong=meter;s.splitDesk=script.splitDesk;s.acoustics=acoustics;s.acoustics.room=script.room;s.rim=rim;s.tick=tick;s.selected=selected;
    s.acoustics.head=listener;s.elevation=camera.home-(listener.pitch-script.listener.pitch)*float(pi/180);
    s.hasGong=gong>=0;s.nonlinear=script.nonlinear;s.hasMarble=marble>=0 && dish>=0;
    s.held=dragged>=0 && !scripted && !bodies[dragged]->spec.suspended;s.marbleDelay=marbleDelay;
    s.orbit=orbit;s.strength=malletImpulse;s.tags=tags;s.keys=keys;s.desk=script.deskSound;s.acceleration=script.acceleration;
    s.paused=paused;s.headphones=listener.headphones;s.twoWay=coupledModes>0;
    for(auto& p:bodies){
        s.poses.push_back(p->rigid->getWorldTransform());s.flash.push_back(p->flash);
        s.levels.push_back(p->level);s.materials.push_back(presets[p->spec.material].name);
        s.names.push_back(p->spec.name);s.notes.push_back(p->spec.keyNote);
    }
    return s;
}

// Diagonal viscous support loss, adapted from Zheng & James (2011), section 5.3.
// Scale each mass-normalized mode by local velocity participation and normal load.
static void supportLoss(Body& b,const btTransform& pose,B point,B normal,float impulse,
                        float mu,Kick& loss,double& load){
    if(impulse<=0 || b.bank.tones.empty())return;
    double weight=impulse*hz/(9.81*b.mass);
    V p=ev(pose.invXform(point)+b.center)/b.spec.size;
    auto& g=b.modes->grid;
    auto it=std::find_if(b.patches.begin(),b.patches.end(),[&](auto& patch){
        return (patch.position-p).squaredNorm()<1e-9;
    });
    if(it==b.patches.end()){
        if(b.patches.size()>=256)b.patches.clear();
        b.patches.push_back({p,nearest(g,p.cwiseQuotient(g.extent))});
        it=b.patches.end()-1;
    }
    V n=ev(pose.getBasis().transpose()*normal).normalized();
    load+=weight;
    for(size_t i=0;i<b.bank.tones.size();++i){
        V u=sample(*b.modes,b.bank.tones[i].column,it->face);
        double d=u.dot(n);
        loss[i]+=weight*b.modes->volume*(mu*u.squaredNorm()+(1-mu)*d*d);
    }
}
#include "rolling.inl"
#include "modal_contact.inl"

// A compact-sphere dipole for a ball. For a general body distribute the
// dipoles over a Gaussian cloud of equal volume weight and matched inertia.
// The contact solver already applied J. No reaction is applied a second time.
void Body::accelerate(const btMatrix3x3& basis,B local,B impulse,double width){
    if(!(width>0 && impulse.length2()>0))return;
    constexpr double air=343.,rho=1.204,monitor=.095;
    auto inverse=basis.transpose();
    B j=inverse*impulse;
    B spin=sphere?B(0,0,0):rigid->getInvInertiaDiagLocal()*local.cross(j);
    double a=volumeRadius;
    double width2=width*width+1./(double(rate)*rate);
    double spread=std::max(.25*a*a,double(variance[variance.maxAxis()]));
    int length=int(std::ceil(10*rate*std::sqrt(width2+spread/(air*air))));
    double scale=monitor*rho*a*a*a/(2*air)*(spec.keyNote?keyTrim:1.);
    pulses.push_back({inverse,j/mass,spin,width2,scale,length});
    ++accelerationHits;
}
void Body::projectAcceleration(B direction,float* pressure)const{
    constexpr double air=343.;
    for(const auto& pulse:pulses){
        B n=pulse.inverse*direction;
        B cn=variance*n;
        double spread=.25*volumeRadius*volumeRadius;
        if(!sphere)spread=std::max(spread,double(cn.dot(n)));
        double sigma=std::sqrt(pulse.width2+spread/(air*air));
        double linear=n.dot(pulse.velocity);
        double angular=n.dot(pulse.spin.cross(cn))/(air*sigma);
        double gain=pulse.scale*rate/(std::sqrt(2*pi)*sigma);
        // With retarded time t+n.x/c the Gaussian integral of the projected
        // velocity is (n.dv)g + (n.(dw cross Cn)/c)g'. Difference endpoints
        // to integrate the pressure derivative exactly over a sample.
        auto envelope=[&](int j){
            if(j<=0 || j>=pulse.length)return 0.;
            double x=(j-.5*pulse.length)/(rate*sigma);
            return gain*(linear-angular*x)*std::exp(-.5*x*x);
        };
        double a=envelope(pulse.sample);
        int count=std::min(frames,pulse.length-pulse.sample);
        for(int j=0;j<count;++j){
            double next=envelope(pulse.sample+j+1);
            pressure[j]+=float(next-a);a=next;
        }
    }
}
void Body::advancePulses(){
    for(auto& p:pulses)p.sample+=frames;
    pulses.erase(std::remove_if(pulses.begin(),pulses.end(),[](const auto& p){
        return p.sample>=p.length;
    }),pulses.end());
}

void Sim::step(int16_t* audio){
    std::lock_guard guard(mutex);
    contacts.clear();drives.clear();exchange.clear();rolling.clear();
    for(auto& item:bodies){
        item->forces.clear();item->rub=item->speedRub=item->hideRub=0;item->rubPoint.setZero();
    }
    if(paused){std::fill_n(audio,2*frames,0);return;}
    while(scripted && event<script.events.size() && script.events[event].time==tick)command(script.events[event++]);
    moveListener();
    if(marbleDelay>0)releaseMarble();
    if(dragged>=0){
        auto& b=*bodies[dragged];auto& r=*b.rigid;
        B arm=r.getWorldTransform().getBasis()*anchor;
        B error=target-r.getCenterOfMassPosition()-arm;
        B accel=error*230.f-r.getVelocityInLocalPoint(arm)*21.f+B(0,0,9.81f);
        if(slide)accel.setZ(0);
        if(accel.length()>46)accel=accel.normalized()*46;
        r.activate(true);r.applyForce(b.mass*accel,arm);
    }
    ContactState pre[16];
    PatchMap patches;
    for(size_t i=0;i<bodies.size();++i){
        auto& r=*bodies[i]->rigid;
        if(r.getLinearVelocity().length()>6)r.setLinearVelocity(r.getLinearVelocity().normalized()*6);
        float spinLimit=bodies[i]->sphere?std::max(24.f,12.f/bodies[i]->spec.size):24.f;
        if(r.getAngularVelocity().length()>spinLimit)r.setAngularVelocity(r.getAngularVelocity().normalized()*spinLimit);
        pre[i]={r.getLinearVelocity(),r.getAngularVelocity(),r.getCenterOfMassPosition(),r.getWorldTransform()};
    }
    if(rim.id>=0){
        rim.count=0;rim.current=RimSample{};
        rim.tilt=float(std::acos(std::clamp(pre[rim.id].pose.getBasis()[2][2],-1.f,1.f))*180/pi);
    }
    world.stepSimulation(1.f/hz,0);
    struct Contact{int a,b;B p,q,n;float score=0;int first=-1;};
    std::map<std::pair<int,int>,Contact> impacts;
    Kick losses[16]{};double loads[16]{};
    auto vel=[&](int i,B p){return i<0?B(0,0,0):pre[i].v+pre[i].w.cross(p-pre[i].c);};
    for(int i=0;i<dispatcher.getNumManifolds();++i){
        auto m=dispatcher.getManifoldByIndexInternal(i);
        int a=m->getBody0()->getUserIndex(),b=m->getBody1()->getUserIndex();
        for(int j=0;j<m->getNumContacts();++j){
            auto& cp=m->getContactPoint(j);
            B p=cp.getPositionWorldOnA(),q=cp.getPositionWorldOnB(),n=cp.m_normalWorldOnB;
            float speed=(vel(b,q)-vel(a,p)).dot(n);
            float impulse=cp.getAppliedImpulse();
            B friction(0,0,0);
            if(impulse>0){
                if(cp.m_appliedImpulseLateral1!=0)friction+=cp.m_lateralFrictionDir1*cp.m_appliedImpulseLateral1;
                if(cp.m_appliedImpulseLateral2!=0)friction+=cp.m_lateralFrictionDir2*cp.m_appliedImpulseLateral2;
            }
            collectLoad(patches,a,b,p,q,n,impulse,friction,std::max(0.f,cp.m_combinedFriction));
            if(supportGain>0 && impulse>0 && cp.getDistance()<.0005f){
                float mu=std::clamp(cp.m_combinedFriction,0.f,1.f);
                auto surface=top(script.splitDesk,std::min(a,b),a<0?p:q);
                float weight=impulse*float(surface?surface->loss:1.);
                if(a>=0)supportLoss(*bodies[a],pre[a].pose,p,n,weight,mu,losses[a],loads[a]);
                if(b>=0)supportLoss(*bodies[b],pre[b].pose,q,-n,weight,mu,losses[b],loads[b]);
            }
            if(rim.id>=0 && impulse>=1.e-5f && ((a==rim.id && b==-1)||(b==rim.id && a==-1))){
                auto& st=pre[rim.id];auto& traced=*bodies[rim.id];
                B pos=a==rim.id?p:q;
                B local=(st.pose.invXform(pos)+traced.center)*(2.f/traced.spec.size)-B(1,1,0);
                RimSample samplePoint{pos,local,impulse,tick};
                if(rim.count<int(rim.points.size()))rim.points[rim.count++]=samplePoint;
                if(impulse>rim.current.impulse)rim.current=samplePoint;
            }
            int first=int(contacts.size());
            if(trace && (cp.getDistance()<=1e-5f || impulse>0)){
                auto recordPoint=[&](int id,int other,B pos,B normal){
                    if(id<0)return;
                    // Bullet's manifold positions belong to the pre-integration pose.
                    auto local=pre[id].pose.invXform(pos)+bodies[id]->center;
                    contacts.push_back({tick,id,other,cp.getLifeTime(),pos,local,normal,cp.getDistance(),impulse,speed});
                };
                recordPoint(a,b,p,n);recordPoint(b,a,q,-n);
            }
            if(int(contacts.size())==first)first=-1;
            if(speed<.085f || impulse<.0005f)continue;
            auto& record=impacts[std::minmax(a,b)];
            float energy=speed*impulse;
            if(energy>record.score)record={a,b,p,q,n,energy,first};
        }
    }
    for(auto& [pair,c]:impacts){
        if(last.count(pair) && tick-last[pair]<4)continue;
        // A manifold can turn over at a seam with no new collision. Require
        // separation or a substantial new approach while the pair is loaded.
        float approach=(vel(c.b,c.q)-vel(c.a,c.p)).dot(c.n);
        if(tick-history[pair].loaded<=3 && approach<.40f)continue;
        double duration=0;
        float shared=impactExchange(*this,pre,c.a,c.b,c.p,c.q,c.n,c.score/approach,approach,duration);
        if(coupledModes && !rigidControl)c.score=shared*approach;
        last[pair]=tick;++collisions;if(c.a>=0 && c.b>=0)++mutual;
        if(c.first>=0){
            contacts[c.first].sounding=true;
            if(c.a>=0 && c.b>=0)contacts[c.first+1].sounding=true;
        }
        auto surface=top(script.splitDesk,std::min(c.a,c.b),c.a<0?c.p:c.q);
        if(field && script.deskSound && std::min(c.a,c.b)==-1 && soloBody<0){
            B deskPoint=c.a<0?c.p:c.q;
            auto& object=*bodies[std::max(c.a,c.b)];
            field->deskImpulse(deskPoint,c.score/approach*std::abs(c.n.z()),script.splitDesk && deskPoint.x()>=0,
                               ((object.sphere && object.spec.material==3) || surface==&stoneTop)?duration:0.);
        }
        auto monitor=script.pairGain.find(pair);
        float trim=monitor!=script.pairGain.end()?monitor->second.hit:1.f;
        auto ring=[&](int i,B p,B n){
            if(i<0)return;
            auto& b=*bodies[i];
            auto& t=pre[i].pose;
            if(script.acceleration)b.accelerate(t.getBasis(),t.invXform(p),n*shared,.21*duration);
            sound(i,t.invXform(p),t.getBasis().transpose()*n,b.bank.gong?c.score/(approach*std::sqrt(b.mass)):trim*1.15f*std::sqrt(c.score/b.mass),surface?surface->width:0);
            ++b.contacts;
        };
        ring(c.a,c.p,c.n);ring(c.b,c.q,-c.n);
    }
    if(rim.id>=0)rim.tail[tick%rim.tail.size()]=rim.current;
    rollingPatches(*this,pre,patches);
    // Saturate large impact loads and smooth the transition over a few ticks.
    // The small distributed term approximates a finite patch missed by point sampling.
    for(size_t i=0;i<bodies.size();++i){
        Body& b=*bodies[i];
        for(size_t j=0;j<b.bank.tones.size();++j){
            double loss=(17.*losses[i][j]+4.*loads[i])/std::max(1.,loads[i]);
            double attenuation=supportGain*std::min(72.,loss);
            b.support[j]+=(attenuation-b.support[j])*(loads[i]>0?.28:.65);
        }
    }
    if(coupledModes)advanceElastic(*this,pre,patches);
    // The stone facing feels the opposite dynamic normal force at the
    // same rolling patch. Keep this path independent of sliding friction,
    // the presence of a dish and any audible modes in the rolling body.
    if(field && script.splitDesk && script.deskSound && soloBody<0 && rollingEnabled){
        for(auto& [pair,rows]:patches){
            if(pair.first!=-1)continue;
            auto& b=*bodies[pair.second];
            for(auto& row:rows){
                if(row.driveA<0 || row.rollShare<=0 || (row.q.x()>=0 && row.deskStart.x()>=0))continue;
                const auto& dv=b.forces[row.driveA].dv;
                float force[frames];
                // Calibrate the continuous normal path independently of the
                // brief impact. Cap its contribution at the reference marble
                // load when rolling larger bodies or pressing down by hand.
                constexpr float pickup=128.f,referenceN=.35f;
                float trim=referenceN/std::max(referenceN,row.impulse*hz);
                float scale=-row.normal.z()*row.rollShare*row.listen*pickup*trim;
                for(int i=0;i<frames;++i)force[i]=scale*b.mass*rate*dv[i];
                field->stoneRoll(row.deskStart,row.q,force);
            }
        }
    }
    // A marble has no audible modes of its own. Feed the dynamic component
    // of the vertical load into the supporting panel, including through a
    // resting dish. No static weight and no new mechanical impulse.
    if(field && script.deskSound && soloBody<0 && marble>=0 && rollingEnabled){
        for(int id:{marble,dish}){
            if(id<0)continue;
            Pair pair=std::minmax(id==marble?-1:id,marble);
            auto it=patches.find(pair);
            if(it==patches.end() || (id==dish && !patches.count({-1,id})))continue;
            auto& b=*bodies[id];
            for(auto& row:it->second){
                int channel=id==it->first.second?row.driveA:row.driveB;
                if(channel<0)continue;
                float force[frames];
                const auto& dv=b.forces[channel].dv;
                // Normal points into the higher-index body. The plate transmits
                // the low-frequency load to the desk through its foot ring.
                float z=row.normal.z()*(id==marble || id==pair.first?-1.f:1.f);
                auto gain=script.pairGain.find(pair);
                if(gain!=script.pairGain.end())z*=std::sqrt(gain->second.roll);
                for(int k=0;k<frames;k++)force[k]=z*b.mass*rate*dv[k];
                field->deskForce(id==dish?pre[id].c:row.q,force);
            }
        }
    }
    float mix[2*frames]{};
    int16_t pcm[2*frames];
    if(gong>=0)bodies[gong]->synth->trace=probes;
    if(field)field->render(*this,mix);
    else for(auto& ptr:bodies){
        auto& b=*ptr;
        b.flash*=.92f;
        int id=b.rigid->getUserIndex();
        b.synth->block(pcm,frames,soloBody==id?soloMode:-1,&b.support,&b.forces);
        if(!b.pulses.empty() && soloBody<0){
            B direction=listener.position-b.rigid->getCenterOfMassPosition();
            if(direction.length2()>1.e-12f)direction.normalize();
            float pressure[frames]{};
            b.projectAcceleration(direction,pressure);
            for(int j=0;j<frames;++j){
                float pulse=32760.f*pressure[j];
                for(int k:{2*j,2*j+1})pcm[k]=int16_t(std::clamp(pcm[k]+pulse,-32760.f,32760.f));
            }
        }
        double rms=0;for(int16_t v:pcm)rms+=double(v)*v;
        b.level=std::max(b.level*.93f,float(std::sqrt(rms/(2*frames))/32768));
        if(soloBody>=0 && soloBody!=id){b.level=0;continue;}
        B pos=b.rigid->getCenterOfMassPosition();
        if(listener.headphones){b.spatial.mix(listener,pos,pcm,mix);continue;}
        float pan=std::clamp(pos.x()*.64f,-.85f,.85f);
        float gain=.59f/std::max(.8f,1+pos.y()*.27f);
        float l=gain*std::sqrt(1-pan),r=gain*std::sqrt(1+pan);
        for(int j=0;j<2*frames;j+=2){
            mix[j]+=l*(.81f*pcm[j]+.19f*pcm[j+1]);
            mix[j+1]+=r*(.81f*pcm[j+1]+.19f*pcm[j]);
        }
    }
    for(auto& b:bodies)if(!b->pulses.empty())b->advancePulses();
    if(gong>=0)measureGong();
    // Feed the nonlinear state back into the next Bullet interval. Convert
    // from synthesis scale to mass-normalized mechanical velocity coordinates.
    if(coupledModes && !rigidControl)for(auto& b:bodies)if(b->bank.gong)
        b->synth->feedback(b->elasticRe,b->elasticIm,coupledModes,std::sqrt(b->modes->volume)/b->bank.scale);
    for(int j=0;j<2*frames;++j)audio[j]=int16_t(32760*std::tanh(mix[j]/32768.f));
    ++tick;
}
}
