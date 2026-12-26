#include "scene.hpp"
#include <Eigen/Cholesky>
#include <Eigen/Geometry>
#include <algorithm>
#include <complex>
#include <fstream>
#include <iostream>
#include <cstring>
#include <xmmintrin.h>
#include <chrono>
#ifdef MF_HRTF_AVX
#include <windows.h>
#endif

namespace scene {
#ifdef MF_HRTF_AVX
void convolveAVX(const float* samples,const float* current,const float* next,int taps,int count,float* output);
#endif
namespace {
constexpr float air=343.f, invAir=rate/air;
constexpr int taps=144,paths=7;
struct Response {float x,y,z,h[2][taps];};
struct Kernel {float h[2][taps]{};};
struct Manikin {
    std::vector<Response> data;
    explicit Manikin(const fs::path& root){
        std::ifstream f(root/"vendor/kemar/kemar48.bin",std::ios::binary);
        uint32_t meta[4]{};
        f.read(reinterpret_cast<char*>(meta),sizeof(meta));
        if(!f || memcmp(meta,"MFK1",4) || meta[1]!=710 || meta[2]!=taps || meta[3]!=rate)
            throw std::runtime_error("Expected MIT KEMAR data in vendor/kemar/kemar48.bin");
        data.resize(meta[1]);
        f.read(reinterpret_cast<char*>(data.data()),sizeof(Response)*data.size());
        if(!f)throw std::runtime_error("Truncated KEMAR data");
        std::cout<<"HRTF: MIT Media Lab KEMAR, Gardner & Martin (1994), 710 directions at 48 kHz\n";
    }
    Kernel lookup(B q)const{
        // Three angular neighbors. Inverse squared chord weighting reproduces
        // the original measured impulse at each sample direction.
        float d[3]={10,10,10};
        int index[3]{};
        for(int i=0;i<int(data.size());++i){
            auto& r=data[i];
            float delta=std::max(0.f,1-(q.x()*r.x+q.y()*r.y+q.z()*r.z));
            if(delta>=d[2])continue;
            int j=2;
            while(j && delta<d[j-1]){d[j]=d[j-1];index[j]=index[j-1];--j;}
            d[j]=delta;index[j]=i;
        }
        Kernel h;
        float sum=0;
        for(float& x:d){x=1.f/(x+1.e-7f);sum+=x;}
        for(int k=0;k<3;k++)for(int ear=0;ear<2;ear++)for(int i=0;i<taps;i++)
            h.h[ear][i]+=data[index[k]].h[ear][i]*(d[k]/sum);
        return h;
    }
};

struct Transfer { float x=0,y=0; };
struct Surface {
    static constexpr int az=32,el=17,bins=384;
    std::vector<Transfer> table;
    int modes=0;
    struct FaceSample {B p,normal;std::array<float,maxModes> flux;};
    #include "shell_radiation.inl"
    explicit Surface(const Body& b){
        // Far-field pressure from coherent integration of normal acceleration
        // on exposed FEM faces. Bin projected distances before the Fourier sum.
        const auto& m=*b.modes;const auto& grid=m.grid;
        modes=int(b.bank.tones.size());table.resize(az*el*modes);
        if(!modes)return;
        bool shell=!grid.section.empty();
        if(modes>maxModes)throw std::runtime_error("Too many scene modes");
        std::vector<FaceSample> faces;
        faces.reserve(grid.faces.size());
        double size=b.spec.size;
        // Free bars are thin screens. Retain the pressure jump between
        // faces, including edge relief, instead of cancelling two monopole sheets.
        bool screen=m.gong || b.spec.keyNote;
        if(shell)shellRadiation(b,faces);
        else for(int i=0;i<int(grid.faces.size());++i){
            auto& face=grid.faces[i];auto hit=faceHit(grid,i,.5,.5);
            if(screen && (face.axis!=2 || face.sign!=1))continue;
            auto& point=faces.emplace_back();
            point.p=B(float(hit.point.x()*size),float(hit.point.y()*size),float(hit.point.z()*size))-b.center;
            double area=size*size*grid.step[(face.axis+1)%3]*grid.step[(face.axis+2)%3];
            for(int j=0;j<modes;j++)point.flux[j]=float(area*face.sign*sample(m,b.bank.tones[j].column,hit)[face.axis]);
        }
        if(faces.empty())throw std::runtime_error("No radiating surface");
        if(screen && !shell){
            // Thin open screen: solve the low-frequency normal-velocity
            // boundary equation for the potential jump across a flat plate.
            // Piecewise-constant panels, collocated finite-part kernel
            // -1/(4 pi r^3), including the analytic self integral.
            int count=int(faces.size());
            Eigen::MatrixXd H(count,count),rhs(count,modes);
            double a=.5*grid.step.x()*size,b0=.5*grid.step.y()*size;
            auto corner=[](double x,double y){return std::hypot(x,y)/(x*y);};
            for(int i=0;i<count;++i){
                faces[i].p.setZ(0);
                for(int j=0;j<=i;++j){
                    auto r=faces[i].p-faces[j].p;
                    double x=r.x(),y=r.y();
                    H(i,j)=(corner(x+a,y+b0)-corner(x-a,y+b0)-corner(x+a,y-b0)+corner(x-a,y-b0))/(4*pi);
                }
                for(int j=0;j<modes;++j)rhs(i,j)=faces[i].flux[j];
            }
            Eigen::LLT<Eigen::MatrixXd> factor(H);
            if(factor.info()!=Eigen::Success)throw std::runtime_error("Disc radiation operator failed");
            factor.solveInPlace(rhs);
            for(int i=0;i<count;++i)for(int j=0;j<modes;++j)faces[i].flux[j]=float(rhs(i,j));
        }
        std::vector<float> depth(bins*modes);
        float extent=0;
        for(auto& face:faces)extent=std::max(extent,face.p.length());
        float stride=2*extent/(bins-2);
        double norm=0,target=0,weight=0;
        for(auto& t:b.bank.tones)target+=.5*(t.left*t.left+t.right*t.right)*t.filter*t.filter;
        for(int j=0;j<el;++j)for(int i=0;i<az;++i){
            double a=i*2*pi/az,e=j*pi/(el-1)-pi/2;
            B dir(float(cos(a)*cos(e)),float(sin(a)*cos(e)),float(sin(e)));
            std::fill(depth.begin(),depth.end(),0);
            for(auto& f:faces){
                float t=(f.p.dot(dir)+extent)/stride;
                int k=std::clamp(int(t),0,bins-2);
                float v=t-k;
                float directivity=shell?f.normal.dot(dir):1.f;
                float* p=depth.data()+k*modes;
                for(int n=0;n<modes;++n){
                    float source=directivity*f.flux[n];p[n]+=(1-v)*source;p[modes+n]+=v*source;
                }
            }
            weight+=cos(e);
            for(int n=0;n<modes;++n){
                auto& tone=b.bank.tones[n];
                double omega=2*pi*tone.hz,k=omega/air;
                double re=0,im=0;
                // One complex oscillator per projection bin. Phase is relative
                // to the center delay applied later in the propagation stage.
                double c=cos(-extent*k),s=sin(-extent*k),dc=cos(k*stride),ds=sin(k*stride);
                for(int j2=0;j2<bins;j2++){
                    double x=depth[j2*modes+n];re+=x*c;im+=x*s;
                    double next=c*dc-s*ds;s=s*dc+c*ds;c=next;
                }
                double scale=1.204*omega/(4*pi);
                auto& h=table[(j*az+i)*modes+n];
                if(screen){
                    // Far-field double layer relative to the monopole sum.
                    scale*=k*(shell?1.:dir.z());
                    h={float(-re*scale),float(im*scale)};
                }else h={float(-im*scale),float(-re*scale)};
                norm+=cos(e)*(h.x*h.x+h.y*h.y)*tone.filter*tone.filter;
            }
        }
        // One listening calibration per object, preserving angular nulls,
        // relative modal strengths and changes of source orientation.
        float gain=float(std::sqrt(target*weight/std::max(1.e-24,norm)));
        for(auto& h:table){h.x*=gain;h.y*=gain;}
    }
    void sampleRay(B d,Transfer* result)const{
        if(!modes)return;
        float u=float(std::atan2(d.y(),d.x())*(az/(2*pi))+az);
        float v=float((std::asin(std::clamp(d.z(),-1.f,1.f))/pi+.5)*(el-1));
        int i=int(u)%az,j=std::clamp(int(v),0,el-2);
        float x=u-int(u),y=v-j;
        auto a=table.data()+(j*az+i)*modes,b=table.data()+(j*az+(i+1)%az)*modes;
        for(int n=0;n<modes;++n){
            int m=n+az*modes;
            result[n].x=(1-y)*((1-x)*a[n].x+x*b[n].x)+y*((1-x)*a[m].x+x*b[m].x);
            result[n].y=(1-y)*((1-x)*a[n].y+x*b[n].y)+y*((1-x)*a[m].y+x*b[m].y);
        }
    }
};
// Approximate low/high energy absorption. Finishes are adjustable presets,
// not measurements of a specific room.
struct Bands {float lo,hi;};
constexpr Bands absorption[]={{.025f,.055f},{.13f,.21f},{.08f,.12f},{.30f,.76f},{.030f,.28f}};
static float meanPath(const Room& r){
    float w=r.size.x(),d=r.size.y(),h=r.size.z();
    return 2*w*d*h/(w*d+w*h+h*d);
}
static Bands decay(const Room& r){
    float w=r.size.x(),d=r.size.y(),h=r.size.z();
    auto wall=absorption[int(r.walls)],floor=absorption[int(r.floor)],ceil=absorption[int(r.ceiling)];
    float a=2*h*(w+d),b=w*d,S=a+2*b;
    auto time=[&](float absorb){
        return std::clamp(-.161f*w*d*h/(S*std::log(1-absorb/S)),.12f,5.f);
    };
    Bands rt{time(a*wall.lo+b*(floor.lo+ceil.lo)),time(a*wall.hi+b*(floor.hi+ceil.hi))};
    // Model low-frequency energy returning from connected side cavities.
    // The high band loses energy on the rough exposed rock.
    if(r.walls==Finish::Cave)rt.lo=std::min(5.f,1.48f*rt.lo);
    return rt;
}
struct Reverb {
    // Eight orthogonal feedback delay lines. Delays scale with mean free path.
    struct Line {std::array<float,8192> data{};int pos=0,len=1;float low=0,gl=0,gh=0;};
    std::array<Line,8> lines;
    float injection=.23f;
    void configure(const Room& r,Bands rt){
        float flight=meanPath(r)*invAir;
        injection=r.walls==Finish::Cave?.39f:.23f;
        constexpr float factors[]={1.19f,1.37f,1.61f,1.94f,2.32f,2.78f,3.26f,3.73f};
        for(int k=0;k<8;++k){
            auto& l=lines[k];l.len=std::min(8191,int(flight*factors[k])|1);
            l.gl=std::pow(.001f,l.len/(rate*rt.lo));l.gh=std::pow(.001f,l.len/(rate*rt.hi));
        }
    }
    void mix(float* send,float* out){
        for(int i=0;i<frames;++i){
            float t[8];
            for(int k=0;k<8;++k){auto& l=lines[k];t[k]=l.data[l.pos];}
            out[2*i]+=.25f*(t[0]+t[2]-t[4]-t[6]);
            out[2*i+1]+=.25f*(t[1]-t[3]+t[5]-t[7]);
            for(int step=1;step<8;step*=2)
            for(int k=0;k<8;k+=2*step)for(int j=k;j<k+step;++j){
                float a=t[j],b=t[j+step];t[j]=a+b;t[j+step]=a-b;
            }
            for(int k=0;k<8;++k){
                auto& l=lines[k];
                l.low+=.17f*(t[k]-l.low);
                if(std::abs(l.low)<1.e-20f)l.low=0;
                float s=.35355339f*(l.gh*t[k]+(l.gl-l.gh)*l.low)+injection*send[i];
                l.data[l.pos]=std::abs(s)<1e-16f?0.f:s;
                l.pos=(l.pos+1==l.len?0:l.pos+1);
            }
        }
    }
};
static B headDirection(const Listener& l,B ray){
    float yaw=float(l.yaw*pi/180),pitch=float(l.pitch*pi/180),roll=float(l.roll*pi/180);
    B right(cosf(yaw),-sinf(yaw),0),front(sinf(yaw),cosf(yaw),0),z(0,0,1);
    B up=z*cosf(pitch)-front*sinf(pitch);
    front=front*cosf(pitch)+z*sinf(pitch);
    return B(ray.dot(right*cosf(roll)+up*sinf(roll)),ray.dot(front),ray.dot(up*cosf(roll)-right*sinf(roll)));
}
struct Ray {
    B arriving,departing;
    float distance;
    Bands reflection;
};
static Ray traceRay(B source,const Listener& l,const Room& room,int index){
    B image=source;
    Bands refl{1,1};
    if(index){
        int axis=(index-1)/2;
        float plane=axis==2?(-.94f+(index==6?room.size.z():0)):((index%2?-.5f:.5f)*room.size[axis]);
        image[axis]=2*plane-source[axis];
        auto material=index==5?room.floor:index==6?room.ceiling:room.walls;
        auto a=absorption[int(material)];
        refl={std::sqrt(1-a.lo),std::sqrt(1-a.hi)};
    }
    B ray=image-l.position;
    float d=std::max(.001f,ray.length());
    ray/=d;
    B launch=-ray;
    if(index)launch[(index-1)/2]*=-1;
    return {headDirection(l,ray),launch,d,refl};
}
struct Path {
    static constexpr int capacity=16384;
    std::array<float,capacity> delay{};
    int cursor=0;
    float lastDelay=0,low=0;
    float history[taps+frames]{};
    Kernel previous{};
    bool ready=false;
    B previousDir{0,0,0};
    void run(const Manikin& bank,const Ray& ray,const Pressure& field,int channel,const Listener& listener,
             float* out,float* send,float priorDistance=0){
        float goal=std::min(float(capacity-2),ray.distance*invAir);
        if(!lastDelay)lastDelay=goal;
        float step=(goal-lastDelay)/frames;
        float peak=0;
        for(int i=0;i<frames;++i){
            float d=lastDelay+step*(i+1);
            float sample=field.signal[i][channel];
            delay[cursor]=sample;
            int n=int(d),j=(cursor-n)&(capacity-1);
            float s=delay[j]+(d-n)*(delay[(j-1)&(capacity-1)]-delay[j]);
            cursor=(cursor+1)&(capacity-1);
            low+=.17f*(s-low);
            // A scattered return has already travelled the first image path.
            float distance=d/invAir;
            float spread=priorDistance>0?priorDistance/(priorDistance+distance):.60f/std::max(.35f,distance);
            float v=(ray.reflection.hi*s+(ray.reflection.lo-ray.reflection.hi)*low)*spread;
            if(std::abs(v)<1e-12f)v=0;
            history[taps+i]=v;peak=std::max(peak,std::abs(v));
            if(channel)send[i]+=v;
        }
        lastDelay=goal;
        if(std::abs(low)<1e-20f)low=0;
        for(int i=0;i<taps;++i)peak=std::max(peak,std::abs(history[i]));
        if(peak>1.e-9f){
            if(listener.headphones){
                bool move=!ready || (previousDir-ray.arriving).length2()>1.e-5f;
                Kernel next;
                if(move){next=bank.lookup(ray.arriving);previousDir=ray.arriving;}
                if(!ready){previous=next;ready=true;}
                // Vectorize four adjacent FIR outputs and interpolate filter
                // coefficients every eight samples when the head or source moves.
                alignas(32) float ears[2][frames];
#ifdef MF_HRTF_AVX
                // Windows checks CPU and OS support. Other CPUs run the SSE path.
                static const bool wide=IsProcessorFeaturePresent(PF_AVX_INSTRUCTIONS_AVAILABLE)!=FALSE;
                static_assert(frames%8==0);
                if(wide){
                    for(int ear=0;ear<2;++ear)
                        convolveAVX(history+taps,previous.h[ear],move?next.h[ear]:nullptr,taps,frames,ears[ear]);
                }else
#endif
                for(int ear=0;ear<2;++ear)for(int i=0;i<frames;i+=8){
                    if(!move && i+16<=frames){
                        __m128 a=_mm_setzero_ps(),b=a,c=a,d=a;
                        for(int j=0;j<taps;++j){
                            __m128 h=_mm_set1_ps(previous.h[ear][j]);
                            auto q=history+taps+i-j;
                            a=_mm_add_ps(a,_mm_mul_ps(h,_mm_loadu_ps(q)));
                            b=_mm_add_ps(b,_mm_mul_ps(h,_mm_loadu_ps(q+4)));
                            c=_mm_add_ps(c,_mm_mul_ps(h,_mm_loadu_ps(q+8)));
                            d=_mm_add_ps(d,_mm_mul_ps(h,_mm_loadu_ps(q+12)));
                        }
                        auto p=ears[ear]+i;
                        _mm_store_ps(p,a);_mm_store_ps(p+4,b);
                        _mm_store_ps(p+8,c);_mm_store_ps(p+12,d);
                        i+=8;continue;
                    }
                    __m128 l=_mm_setzero_ps(),r=l;
                    float t=(i+8)/float(frames);
                    for(int j=0;j<taps;++j){
                        float v=previous.h[ear][j];
                        if(move)v+=t*(next.h[ear][j]-v);
                        __m128 c=_mm_set1_ps(v);
                        auto q=history+taps+i-j;
                        l=_mm_add_ps(l,_mm_mul_ps(c,_mm_loadu_ps(q)));
                        r=_mm_add_ps(r,_mm_mul_ps(c,_mm_loadu_ps(q+4)));
                    }
                    _mm_store_ps(ears[ear]+i,l);_mm_store_ps(ears[ear]+i+4,r);
                }
                for(int i=0;i<frames;++i){out[2*i]+=ears[0][i];out[2*i+1]+=ears[1][i];}
                if(move)previous=next;
            }else{
                ready=false;
                float pan=std::clamp(ray.arriving.x(),-.98f,.98f);
                float left=std::sqrt(1-pan),right=std::sqrt(1+pan);
                for(int i=0;i<frames;++i){out[2*i]+=left*history[taps+i];out[2*i+1]+=right*history[taps+i];}
            }
        }else ready=false;
        std::copy_n(history+frames,taps,history);
    }
};
// Irregular second and higher order returns. Start with the six summed
// first arrivals before ear filtering. Each return gets its own propagation
// delay and head-relative direction. Never recirculate these into the send.
struct CaveReturns {
    static constexpr int count=6;
    std::array<Path,count> routes;
    Pressure field;
    void mix(const Manikin& bank,const Listener& head,const Room& room,float* send,float* out){
        static const B facets[count]={
            B(-.87f,.32f,.38f),B(.69f,-.48f,.54f),B(.36f,.88f,-.24f),
            B(-.43f,-.75f,.50f),B(.91f,.32f,.27f),B(-.32f,.68f,.66f)};
        constexpr float flights[count]={1.47f,2.19f,2.83f,3.61f,4.59f,5.73f};
        float path=meanPath(room);
        for(int i=0;i<frames;++i)field.signal[i][0]=send[i];
        for(int k=0;k<count;++k){
            auto dir=headDirection(head,(facets[k]*room.size).normalized());
            Ray ray{dir,B(0,0,0),path*flights[k],{.53f,.10f}};
            routes[k].run(bank,ray,field,0,head,out,send,1.6f*path);
        }
    }
};
#include "soundboard.inl"
#include "friction.inl"
struct Emitter {
    Rub rub;
    Surface surface;
    Pressure field;
    std::array<Path,paths> routes;
    unsigned generation=0;
    bool active=false;
    int silentFrames=0;
    explicit Emitter(const Body& body):surface(body){}
    void prepare(const Body& body,const Room& room,const Ray* rays){
        auto inv=body.rigid->getWorldTransform().getBasis().transpose();
        for(int j=0;j<paths;++j){
            Transfer values[maxModes]{};
            if(!j || room.reflections){
                if(room.radiation)surface.sampleRay(inv*rays[j].departing,values);
                else for(int i=0;i<surface.modes;++i){
                    auto& t=body.bank.tones[i];values[i].x=float(.57*t.left+.43*t.right);
                }
            }
            for(int i=0;i<surface.modes;i++){
                if(!active){field.x[i][j]=values[i].x;field.y[i][j]=values[i].y;}
                field.dx[i][j]=(values[i].x-field.x[i][j])/frames;
                field.dy[i][j]=(values[i].y-field.y[i][j])/frames;
            }
        }
        active=true;
    }
    void pattern(const Body& body,AcousticView& view,int solo){
        auto env=body.synth->envelope();
        auto inv=body.rigid->getWorldTransform().getBasis().transpose();
        float peak=0;
        for(int k=0;k<48;++k){
            Transfer values[maxModes]{};
            float angle=float(2*pi*k/48);
            surface.sampleRay(inv*B(std::sin(angle),std::cos(angle),0),values);
            double energy=0;
            for(int j=0;j<surface.modes;++j)if(solo<0 || j==solo){
                auto h=values[j];
                energy+=(h.x*h.x+h.y*h.y)*env[j]*env[j];
            }
            view.polar[k]=float(std::sqrt(energy));peak=std::max(peak,view.polar[k]);
        }
        for(float& p:view.polar)p=peak>1.e-10f?(view.room.radiation?p/peak:1.f):0;
    }
};

struct Engine final:AcousticEngine {
    Soundboard desk;
    std::unique_ptr<Soundboard> facing[2];
    void resetDesk()override{
        desk.clear();
        for(auto& part:facing)if(part)part->clear();
    }
    void deskForce(B p,const float* f)override{desk.rub(p,f);}
    void stoneRoll(B from,B to,const float* f)override{
        if(facing[0])facing[0]->rolling(from,to,f);
    }
    void deskImpulse(B p,double impulse,bool hide,double duration)override{
        desk.strike(p,impulse,hide);
        if(duration>0 && facing[hide]){
            // A heavy landing can combine several supports in one Bullet
            // event. Cap the local point pickup above a marble-sized hit.
            // The shared panel and contact solver retain the full impulse.
            double extra=std::max(0.,impulse-.20);
            double local=std::min(.20,impulse)+extra/(1.+extra/.60);
            facing[hide]->strike(p,local,hide,duration);
        }
    }
    Manikin bank;
    std::vector<std::unique_ptr<Emitter>> emitters;
    std::unique_ptr<Reverb> late;
    std::unique_ptr<CaveReturns> cave;
    Room oldRoom;
    int focus=0;
    int previousSolo=-2,previousMode=-2;
    explicit Engine(const Sim& sim,const fs::path& root):bank(root){
        for(auto& body:sim.bodies)emitters.push_back(std::make_unique<Emitter>(*body));
        if(sim.marble>=0 || sim.script.splitDesk){
            using Layer=Soundboard::Layer;
            facing[0]=std::make_unique<Soundboard>(sim.script.splitDesk?Layer::Stone:Layer::Timber);
            if(sim.script.splitDesk && sim.marble>=0)facing[1]=std::make_unique<Soundboard>(Layer::Leather);
        }
    }
    float meters[2]{-100,-100};
    void render(Sim& sim,float* out)override{
        auto& view=sim.acoustics;
        auto& room=sim.script.room;
        auto& head=sim.listener;
        auto rt=decay(room);
        bool changed=!sim.tick || !late || room.size!=oldRoom.size || room.walls!=oldRoom.walls ||
            room.floor!=oldRoom.floor || room.ceiling!=oldRoom.ceiling || room.reflections!=oldRoom.reflections ||
            previousSolo!=sim.soloBody || previousMode!=sim.soloMode;
        if(changed){
            late=std::make_unique<Reverb>();late->configure(room,rt);oldRoom=room;
            cave=room.reflections && room.walls==Finish::Cave?std::make_unique<CaveReturns>():nullptr;
            previousSolo=sim.soloBody;previousMode=sim.soloMode;
            meters[0]=meters[1]=-100;
        }
        view.room=room;view.head=head;
        view.rtLow=rt.lo;view.rtHigh=rt.hi;
        float send[frames]{};
        int watch=sim.selected>=0?sim.selected:sim.soloBody;
        // Follow the loudest direct emission with hysteresis unless the user has selected a body.
        float best=0;
        if(view.visible && watch<0 && !sim.tick)focus=0;
        int picked=focus;
        for(int id=0;id<int(sim.bodies.size());++id){
            auto& body=*sim.bodies[id];
            auto& e=*emitters[id];
            if(changed || e.generation!=body.generation){
                for(auto& route:e.routes)route=Path{};
                e.rub=Rub{};e.rub.seed=271828183u+uint32_t(id)*333337u;
                e.active=false;e.silentFrames=0;e.generation=body.generation;
            }
            body.flash*=.92f;
            // Unplayed suspended bars have no pre-roll, radiation or delayed
            // history. Skip the empty paths until a real drive arrives.
            if(body.spec.keyNote && body.pulses.empty() && body.forces.empty() && sim.soloBody<0 &&
               ((!e.active && body.lastTick<0) || (e.silentFrames>rate/4 && body.lastTick!=sim.tick))){
                body.level=0;continue;
            }
            B pos=body.rigid->getCenterOfMassPosition();
            Ray rays[paths];
            for(int k=0;k<paths;++k)rays[k]=traceRay(pos,head,room,k);
            int solo=sim.soloBody==id?sim.soloMode:-1;
            bool hear=sim.soloBody<0 || id==sim.soloBody;
            if(hear)e.prepare(body,room,rays);
            int16_t pcm[frames*2];
            body.synth->block(pcm,frames,solo,&body.support,&body.forces,hear?&e.field:nullptr);
            if(body.spec.keyNote){
                // Flush delays and the FIR before sleeping a previously played key.
                bool silent=true;
                for(double level:body.synth->envelope())if(level!=0){silent=false;break;}
                e.silentFrames=silent?std::min(rate,e.silentFrames+frames):0;
            }
            // Add each side of a collision before distance, delay and HRTF.
            if(hear && !body.pulses.empty() && sim.soloBody<0){
                using Clock=std::chrono::steady_clock;
                auto start=profile?Clock::now():Clock::time_point{};
                for(int j=0;j<(room.reflections?paths:1);++j){
                    float pressure[frames]{};
                    body.projectAcceleration(rays[j].departing,pressure);
                    for(int i=0;i<frames;++i)e.field.signal[i][j]+=pressure[i];
                }
                if(profile){
                    pulseUs+=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
                    ++pulseBlocks;
                }
            }
            if(hear && sim.soloBody<0)e.rub.run(body,e.field,sim.script.deskSound?&desk:nullptr,
                    sim.script.splitDesk?facing[0].get():nullptr);
            float rms=0;
            if(hear)for(auto& sample:e.field.signal)rms+=sample[0]*sample[0];
            float magnitude=std::sqrt(rms/frames)/std::max(.35f,rays[0].distance);
            body.level=hear?std::max(body.level*.925f,magnitude):0;
            if(hear)for(int k=0;k<(room.reflections?paths:1);++k)
                e.routes[k].run(bank,rays[k],e.field,k,head,out,send);
            if(!view.visible)continue;
            if(watch<0){
                float power=0;
                for(auto& sample:e.field.signal)power+=sample[0]*sample[0];
                power/=std::max(.1225f,rays[0].distance*rays[0].distance);
                if(id==focus)power=2*power+1.e-24f;
                if(power>best){best=power;picked=id;}
            }
        }
        if(view.visible){
            focus=watch<0?picked:watch;
            auto& body=*sim.bodies[focus];
            view.source=body.rigid->getCenterOfMassPosition();view.name=body.spec.name;
            for(int j=0;j<paths;++j){
                auto ray=traceRay(view.source,head,room,j);
                view.ms[j]=1000*ray.distance/air;
                view.gain[j]=ray.reflection.hi/std::max(.35f,ray.distance);
                if(!j)view.azimuth=float(std::atan2(ray.arriving.x(),ray.arriving.y())*180/pi);
            }
            emitters[focus]->pattern(body,view,sim.soloBody==focus?sim.soloMode:-1);
        }
        desk.mix(bank,head,room,sim.script.deskSound && sim.soloBody<0,changed,out,send);
        for(auto& part:facing)if(part)part->mix(bank,head,room,sim.script.deskSound && sim.soloBody<0,changed,out,send);
        if(cave)cave->mix(bank,head,room,send,out);
        if(room.reflections)late->mix(send,out);
        for(int j=0;j<2;++j){
            double rms=0;
            for(int i=0;i<frames;++i){
                auto& v=out[2*i+j];v*=sim.script.pressureGain;rms+=v*v;v*=32768;
            }
            meters[j]=std::max(meters[j]-.36f,float(10*std::log10(1e-10+rms/frames)));
            view.db[j]=meters[j];
        }
    }
};
}
std::shared_ptr<AcousticEngine> createEngine(const Sim& sim,const fs::path& root){
    return std::make_shared<Engine>(sim,root);
}
}
