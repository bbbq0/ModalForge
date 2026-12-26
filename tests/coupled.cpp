// Reuse the FEM basis for all trials. Measure the exact 400-frame work unit
// queued by the live player. No file IO or graphics inside the timed region.
#include "scene.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
using namespace scene;
using Clock=std::chrono::steady_clock;
static void check(bool truth,const char* reason){if(!truth)throw std::runtime_error(reason);}
struct Result {
    std::vector<float> path;
    std::vector<int16_t> pcm;
};
static Result trial(Sim& sim,int modes,bool control,float gain){
    sim.reset(true,modes);
    sim.rigidControl=control;sim.script.rollingGain=gain;
    auto ticks=sim.script.ticks;
    Result result;
    result.pcm.resize(size_t(2)*frames*ticks);
    std::vector<double> ms;
    double elapsed=0;
    int late=0;
    for(int t=0;t<ticks;t+=2){
        auto block=&result.pcm[2*t*frames];
        auto begin=Clock::now();
        sim.step(block);sim.step(block+2*frames);
        double dt=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        elapsed+=dt;ms.push_back(dt);if(dt>1000./120)++late;
        for(auto& body:sim.bodies){
            auto& r=*body->rigid;
            for(B v:{r.getCenterOfMassPosition(),r.getLinearVelocity(),r.getAngularVelocity()}){
                for(int k=0;k<3;++k){
                    check(std::isfinite(v[k]),"Nonfinite rigid state");
                    result.path.push_back(v[k]);
                }
            }
        }
    }
    std::sort(ms.begin(),ms.end());
    std::cout<<"modes "<<modes<<" control "<<control<<" gain "<<gain
             <<" | run_s "<<elapsed*.001<<" | x real-time "<<1000.*ticks/hz/elapsed
             <<" | ms p50 "<<ms[ms.size()/2]<<" p95 "<<ms[ms.size()*95/100]
             <<" p99 "<<ms[ms.size()*99/100]<<" max "<<ms.back()<<" >8.33ms "<<late<<std::endl;
    return result;
}
static void seeded(){
    // No roughness or external kicks. A mechanical vibration alone must
    // alter a resting support's rigid velocity and excite the listening bank.
    Script s;
    Spec spec{};spec.name="ball";spec.size=.052f;spec.grid=14;spec.material=5;
    spec.mesh="examples/ball.obj";spec.position=B(0,0,.026f);spec.yaw=0;
    s.objects.push_back(spec);
    Sim world(s);world.coupledModes=8;world.trace=true;world.rollingEnabled=false;
    int16_t buffer[2*frames];
    for(int i=0;i<160;++i)world.step(buffer);
    auto& b=*world.bodies[0];
    check(b.rigid->getLinearVelocity().length()<1.e-4f,"Rest not reached");
    auto h=nearest(b.modes->grid,V(.5,.5,0));
    for(int i=0;i<8;++i)b.elasticRe[i]=.00012*sample(*b.modes,b.bank.tones[i].column,h).z();
    world.step(buffer);
    check(!world.exchange.empty(),"No contact feedback");
    double impulse=0;
    for(auto& e:world.exchange){
        check(!e.impact && e.texture==0,"Unexpected forcing in seeded trial");
        impulse+=e.normal;
    }
    auto velocity=b.rigid->getLinearVelocity().z();
    std::cout<<"Seeded sphere feedback "<<std::scientific<<impulse<<" Ns, vertical speed "<<velocity<<" m/s"<<std::endl;
    check(std::abs(impulse)>1e-11 && std::abs(velocity)>1.e-9,"No transfer to Bullet");
    check(std::abs(b.mass*velocity-impulse)<2.e-8,"Impulse inconsistent with momentum change");
    for(int i=0;i<240;++i)world.step(buffer);
    check(b.rigid->getLinearVelocity().length()<1.e-4f,"Resting contact grew unstable");
}
int main()try{
    Sim sim(Script("examples/rolling.scene"));
    float gain=sim.script.rollingGain;
    std::cout<<std::fixed<<std::setprecision(4);
    auto ref=trial(sim,0,false,gain);
    auto control=trial(sim,8,true,gain);
    auto full=trial(sim,8,false,gain);
    auto repeat=trial(sim,8,false,gain);
    auto quiet=trial(sim,8,false,1);
    check(full.pcm==repeat.pcm && full.path==repeat.path,"Replay differed");
    check(ref.path!=full.path && control.path!=full.path,"Elastic modes did not affect trajectory");
    check(quiet.pcm!=full.pcm && quiet.path==full.path,"Monitor gain affected dynamics");
    double peak=0;
    for(size_t i=9;i<full.path.size();i+=18){
        double d=0;
        for(int k=0;k<3;++k)d+=std::pow(full.path[i+k]-control.path[i+k],2);
        peak=std::max(peak,std::sqrt(d));
    }
    std::cout<<"Peak ball center difference vs rigid patches "<<1000*peak<<" mm"<<std::endl;
    trial(sim,40,false,gain);
    seeded();
    std::cout<<"PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
