#include "scene.hpp"
#include <algorithm>

namespace scene {
// Structural HRIR approximation. Each source has its own history and two ear filters.
void Spatial::mix(const Listener& head,B source,const int16_t* pcm,float* out){
    constexpr float c=343.f;
    const float y=float(head.yaw*pi/180),p=float(head.pitch*pi/180);
    B right(std::cos(y),-std::sin(y),0),forward(std::sin(y),std::cos(y),0);
    B up=B(0,0,std::cos(p))-forward*std::sin(p);
    forward=forward*std::cos(p)+B(0,0,std::sin(p));
    float roll=float(head.roll*pi/180);
    B earAxis=right*std::cos(roll)+up*std::sin(roll);
    up=up*std::cos(roll)-right*std::sin(roll);
    right=earAxis;
    B ray=source-head.position;
    float d=std::max(.001f,ray.length());
    ray/=d;
    float lateral=std::clamp(ray.dot(right),-1.f,1.f),radius=head.radius;
    float elevation=ray.dot(up),front=ray.dot(forward);
    float pole=c/(rate*radius);
    Ear goal[2];
    for(int j=0;j<2;++j){
        float side=j?lateral:-lateral;
        float theta=std::acos(side);
        float path=d+radius*(side>=0?-side:theta-float(pi*.5));
        auto& e=goal[j];
        e.delay=std::clamp(path*rate/c,1.f,float(capacity-64));
        e.alpha=1.05f+.95f*std::cos(1.2f*theta);
        e.gain=.66f/std::max(.52f,path);
        // Short pinna reflection. Delay is a heuristic, not an individual measurement.
        e.echo=rate*head.pinna/c*(.43f-.12f*elevation-.065f*front+.025f*side);
        if(ears[j].delay==0)ears[j]=e;
    }
    auto read=[&](float n){
        int lag=int(n);float f=n-lag;
        int i=(cursor-lag)&(capacity-1);
        return samples[i]*(1-f)+samples[(i-1)&(capacity-1)]*f;
    };
    for(int i=0;i<frames;++i){
        samples[cursor]=.57f*pcm[2*i]+.43f*pcm[2*i+1];
        for(int j=0;j<2;++j){
            auto& e=ears[j];auto& g=goal[j];
            float t=1.f/(frames-i);
            e.delay+=(g.delay-e.delay)*t;e.alpha+=(g.alpha-e.alpha)*t;
            e.gain+=(g.gain-e.gain)*t;e.echo+=(g.echo-e.echo)*t;
            float x=read(e.delay)+(.32f-.095f*front)*read(e.delay+e.echo);
            e.low=((1-pole)*e.low+pole*(x+e.last))/(1+pole);
            e.last=x;
            out[2*i+j]+=e.gain*(e.low+e.alpha*(x-e.low));
        }
        cursor=(cursor+1)&(capacity-1);
    }
}
}
