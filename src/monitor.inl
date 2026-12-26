scene::Sim* workshop=nullptr;
    int watch=-1,contactCount=0,impactTick=-1,sceneTick=0;
    double contactLoss=0;
    bool muteTest=false,ultrasonic=false;
    void inspectSpectrum(){
        // Metadata for the shape viewer only. Never instantiate oscillators
        // for the glass marble's out-of-band modes.
        ultrasonic=bank.tones.empty() && file.filename()==L"ball.obj" && material==3 &&
            model->lambda.size() && model->lambda[0]*ctl.mat.young/ctl.mat.density >
            std::pow(2*pi*20000*ctl.length,2);
        if(!ultrasonic)return;
        response=false;solo=false;
        for(int j=0;j<int(model->lambda.size()) && j<maxModes;j++){
            double w=std::sqrt(model->lambda[j]*ctl.mat.young/ctl.mat.density)/ctl.length;
            double a=.5*ctl.loss*(ctl.mat.alpha+ctl.mat.beta*w*w);
            bank.tones.push_back({j,w/(2*pi),a,0,0,0,0,0,0});
        }
    }
    void applySolo(){
        if(live)live->isolate(solo?selected:-1);
        if(workshop){
            std::lock_guard guard(workshop->mutex);
            workshop->soloBody=solo?watch:-1;
            workshop->soloMode=solo?selected:-1;
        }
    }
    void observe(){
        auto& sim=*workshop;
        int id;
        bool changed=false;
        {
            std::lock_guard guard(sim.mutex);
            id=sim.selected>=0?sim.selected:0;
            auto& b=*sim.bodies[id];
            changed=watch!=id;
            if(changed){
                polys.clear();watch=id;file=b.spec.mesh;material=b.spec.material;grid=b.spec.grid;
                ctl.mat=presets[material];ctl.length=b.spec.size;
                bank=b.bank;bank.gong.reset();model=b.modes;
                ctl.gain=b.spec.keyNote?scene::keyTrim:1.;
                inspectSpectrum();
                if(ultrasonic)sim.soloBody=sim.soloMode=-1;
                selected=0;impactTick=-1;audition=false;
                if(solo){sim.soloBody=id;sim.soloMode=0;}
            }
            paused=sim.paused;sceneTick=sim.tick;
            contactCount=b.contacts;contactLoss=b.support[selected];
            if(!paused)audition=false;
            if(!audition)levels=b.synth->envelope();
            setDrive(b.lastKick);
            if(b.lastTick!=impactTick){
                impactTick=b.lastTick;
                if(impactTick>=0){hit=b.lastHit;lastHit=GetTickCount64();}
            }
        }
        if(changed){
            live.reset();
            if(impactTick<0)hit=nearest(model->grid,{.93,.17,1});
            selectMode(0);
        }
        if(!audition && live)live.reset();
        if(audition && live)levels=live->envelope();
    }
    void workshopControl(int id){
        auto& sim=*workshop;
        if(id==36 || id==38 || id==42 || id==43 || id==44){
            std::lock_guard guard(sim.mutex);
            if(id==38)sim.paused=!sim.paused;else sim.paused=false;
        }
        if(id==36)sim.lift(watch);
        if(id==44)sim.reset(true);
        if(id==45 || id==46){
            std::lock_guard guard(sim.mutex);
            int n=int(sim.bodies.size());
            sim.selected=(watch+(id==45?-1:1)+n)%n;
        }
        if(id==42 || id==43){hit.direction=id==42?V(0,1,0):V(0,0,-1);strike();}
        observe();
    }
