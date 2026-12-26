#pragma once
#include "audio.hpp"
#include <btBulletDynamicsCommon.h>
#include <memory>
#include <mutex>
#include <string>
#include <map>

namespace scene {
using namespace mf;
using B=btVector3;
constexpr int hz=240, frames=rate/hz;
struct Box {B center,half;};
// Fixed monitor trim for the wooden keys in the scene and modal inspector.
inline constexpr double keyTrim=.32;
struct Spec {
    std::string name;
    fs::path mesh;
    int material,grid;
    float size,yaw;
    B position;
    float roll=0,pitch=0,verticalSpin=0,axialSpin=0;
    B velocity{0,0,0};
    bool dishBands=false,suspended=false,hoop=false;
    int keyNote=0;
    float pinOffset=0;
    B pin(float side)const{
        // Upper nodal line of the free-free bar. Two pins leave it free to swing.
        if(keyNote)return B(-.276f,.056f*side,0)*size;
        return B(.18f*side,.419f,pinOffset)*size;
    }
};
struct Command {
    int time=0,object=-1;
    std::string type;
    B a{0,0,0}, b{0,0,0};
};
struct Listener {
    B position{0,-1.1f,.68f};
    float yaw=0, pitch=-23, roll=0, radius=.0875f, pinna=.065f;
    bool headphones=true;
};
struct Spatial {
    static constexpr int capacity=4096;
    float samples[capacity]{};
    int cursor=0;
    struct Ear {float delay=0,alpha=1,low=0,last=0,gain=0,echo=0;};
    Ear ears[2]{};
    void mix(const Listener&,B source,const int16_t* pcm,float* out);
};
enum class Finish {Stone,Timber,Plaster,Drapes,Cave};
inline constexpr const char* finishes[]={"Stone","Timber","Plaster","Drapes","Cave"};
struct Room {
    B size{6.4f,5.2f,3.6f}; // full dimensions, floor at -0.94 m
    Finish walls=Finish::Stone,floor=Finish::Timber,ceiling=Finish::Timber;
    bool reflections=true,radiation=true;
};
Finish finishFromName(const std::string&);
struct AcousticView {
    bool visible=false;
    Listener head;
    Room room;
    B source{0,0,0};
    std::string name;
    float db[2]{-100,-100},rtLow=0,rtHigh=0;
    float ms[7]{},gain[7]{},polar[48]{};
    float azimuth=0;
};
struct Sim;
struct AcousticEngine {
    // Set before starting the muted stream. Read under the simulation lock.
    bool profile=false;
    unsigned pulseBlocks=0;
    double pulseUs=0;
    virtual ~AcousticEngine()=default;
    virtual void render(Sim&,float*)=0;
    virtual void resetDesk()=0;
    virtual void deskForce(B,const float*)=0;
    virtual void stoneRoll(B,B,const float*)=0;
    virtual void deskImpulse(B,double,bool,double)=0;
};
std::shared_ptr<AcousticEngine> createEngine(const Sim&,const fs::path&);
struct Script {
    bool splitDesk=false,nonlinear=true,deskSound=false,acceleration=true;
    float lowHz=5;
    int gongModes=80;
    float gongFloor=5,malletMs=.38f;
    Room room;
    Listener listener;
    int ticks=0;
    float pressureGain=1;
    float rollingGain=12;
    struct Monitor {float hit,roll;};
    std::map<std::pair<int,int>,Monitor> pairGain;
    std::vector<Spec> objects;
    std::vector<Command> events;
    Script()=default;
    explicit Script(const fs::path& path);
};
struct Body {
    Spec spec;
    std::shared_ptr<Modes> modes;
    Bank bank;
    std::unique_ptr<Synth> synth;
    float mass;
    B center;
    bool sphere=false;
    // Rigid acceleration is an acoustic output only. Freeze the contact pose
    // for the short event and project the pulse separately along each ray.
    B variance{0,0,0};
    double volumeRadius=0,strikeWidth=0;
    struct Pulse {
        btMatrix3x3 inverse;
        B velocity,spin;
        double width2,scale;
        int length,sample=0;
    };
    std::vector<Pulse> pulses;
    int accelerationHits=0;
    void accelerate(const btMatrix3x3& basis,B local,B impulse,double width);
    void projectAcceleration(B direction,float* pressure)const;
    void advancePulses();
    unsigned generation=0;
    Forces forces;
    std::vector<Box> boxes;
    std::vector<std::unique_ptr<btCollisionShape>> parts;
    std::vector<std::pair<float,float>> profile;
    btCompoundShape compound;
    std::unique_ptr<btRigidBody> rigid;
    Spatial spatial;
    // Physical, mass-normalized modal coordinates. Never use monitor gain in dynamics.
    Kick elasticRe{},elasticIm{};
    Kick support{},lastKick{};
    Hit lastHit{};
    int lastTick=-1;
    struct Patch {V position; Hit face;};
    std::vector<Patch> patches;
    int contacts=0, impulses=0;
    float flash=0,level=0;
    // Dissipated tangential power in watts and its first moments.
    float rub=0,speedRub=0,hideRub=0;
    B rubPoint{0,0,0};
};
struct ContactPoint {
    int tick,body,other,age;
    B world,local,normal; // local metres relative to the mesh bounding box minimum
    float gap,impulse,closing;
    bool sounding=false;
};
struct Drive {int body; Hit hit; float strength;};
struct RimSample {
    B world{0,0,0},local{0,0,0}; // plate center at local XY origin, outer radius = 1
    float impulse=0;
    int tick=-1;
};
struct RimTrace {
    int id=-1,start=0,count=0;
    bool visible=true;
    float tilt=0;
    std::array<RimSample,120> tail{};
    std::array<RimSample,96> points{};
    RimSample current;
};
struct GongView {
    bool visible=false,nonlinear=true,shell=false;
    int count=0,focus=-1;
    float strength=0,hz[5]{},base[5]{},level[5]{};
    std::array<float,180> glide{};
};
struct Snapshot {
    GongView gong;
    bool splitDesk=false;
    AcousticView acoustics;
    RimTrace rim;
    std::vector<btTransform> poses;
    std::vector<float> flash,levels;
    std::vector<int> notes;
    std::vector<std::string> materials,names;
    float orbit=0,strength=0,elevation=0;
    bool nonlinear=false,hasGong=false,hasMarble=false,held=false;
    int marbleDelay=0;
    bool tags=false,keys=true,desk=false,acceleration=true,paused=false,headphones=true,twoWay=true;
    int tick,selected;
};
struct ContactState {
    B v,w,c;
    btTransform pose;
};
struct PatchTrack {
    int stamp=-100;
    B a{},b{},n{};
    float load=0,activity=0;
    double residual=0;
    Kick mapA{},mapB{};
};
struct PairHistory {
    int loaded=-100;
    std::vector<PatchTrack> tracks;
};
struct RollSample {
    int a,b;
    B p,q,n;
    float load,speed,slip,radius,rms;
};
struct Exchange {
    int a,b;
    bool impact;
    double base,texture,normal,tangent,rms,peakVelocity,minPressure;
};
// Keep a single planar manifold across the join. Resample persistent
// contact coefficients immediately before each Bullet constraint solve.
struct BenchWorld final:btDiscreteDynamicsWorld {
    using btDiscreteDynamicsWorld::btDiscreteDynamicsWorld;
    bool split=false;
    void solveConstraints(btContactSolverInfo&)override;
};
struct Sim {
    Script script;
    std::shared_ptr<AcousticEngine> field;
    AcousticView acoustics;
    RimTrace rim;
    Listener listener;
    // Same camera stops for keyboard, scripted head motion and audio-only renders.
    struct View {
        B eye{0,-2.22f,1.58f},target{0,0,.285f};
        float home=0,minPitch=0,maxPitch=0;
    } camera;
    void setPitch(float degrees);
    std::mutex mutex;
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher{&config};
    btDbvtBroadphase broad;
    btSequentialImpulseConstraintSolver solver;
    BenchWorld world{&dispatcher,&broad,&solver,&config};
    std::vector<std::unique_ptr<btBoxShape>> boundaries;
    std::vector<std::unique_ptr<btRigidBody>> walls;
    std::vector<std::unique_ptr<Body>> bodies;
    std::vector<std::unique_ptr<btPoint2PointConstraint>> pins;
    std::map<std::pair<int,int>,int> last;
    std::map<std::pair<int,int>,PairHistory> history;
    std::vector<RollSample> rolling;
    bool rollingEnabled=true,rigidControl=false;
    int coupledModes=8; // 0 keeps the unilateral sound renderer.
    std::vector<Exchange> exchange;
    int tick=0, selected=-1, dragged=-1;
    int soloBody=-1,soloMode=-1;
    size_t event=0;
    B anchor{0,0,0}, target{0,0,0};
    float depth=1;
    int collisions=0,mutual=0;
    bool paused=false, scripted=true;
    int gong=-1,marble=-1,dish=-1,marbleDelay=0;
    void rollMarble();
    GongView meter;
    Synth::Probe probes[frames/8]{};
    double prior[5]{},crossing[5][6]{};
    int cycles[5]{};
    void measureGong();
    float malletImpulse=2.6f;
    float orbit=0,desiredOrbit=0,lookOffset=0;
    int walking=0;
    bool tags=false,keys=true,slide=false;
    float slideZ=0;
    void moveListener();
    // Valid until the next step. All candidate contacts are separate from gated drives.
    std::vector<ContactPoint> contacts;
    std::vector<Drive> drives;
    bool trace=false;
    double supportGain=1.;
    explicit Sim(const Script&,std::shared_ptr<Modes> existing={});
    ~Sim();
    void reset(bool play=true,int modes=-1);
    void step(int16_t* audio);
    void pointer(B eye,B dir,int action,float wheel=0,bool planar=false);
    void lift(int id);
    void playKey(int index);
    void respin();
    void place(int id);
    void tap(int id,const Hit& hit);
    Snapshot snapshot();
private:
    void command(const Command&);
    void releaseMarble();
    void push(int id,B local,B impulse,bool strike=true);
    void sound(int id,B local,B direction,float strength,double width=0);
};
}
