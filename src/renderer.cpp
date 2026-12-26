#include "renderer.hpp"
#include <d3d11.h>
#include <d2d1.h>
#include <dwrite.h>
#include <d3dcompiler.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include <wincodec.h>
#include <iostream>
#include <algorithm>
namespace scene {
using Microsoft::WRL::ComPtr;
using namespace DirectX;
using F=XMFLOAT3;
using M=XMFLOAT4X4;
using C=XMFLOAT4;
static void ok(HRESULT hr){
    if(FAILED(hr))throw std::runtime_error("Direct3D or WIC error "+std::to_string(unsigned(hr)));
}
// Projectors share an atlas. Room fixtures live in the same coordinate
// system as their geometry, including when a wall moves or changes.
constexpr UINT atlasSize=3072;
struct Light { M vp; C origin,energy,tile; };
struct Frame {
    M camera,depthVP,model[19],inverseCamera;
    C body[17],eyeTime,finish,pass,viewport;
    Light lights[16];
};
struct Vertex{F p,n,local,half;XMFLOAT2 key;};
static F ft(B p){return {p.x(),p.y(),p.z()};}
static constexpr float fov=.824f;
#include "rim_display.inl"
struct Renderer::Impl{
    UINT width=maxWidth,height=maxHeight; // scene resolution
    UINT outputWidth=maxWidth,outputHeight=maxHeight; // native HUD and swap chain
    float tanY=std::tan(.5f*fov);
    HWND hwnd=nullptr;
    RimDisplay hud;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11Texture2D> image,msaa,staging,zbuf,shadow,viewZ;
    ComPtr<ID3D11RenderTargetView> rtv,outputView;
    ComPtr<ID3D11Texture2D> sceneImage;
    ComPtr<ID3D11ShaderResourceView> sceneView;
    ComPtr<ID3D11VertexShader> scaleVS;
    ComPtr<ID3D11PixelShader> scalePS;
    ComPtr<ID3D11SamplerState> linear;
    ComPtr<ID3D11DepthStencilView> depth,atlasDepth,viewDepth;
    ComPtr<ID3D11ShaderResourceView> srv,viewSrv;
    enum class Source{Overhead,Lantern,Glass,Fire,Wick};
    struct Fixture {Source type; B position; int room;};
    std::vector<Fixture> fixtures;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11Buffer> vertices,cb;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11VertexShader> vs,svs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<IWICImagingFactory> factory;
    UINT count=0,stage[7]{};
    B home{0,0,0};
    bool table=false;
    B eye,target;
    Frame frame{};
    void setup(HWND window,bool warp,bool nvidia){
        ComPtr<IDXGIFactory1> dx;ok(CreateDXGIFactory1(IID_PPV_ARGS(&dx)));
        ComPtr<IDXGIAdapter1> pick;
        int best=-1;
        for(UINT j=0;!warp;++j){
            ComPtr<IDXGIAdapter1> item;
            if(dx->EnumAdapters1(j,&item)==DXGI_ERROR_NOT_FOUND)break;
            DXGI_ADAPTER_DESC1 d{};ok(item->GetDesc1(&d));
            if((d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE) || (nvidia && d.VendorId!=0x10de))continue;
            int score=(d.VendorId==0x10de?10000:0)+(wcsstr(d.Description,L"RTX 3080")?20000:0)+int(d.DedicatedVideoMemory>>24);
            if(score>best){best=score;pick=item;}
        }
        if(nvidia && !pick)throw std::runtime_error("Requested NVIDIA adapter not present.");
        D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        auto create=[&](){return D3D11CreateDevice(pick.Get(),pick?D3D_DRIVER_TYPE_UNKNOWN:D3D_DRIVER_TYPE_WARP,
            nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,&level,1,D3D11_SDK_VERSION,&device,nullptr,&ctx);};
        HRESULT hr=create();
        if(FAILED(hr) && !nvidia){pick.Reset();hr=create();}
        ok(hr);
        if(pick){
            DXGI_ADAPTER_DESC1 d{};pick->GetDesc1(&d);
            std::wcout<<L"D3D11 adapter: "<<d.Description<<L"\n";
        }else std::cout<<"D3D11 WARP software rendering\n";
        if(window){
            hwnd=window;
            RECT rect{};GetClientRect(hwnd,&rect);
            outputWidth=std::max(1L,rect.right);outputHeight=std::max(1L,rect.bottom);
            ComPtr<IDXGIDevice1> queue;
            if(SUCCEEDED(device.As(&queue)))queue->SetMaximumFrameLatency(1);
            DXGI_SWAP_CHAIN_DESC d{};d.BufferDesc.Width=outputWidth;d.BufferDesc.Height=outputHeight;
            d.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
            d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.BufferCount=2;d.OutputWindow=window;d.Windowed=TRUE;
            d.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
            ok(dx->CreateSwapChain(device.Get(),&d,&swap));
            ok(swap->GetBuffer(0,IID_PPV_ARGS(&image)));
        }
        targets();
    }
    void resize(){
        if(!hwnd)return;
        RECT rect{};GetClientRect(hwnd,&rect);
        if(rect.right<=0 || rect.bottom<=0 || (outputWidth==UINT(rect.right) && outputHeight==UINT(rect.bottom)))return;
        // Direct2D and D3D both retain references to the old swap-chain buffer.
        hud=RimDisplay{};
        ctx->ClearState();
        rtv.Reset();outputView.Reset();sceneImage.Reset();sceneView.Reset();image.Reset();msaa.Reset();staging.Reset();factory.Reset();
        depth.Reset();zbuf.Reset();viewDepth.Reset();viewSrv.Reset();viewZ.Reset();
        ctx->Flush();
        outputWidth=UINT(rect.right);outputHeight=UINT(rect.bottom);
        ok(swap->ResizeBuffers(0,outputWidth,outputHeight,DXGI_FORMAT_UNKNOWN,0));
        ok(swap->GetBuffer(0,IID_PPV_ARGS(&image)));
        targets();
    }
    void targets(){
        // Fit the 3D passes inside HD without changing the monitor's video mode.
        double factor=std::min({1.,double(maxWidth)/outputWidth,double(maxHeight)/outputHeight});
        width=std::max(1u,UINT(std::lround(outputWidth*factor)));
        height=std::max(1u,UINT(std::lround(outputHeight*factor)));
        D3D11_TEXTURE2D_DESC d{};d.Width=width;d.Height=height;d.MipLevels=1;d.ArraySize=1;
        d.SampleDesc.Count=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.BindFlags=D3D11_BIND_RENDER_TARGET;
        if(!image)ok(device->CreateTexture2D(&d,nullptr,&image));
        if(width!=outputWidth || height!=outputHeight){
            d.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
            ok(device->CreateTexture2D(&d,nullptr,&sceneImage));
            ok(device->CreateShaderResourceView(sceneImage.Get(),nullptr,&sceneView));
            ok(device->CreateRenderTargetView(image.Get(),nullptr,&outputView));
            d.BindFlags=D3D11_BIND_RENDER_TARGET;
        }
        UINT levels=0,zlevels=0;
        device->CheckMultisampleQualityLevels(d.Format,4,&levels);
        device->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT,4,&zlevels);
        if(levels && zlevels){
            d.SampleDesc.Count=4;
            ok(device->CreateTexture2D(&d,nullptr,&msaa));
        }
        ok(device->CreateRenderTargetView(msaa?msaa.Get():sceneImage?sceneImage.Get():image.Get(),nullptr,&rtv));
        d.Format=DXGI_FORMAT_D32_FLOAT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ok(device->CreateTexture2D(&d,nullptr,&zbuf));ok(device->CreateDepthStencilView(zbuf.Get(),nullptr,&depth));
        d.SampleDesc.Count=1;d.Width=d.Height=atlasSize;d.Format=DXGI_FORMAT_R32_TYPELESS;d.BindFlags|=D3D11_BIND_SHADER_RESOURCE;
        D3D11_DEPTH_STENCIL_VIEW_DESC dd{};dd.Format=DXGI_FORMAT_D32_FLOAT;dd.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};sd.Format=DXGI_FORMAT_R32_FLOAT;sd.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;sd.Texture2D.MipLevels=1;
        if(!shadow){
            ok(device->CreateTexture2D(&d,nullptr,&shadow));
            ok(device->CreateDepthStencilView(shadow.Get(),&dd,&atlasDepth));
            ok(device->CreateShaderResourceView(shadow.Get(),&sd,&srv));
        }
        d.Width=width;d.Height=height;
        ok(device->CreateTexture2D(&d,nullptr,&viewZ));
        ok(device->CreateDepthStencilView(viewZ.Get(),&dd,&viewDepth));
        ok(device->CreateShaderResourceView(viewZ.Get(),&sd,&viewSrv));
        if(sampler)return;
        D3D11_SAMPLER_DESC ss{};ss.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        ss.AddressU=ss.AddressV=ss.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;ss.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
        ok(device->CreateSamplerState(&ss,&sampler));
        ss.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;ss.ComparisonFunc=D3D11_COMPARISON_NEVER;
        ok(device->CreateSamplerState(&ss,&linear));
        D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;rd.MultisampleEnable=TRUE;
        ok(device->CreateRasterizerState(&rd,&raster));
    }
    void shaders(fs::path path){
        auto compile=[&](const char* entry,const char* profile){
            ComPtr<ID3DBlob> blob,error;
            auto hr=D3DCompileFromFile(path.c_str(),nullptr,nullptr,entry,profile,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&error);
            if(error)std::cerr<<static_cast<char*>(error->GetBufferPointer());
            ok(hr);return blob;
        };
        auto v=compile("mainVS","vs_5_0"),s=compile("depthVS","vs_5_0"),p=compile("mainPS","ps_5_0");
        ok(device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs));
        ok(device->CreateVertexShader(s->GetBufferPointer(),s->GetBufferSize(),nullptr,&svs));
        ok(device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps));
        auto upVS=compile("scaleVS","vs_5_0"),upPS=compile("scalePS","ps_5_0");
        ok(device->CreateVertexShader(upVS->GetBufferPointer(),upVS->GetBufferSize(),nullptr,&scaleVS));
        ok(device->CreatePixelShader(upPS->GetBufferPointer(),upPS->GetBufferSize(),nullptr,&scalePS));
        D3D11_INPUT_ELEMENT_DESC fields[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32B32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",1,DXGI_FORMAT_R32G32B32_FLOAT,0,36,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",2,DXGI_FORMAT_R32G32_FLOAT,0,48,D3D11_INPUT_PER_VERTEX_DATA,0}};
        ok(device->CreateInputLayout(fields,5,v->GetBufferPointer(),v->GetBufferSize(),&layout));
        D3D11_BUFFER_DESC bd{};bd.ByteWidth=sizeof(Frame);bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        ok(device->CreateBuffer(&bd,nullptr,&cb));
    }
    void mesh(const Sim& sim){
        std::vector<Vertex> verts;
        auto box=[&](B center,B half,int mat,int id=0){
            for(int a=0;a<3;++a)for(int sign:{-1,1}){
                B n(0,0,0);n[a]=float(sign);
                for(int k:{0,1,3,0,3,2}){
                    B u=n;u[(a+1)%3]=(k&1)?1.f:-1.f;u[(a+2)%3]=(k&2)?1.f:-1.f;
                    B q=u*half;
                    verts.push_back({ft(center+q),ft(n),ft(q),ft(half),{float(mat),float(id)}});
                }
            }
        };
        auto lathe=[&](B center,float radius,float inner,float h,int mat,int id=0){
            float b=std::min(.003f,h*.33f);
            struct Section{float x,z,n,m;};
            Section path[]={{inner+b,h,0,1},{radius-b,h,0,1},{radius,h-b,1,0},{radius,-h+b,1,0},
                {radius-b,-h,0,-1},{inner+b,-h,0,-1},{inner,-h+b,-1,0},{inner,h-b,-1,0},{inner+b,h,0,1}};
            int sides=radius<.04f?16:radius<.13f?32:80;
            for(int j=0;j<sides;++j)for(int k=0;k<8;++k)for(int ix:{0,1,3,0,3,2}){
                auto s=path[k+(ix>>1)];
                float a=float((j+(ix&1))*2*pi/sides);
                B radial(std::cos(a),std::sin(a),0);
                B q=radial*s.x+B(0,0,s.z);
                verts.push_back({ft(center+q),ft(radial*s.n+B(0,0,s.m)),ft(q),{0,0,0},{float(mat),float(id)}});
            }
        };
        int id=0;
        float rackMin=10,rackMax=-10,rackY=0;
        for(auto& item:sim.bodies){
            ++id;auto& b=*item;
            int material=b.spec.material==6?10:b.spec.material==7?18:b.spec.material;
            if(b.spec.keyNote){
                // Hinge at the upper node. Cords end just above each pin.
                for(float side:{-1.f,1.f}){
                    B pin=b.spec.pin(side),fixed=b.rigid->getWorldTransform()*pin;
                    float h=.5f*(1.07f-fixed.z());
                    box(fixed+B(0,0,h),B(.003f,.003f,h),20);
                    lathe(pin+B(0,0,b.spec.size*.033f),.0065f,0,.0025f,2,id);
                    rackMin=std::min(rackMin,fixed.x());rackMax=std::max(rackMax,fixed.x());rackY=fixed.y();
                }
            }
            if(b.bank.gong){
                float R=b.spec.size*.5f;
                if(b.modes->grid.section.empty())lathe(B(0,0,0),R,0,.003215f*R*2,19,id);
                else {
                    // Follow the actual curved mid-surface, its return lip and both skins.
                    auto& path=b.modes->grid.section;
                    int last=int(path.size())-1;
                    struct Skin {double r,z,nr,nz;};
                    std::vector<Skin> skin;
                    for(int sign:{1,-1})for(int step=0;step<=last;step++){
                        int i=sign>0?step:last-step;
                        V p=path[i],d=path[std::min(last,i+1)]-path[std::max(i-1,0)];
                        if(!i)d.y()=0;
                        d.z()=0;d.normalize();
                        skin.push_back({p.x()-.5*sign*p.z()*d.y(),p.y()+.5*sign*p.z()*d.x(),-sign*d.y(),sign*d.x()});
                    }
                    for(int i=0;i+1<int(skin.size());++i)for(int j=0;j<160;++j)for(int ix:{0,1,3,0,3,2}){
                        auto& p=skin[i+(ix>>1)];
                        float angle=float(2*pi*(j+(ix&1))/160.);
                        B radial(cosf(angle),sinf(angle),0);
                        B norm=radial*float(p.nr)+B(0,0,float(p.nz));
                        B q=(radial*float(p.r)+B(.5f,.5f,float(p.z)))*b.spec.size-b.center;
                        verts.push_back({ft(q),ft(norm),ft(q),{0,R,0},{27.f,float(id)}});
                    }
                }
                if(b.spec.suspended)for(float side:{-1.f,1.f}){
                    B pin=b.spec.pin(side);
                    lathe(pin,.014f,.005f,.0045f,15,id);
                    lathe(pin,.005f,0,.005f,6,id);
                    B fixed=b.rigid->getWorldTransform()*pin;
                    fixed+=B(0,-.007f,0);
                    box(fixed+B(0,0,3.f),B(.005f,.005f,3.f),20);
                    for(int j=0;j<6;++j)lathe(fixed+B(0,0,.019f+j*.005f),.008f,0,.0024f,j%2?15:6);
                }
            }else if(b.sphere){
                for(int row=0;row<32;++row)for(int j=0;j<64;++j)
                for(int ix:{0,1,3,0,3,2}){
                    float angle=float((j+(ix&1))*2*pi/64);
                    float lat=float(((row+(ix>>1))/32.-.5)*pi);
                    B n(std::cos(angle)*std::cos(lat),std::sin(angle)*std::cos(lat),std::sin(lat));
                    B pos=n*(.5f*b.spec.size);
                    verts.push_back({ft(pos),ft(n),ft(pos),{0,0,0},{float(material),float(id)}});
                }
            }else if(!b.profile.empty()){
                // Revolve the same section as the watertight OBJ. Smooth normals
                // follow the ceramic glaze across the rim and underside.
                auto& path=b.profile;
                float scale=b.spec.size/280.f;
                for(int k=0;k+1<int(path.size());++k)for(int j=0;j<128;++j)
                for(int ix:{0,1,3,0,3,2}){
                    int q=k+(ix>>1);
                    float angle=float((j+(ix&1))*2*pi/128);
                    B radial(std::cos(angle),std::sin(angle),0);
                    auto [r,z]=path[q];
                    auto [r0,z0]=path[std::max(q-1,0)];
                    auto [r1,z1]=path[std::min(q+1,int(path.size())-1)];
                    B n=(radial*(z0-z1)+B(0,0,r1-r0)).normalized();
                    B pos=(radial*r+B(140,140,z))*scale-b.center;
                    verts.push_back({ft(pos),ft(n),{r/140.f,z/35.f,radial.x()},{0,0,0},{float(material),float(id)}});
                }
            }else if(b.spec.mesh.filename()==L"ring.obj" && b.modes->grid.extent.isApprox(V(1,1,.024/.42),1e-6))
                lathe(B(0,0,0),b.spec.size*.5f,b.spec.size*(.148f/.42f),b.spec.size*(.012f/.42f),b.spec.hoop && material==1?26:material,id);
            else for(auto& part:b.boxes)box(part.center,part.half,material,id);
        }
        if(rackMax>rackMin){
            float center=.5f*(rackMax+rackMin),r=.5f*(rackMax-rackMin)+.063f;
            box(B(center,rackY,1.085f),B(r,.029f,.026f),7);
            box(B(center,rackY-.03f,1.085f),B(r,.001f,.003f),2);
            for(float side:{-1.f,1.f}){
                float x=center+side*(r-.057f);
                box(B(x,rackY,1.085f),B(.018f,.032f,.032f),15);
                box(B(x,rackY,4.1f),B(.006f,.006f,3.f),20);
            }
        }
        if(sim.script.splitDesk){
            box(B(-.66f,0,-.055f),B(.66f,.81f,.055f),21);
            box(B(.66f,0,-.055f),B(.66f,.81f,.055f),22);
        }else for(int i=0;i<10;++i)box(B(0,(i-4.5f)*.162f,-.055f),B(1.32f,.0806f,.055f),7);
        for(float sign:{-1.f,1.f}){
            box(B(1.352f*sign,0,-.034f),B(.032f,.874f,.067f),6);
            box(B(0,.842f*sign,-.034f),B(1.32f,.032f,.067f),6);
            box(B(1.337f*sign,0,.034f),B(.002f,.865f,.001f),2);
            box(B(0,.827f*sign,.034f),B(1.32f,.002f,.001f),2);
            for(int j=-7;j<=7;++j)lathe(B(j*.178f,.851f*sign,.033f),.010f,0,.004f,2);
            for(int j=-4;j<=4;++j)lathe(B(1.36f*sign,j*.18f,.033f),.010f,0,.004f,2);
            // Warm hanging forge lanterns, clear of the playable area.
            B base(sign*1.49f,1.12f,.23f);
            for(int j:{0,1})lathe(base+B(0,0,j*.225f),j?.095f:.102f,0,.021f,6);
            B flame=base+B(0,0,.116f);
            lathe(flame,.060f,0,.10f,9);
            fixtures.push_back({Source::Lantern,flame,-1});
            for(int j=0;j<8;++j){
                float a=float(j*pi/4);
                box(base+B(.076f*std::cos(a),.076f*std::sin(a),.113f),B(.006f,.006f,.11f),2);
            }
            lathe(base+B(0,0,.260f),.071f,0,.014f,2);
            lathe(base+B(0,0,.284f),.038f,0,.013f,6);
            box(base+B(0,0,3.28f),B(.006f,.006f,3.f),6);
            box(B(1.195f*sign,0,-.51f),B(.094f,.64f,.41f),7);
        }
        // Brass overhead task lamp, just above the camera's usual field of view.
        B lamp(-.37f,-.81f,1.735f);
        lathe(lamp,.137f,0,.032f,32);
        lathe(lamp+B(0,0,.037f),.17f,0,.022f,15);
        lathe(lamp+B(0,0,.089f),.083f,0,.045f,6);
        box(lamp+B(0,0,3.12f),B(.006f,.006f,3.f),20);
        fixtures.push_back({Source::Overhead,lamp,-1});
        #include "hall_mesh.inl"
        count=UINT(verts.size());
        D3D11_BUFFER_DESC d{};d.ByteWidth=count*sizeof(Vertex);d.BindFlags=D3D11_BIND_VERTEX_BUFFER;d.Usage=D3D11_USAGE_IMMUTABLE;
        D3D11_SUBRESOURCE_DATA init{verts.data(),0,0};ok(device->CreateBuffer(&d,&init,&vertices));
    }

    void save(const fs::path& path){
        if(!staging){
            ok(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
            D3D11_TEXTURE2D_DESC d{};image->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;
            d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.BindFlags=0;d.MiscFlags=0;
            ok(device->CreateTexture2D(&d,nullptr,&staging));
        }
        ctx->CopyResource(staging.Get(),image.Get());
        ComPtr<IWICStream> stream;ok(factory->CreateStream(&stream));
        ok(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
        ComPtr<IWICBitmapEncoder> encoder;ok(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
        ok(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        ComPtr<IWICBitmapFrameEncode> dest;
        ok(encoder->CreateNewFrame(&dest,nullptr));ok(dest->Initialize(nullptr));ok(dest->SetSize(outputWidth,outputHeight));
        WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;ok(dest->SetPixelFormat(&fmt));
        D3D11_MAPPED_SUBRESOURCE mapped{};ok(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped));
        auto hr=dest->WritePixels(outputHeight,mapped.RowPitch,outputHeight*mapped.RowPitch,static_cast<BYTE*>(mapped.pData));
        ctx->Unmap(staging.Get(),0);ok(hr);ok(dest->Commit());ok(encoder->Commit());
    }
    void draw(const Snapshot& state,const fs::path& path){
        resize();
        auto vec=[](B b){return XMVectorSet(b.x(),b.y(),b.z(),1);};
        auto up=XMVectorSet(0,0,1,0);
        auto d=home-target;
        float a=state.orbit*float(pi/180),c=cosf(a),u=sinf(a);
        float zoom=table?1.19f+.40f*std::abs(u):1.f;
        // Pivot about the work so tilting the listener keeps it in reach.
        B horizontal(c*d.x()-u*d.y(),u*d.x()+c*d.y(),0);
        float elevation=state.elevation;
        eye=target+zoom*d.length()*(cosf(elevation)*horizontal.normalized()+B(0,0,sinf(elevation)));
        float aspect=outputWidth/float(outputHeight);
        tanY=std::tan(fov*.5f)*std::max(1.f,(16.f/9)/aspect);
        frame.viewport={float(width),float(height),height/(2*tanY),0};
        auto view=XMMatrixLookAtRH(vec(eye),vec(target),up)*XMMatrixPerspectiveFovRH(2*std::atan(tanY),aspect,.04f,20.f);
        XMStoreFloat4x4(&frame.camera,view);
        XMStoreFloat4x4(&frame.inverseCamera,XMMatrixInverse(nullptr,view));
        XMStoreFloat4x4(&frame.model[0],XMMatrixIdentity());
        frame.finish={float(int(state.acoustics.room.walls)),state.acoustics.room.reflections?1.f:0.f,state.splitDesk?1.f:0.f,0};
        const auto& room=state.acoustics.room;
        frame.finish.w=.5f*room.size.y()-1.64f;
        XMStoreFloat4x4(&frame.model[17],XMMatrixScaling(1,1,room.size.z()/3.6f)*XMMatrixTranslation(0,frame.finish.w,0));
        XMStoreFloat4x4(&frame.model[18],XMMatrixScaling(room.size.x()/6.4f,1,1));
        unsigned backdrop=room.reflections?unsigned(room.walls):5;
        auto drawRoom=[&](){
            ctx->Draw(stage[0],0);
            ctx->Draw(stage[backdrop+1]-stage[backdrop],stage[backdrop]);
        };
        frame.body[0].w=0;
        frame.body[0].x=room.size.z()/3.6f;
        frame.eyeTime={eye.x(),eye.y(),eye.z(),state.tick/float(hz)};
        for(size_t i=0;i<state.poses.size();++i){
            auto& t=state.poses[i];auto center=t.getOrigin();
            float m[16];t.getOpenGLMatrix(m);memcpy(&frame.model[1+i],m,sizeof(m));
            frame.body[1+i]={center.x(),center.y(),center.z(),1};
        }
        // Narrow the shadow frustum of each fixture to the illuminated side.
        // Nothing outside the frustum gets unshadowed direct lighting.
        int lit=0;
        for(auto& src:fixtures){
            if(src.room>=0 && unsigned(src.room)!=backdrop)continue;
            if(!room.reflections && src.type!=Source::Overhead)continue;
            B pos=src.position;
            if(src.room>=0)pos=B(pos.x(),pos.y()+frame.finish.w,pos.z()*frame.body[0].x);
            B aim(0,0,.15f),rgb(1,.42f,.14f);
            float power=1.f,radius=.13f,angle=2.55f;
            float time=frame.eyeTime.w,phase=pos.x()*35.f+pos.z()*11.f;
            float flicker=1.f+.038f*sinf(12*time+phase)+.023f*sinf(23*time-phase);
            switch(src.type){
            case Source::Overhead:
                rgb=room.reflections?B(1,.82f,.59f):B(.73f,.87f,1);
                power=7.4f;radius=.22f;angle=2.12f;break;
            case Source::Glass:
                rgb=B(.54f,.76f,1);power=5.1f;radius=.48f;
                aim=B(.44f*pos.x(),0,.02f);break;
            case Source::Lantern:
                power=1.65f*flicker;radius=.155f;break;
            case Source::Fire:
                rgb=B(1,.262f,.052f);power=2.22f*flicker;radius=.30f;break;
            case Source::Wick:
                rgb=B(1,.45f,.125f);power=.087f*flicker;radius=.047f;
                aim=pos+B(-.19f*pos.x(),-1,-.53f);break;
            }
            if(lit>=16)throw std::runtime_error("Too many shadow lights");
            auto& l=frame.lights[lit];
            l.origin={pos.x(),pos.y(),pos.z(),radius};
            l.energy={rgb.x()*power,rgb.y()*power,rgb.z()*power,0};
            // Projection constant for the slope of receiver depth in atlas UV.
            float t=std::tan(angle*.5f);
            float slope=.019f*32.f/(32.f-.019f)*t*t;
            l.tile={.25f*(lit%4),.25f*(lit/4),src.type==Source::Wick?.125f:.25f,slope};
            auto proj=XMMatrixPerspectiveFovRH(angle,1.f,.019f,32.f);
            XMStoreFloat4x4(&l.vp,XMMatrixLookAtRH(vec(pos),vec(aim),up)*proj);
            ++lit;
        }
        frame.pass={float(lit),0,1.f/atlasSize,0};

        UINT stride=sizeof(Vertex),offset=0;
        ctx->IASetVertexBuffers(0,1,vertices.GetAddressOf(),&stride,&offset);
        ctx->IASetInputLayout(layout.Get());ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetConstantBuffers(0,1,cb.GetAddressOf());ctx->PSSetConstantBuffers(0,1,cb.GetAddressOf());
        ctx->RSSetState(raster.Get());
        D3D11_VIEWPORT vp{0,0,0,0,0,1};
        ID3D11ShaderResourceView* empty[2]{};ctx->PSSetShaderResources(0,2,empty);
        ctx->OMSetRenderTargets(0,nullptr,atlasDepth.Get());
        ctx->ClearDepthStencilView(atlasDepth.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->VSSetShader(svs.Get(),nullptr,0);ctx->PSSetShader(nullptr,nullptr,0);
        for(int j=0;j<lit;j++){
            auto& lamp=frame.lights[j];
            frame.depthVP=lamp.vp;
            vp.TopLeftX=lamp.tile.x*atlasSize;vp.TopLeftY=lamp.tile.y*atlasSize;
            vp.Width=vp.Height=lamp.tile.z*atlasSize;
            ctx->RSSetViewports(1,&vp);
            ctx->UpdateSubresource(cb.Get(),0,nullptr,&frame,0,0);
            drawRoom();
        }
        // A separate single-sample depth pass lets MSAA remain enabled for color.
        vp.TopLeftX=vp.TopLeftY=0;vp.Width=float(width);vp.Height=float(height);ctx->RSSetViewports(1,&vp);
        frame.depthVP=frame.camera;frame.pass.y=1;
        ctx->UpdateSubresource(cb.Get(),0,nullptr,&frame,0,0);
        ctx->OMSetRenderTargets(0,nullptr,viewDepth.Get());
        ctx->ClearDepthStencilView(viewDepth.Get(),D3D11_CLEAR_DEPTH,1,0);
        drawRoom();
        ctx->OMSetRenderTargets(1,rtv.GetAddressOf(),depth.Get());
        float clear[]={.04f,.03f,.02f,1};
        ctx->ClearRenderTargetView(rtv.Get(),clear);ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
        ID3D11ShaderResourceView* inputs[]={srv.Get(),viewSrv.Get()};
        ctx->PSSetShaderResources(0,2,inputs);ctx->PSSetSamplers(0,1,sampler.GetAddressOf());
        ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);drawRoom();
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        if(msaa)ctx->ResolveSubresource(sceneImage?sceneImage.Get():image.Get(),0,msaa.Get(),0,DXGI_FORMAT_B8G8R8A8_UNORM);
        if(sceneImage){
            // Upscale once, then draw text and projected controls in native pixels.
            vp.Width=float(outputWidth);vp.Height=float(outputHeight);
            ctx->RSSetViewports(1,&vp);
            ctx->OMSetRenderTargets(1,outputView.GetAddressOf(),nullptr);
            ctx->IASetInputLayout(nullptr);
            ctx->VSSetShader(scaleVS.Get(),nullptr,0);ctx->PSSetShader(scalePS.Get(),nullptr,0);
            ctx->PSSetShaderResources(2,1,sceneView.GetAddressOf());
            ctx->PSSetSamplers(1,1,linear.GetAddressOf());
            ctx->Draw(3,0);
            ctx->PSSetShaderResources(2,1,empty);
            ctx->OMSetRenderTargets(0,nullptr,nullptr);
        }
        hud.paint(state,frame.camera,image.Get());
        if(!path.empty())save(path);
        if(swap)ok(swap->Present(1,0));
    }
};
Renderer::Renderer(HWND window,const fs::path& root,const Sim& sim,bool warp,bool nvidia):impl(std::make_unique<Impl>()){
    impl->eye=sim.camera.eye;impl->target=sim.camera.target;
    impl->table=sim.bodies.size()>1 && sim.script.splitDesk;
    impl->home=impl->eye;
    impl->setup(window,warp,nvidia);impl->shaders(root/L"src/workshop.hlsl");impl->mesh(sim);
}
Renderer::~Renderer()=default;
void Renderer::draw(const Snapshot& s,const fs::path& p){impl->draw(s,p);}
SIZE Renderer::surfaceSize()const{
    D3D11_TEXTURE2D_DESC d{};impl->image->GetDesc(&d);
    return {LONG(d.Width),LONG(d.Height)};
}
SIZE Renderer::renderSize()const{
    D3D11_TEXTURE2D_DESC d{};impl->zbuf->GetDesc(&d);
    return {LONG(d.Width),LONG(d.Height)};
}
B Renderer::eye()const{return impl->eye;}
B Renderer::ray(float u,float v)const{
    B d=(impl->target-eye()).normalized(),right=d.cross(B(0,0,1)).normalized(),up=right.cross(d);
    return (d+impl->tanY*((2*u-1)*(impl->outputWidth/float(impl->outputHeight))*right+(1-2*v)*up)).normalized();
}
}
