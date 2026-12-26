#pragma once
#include "scene.hpp"
#include "live.hpp"

namespace ui {
using namespace mf;
struct Frame {
    btTransform pose;
    std::vector<scene::ContactPoint> points;
    Kick envelope{};
    Hit last{};
    int impact=-1;
};
struct Drop {
    std::shared_ptr<Track> track=std::make_shared<Track>();
    std::vector<Frame> frames;
    scene::B center;
    double length=0;
    Drop(std::shared_ptr<Modes> modes,const fs::path& path,int material,int grid,
         const Controls& ctl,const Bank& bank){
        scene::Script script;
        scene::Spec s{};
        s.mesh=path;s.name="sample";s.material=material;s.size=float(ctl.length);s.grid=grid;
        length=s.size;
        if(length<.03 || length>1.2)throw std::runtime_error("Drop supports objects between 30 and 1200 mm.");
        s.position=scene::B(-.16f,-.06f,float(std::max(.32,.5*length*modes->grid.extent.norm()+.03)));
        s.yaw=12;s.roll=9;s.pitch=-14;
        if(path.filename()==L"plate.obj"){s.roll=18;s.pitch=-33;}
        s.velocity=scene::B(.87f,.28f,0);
        script.objects.push_back(s);
        scene::Sim world(script,modes);
        world.trace=true;
        auto& body=*world.bodies.front();
        body.bank=bank;body.synth=std::make_unique<Synth>(bank);
        center=body.center;
        int16_t scratch[scene::frames*2];
        int latest=-1;
        Hit last{};
        frames.reserve(scene::hz*3);track->reserve(scene::hz*3);
        for(int t=0;t<scene::hz*3;++t){
            Frame frame{};
            frame.pose=body.rigid->getWorldTransform();
            world.step(scratch);
            frame.points=world.contacts;
            Beat beat;
            for(auto& drive:world.drives){
                last=drive.hit;latest=t;
                Kick k=excite(*modes,bank,last,drive.strength);
                for(size_t i=0;i<bank.tones.size();++i)beat.impulse[i]+=k[i];
            }
            frame.impact=latest;frame.last=last;
            frame.envelope=body.synth->envelope();
            beat.loss=body.support;
            beat.forces=body.forces;
            track->push_back(std::move(beat));frames.push_back(std::move(frame));
        }
    }
};
}
