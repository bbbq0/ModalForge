// Mixed, simply supported Kirchhoff plate on a uniform Q1 (bilinear)
// mesh. Eliminating the auxiliary Laplacian gives D K M^-1 K, with K
// and M the bilinear membrane stiffness and consistent area mass. On a
// rectangle two 1D finite-element eigenvectors form each 2D mode.
struct SlabMesh {
    static constexpr int nx=132,ny=162; // 10 mm elements on 1.32 x 1.62 m
    struct Axis {
        std::vector<float> phi;
        double lambda=0,mass=1;
        Axis(int k,int cells,double length){
            double theta=pi*k/cells,dx=length/cells;
            double weight=(2+std::cos(theta))/3;
            lambda=2*(1-std::cos(theta))/(dx*dx*weight);
            mass=.5*length*weight;
            phi.resize(cells+1);
            for(int i=1;i<cells;++i)phi[i]=float(std::sin(i*theta));
        }
        float at(float u)const{
            if(u<=0 || u>=1)return 0;
            float cell=u*float(phi.size()-1);
            int i=std::min(int(cell),int(phi.size())-2);
            return phi[i]+(cell-i)*(phi[i+1]-phi[i]);
        }
        // Fourier integral of the piecewise linear basis on [0,1].
        // Each interior hat contributes sinc^2(k h/2) times its phase.
        std::complex<double> radiation(int mode,double k)const{
            double cells=double(phi.size()-1),q=k/cells,t=pi*mode/cells;
            double sinc=std::abs(q)<1.e-8?1.:std::sin(.5*q)/(.5*q);
            double d=2*(std::cos(q)-std::cos(t));
            std::complex<double> sum{};
            if(std::abs(d)<1.e-8){
                for(int i=1;i<int(cells);++i)
                    sum+=double(phi[i])*std::polar(1.,q*(i-.5*cells));
            }else{
                auto z=std::polar(1.,.5*k);
                sum=(std::conj(z)-(mode%2?-z:z))*(std::sin(t)/d);
            }
            return sum*(sinc*sinc/cells);
        }
    };
    std::vector<Axis> x,y;
    SlabMesh(double w,double h,int mx,int my){
        for(int i=1;i<=mx;i++)x.emplace_back(i,nx,w);
        for(int i=1;i<=my;i++)y.emplace_back(i,ny,h);
    }
    float shape(int m,int n,float u,float v)const{
        return x[m-1].at(u)*y[n-1].at(v);
    }
};
