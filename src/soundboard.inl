#include "slab.inl"
// Simply supported equivalent timber panel. The finishes load and damp
// the panel. Contact is still solved against the rigid workbench.
struct Soundboard {
    static constexpr double depth=1.62;
    double width=2.64,mu=39,sensitivity=.040;
    B center{0,0,0};
    enum class Layer { Panel, Stone, Leather, Timber };
    bool detail=false;
    int quietFrames=0;
    struct Mode {
        int m,n;
        double omega,c,s,x=0,y=0;
        std::array<float,frames> drive{};
    };
    std::vector<Mode> modes;
    std::unique_ptr<SlabMesh> mesh;
    double shape(const Mode& t,B local)const{
        double u=.5+local.x()/width,v=.5+local.y()/depth;
        if(mesh)return mesh->shape(t.m,t.n,float(u),float(v));
        return sin(t.m*pi*u)*sin(t.n*pi*v);
    }
    double invMass(const Mode& t)const{
        if(mesh)return 1/(mu*mesh->x[t.m-1].mass*mesh->y[t.n-1].mass);
        return 4/(width*depth*mu);
    }
    std::array<Path,paths> route;
    Pressure field;
    bool running=false;
    explicit Soundboard(Layer layer=Layer::Panel){
        // The common low panel carries the thump. A short glass contact also
        // drives flexural waves above its cutoff in the struck facing.
        detail=layer!=Layer::Panel;
        bool stone=layer==Layer::Stone,hide=layer==Layer::Leather;
        if(stone || hide){width=1.32;center.setX(stone?-.66f:.66f);}
        // Relative pickup sensitivity for the local wave and the shared panel.
        if(detail)sensitivity=stone?.080:hide?.024:.040;
        double h=stone?.035:.045,nu=stone?.24:.30,E=stone?65e9:10e9;
        if(stone)mu=2700*h;
        double rigidity=E*h*h*h/(12*(1-nu*nu));
        double bend=pi*pi*std::sqrt(rigidity/mu);
        double limit=2*pi*(detail?(hide?3600.:6500.):345.);
        int mx=detail?int(width*std::sqrt(limit/bend)):6;
        int my=detail?int(depth*std::sqrt(limit/bend)):4;
        if(stone)mesh=std::make_unique<SlabMesh>(width,depth,mx,my);
        for(int m=1;m<=mx;++m)
        for(int n=1;n<=my;++n){
            double w=mesh?std::sqrt(rigidity/mu)*(mesh->x[m-1].lambda+mesh->y[n-1].lambda)
                         :bend*(m*m/(width*width)+n*n/(depth*depth));
            if(w>limit || (detail && w<=2*pi*345))continue;
            double decay=detail?(hide?175+.055*w:62+.021*w):10+.012*w;
            double loss=std::exp(-decay/rate);
            modes.push_back({m,n,w,loss*cos(w/rate),loss*sin(w/rate)});
        }
    }
    void clear(){
        for(auto& t:modes){t.x=t.y=0;t.drive.fill(0);}
        if(running)for(auto& path:route)path=Path{};
        quietFrames=0;running=false;
    }
    void strike(B p,double impulse,bool hide,double duration=0){
        running=true;quietFrames=0;p-=center;
        // Spread the impulse in time to avoid a discontinuity in velocity.
        int n=hide?184:68;
        float pulse[frames];
        if(detail){
            // Sample the same Hertz-scale force envelope as the glass.
            // Renormalize the discrete pulse to exactly the shared impulse.
            double sigma=std::clamp(.21*duration*rate,1.,frames/10.);
            n=int(std::ceil(10*sigma));
            double sum=0;
            for(int i=0;i<n;++i){
                double t=(i+.5-.5*n)/sigma;
                pulse[i]=float(std::exp(-.5*t*t));sum+=pulse[i];
            }
            for(int i=0;i<n;++i)pulse[i]/=float(sum);
        }else for(int i=0;i<n;i++)pulse[i]=float((1-std::cos((i+.5)*2*pi/n))/n);
        for(auto& t:modes){
            float change=float(-impulse*shape(t,p)*invMass(t));
            for(int i=0;i<n;i++)t.drive[i]+=change*pulse[i];
        }
    }
    // Local bending due to sliding. The short, high-frequency part of a
    // polished contact radiates separately at the moving body (Rub).
    void rub(B point,const float* excitation){
        if(detail){
            point-=center;
            if(std::abs(point.x())>=.5*width)return;
            running=true;quietFrames=0;
        }
        for(auto& t:modes){
            if(detail && t.omega>2*pi*1500)continue;
            float factor=float(invMass(t)*shape(t,point)/rate);
            for(int i=0;i<frames;i++)t.drive[i]+=factor*excitation[i];
        }
    }
    // Normal rolling excitation. Follow the contact between successive
    // Bullet poses, rather than stepping between nodes or applying fresh hits.
    void rolling(B from,B to,const float* force){
        if(!mesh)return;
        from-=center;to-=center;
        if(std::abs(from.x())>=.5*width && std::abs(to.x())>=.5*width)return;
        running=true;quietFrames=0;
        for(auto& t:modes){
            float factor=float(invMass(t)/rate);
            float a=float(shape(t,from))*factor,b=float(shape(t,to))*factor;
            float delta=(b-a)/frames;
            for(int i=0;i<frames;++i)t.drive[i]+=(a+(i+.5f)*delta)*force[i];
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
        if(!running && (detail || !audible))return;
        if(!audible){clear();return;}
        if(change)for(auto& p:route)p=Path{};
        bool active=false;
        int count=room.reflections?paths:1;
        Ray rays[paths];
        for(int j=0;j<count;++j)rays[j]=traceRay(center,head,room,j);
        for(auto& row:field.signal)std::fill_n(row,8,0.f);
        for(auto& t:modes){
            if(std::abs(t.x)+std::abs(t.y)<1.e-12 && std::none_of(t.drive.begin(),t.drive.end(),[](float a){return a!=0;})){t.x=t.y=0;continue;}
            active=true;
            float a[8]{},b[8]{};
            for(int j=0;j<count;++j){
                auto r=rays[j].departing;
                double k=t.omega/air;
                double kx=k*r.x()*width,ky=k*r.y()*depth;
                auto z=mesh?mesh->x[t.m-1].radiation(t.m,kx)*mesh->y[t.n-1].radiation(t.n,ky)
                           :integral(t.m,kx)*integral(t.n,ky);
                // Relative listening calibration shared across hits.
                z*=sensitivity*t.omega*(.25+.75*std::abs(r.z()));
                a[j]=float(-z.imag());b[j]=float(-z.real());
            }
            int cursor=0;
            for(auto& row:field.signal){
                t.x+=t.drive[cursor];t.drive[cursor++]=0;
                float x=float(t.x),y=float(t.y);
                for(int j=0;j<8;++j)row[j]+=a[j]*x+b[j]*y;
                double next=t.c*t.x-t.s*t.y;
                t.y=t.s*t.x+t.c*t.y;t.x=next;
            }
        }
        for(int j=0;j<count;++j)route[j].run(bank,rays[j],field,j,head,out,send);
        running=true;
        if(detail){
            // Leave time for delayed image paths and both ear filters to drain.
            quietFrames=active?0:quietFrames+frames;
            if(quietFrames>Path::capacity+taps)clear();
        }
    }
};
