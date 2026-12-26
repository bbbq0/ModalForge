// Run via tests/spin-audit.ps1 from the project root.
// scene-audit.inl is a build-only copy with a selectable sector count.
#include "scene-audit.inl"
#include <iomanip>
using namespace scene;
struct Stem {
    Synth synth;
    Spatial ears;
    std::ofstream pcm;
    Stem(const Bank& bank,std::string path):synth(bank),pcm(path,std::ios::binary){}
    void block(Sim& sim,Body& body,bool feed,bool spread=false){
        if(feed && !spread)synth.add(body.lastKick);
        int16_t buffer[frames*2];
        float out[frames*2]{};
        int start=0;
        // Control experiment: same projected impulse and total area, 0.25 ms raised cosine.
        if(feed && spread){
            constexpr int length=rate/4000;
            for(;start<length;++start){
                double weight=(1-std::cos(2*pi*(start+.5)/length))/length;
                auto k=body.lastKick;
                for(double& v:k)v*=weight;
                synth.add(k);
                synth.block(buffer+2*start,1,-1,&body.support);
            }
        }
        synth.block(buffer+2*start,frames-start,-1,&body.support);
        ears.mix(sim.listener,body.rigid->getCenterOfMassPosition(),buffer,out);
        for(int i=0;i<2*frames;++i)buffer[i]=int16_t(32760*std::tanh(out[i]/32768.f));
        pcm.write(reinterpret_cast<const char*>(buffer),sizeof(buffer));
    }
};
int main(){
    Script script("examples/spin.scene");
    std::shared_ptr<Modes> basis;
    for(int count:{48,96,192}){
        auditSectors=count;
        Sim sim(script,basis);sim.coupledModes=0;
        auto& b=*sim.bodies[0];
        basis=b.modes;
        std::string prefix="build/audit-"+std::to_string(count)+"-";
        std::ofstream log(prefix+"pose.csv"),mix(prefix+"all.pcm",std::ios::binary);
        log<<"tick,time_s,tilt_deg,nx,ny,nz,axial_rad_s,omega_rad_s,radius_m,angle_rad,load_Ns,strike,rolling,drive,closing_m_s,age_ticks,smooth_angle_rad\n"<<std::setprecision(9);
        Stem first(b.bank,prefix+"first.pcm"),again(b.bank,prefix+"again.pcm"),roll(b.bank,prefix+"roll.pcm"),hits(b.bank,prefix+"hits.pcm");
        Stem finite(b.bank,prefix+"finite.pcm"),control(b.bank,prefix+"control.pcm");
        sim.trace=true;
        for(int i=0;i<script.ticks;++i){
            auto n=b.rigid->getWorldTransform().getBasis().getColumn(2);
            auto down=b.rigid->getWorldTransform().getBasis().transpose()*B(0,0,-1);
            auto w=b.rigid->getAngularVelocity();
            int16_t pcm[2*frames];
            int before=b.contacts;
            sim.step(pcm);
            mix.write(reinterpret_cast<const char*>(pcm),sizeof(pcm));
            bool strike=b.contacts>before;
            bool rolling=!strike && b.lastTick==i;
            first.block(sim,b,strike && before==0);
            again.block(sim,b,strike && before>0);
            roll.block(sim,b,rolling);
            hits.block(sim,b,strike);
            finite.block(sim,b,rolling,rolling);
            control.block(sim,b,strike || rolling,rolling);
            auto p=sim.rim.current.local;
            float speed=0;int age=0;
            for(auto& c:sim.contacts)if(c.sounding){speed=c.closing;age=c.age;}
            log<<i<<','<<double(i)/hz<<','<<sim.rim.tilt<<','<<n.x()<<','<<n.y()<<','<<n.z()<<','<<n.dot(w)<<','<<w.length()<<','<<std::hypot(p.x(),p.y())*.14<<','<<std::atan2(p.y(),p.x())<<','<<sim.rim.current.impulse<<','<<strike<<','<<rolling<<','<<(sim.drives.empty()?0:sim.drives.front().strength)<<','<<speed<<','<<age<<','<<std::atan2(down.y(),down.x())<<'\n';
        }
    }
}
