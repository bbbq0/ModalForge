#include "scene.hpp"
#include <iostream>
#include <chrono>
#include <algorithm>
#include <numeric>
using namespace scene;
using Clock=std::chrono::steady_clock;
int main()try{
    Script script("examples/workshop.scene");
    Sim sim(script);
    sim.field=createEngine(sim,fs::current_path());
    int16_t pcm[frames*4]{};
    // Repeat the whole simulation in one process in balanced order.
    std::cout<<"Microseconds for physics and synthesis per 400 stereo frames. 0 off, 1 on, 2 on in cave.\n";
    std::vector<double> means[3];
    std::vector<int> reference;
    for(int c : {0,1,1,0,1,0,0,1,2,2}){
        sim.script.acceleration=c>0;
        sim.script.room.walls=c==2?Finish::Cave:Finish::Stone;
        sim.reset(true);
        std::vector<double> times;
        std::vector<int> events;
        double energy=0;
        int peak=0;
        for(int i=0;i<script.ticks;i+=2){
            auto t=Clock::now();
            sim.step(pcm);sim.step(pcm+2*frames);
            double us=std::chrono::duration<double,std::micro>(Clock::now()-t).count();
            times.push_back(us);events.push_back(sim.collisions);
            for(int x:pcm){energy+=double(x)*x;peak=std::max(peak,std::abs(x));}
        }
        int pulses=0;for(auto& p:sim.bodies)pulses+=p->accelerationHits;
        if(reference.empty())reference=events;
        if(reference!=events)throw std::runtime_error("Collision timeline changed on replay");
        if(bool(c)!=(pulses>0))throw std::runtime_error("Unexpected pulse count");
        double mean=std::accumulate(times.begin(),times.end(),0.)/times.size();
        means[c].push_back(mean);
        std::sort(times.begin(),times.end());
        std::cout<<"case "<<c<<" events "<<sim.collisions<<" pulses "<<pulses<<" mean "<<mean
          <<" median "<<times[times.size()/2]<<" p99 "<<times[times.size()*99/100]<<" peak "<<peak<<" rms "
          <<std::sqrt(energy/(script.ticks*2*frames))<<"\n"<<std::flush;
    }
    for(int c=0;c<3;++c){
        auto& data=means[c];std::sort(data.begin(),data.end());
        std::cout<<"Case "<<c<<" median of run means "<<.5*(data[data.size()/2]+data[(data.size()-1)/2])<<" us\n";
    }
    // Measure one pulse of fixed 0.1 ms width and seven rays per body,
    // including the additional blocks needed to complete wide pulses.
    for(auto& item:sim.bodies){
        auto& b=*item;
        auto basis=b.rigid->getWorldTransform().getBasis();
        B rays[7];
        for(int i=0;i<7;++i)rays[i]=B(std::sin(float(i)),0,std::cos(float(i)));
        auto t=Clock::now();
        double guard=0;
        for(int k=0;k<2000;++k){
            b.pulses.clear();
            b.accelerate(basis,B(.2f,0,0),B(0,0,.2f),.0001);
            do{
                for(auto ray:rays){
                    float p[frames]{};
                    b.projectAcceleration(ray,p);
                    guard+=std::abs(p[k%frames]);
                }
                b.advancePulses();
            }while(!b.pulses.empty());
        }
        std::cout<<b.spec.name<<" us per pulse "<<std::chrono::duration<double,std::micro>(Clock::now()-t).count()/2000<<" checksum "<<guard<<"\n";
    }
}catch(const std::exception& e){
    std::cerr<<"Benchmark failed. "<<e.what()<<"\n";return 1;
}
