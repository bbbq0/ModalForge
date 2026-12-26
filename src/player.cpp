#include "renderer.hpp"
#include <windowsx.h>
#include "fullscreen.hpp"
#include <mmsystem.h>
#include <atomic>
#include <thread>
#include <iostream>
#include <fstream>
#include <chrono>
#include <algorithm>

using namespace scene;
using Clock=std::chrono::steady_clock;
struct Options {
    fs::path root,file,wav,png,sequence,contacts,rolling,feedback,probe;
    bool noAcceleration=false,linearGong=false,quietDesk=false,tags=false,keys=true,full=false;
    int gongModes=0;
    int fps=30,at=hz,coupled=8;
    bool legacy=false,scope=false,dry=false,pickup=false;
    float tail=0;
    std::string wall;
    bool control=false,noRolling=false,freeDecay=false,warp=false,nvidia=false,stereo=false,smoke=false;
    Options(int argc,wchar_t** argv){
        wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
        root=fs::path(exe).parent_path().parent_path().parent_path();
        file=root/L"examples/workshop.scene";
        for(int i=1;i<argc;++i){
            std::wstring opt=argv[i];
            auto arg=[&](){if(++i>=argc)throw std::runtime_error("Missing option value");return argv[i];};
            if(opt==L"--tags")tags=true;
            else if(opt==L"--clean")keys=false;
            else if(opt==L"--fullscreen")full=true;
            else if(opt==L"--no-acceleration")noAcceleration=true;
            else if(opt==L"--no-desk-sound")quietDesk=true;
            else if(opt==L"--linear-gong")linearGong=true;
            else if(opt==L"--gong-trace")probe=arg();
            else if(opt==L"--gong-modes"){
                gongModes=std::stoi(arg());
                if(gongModes<16 || gongModes>maxModes)throw std::runtime_error("Use 16 to 96 gong modes");
            }
            else if(opt==L"--acoustics")scope=true;
            else if(opt==L"--legacy-audio")legacy=true;
            else if(opt==L"--dry")dry=true;
            else if(opt==L"--pickup")pickup=true;
            else if(opt==L"--wall"){std::wstring s=arg();wall.assign(s.begin(),s.end());}
            else if(opt==L"--tail"){
                tail=std::stof(arg());
                if(!std::isfinite(tail)||tail<0||tail>15)throw std::runtime_error("Tail must be 0-15 seconds");
            }else if(opt==L"--free-decay")freeDecay=true;
            else if(opt==L"--coupled"){coupled=8;control=false;}
            else if(opt==L"--rigid-patches"){coupled=8;control=true;}
            else if(opt==L"--one-way"){coupled=0;control=false;}
            else if(opt==L"--coupled-modes"){
                control=false;coupled=std::stoi(arg());
                if(coupled<1 || coupled>40)throw std::runtime_error("Use 1 to 40 contact modes");
            }else if(opt==L"--feedback")feedback=arg();
            else if(opt==L"--rolling")rolling=arg();
            else if(opt==L"--no-rolling")noRolling=true;
            else if(opt==L"--contacts")contacts=arg();
            else if(opt==L"--render")wav=arg();
            else if(opt==L"--snapshot")png=arg();
            else if(opt==L"--frames")sequence=arg();
            else if(opt==L"--fps")fps=std::stoi(arg());
            else if(opt==L"--at"){double v=std::stod(arg());if(!(v>=0 && v<=120))throw std::runtime_error("Invalid time");at=int(std::round(v*hz));}
            else if(opt==L"--warp")warp=true;
            else if(opt==L"--require-nvidia")nvidia=true;
            else if(opt==L"--stereo")stereo=true;
            else if(opt==L"--test-live")smoke=true;
            else if(opt==L"--help"){
                std::cout<<"ForgeScene [input.scene] [--render file.wav] [--contacts points.csv] [--rolling patches.csv] [--coupled | --one-way | --rigid-patches | --coupled-modes N] [--feedback reactions.csv] [--gong-modes 16..96] [--linear-gong] [--no-desk-sound] [--no-acceleration] [--gong-trace modes.csv] [--tags] [--clean] [--fullscreen] [--acoustics] [--dry] [--pickup] [--wall Stone|Timber|Plaster|Drapes|Cave] [--tail seconds] [--legacy-audio] [--no-rolling] [--free-decay] [--snapshot file.png --at seconds] [--frames folder --fps 30] [--require-nvidia | --warp] [--stereo] [--test-live]\n";exit(0);
            }else if(opt[0]!=L'-')file=opt;
            else throw std::runtime_error("Unknown argument");
        }
        if(!probe.empty() && (_wcsicmp(probe.extension().c_str(),L".csv") || probe==contacts || probe==feedback || probe==rolling))
            throw std::runtime_error("Gong trace needs a separate .csv path");
        if(!feedback.empty() && (!coupled || _wcsicmp(feedback.extension().c_str(),L".csv") ||
           feedback==rolling || feedback==contacts))throw std::runtime_error("Feedback requires --coupled and a separate CSV");
        if((!rolling.empty() && (_wcsicmp(rolling.extension().c_str(),L".csv") || rolling==contacts)) || (!contacts.empty() && _wcsicmp(contacts.extension().c_str(),L".csv")) || (!wav.empty() && _wcsicmp(wav.extension().c_str(),L".wav")) || (!png.empty() && _wcsicmp(png.extension().c_str(),L".png")) ||
            (warp && nvidia) || fps<1 || fps>120 || hz%fps)throw std::runtime_error("Check output extensions, GPU choice and frame rate (must divide 240).");
    }
};
struct Stream {
    Sim& sim;
    struct Block {WAVEHDR h{};int16_t pcm[frames*4]{};};
    static constexpr int depth=6; // 50 ms of scheduling headroom at 120 buffers/s
    Block buffers[depth];
    HWAVEOUT wave=nullptr;HANDLE event=nullptr;
    std::thread worker;
    std::atomic<bool> stop{false},failed{false};
    std::atomic<int> queued{0},nonzero{0};
    std::atomic<long long> totalUs{0};
    std::atomic<int> slow{0},empty{0},maxUs{0};
    bool mute;
    explicit Stream(Sim& s,bool silent):sim(s),mute(silent){
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,rate,rate*4,4,16,0};
        event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        try {
            if(!event || waveOutOpen(&wave,WAVE_MAPPER,&fmt,DWORD_PTR(event),0,CALLBACK_EVENT))
                throw std::runtime_error("48 kHz waveOut unavailable");
            for(auto& b:buffers){
                b.h.lpData=reinterpret_cast<char*>(b.pcm);b.h.dwBufferLength=sizeof(b.pcm);
                if(waveOutPrepareHeader(wave,&b.h,sizeof(WAVEHDR)))throw std::runtime_error("waveOut preparation failed");
            }
            // The first impacts are often the busiest part of a scene.
            // Prime the normal queue before the device consumes block one.
            if(waveOutPause(wave))throw std::runtime_error("Cannot prime audio output");
            worker=std::thread([this](){
                SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
                try {
                    while(!stop){
                        Block& b=buffers[queued.load()%depth];
                        if(b.h.dwFlags&WHDR_INQUEUE){WaitForSingleObject(event,20);continue;}
                        auto start=Clock::now();
                        sim.step(b.pcm);sim.step(b.pcm+frames*2);
                        if(mute){
                            int us=int(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count());
                            totalUs+=us;
                            if(us>maxUs.load())maxUs=us;
                            if(us>8333)++slow;
                            if(queued>=depth && !(buffers[(queued.load()+depth-1)%depth].h.dwFlags&WHDR_INQUEUE))++empty;
                        }
                        if(mute){
                            bool signal=false;
                            for(auto& v:b.pcm){signal|=(v!=0);v=0;}
                            if(signal)++nonzero;
                        }
                        if(waveOutWrite(wave,&b.h,sizeof(WAVEHDR))){failed=true;break;}
                        if(++queued==depth && waveOutRestart(wave)){failed=true;break;}
                    }
                }catch(...){failed=true;}
            });
        } catch(...){close();throw;}
    }
    void close(){
        stop=true;if(event)SetEvent(event);if(worker.joinable())worker.join();
        if(wave){
            waveOutReset(wave);
            for(auto& b:buffers)if(b.h.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(wave,&b.h,sizeof(WAVEHDR));
            waveOutClose(wave);
        }
        if(event)CloseHandle(event);
    }
    ~Stream(){close();}
};

namespace ui {
    void toggleMonitor(HWND owner,Sim& sim,const fs::path& root,bool hidden=false);
    void closeMonitor();
}
struct Input{Sim* world;Renderer* renderer;const fs::path* root;
    Fullscreen screen;
};
LRESULT CALLBACK events(HWND h,UINT msg,WPARAM w,LPARAM l){
    auto* app=reinterpret_cast<Input*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    if(!app)return DefWindowProcW(h,msg,w,l);
    auto& sim=*app->world;
    if(msg==WM_KILLFOCUS || (msg==WM_KEYUP && (w==VK_LEFT || w==VK_RIGHT))){
        std::lock_guard guard(sim.mutex);sim.walking=0;return 0;
    }
    if(msg==WM_KEYDOWN){
        bool once=!(l&(1<<30));
        if(w==VK_ESCAPE){if(app->screen.full)app->screen.toggle(h);else DestroyWindow(h);return 0;}
        if(w==VK_F11 && once){app->screen.toggle(h);return 0;}
        if(w==VK_LEFT || w==VK_RIGHT || w==VK_HOME || w=='I' || w==VK_F1 ||
            w==VK_OEM_COMMA || w==VK_OEM_PERIOD){
            std::lock_guard guard(sim.mutex);
            if(w==VK_LEFT || w==VK_RIGHT)sim.walking=w==VK_RIGHT?1:-1;
            if(w==VK_HOME){sim.walking=0;sim.desiredOrbit=sim.lookOffset=0;sim.setPitch(sim.script.listener.pitch);}
            if(w==VK_OEM_COMMA || w==VK_OEM_PERIOD)sim.lookOffset+=w==VK_OEM_COMMA?-5.f:5.f;
            if(w=='I' && once)sim.tags=!sim.tags;
            if(w==VK_F1 && once)sim.keys=!sim.keys;
            return 0;
        }
        if(once){
            if(w==VK_OEM_4 || w==VK_OEM_6 || w=='N'){
                std::lock_guard guard(sim.mutex);
                if(w=='N'){
                    sim.script.nonlinear=!sim.script.nonlinear;
                    for(auto& b:sim.bodies)if(b->bank.gong)b->synth->nonlinear=sim.script.nonlinear;
                }else sim.malletImpulse=std::clamp(sim.malletImpulse*(w==VK_OEM_4?.70710678f:1.41421356f),.1f,6.f);
            }
        }
        if(w=='U' && once){
            std::lock_guard guard(sim.mutex);
            sim.script.acceleration=!sim.script.acceleration;
        }
        if(w=='D' && !(l&(1<<30)) && sim.field){
            std::lock_guard guard(sim.mutex);
            sim.script.deskSound=!sim.script.deskSound;
        }
        if(w=='M' && !(l&(1<<30)))ui::toggleMonitor(h,sim,*app->root);
        if((w=='A'||w=='T'||w=='F'||w=='L'||w=='B') && !(l&(1<<30)) && sim.field){
            std::lock_guard guard(sim.mutex);
            auto& r=sim.script.room;
            if(w=='A')sim.acoustics.visible=!sim.acoustics.visible;
            if(w=='T')r.reflections=!r.reflections;
            if(w=='F')r.radiation=!r.radiation;
            if(w=='L')r.walls=Finish((int(r.walls)+1)%int(std::size(finishes)));
            if(w=='B')r.size=r.size.x()<6?B(6.4f,5.2f,3.6f):r.size.x()<9?B(12,9,6):B(4.2f,3.8f,2.8f);
        }
        if(w=='R' && once)sim.reset(true);
        if(w=='V' && !(l&(1<<30))){
            int before;
            {std::lock_guard guard(sim.mutex);before=sim.coupledModes;}
            sim.reset(true,before?0:8);
        }
        if(w=='O' && once)sim.rollMarble();
        if(w=='P' && !(l&(1<<30)))sim.respin();
        if(w=='C' && !(l&(1<<30))){std::lock_guard guard(sim.mutex);sim.rim.visible=!sim.rim.visible;}
        if(w>='1' && w<='8' && (GetKeyState(VK_SHIFT)&0x8000)){
            if(once)sim.playKey(int(w-'1'));
        }else if(w>='1' && w<='9')sim.lift(int(w-'1'));
        if(w==VK_SPACE && once){std::lock_guard guard(sim.mutex);sim.paused=!sim.paused;}
        if(w=='H' || (w>=VK_LEFT && w<=VK_DOWN)){
            std::lock_guard guard(sim.mutex);
            if(w=='H')sim.listener.headphones=!sim.listener.headphones;
            else{
                sim.setPitch(sim.listener.pitch+(w==VK_UP?5.f:w==VK_DOWN?-5.f:0.f));
            }
        }
        return 0;
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_LBUTTONUP || msg==WM_CAPTURECHANGED ||
       ((msg==WM_MOUSEMOVE || msg==WM_MOUSEWHEEL) && (w&MK_LBUTTON))){
        POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};if(msg==WM_MOUSEWHEEL)ScreenToClient(h,&pt);
        RECT r;GetClientRect(h,&r);
        auto& g=*app->renderer;
        int action=msg==WM_LBUTTONDOWN?1:msg==WM_RBUTTONDOWN?((w&MK_LBUTTON)?4:3):msg==WM_LBUTTONUP || msg==WM_CAPTURECHANGED?0:2;
        if(action==1)SetCapture(h);
        if(msg==WM_LBUTTONUP)ReleaseCapture();
        if(r.right && r.bottom)sim.pointer(g.eye(),g.ray(float(pt.x)/r.right,float(pt.y)/r.bottom),action,msg==WM_MOUSEWHEEL?GET_WHEEL_DELTA_WPARAM(w)/120.f:0,(w&MK_SHIFT)!=0);
        if(action==4 && GetCapture()==h)ReleaseCapture();
        return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
static void play(const Options& opts,Sim& sim){
    HINSTANCE instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};wc.lpfnWndProc=events;wc.hInstance=instance;wc.lpszClassName=L"ForgeTable";
    wc.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&wc);
    DWORD style=WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME|WS_MAXIMIZEBOX);
    int width=std::min({1280,GetSystemMetrics(SM_CXSCREEN)-60,(GetSystemMetrics(SM_CYSCREEN)-116)*16/9});
    RECT rect{0,0,width,width*9/16};AdjustWindowRect(&rect,style,FALSE);
    HWND window=CreateWindowW(wc.lpszClassName,L"ModalForge",style,CW_USEDEFAULT,CW_USEDEFAULT,
        rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
    if(!window)throw std::runtime_error("Window creation failed");
    Renderer renderer(window,opts.root,sim,opts.warp,opts.nvidia);
    Input input{&sim,&renderer,&opts.root,{}};
    struct MonitorGuard{~MonitorGuard(){ui::closeMonitor();}} cleanup;SetWindowLongPtrW(window,GWLP_USERDATA,LONG_PTR(&input));
    if(opts.full && !opts.smoke)input.screen.toggle(window);
    if(!opts.smoke)ShowWindow(window,SW_SHOW);
    else {
        auto key=[&](WPARAM code){SendMessageW(window,WM_KEYDOWN,code,0);};
        auto native=[&]{
            renderer.draw(sim.snapshot());
            RECT rc{};GetClientRect(window,&rc);
            auto size=renderer.surfaceSize();
            if(size.cx!=rc.right || size.cy!=rc.bottom)throw std::runtime_error("Renderer pixel size mismatch");
            auto sceneSize=renderer.renderSize();
            double k=std::min({1.,double(Renderer::maxWidth)/rc.right,double(Renderer::maxHeight)/rc.bottom});
            if(sceneSize.cx!=std::lround(rc.right*k) || sceneSize.cy!=std::lround(rc.bottom*k))
                throw std::runtime_error("Oversized or distorted render target");
            std::cout<<"Display "<<size.cx<<" x "<<size.cy<<" | scene "<<sceneSize.cx<<" x "<<sceneSize.cy<<"\n";
        };
        native();B original=renderer.ray(.5f,.5f);
        key(VK_UP);renderer.draw(sim.snapshot());
        if(sim.script.listener.pitch<85 && renderer.ray(.5f,.5f).z()<=original.z())throw std::runtime_error("Tilt failed");
        for(int direction:{VK_UP,VK_DOWN}){
            for(int i=0;i<40;++i)key(direction);
            auto stop=sim.snapshot();
            key(direction);
            if(stop.elevation!=sim.snapshot().elevation ||
                stop.acoustics.head.pitch!=(direction==VK_UP?sim.camera.maxPitch:sim.camera.minPitch))
                throw std::runtime_error("Pitch escaped the camera limits");
            key(direction==VK_UP?VK_DOWN:VK_UP);
            if(sim.snapshot().elevation==stop.elevation)throw std::runtime_error("Pitch dead zone");
        }
        std::cout<<"Pitch limits "<<sim.camera.minPitch<<" to "<<sim.camera.maxPitch<<" deg\n";
        key(VK_HOME);
        auto before=sim.snapshot();
        for(auto code:{'F','D','N','C','U'})key(code);
        auto after=sim.snapshot();
        if((sim.field && (before.desk==after.desk || before.acoustics.room.radiation==after.acoustics.room.radiation))
            || before.acceleration==after.acceleration || before.nonlinear==after.nonlinear || before.rim.visible==after.rim.visible)
            throw std::runtime_error("Inspect workshop switches");
        for(auto code:{'F','D','N','C','U'})key(code);
        key(VK_F11);if(!input.screen.full)throw std::runtime_error("Fullscreen failed");
        native();key(VK_ESCAPE);native();if(input.screen.full)throw std::runtime_error("Restore failed");
        bool tags=sim.tags;key('I');if(sim.tags==tags)throw std::runtime_error("Tag toggle failed");key('I');
        float value=sim.malletImpulse;
        key(VK_OEM_4);if(sim.malletImpulse>=value)throw std::runtime_error("Impulse control failed");
        key(VK_OEM_6);
        key(VK_RIGHT);if(!sim.walking)throw std::runtime_error("Orbit key failed");
        SendMessageW(window,WM_KEYUP,VK_RIGHT,0);
        if(sim.walking)throw std::runtime_error("Orbit key release failed");
        if(sim.bodies.size()==1 && sim.bodies[0]->spec.mesh.filename()==L"bar.obj"){
            auto strike=[&](float strength){
                sim.reset(true);sim.malletImpulse=strength;
                B origin=sim.bodies[0]->spec.position+B(0,0,1);
                sim.pointer(origin,B(0,0,-1),3);
                if(sim.selected!=0)throw std::runtime_error("Missed test bar");
                double power=0;for(double k:sim.bodies[0]->lastKick)power+=k*k;
                return power;
            };
            double soft=strike(.4f),hard=strike(3.6f);
            if(!(soft>0 && hard>2*soft))throw std::runtime_error("Check bar strength");
            sim.malletImpulse=value;sim.reset(true);
            B origin=sim.bodies[0]->spec.position+B(0,0,1);
            sim.pointer(origin,B(0,0,-1),1);
            if(!sim.snapshot().held)throw std::runtime_error("Grab failed");
            sim.pointer(origin,B(0,0,-1),4);
            auto velocity=sim.bodies[0]->rigid->getLinearVelocity();
            if(sim.snapshot().held || velocity.z()<=0 || velocity.y()<=0)throw std::runtime_error("Throw failed");
            sim.reset(true);
            std::cout<<"Grab and throw checked. Right-click strength on bar checked\n";
        }
        int index=0;
        for(auto& item:sim.bodies)if(item->spec.keyNote){
            for(size_t wall=1;wall<sim.walls.size();++wall)
                if(item->rigid->checkCollideWith(sim.walls[wall].get()))
                    throw std::runtime_error("Suspended key can hit a side rail");
            sim.playKey(index++);
            if(sim.selected!=item->rigid->getUserIndex() || std::abs(item->lastKick[0])<1.e-8)
                throw std::runtime_error("Xylophone selection failed");
        }
        if(index){sim.reset(true);std::cout<<index<<" xylophone keys checked\n";}
        if(sim.dish>=0 && sim.marble>=0){
            key('O');
            if(!sim.snapshot().marbleDelay)throw std::runtime_error("Marble release failed");
            sim.reset(true);
        }
        if(opts.full){key(VK_F11);native();}
        std::cout<<"Fullscreen, tilt, tags, F/D/N/C/U, orbit and impulse controls checked\n";
    }
    renderer.draw(sim.snapshot());
    if(sim.field)sim.field->profile=opts.smoke;
    Stream stream(sim,opts.smoke);
    auto begin=Clock::now();int draws=0;
    for(;;){
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)return;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(stream.failed)throw std::runtime_error("Live playback failed");
        renderer.draw(sim.snapshot());++draws;
        if(IsIconic(window) || (opts.smoke && !opts.full))Sleep(8);
        if(opts.smoke){
            double elapsed=std::chrono::duration<double>(Clock::now()-begin).count();
            if(elapsed>=std::max(2.,sim.script.ticks/double(hz))){
                double pace=stream.queued.load()/120./elapsed;
                std::cout<<"Live test muted, draws "<<draws<<" ("<<draws/elapsed<<" fps), audio pace "<<pace<<", nonzero blocks "<<stream.nonzero.load()<<"\n";
                std::cout<<"Audio buffers "<<stream.queued<<" | above 8.33 ms "<<stream.slow
                    <<" | mean us "<<stream.totalUs.load()/double(std::max(1,stream.queued.load()))<<" | max us "<<stream.maxUs<<" | empty queue observations "<<stream.empty<<"\n";
                if(sim.field){
                    std::lock_guard guard(sim.mutex);
                    std::cout<<"Acceleration projection us "<<sim.field->pulseUs<<" | active body blocks "
                             <<sim.field->pulseBlocks<<" | us per audio buffer "
                             <<sim.field->pulseUs/std::max(1,stream.queued.load())<<"\n";
                }
                if(stream.nonzero<1 || pace<.94 || pace>1.1)throw std::runtime_error("Check streaming timing or signal");
                ui::toggleMonitor(window,sim,opts.root,true);
                ui::closeMonitor();
                std::cout<<"Live eigenmode monitor checked\n";
                DestroyWindow(window);return;
            }
        }
    }
}
static void offline(const Options& opts,Sim& sim){
    int ticks=sim.script.ticks;
    if(!opts.png.empty() && opts.at>=ticks)throw std::runtime_error("Snapshot must be inside duration.");
    std::unique_ptr<Renderer> renderer;
    if(!opts.sequence.empty() || !opts.png.empty() || opts.nvidia)
        renderer=std::make_unique<Renderer>(nullptr,opts.root,sim,opts.warp,opts.nvidia);
    if(!opts.sequence.empty())fs::create_directories(opts.sequence);
    std::ofstream probe;
    if(!opts.probe.empty()){
        if(sim.gong<0)throw std::runtime_error("No gong in this scene");
        probe.exceptions(std::ios::failbit|std::ios::badbit);
        probe.open(opts.probe);probe.precision(10);
        probe<<"time_s";
        for(int j=1;j<=Gong::order;++j)probe<<",q"<<j;
        probe<<"\n";
    }
    std::ofstream feedback;
    if(!opts.feedback.empty()){
        feedback.exceptions(std::ios::failbit|std::ios::badbit);
        feedback.open(opts.feedback);feedback.precision(10);
        feedback<<"tick,time_s,a,b,impact,rigid_Ns,texture_Ns,feedback_Ns,tangent_Ns,feedback_rms_N,peak_modal_m_s,min_normal_Ns\n";
        sim.trace=true;
    }
    std::ofstream rollingFile;
    if(!opts.rolling.empty()){
        rollingFile.exceptions(std::ios::failbit|std::ios::badbit);
        rollingFile.open(opts.rolling);
        rollingFile<<"tick,time_s,a,b,ax_m,ay_m,az_m,bx_m,by_m,bz_m,nx,ny,nz,load_N,travel_m_s,slip_m_s,radius_m,force_rms_N\n";
        rollingFile.precision(9);
        sim.trace=true;
    }
    std::ofstream contactFile;
    if(!opts.contacts.empty()){
        contactFile.exceptions(std::ios::failbit|std::ios::badbit);
        contactFile.open(opts.contacts);
        contactFile<<"tick,time_s,body,other,age_ticks,x_m,y_m,z_m,local_x_m,local_y_m,local_z_m,nx,ny,nz,gap_m,impulse_Ns,closing_m_s,sounding\n";
        contactFile.precision(9);
        sim.trace=true;
    }
    std::ofstream wav;
    if(!opts.wav.empty()){
        wav.exceptions(std::ios::failbit|std::ios::badbit);
        wav.open(opts.wav,std::ios::binary);
        auto u16=[&](int n){wav.put(char(n));wav.put(char(n>>8));};
        auto u32=[&](int n){u16(n);u16(n>>16);};
        int bytes=ticks*frames*4;
        wav<<"RIFF";u32(36+bytes);wav<<"WAVEfmt ";u32(16);u16(1);u16(2);
        u32(rate);u32(rate*4);u16(4);u16(16);wav<<"data";u32(bytes);
    }
    int16_t pcm[frames*2];
    int peak=0;
    auto begin=Clock::now();
    for(int i=0;i<ticks;++i){
        if(!opts.png.empty() && i==opts.at)renderer->draw(sim.snapshot(),opts.png);
        if(!opts.sequence.empty() && i%(hz/opts.fps)==0){
            wchar_t name[64];swprintf_s(name,L"frame-%06d.png",i/(hz/opts.fps));
            renderer->draw(sim.snapshot(),opts.sequence/name);
        }
        sim.step(pcm);
        if(probe.is_open())for(int k=0;k<frames/8;++k){
            probe<<(i*frames+8*k)/double(rate);
            for(auto x:sim.probes[k])probe<<','<<x;
            probe<<'\n';
        }
        if(feedback.is_open())for(auto& e:sim.exchange){
            auto name=[&](int id){return id>=0?sim.bodies[id]->spec.name:std::string(id==-1?"desk":"rail");};
            feedback<<i<<','<<i/double(hz)<<','<<name(e.a)<<','<<name(e.b)<<','<<int(e.impact)
                <<','<<e.base<<','<<e.texture<<','<<e.normal<<','<<e.tangent<<','<<e.rms<<','<<e.peakVelocity<<','<<e.minPressure<<'\n';
        }
        if(rollingFile.is_open())for(auto& p:sim.rolling){
            auto name=[&](int id){return id>=0?sim.bodies[id]->spec.name:std::string(id==-1?"desk":"rail");};
            rollingFile<<i<<','<<i/double(hz)<<','<<name(p.a)<<','<<name(p.b);
            for(B v:{p.p,p.q,p.n})rollingFile<<','<<v.x()<<','<<v.y()<<','<<v.z();
            rollingFile<<','<<p.load<<','<<p.speed<<','<<p.slip<<','<<p.radius<<','<<p.rms<<'\n';
        }
        if(contactFile.is_open())for(auto& p:sim.contacts){
            auto name=[&](int id){return id>=0?sim.bodies[id]->spec.name:std::string(id==-1?"desk":"rail");};
            contactFile<<p.tick<<','<<p.tick/double(hz)<<','<<name(p.body)<<','<<name(p.other)<<','<<p.age;
            for(B v:{p.world,p.local,p.normal})contactFile<<','<<v.x()<<','<<v.y()<<','<<v.z();
            contactFile<<','<<p.gap<<','<<p.impulse<<','<<p.closing<<','<<p.sounding<<'\n';
        }
        if(wav.is_open()){
            for(int j=0;j<frames*2;++j){
                int left=(ticks-i)*frames-1-j/2;
                if(left<480)pcm[j]=int16_t(pcm[j]*(left/480.f));
                peak=std::max(peak,std::abs(int(pcm[j])));
            }
            wav.write(reinterpret_cast<char*>(pcm),sizeof(pcm));
        }
    }
    if(feedback.is_open())feedback.close();
    if(rollingFile.is_open())rollingFile.close();
    if(contactFile.is_open())contactFile.close();
    if(wav.is_open())wav.close();
    std::cout<<"ticks "<<ticks<<" | collision events "<<sim.collisions<<" | object pairs hit "<<sim.mutual
        <<" | peak "<<peak<<" | render seconds "<<std::chrono::duration<double>(Clock::now()-begin).count()<<"\n";
    for(auto& b:sim.bodies)std::cout<<b->spec.name<<" contacts "<<b->contacts<<", external impulses "<<b->impulses<<", acceleration pulses "<<b->accelerationHits<<"\n";
}
int wmain(int argc,wchar_t** argv)try{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Options opts(argc,argv);
    Script script(opts.file);script.listener.headphones=!opts.stereo;
    script.room.reflections=!opts.dry;script.room.radiation=!opts.pickup;
    if(!opts.wall.empty())script.room.walls=finishFromName(opts.wall);
    if(opts.legacy && (opts.scope || opts.dry || opts.pickup || !opts.wall.empty()))
        throw std::runtime_error("Acoustic options require the current renderer");
    script.ticks+=int(std::round(opts.tail*hz));
    if(opts.noAcceleration)script.acceleration=false;
    if(opts.quietDesk)script.deskSound=false;
    if(opts.gongModes)script.gongModes=opts.gongModes;
    script.nonlinear=!opts.linearGong;
    Sim sim(script);sim.coupledModes=opts.coupled;sim.rigidControl=opts.control;
    sim.tags=opts.tags;sim.keys=opts.keys;
    std::cout<<"Mechanical feedback modes per body (max) "<<(opts.control?0:opts.coupled)<<"\n";
    if(!opts.legacy){
        sim.acoustics.visible=opts.scope;
        sim.field=createEngine(sim,opts.root);
        std::cout<<"Room "<<script.room.size.x()<<" x "<<script.room.size.y()<<" x "<<script.room.size.z()
                 <<" m, "<<finishes[int(script.room.walls)]<<" walls, "
                 <<(opts.dry?"direct only":"six reflections and late field")<<"\n";
    }
    sim.rollingEnabled=!opts.noRolling;if(opts.freeDecay)sim.supportGain=0;
    if(opts.wav.empty() && opts.png.empty() && opts.sequence.empty() && opts.contacts.empty() && opts.rolling.empty() && opts.feedback.empty() && opts.probe.empty())play(opts,sim);else offline(opts,sim);
    CoUninitialize();return 0;
}catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<"\n";return 1;}
