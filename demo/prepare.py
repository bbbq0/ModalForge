"""Prepare a portrait-only build using the Workshop renderer and the real inspector."""
from pathlib import Path
import shutil
src=Path('src')
dst=Path('build/film')
dst.mkdir(exist_ok=True,parents=True)
shutil.copy('demo/capture.cpp',dst/'capture.cpp')
def read(p): return (src/p).read_text(encoding='utf-8-sig')
def put(p,x): (dst/p).write_text(x,encoding='utf-8')
put('renderer.hpp',read('renderer.hpp').replace('maxWidth=1280,maxHeight=720','maxWidth=1080,maxHeight=1920'))
s=read('renderer.cpp')
s=s[:s.index('    void save(')]+'''
    void capture(std::ofstream& out){
        if(!staging){
            D3D11_TEXTURE2D_DESC d{};image->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;
            d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.BindFlags=0;d.MiscFlags=0;
            ok(device->CreateTexture2D(&d,nullptr,&staging));
        }
        ctx->CopyResource(staging.Get(),image.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};ok(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped));
        for(unsigned i=0;i<height;++i)out.write(static_cast<char*>(mapped.pData)+mapped.RowPitch*i,4*width);
        ctx->Unmap(staging.Get(),0);
    }
''' + s[s.index('    void draw(const Snapshot&'):]
s=s[:s.index('        auto d=home-target;')]+'''        float aspect=outputWidth/float(outputHeight);
''' + s[s.index('        frame.viewport='):]
s=s.replace('        hud.paint(state,frame.camera,image.Get());','').replace('        if(!path.empty())save(path);','')
put('portrait-render.inc',s)
d=read('demo.inl').split('        prepare(L"plate.obj"')[0]+'        return 0;\n    }\n'
d=d.replace('build/mode-demo','build/film/modes').replace('output/mode-test.txt','build/film/fork.txt').replace('?6:0','?6:2').replace('Bitmap bmp(W,H','Bitmap bmp(W*2,H*2').replace('draw(g,W,H)','draw(g,W*2,H*2)').replace('output/mode-','build/film/mode-')
put('demo.inl',d)
put('studio-fork.cpp',read('studio.cpp').replace('output/demo-error.txt','build/film/mode-error.txt'))
