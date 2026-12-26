// Simply supported equivalent timber panel. The finishes load and damp
// the panel. Contact is still solved against the rigid workbench.
struct Soundboard {
    static constexpr double width=2.64,depth=1.62,h=.045,mu=39,nu=.30;
    static constexpr double rigidity=10.e9*h*h*h/(12*(1-nu*nu));
    struct Mode {
        int m,n;
        double omega,c,s,x=0,y=0;
        std::array<float,frames> rub{};
    };
    std::vector<Mode> modes;
    std::array<Path,paths> route;
    Pressure field;
    bool running=false;
    Soundboard(){
        for(int m=1;m<=6;++m)for(int n=1;n<=4;++n){
            double w=pi*pi*std::sqrt(rigidity/mu)*(m*m/(width*width)+n*n/(depth*depth));
            if(w>2*pi*345)continue;
            double loss=std::exp(-(10+.012*w)/rate);
            modes.push_back({m,n,w,loss*cos(w/rate),loss*sin(w/rate)});
        }
    }
    void strike(B p,double impulse,bool hide){
        for(auto& t:modes){
            double phi=sin(t.m*pi*(.5+p.x()/width))*sin(t.n*pi*(.5+p.y()/depth));
            double blur=(hide?.0012:.00029)*t.omega;
            t.x-=4*impulse*phi*std::exp(-.5*blur*blur)/(width*depth*mu);
        }
    }
    // Tangential asperities excite the timber through the surface layer.
    // The diffuse component is incoherent with the resolved rolling force.
    void rub(B point,const float* excitation){
        for(auto& t:modes){
            double shape=sin(t.m*pi*(.5+point.x()/width))*sin(t.n*pi*(.5+point.y()/depth));
            float factor=float(4*shape/(width*depth*mu*rate));
            for(int i=0;i<frames;i++)t.rub[i]+=factor*excitation[i];
        }
    }
    // Separable Fourier transform of the panel's sine shapes.
    static std::complex<double> integral(int n,double k){
        double f=n*pi;
        if(std::abs(std::abs(k)-f)<1.e-6)k=std::copysign(f+1.e-6,k);
        auto z=std::polar(1.,k*.5);
        return f*(std::conj(z)-(n%2?-1.:1.)*z)/(f*f-k*k);
    }
    void mix(const Manikin& bank,const Listener& head,const Room& room,bool audible,bool change,
             float* out,float* send){
        if(!audible && !running)return;
        if(change || !audible)for(auto& p:route)p=Path{};
        if(!audible){
            for(auto& t:modes)t.x=t.y=0;
            running=false;return;
        }
        int count=room.reflections?paths:1;
        Ray rays[paths];
        for(int j=0;j<count;++j)rays[j]=traceRay(B(0,0,0),head,room,j);
        for(auto& row:field.signal)std::fill_n(row,8,0.f);
        for(auto& t:modes){
            if(std::abs(t.x)+std::abs(t.y)<1.e-12 && std::none_of(t.rub.begin(),t.rub.end(),[](float a){return a!=0;})){t.x=t.y=0;continue;}
            float a[8]{},b[8]{};
            for(int j=0;j<count;++j){
                auto r=rays[j].departing;
                double k=t.omega/air;
                auto z=integral(t.m,k*r.x()*width)*integral(t.n,k*r.y()*depth);
                // Relative listening calibration shared across hits.
                z*=.040*t.omega*(.25+.75*std::abs(r.z()));
                a[j]=float(-z.imag());b[j]=float(-z.real());
            }
            int cursor=0;
            for(auto& row:field.signal){
                t.x+=t.rub[cursor];t.rub[cursor++]=0;
                float x=float(t.x),y=float(t.y);
                for(int j=0;j<8;++j)row[j]+=a[j]*x+b[j]*y;
                double next=t.c*t.x-t.s*t.y;
                t.y=t.s*t.x+t.c*t.y;t.x=next;
            }
        }
        for(int j=0;j<count;++j)route[j].run(bank,rays[j],field,j,head,out,send);
        running=true;
    }
};
