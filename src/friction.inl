// Residual texture below the resolved Hertz footprint. White innovations
// pass through a speed-dependent bandpass. The drive is square-root power
// from Bullet's lateral impulses, with continuous envelopes across patches.
struct Rub {
    uint32_t seed=1;
    float amplitude=0,lo=0,hi=0,smooth=0,speed=0,hide=0;
    B point{0,0,0};
    void run(const Body& b,Pressure& field,Soundboard* desk){
        float goal=std::sqrt(std::min(20.f,b.rub));
        if(goal<1.e-6f && amplitude<1.e-5f){amplitude=lo=hi=smooth=0;return;}
        if(b.rub>1.e-8f){
            float t=amplitude>0?.3f:1.f;
            speed+=t*(b.speedRub/b.rub-speed);
            hide+=t*(b.hideRub/b.rub-hide);
            point=point.lerp(b.rubPoint/b.rub,t);
        }
        float highHz=std::clamp(300.f+speed*(3500.f-2450.f*hide),350.f,4100.f);
        float lowHz=90.f+160.f*(1-hide);
        float high=1-std::exp(-float(2*pi/rate)*highHz),low=1-std::exp(-float(2*pi/rate)*lowHz);
        float force[frames];
        for(int i=0;i<frames;i++){
            amplitude+=(goal-amplitude)*(goal>amplitude?.0027f:.0011f);
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            float noise=float(int(seed>>8)-8388608)/4843165.f;
            hi+=high*(noise-hi);smooth+=high*(hi-smooth);lo+=low*(smooth-lo);
            float signal=(smooth-lo)*amplitude;
            float sound=signal*(.019f+.025f*hide);
            for(int p=0;p<paths;++p)field.signal[i][p]+=sound;
            force[i]=signal*(3.2f+5.f*hide);
        }
        if(desk)desk->rub(point,force);
    }
};
