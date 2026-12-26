#pragma once
#include "scene.hpp"
#include <windows.h>
namespace scene {
struct Renderer {
    struct Impl;
    std::unique_ptr<Impl> impl;
    Renderer(HWND,const fs::path& root,const Sim&,bool warp,bool nvidia);
    ~Renderer();
    void draw(const Snapshot&,const fs::path& image={});
    static constexpr int maxWidth=1280,maxHeight=720;
    SIZE surfaceSize()const;
    SIZE renderSize()const;
    B eye()const;
    B ray(float u,float v)const;
};
}
