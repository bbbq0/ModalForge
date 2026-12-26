#include "audio.hpp"
#include <algorithm>
#include <fstream>
#if defined(_M_X64) || defined(__SSE2__)
#include <xmmintrin.h>
#define MF_LANES
#endif

namespace mf {
// Interpolation on the struck boundary face is the trace of the brick shape functions.
V sample(const Modes& m,int col,const Hit& h){
    auto& n=m.grid.faces[h.face].nodes;
    double u=h.u,v=h.v;
    auto at=[&](int i){return m.phi.col(col).segment<3>(3*n[i]);};
    return (1-v)*((1-u)*at(0)+u*at(1))+v*((1-u)*at(3)+u*at(2));
}

Bank tune(const Modes& m,const Controls& cfg){
    auto mat=cfg.mat;
    Bank b;
    Hit l=nearest(m.grid,{.04,.18,1}),r=nearest(m.grid,{.91,.95,.74});
    V dl=V(.31,.24,1).normalized(), dr=V(-.29,.57,1).normalized();
    double power=0;
    for(int j=0;j<m.lambda.size();++j){
        double w=std::sqrt(m.lambda[j]*mat.young/mat.density)/cfg.length;
        double a=.5*cfg.loss*(mat.alpha+mat.beta*w*w);
        if(a>=w) continue;
        double d=std::sqrt(w*w-a*a), f=d/(2*pi);
        if(f<cfg.lowHz || f>20000) continue;
        double radius=std::exp(-a/rate), x=sample(m,j,l).dot(dl), y=sample(m,j,r).dot(dr);
        double filter=std::exp(-.5*std::pow(w*cfg.softness*.001,2));
        b.tones.push_back({j,f,a,radius*std::cos(d/rate),radius*std::sin(d/rate),a/d,x,y,filter});
        power+=(x*x+y*y)*filter*filter;
    }
    // Global listening gain for the bank, shared by all hits. No per-strike normalization.
    if(power>0) b.scale=.32*cfg.gain*std::sqrt(m.volume/power);
    if(m.gong){
        b.gong=m.gong;b.length=cfg.length;
        double massUnit=mat.density*std::pow(cfg.length,3);
        b.motionScale=b.scale*std::sqrt(massUnit/m.volume);
        b.accel=mat.young/(mat.density*cfg.length*cfg.length);
    }
    return b;
}
Kick excite(const Modes& m,const Bank& b,const Hit& h,double strength){
    Kick k{};
    for(size_t i=0;i<b.tones.size();++i){
        auto& t=b.tones[i];
        k[i]=strength*b.scale*t.filter*sample(m,t.column,h).dot(h.direction);
    }
    return k;
}
void Synth::add(const Kick& k){
    // Keep the mechanical impulse exact. Fade in only the new radiating
    // component, leaving a previously ringing oscillator undisturbed.
    if(std::none_of(k.begin(),k.end(),[](double v){return v!=0;}))return;
    if(!attack){attackX.fill(0);attackY.fill(0);}
    rise=bank.gong?168:64;
    attack=rise;
    for(size_t i=0;i<bank.tones.size();++i){re[i]+=k[i];attackX[i]+=k[i];}
}
Kick Synth::envelope()const{
    Kick result{};
    for(size_t i=0;i<bank.tones.size();++i)result[i]=std::hypot(re[i],im[i]);
    return result;
}
void Synth::feedback(Kick& x,Kick& y,int count,double scale)const{
    for(int i=0;i<count && i<int(bank.tones.size());i++){
        x[i]=re[i]*scale;
        y[i]=im[i]*scale;
    }
}
// Symmetric split: exact linear propagation for two samples on each side
// of the nonlinear membrane impulse. q is in metres per normalized shape.
void Synth::stretch(){
    constexpr int N=Gong::order;
    alignas(16) double q[N]{},grad[N]{},v[N];
    double q2=0;
    for(size_t i=0;i<bank.tones.size();++i){
        auto& t=bank.tones[i];if(t.column>=N)break;
        double z=im[i]/(2*pi*t.hz*bank.motionScale);
        q[t.column]=z;q2+=z*z;
    }
    if(q2<1.e-26)return;
    // Mixed strains also include a linear term. The linear oscillator already accounts for its square.
    for(int r=0;r<Gong::rank+bank.gong->mixed;++r){
        auto& K=bank.gong->K[r];
        double product=0;
        for(int j=0;j<N;j++){
#ifdef MF_LANES
            __m128d a=_mm_setzero_pd(),b=a;
            for(int k=0;k<N;k+=4){
                a=_mm_add_pd(a,_mm_mul_pd(_mm_load_pd(q+k),_mm_load_pd(K[j]+k)));
                b=_mm_add_pd(b,_mm_mul_pd(_mm_load_pd(q+k+2),_mm_load_pd(K[j]+k+2)));
            }
            a=_mm_add_pd(a,b);
            v[j]=_mm_cvtsd_f64(a)+_mm_cvtsd_f64(_mm_unpackhi_pd(a,a));
#else
            v[j]=0;for(int k=0;k<N;k++)v[j]+=K[j][k]*q[k];
#endif
            product+=q[j]*v[j];
        }
        if(r>=Gong::rank){
            int i=r-Gong::rank;
            double w=bank.length*bank.gong->linear[i];
            grad[i]+=.5*w*product;
            product+=w*q[i];
        }
        for(int j=0;j<N;j++)grad[j]+=product*v[j];
    }
    double dt=4./rate;
    double scale=2*dt*bank.accel;
    // Protect the explicit step only for extreme repeated overdriving.
    double norm=0;for(auto f:grad)norm+=f*f;
    if(norm>0)scale=std::min(scale,.12*std::sqrt(q2/norm)/dt);
    for(size_t i=0;i<bank.tones.size();++i){
        int j=bank.tones[i].column;if(j>=N)break;
        re[i]-=bank.motionScale*scale*grad[j];
    }
}
void Synth::block(int16_t* out,int frames,int solo,const Kick* loss,const Forces* forces,Pressure* pressure){
    if(pressure && frames!=200)throw std::logic_error("Pressure block needs 200 samples");
    if(forces && !forces->empty() && frames!=200)throw std::logic_error("Contact block must span one physics tick");
    // With a pressure destination the spatializer handles the final PCM conversion.
    if(pressure)std::fill_n(out,frames*2,int16_t{});
    if(trace)std::fill_n(trace,frames/8,Probe{});
    if(pressure && (!forces || forces->empty())){
        bool vibrating=false;
        for(size_t i=0;i<bank.tones.size();++i)if(re[i]!=0 || im[i]!=0){vibrating=true;break;}
        if(!vibrating){
            for(auto& row:pressure->signal)std::fill_n(row,8,0.f);
            for(size_t i=0;i<bank.tones.size();++i)for(int k=0;k<8;++k){
                pressure->x[i][k]+=frames*pressure->dx[i][k];
                pressure->y[i][k]+=frames*pressure->dy[i][k];
            }
            return;
        }
    }
    // Passive amplitude decay from the support over this block, in inverse seconds.
    Kick cosine{},sine{};
    for(size_t i=0;i<bank.tones.size();++i){
        double r=loss?std::exp(-std::max(0.,(*loss)[i])/rate):1.;
        cosine[i]=bank.tones[i].c*r;sine[i]=bank.tones[i].s*r;
    }
    auto pcm=[](double x){return int16_t(std::lround(32760*std::tanh(x)));};
    for(int frame=0;frame<frames;++frame){
        if(forces && !forces->empty()){
            double t=(frame+.5)/frames;
            for(const auto& drive:*forces){
                double v=drive.dv[frame];
                for(size_t i=0;i<bank.tones.size();++i)
                    re[i]+=v*((1-t)*drive.begin[i]+t*drive.end[i]);
            }
        }
        if(bank.gong){
            if(nonlinear && phase==2)stretch();
            phase=(phase+1)%4;
            if(trace && frame%8==0)for(auto& t:bank.tones){
                if(t.column>=Gong::order)break;
                trace[frame/8][t.column]=im[&t-bank.tones.data()]/(2*pi*t.hz*bank.motionScale);
            }
        }
        double l=0,r=0;
        double tail=double(attack)/rise;
        tail*=tail*(3-2*tail);
#ifdef MF_LANES
        __m128 p0=_mm_setzero_ps(),p1=p0;
#else
        if(pressure)std::fill_n(pressure->signal[frame],8,0.f);
#endif
        for(size_t i=0;i<bank.tones.size();++i){
            auto& t=bank.tones[i];
            double x=re[i],y=im[i];
            // Exact damped velocity following an initial velocity impulse.
            double vx=x,vy=y;
            if(attack){
                double ax=attackX[i],ay=attackY[i];
                vx-=tail*ax;vy-=tail*ay;
                attackX[i]=cosine[i]*ax-sine[i]*ay;
                attackY[i]=sine[i]*ax+cosine[i]*ay;
            }
            double vel=vx-vy*t.ratio;
            if(pressure){
#ifdef MF_LANES
                for(int k=0;k<8;k+=4){
                    auto x0=pressure->x[i]+k,y0=pressure->y[i]+k;
                    _mm_store_ps(x0,_mm_add_ps(_mm_load_ps(x0),_mm_load_ps(pressure->dx[i]+k)));
                    _mm_store_ps(y0,_mm_add_ps(_mm_load_ps(y0),_mm_load_ps(pressure->dy[i]+k)));
                }
#else
                for(int k=0;k<8;++k){
                    pressure->x[i][k]+=pressure->dx[i][k];pressure->y[i][k]+=pressure->dy[i][k];
                }
#endif
            }
            if(solo<0 || solo==int(i)){
                if(!pressure){l+=vel*t.left; r+=vel*t.right;}
                if(pressure){
                    float a=float(vel),b=float(vy+vx*t.ratio);
#ifdef MF_LANES
                    auto accumulate=[&](int k,__m128 sum){
                        return _mm_add_ps(sum,_mm_add_ps(_mm_mul_ps(_mm_set1_ps(a),_mm_load_ps(pressure->x[i]+k)),
                            _mm_mul_ps(_mm_set1_ps(b),_mm_load_ps(pressure->y[i]+k))));
                    };
                    p0=accumulate(0,p0);p1=accumulate(4,p1);
#else
                    for(int k=0;k<8;++k)pressure->signal[frame][k]+=a*pressure->x[i][k]+b*pressure->y[i][k];
#endif
                }
            }
            re[i]=cosine[i]*x-sine[i]*y; im[i]=sine[i]*x+cosine[i]*y;
        }
#ifdef MF_LANES
        if(pressure){_mm_store_ps(pressure->signal[frame],p0);_mm_store_ps(pressure->signal[frame]+4,p1);}
#endif
        if(attack)--attack;
        if(!pressure){*out++=pcm(l); *out++=pcm(r);}
    }
    for(size_t i=0;i<bank.tones.size();++i)
        if(std::abs(re[i])+std::abs(im[i])<1e-18) re[i]=im[i]=0.;
}
void render(const fs::path& file,const Bank& b,const Kick& k,double seconds){
    if(b.tones.empty()) throw std::runtime_error("No audible modes. Change length, material or mode count.");
    if(!(seconds>=.05 && seconds<=120)) throw std::runtime_error("Duration must be 0.05 to 120 seconds.");
    int frames=int(std::round(seconds*rate)),bytes=frames*4;
    std::ofstream out(file,std::ios::binary);
    if(!out) throw std::runtime_error("Cannot create WAV output.");
    auto u16=[&](unsigned n){out.put(char(n));out.put(char(n>>8));};
    auto u32=[&](unsigned n){u16(n);u16(n>>16);};
    out<<"RIFF";u32(36+bytes);out<<"WAVEfmt ";u32(16);u16(1);u16(2);
    u32(rate);u32(rate*4);u16(4);u16(16);out<<"data";u32(bytes);
    Synth synth(b); synth.add(k);
    int16_t pcm[1024];
    while(frames){
        int n=std::min(512,frames);
        synth.block(pcm,n);
        for(int j=0;j<n;++j){
            double fade=std::min(1.,(frames-j-1)/480.);
            for(int c=0;c<2;++c) u16(uint16_t(int16_t(std::round(fade*pcm[2*j+c]))));
        }
        frames-=n;
    }
    out.close();
    if(!out) throw std::runtime_error("WAV output failed.");
}
}
