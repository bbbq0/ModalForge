#include "audio.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <chrono>
using namespace mf;
static double number(std::string s,double low,double high){
    size_t pos=0; double x=std::stod(s,&pos);
    if(pos!=s.size() || !(low<=x && x<=high)) throw std::runtime_error("Out of range: "+s);
    return x;
}
int main(int argc,char** argv) try {
    if(argc<2 || std::string(argv[1])=="--help"){
        std::cout<<"modal-cli input.obj|input.shell [--wav sound.wav] [--csv modes.csv]\n"
          "  --material Aluminum|Steel|Brass|Glass|Wood|Polymer|Ceramic|Bronze\n"
          "  --plate-basis (linear bending analysis for a flat plate)\n"
          "  --length metres (default OBJ units in metres) --grid 4..64 --modes 1..96\n"
          "  --hit X Y Z (0..1) --direction X Y Z (defaults to inward grid normal)\n"
          "  --low-hz 0..20 (default 5) --softness ms --loss multiplier --gain multiplier --seconds duration\n"
          "  --young Pa --density kg/m3 --poisson ratio --alpha per_second --beta seconds\n"
          "Set preset before overrides. Without outputs, print mode summary only.\n";
        return argc<2?1:0;
    }
    fs::path file=argv[1],wav,csv;
    Controls cfg; cfg.length=0;
    bool plate=false;
    int grid=16,count=40; double seconds=4;
    V location(.93,.17,1),dir=V::Zero();
    for(int i=2;i<argc;++i){
        std::string opt=argv[i];
        auto arg=[&]()->std::string{if(++i>=argc) throw std::runtime_error("Missing value for "+opt);return argv[i];};
        auto num=[&](double a,double b){return number(arg(),a,b);};
        auto integer=[&](int a,int b){double x=num(a,b);if(x!=int(x))throw std::runtime_error("Expected integer.");return int(x);};
        if(opt=="--plate-basis")plate=true;
        else if(opt=="--wav") wav=arg();
        else if(opt=="--csv") csv=arg();
        else if(opt=="--material"){
            auto v=arg();
            auto lower=[](std::string s){for(char& c:s)c=char(std::tolower((unsigned char)c));return s;};
            auto it=std::find_if(std::begin(presets),std::end(presets),[&](auto m){return lower(v)==lower(m.name);});
            if(it==std::end(presets))throw std::runtime_error("Unknown material.");
            cfg.mat=*it;
        } else if(opt=="--grid") grid=integer(4,64);
        else if(opt=="--modes") count=integer(1,maxModes);
        else if(opt=="--length") cfg.length=num(.001,100);
        else if(opt=="--low-hz") cfg.lowHz=num(0,20);
        else if(opt=="--loss") cfg.loss=num(.01,100);
        else if(opt=="--gain") cfg.gain=num(.001,20);
        else if(opt=="--softness") cfg.softness=num(0,5);
        else if(opt=="--seconds") seconds=num(.05,120);
        else if(opt=="--young") cfg.mat.young=num(1e4,2e12);
        else if(opt=="--density") cfg.mat.density=num(1,1e5);
        else if(opt=="--poisson") cfg.mat.poisson=num(-.94,.49);
        else if(opt=="--alpha") cfg.mat.alpha=num(0,1e5);
        else if(opt=="--beta") cfg.mat.beta=num(0,.1);
        else if(opt=="--hit"){for(int j=0;j<3;++j)location[j]=num(0,1);}
        else if(opt=="--direction"){
            for(int j=0;j<3;++j)dir[j]=num(-1e6,1e6);
            if(dir.norm()<1e-10)throw std::runtime_error("Zero direction.");
            dir.normalize();
        } else throw std::runtime_error("Unknown option "+opt);
    }
    auto check=[&](fs::path p,std::string ext){
        if(p.empty())return;
        auto suffix=p.extension().string();
        for(char& c:suffix)c=char(std::tolower((unsigned char)c));
        if(suffix!=ext || (fs::exists(p) && fs::equivalent(p,file)))throw std::runtime_error("Use a separate "+ext+" output file.");
    };
    check(wav,".wav");check(csv,".csv");
    auto start=std::chrono::steady_clock::now();
    bool shell=file.extension()==".shell";
    auto g=shell?shellGrid(file,grid):voxelize(file,grid);
    if(cfg.length==0) cfg.length=g.sourceLength;
    if(cfg.length<.001 || cfg.length>100) throw std::runtime_error("Set --length in metres (0.001 to 100).");
    auto m=(shell?solveShell:plate?solveGong:solve)(std::move(g),cfg.mat.poisson,count);
    auto b=tune(m,cfg);
    b.gong.reset(); // CLI audition is the linear eigenbasis.
    auto h=nearest(m.grid,location);
    if(dir.norm()>0) h.direction=dir;
    auto k=excite(m,b,h);
    std::cout<<"grid "<<m.grid.dims.transpose()<<" | elements "<<(shell?m.grid.faces.size():m.grid.cells.size())<<" | dof "<<m.phi.rows()
      <<" | rigid "<<m.rigid<<" | residual "<<m.maxResidual<<" | solve_s "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()
      <<"\nlength_m "<<cfg.length<<" | mass_kg "<<m.volume*std::pow(cfg.length,3)*cfg.mat.density
      <<" | audible "<<b.tones.size()<<" | hit_m "<<(h.point*cfg.length).transpose()<<" | direction "<<h.direction.transpose()<<"\n";
    std::ofstream f;
    if(!csv.empty()){
        f.open(csv); f<<"mode,natural_hz,damped_hz,decay_per_s,drive,left,right\n"<<std::setprecision(12);
    }
    for(int j=0;j<m.lambda.size();++j){
        double hz=std::sqrt(m.lambda[j]*cfg.mat.young/cfg.mat.density)/(2*pi*cfg.length);
        if(j<10)std::cout<<hz<<" ";
        if(csv.empty())continue;
        f<<j+1<<","<<hz;
        auto t=std::find_if(b.tones.begin(),b.tones.end(),[&](auto& x){return x.column==j;});
        if(t!=b.tones.end()) f<<","<<t->hz<<","<<t->decay<<","<<k[t-b.tones.begin()]<<","<<t->left<<","<<t->right;
        else f<<",,,,,";
        f<<"\n";
    }
    std::cout<<"Hz (natural)\n";
    if(!csv.empty()){f.close();if(!f)throw std::runtime_error("CSV write failed.");}
    if(!wav.empty())render(wav,b,k,seconds);
    return 0;
} catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<"\n";return 1;}
