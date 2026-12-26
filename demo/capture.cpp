#include <fstream>
#include <iomanip>
#include "portrait-render.inc"
using namespace scene;
static void camera(Renderer::Impl& lens,const Snapshot& s,const std::string& name){
    float t=s.tick/float(hz);
    auto shot=[&](B center,float width,float distance,float elevation,float angle){
        float a=angle*float(pi/180),b=elevation*float(pi/180);
        lens.eye=center+distance*B(sinf(a)*cosf(b),-cosf(a)*cosf(b),sinf(b));
        lens.target=center;lens.tanY=width*1920/(2160*distance);
    };
    if(name=="workshop"){
        float p=std::min(1.f,t/6);
        shot(B(-.42f+.77f*p,.22f,.48f),2.28f+.55f*sinf(p*3.14f),2.87f,17+13*p,-35+64*p);
    }else if(name=="spin"){
        B loc=s.poses[0].getOrigin();
        shot(B(loc.x(),loc.y(),.07f),.49f-.015f*t,.73f,32+4*t,-8+4*t);
    }else if(name=="marble"){
        shot(B(0,0,.028f),.46f-.014f*t,.59f,45+4*t,15-6*t);
    }else if(name=="orbit"){
        // Same arc angle as the listener, framed from behind. Keep the moving
        // source in frame with a modest look-ahead on the azimuth.
        float a=s.orbit*float(pi/180),r=1.10f+.65f*sinf(a)*sinf(a);
        lens.eye=B(r*sinf(a),-r*cosf(a),.68f);
        lens.target=B(0,-.345f,.42f);lens.tanY=1.0f;
    }else if(name=="gong"){
        shot(B(0,.35f,.64f),1.28f-.024f*t,1.55f,6.0f,-16+4*t);
    }else if(name=="counter"){
        shot(B(-.58f,-.386f,.018f),.362f,.54f,55,-21);
    }else if(name=="bounce"){
        shot(B(-.42f,-.10f,.133f),.44f,.74f,9,5);
    }else if(name=="stone" || name=="hide"){
        shot(B(name=="stone"?-.62f:.62f,0,.045f),.68f,1.03f,57,0);
    }else if(name=="pair"||name=="off"){
        B mid=(s.poses[0].getOrigin()+s.poses[1].getOrigin())*.5f;
        shot(B(-.01f,.01f,.06f+.84f*mid.z()),.96f,1.46f,53,13);
    }else if(name=="rack"){
        shot(B(.755f,.54f,.707f),1.26f,1.26f,1,-18+6*t);
    }else if(name=="fork"){
        shot(B(-.23f,0,.07f),.681f,.842f,55,-28+4*t);
    }else{
        shot(B(.335f,.54f,.641f),.77f+.045f*t,1.04f+.08f*t,4,-16+6*t);
    }
}
int main(int argc,char** argv)try{
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    for(int j=1;j<argc;++j){
        std::string name=argv[j],base="build/film/"+name;
        std::cout<<"Shooting "<<name<<"\n"<<std::flush;
        Script script(base+".scene");
        if(name=="dry" || name=="stone" || name=="hide" || name=="pair" || name=="off" || name=="bounce" || name=="counter")script.room.reflections=false;
        if(name=="castle")script.room.walls=Finish::Stone;
        if(name=="off")script.acceleration=false;
        Sim sim(script);sim.field=createEngine(sim,fs::current_path());
        sim.trace=true;
        std::ofstream pcm(base+".pcm",std::ios::binary),info(base+".csv"),events(base+".hits");
        std::ofstream video;
        std::unique_ptr<Renderer> cameraRig;
        if(name!="off"){
            cameraRig=std::make_unique<Renderer>(nullptr,fs::current_path(),sim,false,false);
            video.open(base+".bgra",std::ios::binary);
        }
        int16_t pcmBuf[frames*2];
        auto project=[&](B p){
            auto& m=cameraRig->impl->frame.camera;
            auto q=XMVector3TransformCoord(XMVectorSet(p.x(),p.y(),p.z(),1),XMLoadFloat4x4(&m));
            return std::pair<float,float>{(1+XMVectorGetX(q))*540,(1-XMVectorGetY(q))*960};
        };
        for(int i=0;i<script.ticks;i++){
            if(i%10==0 && cameraRig){
                auto s=sim.snapshot();
                camera(*cameraRig->impl,s,name);cameraRig->draw(s);
                cameraRig->impl->capture(video);
                info<<i<<","<<s.orbit;
                for(auto& pose:s.poses){
                    auto p=project(pose.getOrigin());info<<","<<p.first<<","<<p.second;
                }
                auto p=project(s.rim.current.world);
                info<<","<<p.first<<","<<p.second<<","<<s.rim.current.impulse<<"\n";
            }
            sim.step(pcmBuf);pcm.write((char*)pcmBuf,sizeof(pcmBuf));
            if(cameraRig)for(auto& c:sim.contacts)if(c.sounding){
                auto p=project(c.world);events<<i<<","<<c.body<<","<<c.other<<","<<p.first<<","<<p.second<<","<<c.impulse<<"\n";
            }
        }
        if(!pcm || (cameraRig && !video))throw std::runtime_error("capture write failed");
        std::cout<<"Done "<<name<<" frames "<<(script.ticks+9)/10<<" events "<<sim.collisions<<"\n"<<std::flush;
    }
    CoUninitialize();
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
