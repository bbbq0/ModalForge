// Baseline fixture for spin-audit only, prior to continuous patch forces.
    if(rim.id>=0){
        // A small force variation from surface roughness while a loaded edge moves.
        // Sample in material coordinates, without retriggering the impact gate.
        auto& samplePoint=rim.current;
        auto& body=*bodies[rim.id];
        float radius=std::hypot(samplePoint.local.x(),samplePoint.local.y());
        auto& st=pre[rim.id];
        float speed=st.w.length()*body.spec.size*.5f;
        if(radius>.84f && speed>.035f && body.lastTick!=tick){
            float angle=std::atan2(samplePoint.local.y(),samplePoint.local.x());
            float rough=.52f*std::sin(19*angle)+.31f*std::sin(43*angle+.6f)+.17f*std::sin(71*angle+2);
            float load=std::min(2.f,samplePoint.impulse*hz/(9.81f*body.mass));
            float strength=.042f*rough*std::sqrt(load*std::min(speed,3.f));
            sound(rim.id,st.pose.invXform(samplePoint.world),st.pose.getBasis().transpose()*B(0,0,1),strength);
        }
    }
