#pragma once
#include "model.hpp"
#include <cstdint>

namespace mf {
struct Controls {
    Material mat=presets[0];
    double length=.48, loss=1., softness=.045, gain=1.,lowHz=5.;
};
struct Tone {
    int column;
    double hz, decay, c, s, ratio, left, right, filter;
};
struct Bank {
    std::vector<Tone> tones;
    double scale=1;
    std::shared_ptr<Gong> gong;
    double length=1,motionScale=1,accel=0;
};
using Kick=std::array<double,maxModes>;
V sample(const Modes&,int,const Hit&);
Bank tune(const Modes&,const Controls&);
Kick excite(const Modes&,const Bank&,const Hit&,double strength=1.);
// Per-sample increments of normal velocity, projected onto a moving FEM patch.
struct MovingForce {
    Kick begin{},end{};
    std::array<float,200> dv{};
};
using Forces=std::vector<MovingForce>;
// Real and quadrature coefficients for the listener and six image sources.
// Eighth lane pads the path bank for four-wide SIMD.
struct alignas(16) Pressure {
    alignas(16) float x[maxModes][8]{},y[maxModes][8]{},dx[maxModes][8]{},dy[maxModes][8]{};
    alignas(16) float signal[200][8]{};
};
class Synth {
    Bank bank;
    Kick re{}, im{}, attackX{}, attackY{};
    int attack=0, rise=1;
    int phase=0;
    void stretch();
public:
    explicit Synth(const Bank& b):bank(b){}
    bool nonlinear=true;
    using Probe=std::array<double,Gong::order>;
    Probe* trace=nullptr; // optional displacement probes, every eighth sample
    void add(const Kick& k);
    void feedback(Kick& x,Kick& y,int count,double scale)const;
    void clear(){attack=phase=0;re.fill(0);im.fill(0);}
    Kick envelope()const;
    void block(int16_t* out,int frames,int solo=-1,const Kick* loss=nullptr,const Forces* forces=nullptr,Pressure* pressure=nullptr);
};
void render(const fs::path&, const Bank&, const Kick&, double seconds);
}
