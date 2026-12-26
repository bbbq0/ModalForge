#include "motion.hpp"
#include "fullscreen.hpp"
#include <Eigen/Geometry>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <gdiplus.h>
#include <algorithm>
#include <future>
#include <fstream>
#include <string>
#include <memory>

namespace ui {
using namespace mf;
using namespace Gdiplus;
using std::wstring;
constexpr int W=1100,H=838;
constexpr DWORD bg=0xff101519, panel=0xff171e23, line=0xff303a40, text=0xfff3f5f4,
    quiet=0xff9babb4, teal=0xff77e5ca, amber=0xffffb55c;
wstring fmt(double v,int n=1){
    wchar_t s[64];swprintf_s(s,L"%.*f",n,v);return s;
}
wstring widen(const std::string& s){return {s.begin(),s.end()};}
struct Paint {
    Graphics& g;
    void box(float x,float y,float w,float h,DWORD color){
        SolidBrush b(color);g.FillRectangle(&b,x,y,w,h);
    }
    void stroke(float x,float y,float u,float v,DWORD color,float w=1){
        Pen p(color,w);g.DrawLine(&p,x,y,u,v);
    }
    void label(wstring s,float x,float y,float size,DWORD color=text,bool bold=false,int align=0,bool mono=false){
        Font f(mono?L"Consolas":L"Segoe UI",size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        SolidBrush b(color); StringFormat sf; sf.SetAlignment(StringAlignment(align));sf.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(s.c_str(),-1,&f,PointF(x,y),&sf,&b);
    }
    void dot(float x,float y,float r,DWORD color){
        SolidBrush b(color);g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
};
struct Quad {PointF p[4]; double depth,light,heat; int id;};
struct Button { RectF rect; int id; };
struct App {
    Fullscreen screen;
    fs::path root, file, incoming;
    HWND win=nullptr;
    std::shared_ptr<Modes> model;
    Controls ctl;
    Bank bank; Hit hit{};
    std::unique_ptr<Live> live;
    std::future<Modes> pending;
    std::vector<Quad> polys;
    std::vector<Button> buttons;
    int grid=48,material=0,nextGrid=0,nextMat=0;
    float mx=-1,my=-1,scale=1,ox=0,oy=0;
    double yaw=.37,pitch=.88;
    bool rotating=false;
    wstring message;
    ULONGLONG lastHit=0;
    int selected=0,hover=-1,frame=0;
    bool solo=false,freeze=false,response=false,paused=false,slow=false,startPlate=false;
    double phase=0,visualTime=0;
    ULONGLONG previous=0;
    Kick drive{},levels{};
    double peak=0;
    std::unique_ptr<Drop> drop;
    std::vector<V> shape;
    double maximum=1;
    bool audition=false;
    static constexpr int resolutions[]={8,12,16,20,24,32,40,48,60,64};
    explicit App(fs::path dir):root(std::move(dir)){}
    bool ready()const{return model&&!bank.tones.empty();}
#include "monitor.inl"
    void selectMode(int index){
        if(!ready())return;
        int n=int(bank.tones.size());selected=(index+n)%n;
        auto& t=bank.tones[selected];
        maximum=1e-16;
        shape.resize(model->grid.nodes.size());
        for(int i=0;i<int(shape.size());++i){
            shape[i]=model->phi.col(t.column).segment<3>(3*i);
            maximum=std::max(maximum,shape[i].norm());
        }
        for(auto& u:shape)u/=maximum;
        phase=.25;
        applySolo();
        if(audition)hear();
    }
    void audio(){
        live.reset();message=L"";
        if(ultrasonic)return;
        if(!ready()){message=L"No audible modes. Try increasing the size.";return;}
        try{
            live=std::make_unique<Live>(bank,win==nullptr,drop?drop->track:nullptr,slow?8:1);
            live->isolate(solo?selected:-1);
        }catch(const std::exception& e){message=widen(e.what())+L"   /   Export available";}
    }
    void setDrive(const Kick& k){
        drive=k;peak=1e-24;
        for(double x:k)peak=std::max(peak,std::abs(x));
    }
    void refresh(){
        drop.reset();levels={};audition=false;shape.clear();
        bank=tune(*model,ctl);
        bank.gong.reset(); // Isolate the small-signal basis in the standalone inspector.
        inspectSpectrum();
        if(selected>=int(bank.tones.size()))selected=0;
        setDrive(excite(*model,bank,hit));selectMode(selected);audio();
    }
    void dropStart(){
        if(workshop || ultrasonic)return;
        if(!ready()||pending.valid())return;
        try{
            if(!drop)drop=std::make_unique<Drop>(model,file,material,grid,ctl,bank);
            response=true;paused=false;freeze=false;frame=0;audition=false;
            visualTime=0;previous=GetTickCount64();lastHit=0;levels={};setDrive({});
            audio();
        }catch(const std::exception& e){message=widen(e.what());}
    }
    void dropEnd(){
        if(!drop)return;
        drop.reset();paused=false;response=false;refresh();
    }
    void showFrame(int t){
        frame=std::clamp(t,0,int(drop->frames.size())-1);
        auto& f=drop->frames[frame];
        if(f.impact>=0){
            if(lastHit==0 || hit.face!=f.last.face || (hit.point-f.last.point).norm()>1e-7)lastHit=GetTickCount64();
            hit=f.last;setDrive((*drop->track)[f.impact].impulse);
        }else setDrive({});
        if(paused || !live)levels=f.envelope;
    }
    void advance(){
        auto now=GetTickCount64();
        double dt=previous?(now-previous)*.001:0;
        previous=now;
        if(!ready() || pending.valid())return;
        if(workshop)observe();
        if(!freeze && (!paused || audition))phase=std::fmod(phase+dt*.72,1.);
        if(live && !paused)levels=live->envelope();
        if(!workshop && !drop && !live)for(size_t j=0;j<bank.tones.size();++j)levels[j]*=std::exp(-dt*bank.tones[j].decay);
        if(drop && !paused){
            visualTime+=dt;
            int t=live?live->position():int(visualTime*scene::hz/(slow?8:1));
            showFrame(t);
        }
    }
    Kick soloNote(int i)const{
        auto& t=bank.tones[i];
        Kick note{};
        note[i]=.20*ctl.gain/std::max({1e-12,std::abs(t.left),std::abs(t.right)});
        return note;
    }
    void hear(){
        if(ultrasonic || !ready())return;
        dropEnd();
        if(workshop){
            {std::lock_guard guard(workshop->mutex);workshop->paused=true;}
            if(!live){
                try{live=std::make_unique<Live>(bank,muteTest);}
                catch(const std::exception& e){message=widen(e.what());return;}
            }
        }
        auto note=soloNote(selected);
        if(live)live->push(note,true);
        audition=true;levels=note;response=false;freeze=false;phase=0;
    }
    void strike(){
        if(!ready()||pending.valid() || (ultrasonic && !workshop))return;
        if(workshop){
            {std::lock_guard guard(workshop->mutex);workshop->paused=false;}
            workshop->tap(watch,hit);observe();return;
        }
        dropEnd();
        setDrive(excite(*model,bank,hit));
        if(live && !live->push(drive,audition))message=L"Audio busy. Change a control to restart.";
        audition=false;levels=drive;phase=0;
        lastHit=GetTickCount64();
        if(win)InvalidateRect(win,nullptr,FALSE);
    }
    void control(int id){
        if(ultrasonic && (id==32 || id==33 || id==34))return;
        if(!ready()||pending.valid())return;
        if(workshop && id>=36 && id<100){workshopControl(id);return;}
        switch(id){
        case 30:selectMode(selected-1);break;
        case 31:selectMode(selected+1);break;
        case 32:hear();break;
        case 33:solo=!solo;applySolo();break;
        case 34:response=!response;break;
        case 35:freeze=!freeze;break;
        case 36:dropStart();break;
        case 37:dropEnd();break;
        case 38:if(drop){paused=!paused;if(live)live->pause(paused);}break;
        case 39:slow=!slow;if(live)live->slow(slow?8:1);visualTime=double(frame)*(slow?8:1)/scene::hz;break;
        case 40:case 41:if(drop){
            paused=true;if(live)live->pause(true);
            showFrame(frame+(id==40?-1:1));
            if(live)live->jump(frame);
            visualTime=double(frame)*(slow?8:1)/scene::hz;
        }break;
        case 42:if(!drop){
            // Compare a side tap and a normal tap at exactly the same point.
            hit.direction=V::UnitY();
            strike();
        }break;
        case 43:if(!drop){hit.direction=-V::UnitZ();strike();}break;
        default:if(id>=100)selectMode(id-100);break;
        }
    }
    void analyze(fs::path path,int res,int preset){
        if(pending.valid())return;
        bool shell=path.extension()==L".shell";
        if(shell || path.filename()==L"gong.obj"){if(!res){preset=7;res=32;}}
        if(shell)res=std::clamp(res,16,48);
        nextGrid=res;nextMat=preset;incoming=path;
        pending=std::async(std::launch::async,[path,res,preset]{
            if(path.extension()==L".shell")return solveShell(shellGrid(path,res),presets[preset].poisson,80);
            if(path.filename()==L"gong.obj")return solveGong(voxelize(path,res),presets[preset].poisson,80);
            if(!res){
                // Start imported objects at a practical cost, and retry thin joints.
                std::string last;
                for(int n:{16,24,32,48,64}){
                    Grid gridData;
                    try {gridData=voxelize(path,n);}
                    catch(const std::exception& e){
                        last=e.what();
                        if(last.find("5500")!=std::string::npos){
                            if(n==16)gridData=voxelize(path,12);
                            else break;
                        }else if(last.find("Disconnected")==0 || last.find("Grid missed")==0 || last.find("Ambiguous")==0)continue;
                        else throw;
                    }
                    if(n==16 && gridData.cells.size()>2400){
                        try{auto coarse=voxelize(path,12);gridData=std::move(coarse);}
                        catch(const std::exception&){ /* retain original resolution */ }
                    }
                    return solve(std::move(gridData),presets[preset].poisson,40);
                }
                throw std::runtime_error("No suitable connected grid for this import. "+last);
            }
            return solve(voxelize(path,res),presets[preset].poisson,40);
        });
        if(win)InvalidateRect(win,nullptr,FALSE);
    }
    void poll(){
        if(!pending.valid() || pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
        try{
            auto fresh=std::make_unique<Modes>(pending.get());
            V pos(.93,.17,1);
            if(model && incoming==file)pos=hit.point.cwiseQuotient(model->grid.extent);
            else{
                yaw=.37;pitch=.88;
                double len=fresh->grid.sourceLength;
                ctl.length=(len>=.001 && len<=100)?len:.5;
            }
            if(incoming==file && incoming.filename()==L"ball.obj" && material!=nextMat){
                if(nextMat==3)ctl.length=.030;
                else if(material==3)ctl.length=fresh->grid.sourceLength;
            }
            if(file!=incoming){
                if(incoming.filename()==L"ball.obj" && nextMat==3)ctl.length=.030;
                if(incoming.filename()==L"xylophone.obj")ctl.gain=scene::keyTrim;
                else if(file.filename()==L"xylophone.obj")ctl.gain=1.;
                selected=0;solo=false;
                ctl.softness=fresh->gong?(incoming.filename()==L"tam-tam.shell"?1.:.38):.045;
                if(incoming.filename()==L"xylophone.obj")ctl.softness=.38*ctl.length;
                if(fresh->gong)pos=V(.65,.5,1);
            }
            file=incoming;model=std::move(fresh);grid=nextGrid?nextGrid:model->grid.dims.maxCoeff();material=nextMat;
            ctl.mat=presets[material];hit=nearest(model->grid,pos);
            polys.clear(); refresh();if(startPlate){startPlate=false;dropStart();}
        }catch(const std::exception& e){
            if(!win)throw;
            MessageBoxW(win,widen(e.what()).c_str(),L"Cannot analyze solid",MB_ICONWARNING);
        }
        if(win)InvalidateRect(win,nullptr,FALSE);
    }
    void dialog(bool save){
        wchar_t path[32768]{};
        auto place=root/(save?L"output":L"examples");
        OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=win;
        of.lpstrFile=path;of.nMaxFile=32768;of.lpstrInitialDir=place.c_str();
        of.lpstrFilter=save?L"Stereo WAV\0*.wav\0":L"OBJ or revolved shell\0*.obj;*.shell\0";
        of.lpstrDefExt=save?L"wav":L"obj";
        of.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        if(save){
            if(drop || workshop || ultrasonic)return;
            if(model && !bank.tones.empty() && GetSaveFileNameW(&of)){
                if(_wcsicmp(fs::path(path).extension().c_str(),L".wav")){
                    MessageBoxW(win,L"Choose a .wav file.",L"Export",MB_ICONWARNING);return;
                }
                try {
                    Kick k=audition?soloNote(selected):excite(*model,bank,hit);
                    if(solo)for(int i=0;i<maxModes;++i)if(i!=selected)k[i]=0;
                    render(path,bank,k,4);
                    message=L"Saved   /   "+fs::path(path).filename().wstring();}
                catch(const std::exception& e){MessageBoxW(win,widen(e.what()).c_str(),L"Export",MB_ICONERROR);}
            }
        }else if(GetOpenFileNameW(&of))analyze(path,0,material);
    }
#include "catalog.inl"
    void action(int id){
        if(pending.valid())return;
        if(id==8 || id==9){catalog(id==9);return;}
        if(id>=30){control(id);return;}
        if(workshop){if(id==3)strike();return;}
        if(drop)return;
        if(id==7){analyze(root/L"examples/plate.obj",56,6);return;}
        if(id==1){dialog(false);return;}
        if(id>=4 && id<=6){
            analyze(root/L"examples"/(id==4?L"fork.obj":id==5?L"bar.obj":L"ring.obj"),id==4?48:32,material);
            return;
        }
        if(!model)return;
        if(id==2){dialog(true);return;}
        if(id==3){strike();return;}
        int sign=(id%2)?1:-1;
        switch(id/2){
        case 5:analyze(file,grid,(material+sign+8)%8);return;
        case 6:ctl.length=std::clamp(ctl.length*std::pow(1.125,sign),.001,100.);break;
        case 7:{
            int i=int(std::find(std::begin(resolutions),std::end(resolutions),grid)-std::begin(resolutions));
            analyze(file,resolutions[std::clamp(i+sign,0,int(std::size(resolutions))-1)],material);return;}
        case 8:ctl.softness=std::clamp(ctl.softness*std::pow(1.5,sign),.005,1.);break;
        case 9:ctl.loss=std::clamp(ctl.loss*std::pow(1.25,sign),.1,10.);break;
        case 10:ctl.gain=std::clamp(ctl.gain*std::pow(1.25,sign),.05,3.);break;
        default:return;
        }
        refresh();
    }
#include "mode_view.inl"
    void draw(Graphics& canvas,int width,int height){
        canvas.Clear(Color(bg));
        scale=std::min(width/float(W),height/float(H));
        ox=(width-W*scale)*.5f;oy=(height-H*scale)*.5f;
        canvas.TranslateTransform(ox,oy);canvas.ScaleTransform(scale,scale);
        canvas.SetSmoothingMode(SmoothingModeAntiAlias);canvas.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Paint p{canvas};
        buttons.clear();
        auto button=[&](int id,float x,float y,float w,float h,wstring title,bool active=false,bool enabled=true){
            RectF r(x,y,w,h);bool over=r.Contains(mx,my);
            if(enabled && !pending.valid())buttons.push_back({r,id});
            p.box(x,y,w,h,!enabled?line:active?(over?0xffa8f3de:teal):(over?0xff394950:0xff253038));
            p.label(title,x+w/2,y+h/2-1,14,!enabled?quiet:active?bg:text,true,1);
        };
        for(int j=0;j<5;++j){
            float h=float(5+((j*7)%11));
            p.stroke(31.f+j*6,39-h,31.f+j*6,39+h,teal,3);
        }
#include "panel.inl"
    int lookup(){
        for(auto& b:buttons)if(b.rect.Contains(mx,my))return b.id;
        return 0;
    }
    LRESULT handle(UINT msg,WPARAM w,LPARAM l){
        if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN){
            float x=(GET_X_LPARAM(l)-ox)/scale,y=(GET_Y_LPARAM(l)-oy)/scale;
            int old=lookup();
            if(rotating && msg==WM_MOUSEMOVE){ yaw+=(x-mx)*.008; pitch=std::clamp(pitch+(y-my)*.008,-1.55,1.55); }
            mx=x;my=y;
            hover=lookup()>=100?lookup()-100:-1;
            if(old!=lookup() || rotating)InvalidateRect(win,nullptr,FALSE);
        }
        switch(msg){
        case WM_CREATE:
            SetTimer(win,1,workshop?33:20,nullptr);if(workshop)return 0;
            DragAcceptFiles(win,TRUE);
            if(startPlate){slow=true;analyze(root/L"examples/plate.obj",56,6);}
            else analyze(root/L"examples/fork.obj",48,0);
            return 0;
        case WM_DROPFILES:{
            HDROP files=reinterpret_cast<HDROP>(w);
            wchar_t path[32768]{};DragQueryFileW(files,0,path,32768);DragFinish(files);
            if(!_wcsicmp(fs::path(path).extension().c_str(),L".obj") || fs::path(path).extension()==L".shell"){dropEnd();analyze(path,0,material);}
            return 0;}
        case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={825,570};return 0;
        case WM_ERASEBKGND:return 1;
        case WM_TIMER:
            poll();
            if(!IsIconic(win) && ready() && !pending.valid()){
                advance();
                if(!paused || rotating || workshop)InvalidateRect(win,nullptr,FALSE);
            }
            return 0;
        case WM_KEYDOWN:
            if(w==VK_F11 && !(l&(1<<30))){screen.toggle(win);return 0;}
            if(w==VK_ESCAPE && screen.full){screen.toggle(win);return 0;}
            if(w==VK_SPACE){if(drop || workshop)control(38);else strike();}
            else if(w==VK_RIGHT || w==VK_LEFT)control(w==VK_RIGHT?31:30);
            else if(w==VK_RETURN)control(32);
            else if(w==VK_OEM_COMMA || w==VK_OEM_PERIOD)control(w==VK_OEM_COMMA?40:41);
            else if(w=='S' && !(GetKeyState(VK_CONTROL)&0x8000))control(33);
            else if(w=='D')control(36);
            else if(workshop && (w=='M'||w==VK_ESCAPE)){DestroyWindow(win);return 0;}
            else if(w==VK_ESCAPE)control(37);
            else if((GetKeyState(VK_CONTROL)&0x8000) && (w=='O'||w=='S'))action(w=='O'?1:2);
            InvalidateRect(win,nullptr,FALSE);return 0;
        case WM_RBUTTONDOWN:rotating=true;SetCapture(win);return 0;
        case WM_CAPTURECHANGED:rotating=false;return 0;
        case WM_RBUTTONUP:rotating=false;ReleaseCapture();return 0;
        case WM_LBUTTONDOWN:
            if(int id=lookup())action(id);
            else if(pick(mx,my))strike();
            InvalidateRect(win,nullptr,FALSE);return 0;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC dc=BeginPaint(win,&ps);RECT r;GetClientRect(win,&r);
            if(r.right && r.bottom){
                Bitmap buffer(r.right,r.bottom,PixelFormat32bppPARGB);
                { Graphics g(&buffer); draw(g,r.right,r.bottom); }
                Graphics view(dc);view.DrawImage(&buffer,0,0);
            }
            EndPaint(win,&ps);return 0;}
        case WM_NCDESTROY:{
            HWND h=win;win=nullptr;
            return DefWindowProcW(h,msg,w,l);}
        case WM_DESTROY:
            if(workshop){
                solo=false;applySolo();live.reset();
                if(audition){std::lock_guard guard(workshop->mutex);workshop->paused=false;}
            }
            else PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(win,msg,w,l);
    }
#include "demo.inl"
    int catalogCheck(){
        fs::create_directories(root/L"build/test");
        std::ofstream log(root/L"build/test/catalog.txt");
        for(int i=0;i<int(std::size(examples));++i){
            try{
                choose(i);pending.wait();poll();
                if(!ready() || file.filename()!=examples[i].mesh || material!=examples[i].mat)return 34;
                Bitmap bitmap(W,H,PixelFormat32bppARGB);
                {Graphics g(&bitmap);draw(g,W,H);}
                bool picked=false;
                for(int y=164;y<454 && !picked;y+=5)for(int x=42;x<765 && !picked;x+=6)picked=pick(float(x),float(y));
                log<<file.filename().string()<<" "<<bank.tones.size()<<" modes pick "<<picked<<std::endl;
                if(!picked)return 35;
                if(file.filename()==L"xylophone.obj" && ctl.gain!=scene::keyTrim)return 38;
                if(file.filename()==L"ball.obj" && material==3){
                    control(32);
                    log<<"Glass "<<bank.tones.front().hz<<" Hz, visual only "<<ultrasonic<<std::endl;
                    if(!ultrasonic || live || bank.tones.front().hz<=20000)return 39;
                }
                if(i==9){
                    CLSID code{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
                    if(bitmap.Save((root/L"build/test/catalog.png").c_str(),&code,nullptr)!=Ok)return 36;
                }
            }catch(const std::exception& e){log<<e.what()<<std::endl;return 37;}
        }
        return 0;
    }
    int smoke(){
        std::ofstream report(root/L"output/smoke.txt");
        file=root/L"examples/fork.obj";
        model=std::make_unique<Modes>(solve(voxelize(file,48),.33,40));
        ctl.length=model->grid.sourceLength;
        hit=nearest(model->grid,{.93,.17,1});
        refresh();
        selectMode(1);
        levels=drive;
        Bitmap bmp(W,H,PixelFormat32bppARGB);
        {Graphics g(&bmp);draw(g,W,H);}
        CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        if(bmp.Save((root/L"output/preview.png").c_str(),&png,nullptr)!=Ok)return 2;
        int hits=0;
        for(int x=50;x<750;x+=10)for(int y=170;y<455;y+=10)if(pick(float(x),float(y)))++hits;
        report<<"Successful viewport picks: "<<hits<<"\n";
        if(!hits)return 3;
        control(30);control(33);control(32);
        if(!solo || selected!=0 || !audition)return 10;
        control(33);hit=nearest(model->grid,{.93,.17,1});control(42);
        if(audition || std::abs(drive[0])<1e-12)return 11;
        if(!live){report<<"No live device.\n";return 4;}
        // Exercise the hardware queue silently.
        if(!live->push(excite(*model,bank,hit)))return 6;
        Sleep(150);
        auto start=std::chrono::steady_clock::now();
        unsigned before=live->blocks();
        Sleep(1500);
        double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        double pace=(live->blocks()-before)*400./rate/elapsed;
        report<<"Queued audio seconds per wall second: "<<pace<<"\n";
        report<<"Submitted 400-frame silent blocks: "<<live->blocks()<<"\n";
        report<<"Nonzero blocks before muting: "<<live->signalBlocks()<<"\n";
        return pace>.95 && pace<1.05 && live->signalBlocks()>0?0:5;
    }
};
LRESULT CALLBACK proc(HWND window,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCCREATE){
        auto self=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        self->win=window;SetWindowLongPtrW(window,GWLP_USERDATA,LONG_PTR(self));
    }
    auto self=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    return self?self->handle(msg,w,l):DefWindowProcW(window,msg,w,l);
}
#ifdef WORKSHOP_VIEW
// Owned window on the workshop UI thread. Only a small copy of the meter data
// is taken under the simulation lock. Rendering never holds that lock.
static std::unique_ptr<App> monitor;
static ULONG_PTR monitorToken=0;
void closeMonitor(){
    if(monitor && monitor->win && IsWindow(monitor->win))DestroyWindow(monitor->win);
    monitor.reset();
    if(monitorToken){GdiplusShutdown(monitorToken);monitorToken=0;}
}
void toggleMonitor(HWND owner,scene::Sim& sim,const fs::path& root,bool hidden){
    bool open=monitor && monitor->win && IsWindow(monitor->win);
    closeMonitor();
    if(open)return;
    GdiplusStartupInput input;
    if(GdiplusStartup(&monitorToken,&input,nullptr)!=Ok)return;
    monitor=std::make_unique<App>(root);
    monitor->workshop=&sim;
    monitor->muteTest=hidden;
    monitor->observe();
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"ModalForgeMonitor";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.style=CS_HREDRAW|CS_VREDRAW;
    RegisterClassW(&wc);
    const int width=std::clamp(GetSystemMetrics(SM_CXSCREEN)/2,825,1120);
    HWND h=CreateWindowW(wc.lpszClassName,L"ModalForge   /   Live workshop modes",WS_OVERLAPPEDWINDOW,
        std::max(0,GetSystemMetrics(SM_CXSCREEN)-width-20),40,width,width*H/W+34,owner,nullptr,wc.hInstance,monitor.get());
    if(!h){closeMonitor();throw std::runtime_error("Could not open monitor");}
    if(hidden){
        for(int j=0;j<int(sim.bodies.size());++j){
            monitor->choose(j);
            if(sim.bodies[j]->bank.tones.empty()){
                monitor->control(31);monitor->control(32);monitor->control(33);
                if(!monitor->ready() || monitor->audition || monitor->solo || monitor->bank.tones.front().hz<20000)
                    throw std::runtime_error("Ultrasonic inspector failed");
            }
            if(monitor->watch!=j || monitor->model!=sim.bodies[j]->modes)throw std::runtime_error("Live object choice failed");
        }
        int audible=0;
        while(audible<int(sim.bodies.size()) && sim.bodies[audible]->bank.tones.empty())++audible;
        if(audible==int(sim.bodies.size()))return;
        monitor->choose(audible);
        monitor->control(31);monitor->control(33);
        monitor->observe();
        {
            std::lock_guard guard(sim.mutex);
            if(sim.soloBody!=monitor->watch || sim.soloMode!=monitor->selected)
                throw std::runtime_error("Monitor solo failed");
        }
        Bitmap bmp(W,H,PixelFormat32bppARGB);
        Graphics g(&bmp);monitor->draw(g,W,H);
        monitor->control(33);
    }else ShowWindow(h,SW_SHOW);
}
#endif

int run(HINSTANCE instance,PWSTR args,int show){
    wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
    App app(fs::path(exe).parent_path().parent_path().parent_path());
    if(wstring(args)==L"--catalog-test")return app.catalogCheck();
    if(wstring(args)==L"--smoke")return app.smoke();
    if(wstring(args)==L"--demo"){
        try{return app.demo();}
        catch(const std::exception& e){std::ofstream(app.root/L"output/demo-error.txt")<<e.what();return 21;}
    }
    app.startPlate=wstring(args)==L"--plate";
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"ModalForge";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.style=CS_HREDRAW|CS_VREDRAW;
    RegisterClassW(&wc);int clientHeight=std::min({H,GetSystemMetrics(SM_CYSCREEN)-108,(GetSystemMetrics(SM_CXSCREEN)-70)*H/W});
    RECT r{0,0,clientHeight*W/H,clientHeight};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    HWND h=CreateWindowW(wc.lpszClassName,L"ModalForge   /   FEM impact synthesis",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,&app);
    if(!h)return 1;
    ShowWindow(h,show);
    MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return 0;
}
}
#ifndef WORKSHOP_VIEW
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 1;
    int code=ui::run(instance,args,show);
    Gdiplus::GdiplusShutdown(token);
    return code;
}
#endif
