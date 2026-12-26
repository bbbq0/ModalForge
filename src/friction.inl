// Sub-footprint texture is sampled by distance along the slide. The
// separate rolling contact solver already handles resolved asperities.
struct Rub {
    struct Grain {
        float phase=0,left=0,right=0;
        float advance(float distance,uint32_t& seed){
            phase+=distance;
            while(phase>=1){
                phase-=1;left=right;
                seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
                right=float(int(seed>>8)-8388608)/8388608.f;
            }
            return left+(right-left)*phase*phase*(3-2*phase);
        }
    } fine,coarse,grain;
    // Short encounters with load-bearing peaks on a smooth hard surface.
    // Random distances avoid a pitched pulse train at constant slip speed.
    // Keep a separate random stream so crossing a seam preserves the grain.
    struct Polish {
        float gap=0,carry=0,p=0,q=0;
        uint32_t state=0;
        float random(){
            state^=state<<13;state^=state>>17;state^=state<<5;
            return (state>>8)*(1.f/16777216.f);
        }
        float advance(float step,float level){
            float pulse=carry;carry=0;
            if(step>0){
                gap-=step;
                if(gap<=0){
                    // Split the sub-sample impulse across adjacent samples.
                    float f=std::clamp(-gap/step,0.f,1.f);
                    float v=level*(.22f+.78f*random());
                    pulse+=f*v;carry=(1-f)*v;
                    // Always greater than one sample's travel at the 8 m/s cap.
                    gap+=.00020f+.00150f*random();
                }
            }
            p+=.64f*(pulse-p);q+=.64f*(p-q);
            return q;
        }
    } polish;
    // A small group of compliant leather fibres stretches as the contact
    // travels. At a variable yield distance it releases into a broad,
    // short-lived vibration. Only the acoustic drive uses this displacement.
    struct Leather {
        Grain nap,patch;
        uint32_t state=0;
        float stretch=0,limit=.001f,carry=0,x=0,v=0,soft=0,brush=0;
        float advance(float step,float pressure,float base){
            float irregular=patch.advance(step/.037f,state);
            float fibre=nap.advance(std::min(.46f,step/.000080f),state);
            float kick=carry;carry=0;
            stretch+=step;
            if(step>0 && stretch>=limit){
                stretch-=limit;
                float early=std::min(1.f,stretch/step);
                float pulse=limit*850.f*(1.f+.45f*pressure+.45f*irregular);
                kick+=pulse*early;carry=pulse*(1.f-early);
                state^=state<<13;state^=state>>17;state^=state<<5;
                limit=.00036f+.00165f*((state>>8)/16777216.f);
            }
            // Damped velocity response around 700 Hz at 48 kHz. Keep a
            // quieter brushing component even on patches without a catch.
            float w=float(2*pi*700/rate)*(1.f+.11f*irregular);
            v+=kick-w*(x+.49f*v);
            x+=w*v;
            soft+=.136f*(v-soft);
            brush+=.29f*(fibre-brush);
            return .46f*base+.246f*soft+.023f*(fibre-brush)*(1.f+.55f*pressure);
        }
    } leather;
    uint32_t seed=1;
    float amplitude=0,lo=0,hi=0,smooth=0,speed=0,hide=0;
    B point{0,0,0};
    void run(const Body& b,Pressure& field,Soundboard* desk,Soundboard* stone){
        // Limit brief solver corrections and bound the fraction of slip
        // power that can become airborne sound as the load increases.
        float goal=std::sqrt(b.rub/(1.f+b.rub/6.f));
        if(goal<1.e-6f && amplitude<1.e-5f){
            amplitude=lo=hi=smooth=0;
            polish.p=polish.q=polish.carry=0;
            leather.x=leather.v=leather.soft=leather.brush=leather.carry=leather.stretch=0;
            return;
        }
        if(b.rub>1.e-8f){
            float t=amplitude>0?.22f:1.f;
            speed+=t*(std::min(8.f,b.speedRub/b.rub)-speed);
            hide+=t*(b.hideRub/b.rub-hide);
            point=point.lerp(b.rubPoint/b.rub,t);
        }
        float step=speed/rate;
        float highHz=std::min(3100.f,290.f+speed*(2340.f-900.f*hide));
        float high=1-std::exp(-float(2*pi/rate)*highHz);
        float low=1-std::exp(-float(2*pi/rate)*(245.f-115.f*hide));
        // hide is the fraction of slip work carried on leather. A null
        // stone pointer denotes the unsplit timber desk.
        float hard=stone?std::clamp(1.f-hide,0.f,1.f):0.f;
        if(!polish.state)polish.state=seed;
        if(hard<1.e-5f){hard=0;polish.p=polish.q=polish.carry=0;}
        if(!leather.state)leather.state=(seed^0x5bd1e995u)|1u;
        if(hide<1.e-5f)leather.x=leather.v=leather.soft=leather.brush=leather.carry=leather.stretch=0;
        float force[frames],slab[frames];
        for(int i=0;i<frames;i++){
            amplitude+=(goal-amplitude)*(goal>amplitude?.0015f:.00084f);
            // Fine polish, leather grain and slower changes of pressure.
            float a=fine.advance(step/.00016f,seed);
            float bumpy=coarse.advance(step/.00056f,seed);
            float pressure=grain.advance(step/.009f,seed);
            float mod=1.f+(.16f+.32f*hide)*pressure;
            float texture=(a*(.50f-.12f*hide)+bumpy*(.16f+.25f*hide))*mod;
            hi+=high*(texture-hi);smooth+=high*(hi-smooth);lo+=low*(smooth-lo);
            float grainSound=smooth-lo;
            if(hide>1.e-5f){
                float rub=leather.advance(goal>0?step:0.f,pressure,grainSound);
                grainSound+=hide*(rub-grainSound);
            }
            float signal=grainSound*amplitude;
            float sound=signal*(.0031f+.0134f*hide);
            force[i]=signal*(.27f+1.1f*hide);
            if(hard>0){
                float prev=polish.q;
                float level=amplitude*hard*(1.f+.60f*pressure);
                float impulse=polish.advance(goal>0?step:0.f,level);
                // Pressure from the fast change of contact force. Both paths
                // start from this same drive. These gains are for listening
                // only and are never fed into the rigid-body solver.
                sound=signal*(.00040f+.01610f*hide)+.0089f*(impulse-prev);
                force[i]*=1.f-.85f*hard;
                slab[i]=123.f*impulse;
            }
            for(int p=0;p<paths;++p)field.signal[i][p]+=sound;
        }
        if(desk){
            desk->rub(point,force);
            if(hard>0)stone->rub(point,slab);
        }
    }
};
