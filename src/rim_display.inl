// Draw after MSAA resolve on the same DXGI surface in both live and PNG modes.
struct RimDisplay {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> writer;
    ComPtr<IDWriteTextFormat> title,captionFont,value;
    ComPtr<ID2D1RenderTarget> draw;
    ComPtr<ID2D1SolidColorBrush> ink;
    void init(ID3D11Texture2D* image){
        ok(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        ok(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(writer.GetAddressOf())));
        auto font=[&](float size,DWRITE_FONT_WEIGHT weight,IDWriteTextFormat** out){
            ok(writer->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,
                       DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",out));
            (*out)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        };
        font(17,DWRITE_FONT_WEIGHT_SEMI_BOLD,title.GetAddressOf());
        font(13,DWRITE_FONT_WEIGHT_NORMAL,captionFont.GetAddressOf());
        font(19,DWRITE_FONT_WEIGHT_SEMI_BOLD,value.GetAddressOf());
        ComPtr<IDXGISurface> surface;ok(image->QueryInterface(IID_PPV_ARGS(&surface)));
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
        ok(factory->CreateDxgiSurfaceRenderTarget(surface.Get(),&props,&draw));
        draw->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        ok(draw->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&ink));
    }
    void paint(const Snapshot& s,const M& camera,ID3D11Texture2D* image){
        auto& tr=s.rim;
        if(!draw)init(image);
        using namespace D2D1;
        using P=D2D1_POINT_2F;
        constexpr unsigned gold=0xffbe57,sea=0x72ebd4,muted=0xb0c0c5,white=0xf1f5f5,night=0x0d171c;
        // The artwork uses a 1280 x 720 layout. Rasterize it directly at
        // the target resolution, keeping projected labels on the geometry.
        auto pixels=draw->GetPixelSize();
        float scaleUI=std::min(pixels.width/1280.f,pixels.height/720.f);
        float vx=pixels.width/(2*scaleUI),vy=pixels.height/(2*scaleUI);
        auto base=Matrix3x2F::Scale(scaleUI,scaleUI)*Matrix3x2F::Translation((vx-640)*scaleUI,0);
        auto color=[&](unsigned c,float a=1.f){ink->SetColor(ColorF(c,a));return ink.Get();};
        auto label=[&](float x,float y,const std::wstring& t,IDWriteTextFormat* f,unsigned c){
            draw->DrawText(t.c_str(),UINT(t.size()),f,RectF(x,y,x+260,y+28),color(c));
        };
        auto circle=[&](P p,float r,unsigned c,float alpha=1.f){
            draw->FillEllipse(Ellipse(p,r,r),color(c,alpha));
        };
        auto ring=[&](P p,float r,unsigned c,float w,float alpha=1.f){
            draw->DrawEllipse(Ellipse(p,r,r),color(c,alpha),w);
        };
        auto project=[&](B pos){
            XMVECTOR q=XMVector3TransformCoord(XMVectorSet(pos.x(),pos.y(),pos.z(),1),XMLoadFloat4x4(&camera));
            return P{640.f+vx*XMVectorGetX(q),vy*(1-XMVectorGetY(q))};
        };
        draw->BeginDraw();
        draw->SetTransform(base);
        #include "workshop_overlay.inl"
        if(s.keys)draw->SetTransform(Matrix3x2F::Scale(1,.897f)*Matrix3x2F::Translation(0,74)*base);
        if(s.acoustics.visible){
            const auto& a=s.acoustics;
            auto& room=a.room;
            auto& head=a.head;
            auto text=[&](float x,float y,const std::wstring& t,unsigned c=0xe4eeeb,bool bold=false){
                label(x,y,t,bold?title.Get():captionFont.Get(),c);
            };
            auto line=[&](P a,P b,unsigned c,float alpha=1.f,float thickness=1.f){
                draw->DrawLine(a,b,color(c,alpha),thickness);
            };
            auto ruled=[&](float y){line({34,y},{267,y},0x557785,.52f);};
            auto panel=RoundedRect(RectF(16,18,285,700),12,12);
            draw->FillRoundedRectangle(panel,color(0x0a171c,.955f));
            draw->DrawRoundedRectangle(panel,color(0x88aaa9,.45f),1);
            wchar_t buf[92];
            text(34,30,L"Acoustics",white,true);
            text(163,34,head.headphones?L"MIT KEMAR":L"STEREO",sea);
            auto size=room.size;
            swprintf_s(buf,L"%.1f \u00d7 %.1f \u00d7 %.1f m",size.x(),size.y(),size.z());
            text(34,59,buf,muted);
            std::wstring material[]={L"Stone",L"Timber",L"Plaster",L"Drapes",L"Cave"};
            text(199,59,room.reflections?material[int(room.walls)]:L"Dry",gold);
            float scale=std::min(222/size.x(),155/size.y());
            P origin{150,168};
            auto plan=[&](B v){return P{origin.x+scale*v.x(),origin.y-scale*v.y()};};
            P ll=plan(size*-.5f),ur=plan(size*.5f);
            auto rect=RectF(ll.x,ur.y,ur.x,ll.y);
            draw->FillRectangle(rect,color(0x122a33));
            draw->DrawRectangle(rect,color(0x678792),1.5f);
            auto pos=a.source,ear=head.position;
            P src=plan(pos),hear=plan(ear);
            if(room.reflections)for(int k=1;k<=4;++k){
                int ix=(k-1)/2;
                float side=(k%2?-.5f:.5f)*size[ix];
                B mirror=pos;mirror[ix]=2*side-pos[ix];
                float den=mirror[ix]-ear[ix];
                if(std::abs(den)<1.e-6f)continue;
                P bounce=plan(ear.lerp(mirror,std::clamp((side-ear[ix])/den,0.f,1.f)));
                float alpha=std::min(1.f,.29f+2.1f*a.gain[k]);
                line(src,bounce,gold,alpha,1.3f);line(bounce,hear,gold,alpha,1.3f);
                circle(bounce,2.5f,gold);
            }
            line(src,hear,sea,.94f,2.f);
            float yaw=float(head.yaw*pi/180);
            line(hear,{hear.x+14*std::sin(yaw),hear.y-14*std::cos(yaw)},white,1,2.5f);
            circle(hear,5.6f,night);ring(hear,5.7f,white,1.7f);
            circle(src,5,sea);ring(src,8,sea,1,.6f);
            text(35,255,L"Direct",sea);text(128,255,L"First reflections",gold);
            swprintf_s(buf,L"%.1f ms",a.ms[0]);text(35,275,buf,white,true);
            if(room.reflections){
                auto limits=std::minmax_element(a.ms+1,a.ms+7);
                swprintf_s(buf,L"%.1f \u2013 %.1f ms",*limits.first,*limits.second);
            }else swprintf_s(buf,L"Off");
            text(128,275,buf,white,true);
            ruled(309);
            text(35,320,room.radiation?L"Radiation":L"Pickups",white,true);
            text(153,325,std::wstring(a.name.begin(),a.name.end()).substr(0,16),sea);
            P mid{92,409};
            for(int k=1;k<=3;++k)ring(mid,k*17.f,0x698b97,1,.45f);
            line({35,409},{149,409},muted,.45f);line({92,352},{92,466},muted,.45f);
            auto petal=[&](int k){
                float angle=float(k*pi/24),r=51*std::sqrt(a.polar[k%48]);
                return P{mid.x+std::sin(angle)*r,mid.y-std::cos(angle)*r};
            };
            for(int k=0;k<48;++k)line(petal(k),petal(k+1),sea,1,1.8f);
            B v=ear-pos;
            float f=53/std::max(.0001f,std::hypot(v.x(),v.y()));
            line(mid,{mid.x+f*v.x(),mid.y-f*v.y()},white,.9f,1.4f);
            text(163,354,L"Azimuth",muted);
            swprintf_s(buf,L"%+.0f\u00b0",a.azimuth);text(163,372,buf,white,true);
            text(163,408,L"RT60  low / high",muted);
            swprintf_s(buf,L"%.2f / %.2f s",room.reflections?a.rtLow:0,room.reflections?a.rtHigh:0);
            text(163,428,buf);
            ruled(474);
            text(35,483,L"Output",white,true);text(222,487,L"dBFS",muted);
            for(int j=0;j<2;++j){
                float y=523.f+j*22.f,x=55+164*std::clamp((a.db[j]+85)/85,0.f,1.f);
                text(35,y-10,j?L"R":L"L",muted);
                line({55,y},{219,y},0x29434d,1,6);
                line({55,y},{x,y},j?gold:sea,1,6);
                swprintf_s(buf,L"%.0f",a.db[j]);text(227,y-10,buf);
            }
            ruled(565);
            text(35,577,L"B   Size         L   Wall material",muted);
            text(35,600,L"T   Room      F   Radiation",muted);
            text(35,623,L"H   Headphones     ← →   Move",muted);
            text(35,660,L"A   Hide acoustics",sea);
        }
        if(s.gong.visible){
            auto& g=s.gong;
            auto txt=[&](float x,float y,const std::wstring& msg,unsigned col=0xf1f5f5,bool bold=false){
                label(x,y,msg,bold?title.Get():captionFont.Get(),col);
            };
            auto box=RoundedRect(RectF(991,18,1264,700),12,12);
            draw->FillRoundedRectangle(box,color(night,.96f));
            wchar_t t[112]{};
            txt(1009,34,g.shell?L"Rolled shell":L"Flat gong",white,true);
            txt(1164,38,g.nonlinear?L"Nonlinear":L"Linear",sea);
            swprintf_s(t,L"%d bending modes   /   %.2f N·s",g.count,g.strength);
            txt(1009,69,t,gold);
            txt(1009,115,L"Mode        Rest Hz      Current Hz",muted);
            for(int j=0;j<5;++j){
                float y=145+34.f*j;
                unsigned col=j==g.focus?gold:white;
                txt(1009,y,std::to_wstring(j+1),col,true);
                swprintf_s(t,L"%.2f",g.base[j]);txt(1077,y,t,col,true);
                if(g.hz[j]>0)swprintf_s(t,L"%.2f",g.hz[j]);else swprintf_s(t,L"—");
                txt(1170,y,t,col,true);
            }
            int f=g.focus;
            if(f>=0)swprintf_s(t,L"Mode %d   ·   pitch glide",f+1);
            else swprintf_s(t,L"Strike to measure");
            txt(1009,327,t,white,true);
            float span=g.shell?.005f:.20f;
            if(g.shell && f>=0 && g.base[f]>0){
                for(float freq:g.glide)if(freq>0){
                    float delta=std::abs(freq/g.base[f]-1);
                    if(delta>.005f)span=std::max(span,.05f);
                    if(delta>.05f)span=.20f;
                }
            }
            swprintf_s(t,L"Last 3 s      ±%g%%",double(span*100));
            txt(1009,360,t,muted);
            draw->FillRectangle(RectF(1010,392,1244,518),color(0x162d35));
            draw->DrawLine(P{1010,455.f},P{1244,455.f},color(muted,.65f),1);
            if(f>=0){
                auto pt=[&](int i){
                    float rel=g.glide[i]/g.base[f]-1;
                    return P{1010+234.f*i/179,455.f-63*std::clamp(rel/span,-1.f,1.f)};
                };
                for(int j=1;j<180;++j)if(g.glide[j] && g.glide[j-1])
                    draw->DrawLine(pt(j-1),pt(j),color(gold),2);
            }
            txt(1009,545,L"Right-click the face or rim",sea);
            txt(1009,575,L"[   Softer             ]   Harder");
            txt(1009,605,L"N   Toggle nonlinear response");
            txt(1009,635,L"I   Material tag     F11   Full screen",muted);
            txt(1009,660,L"R   Replay              M   Modes",muted);
        }
        draw->SetTransform(base);
        if(tr.id<0 || !tr.visible){ok(draw->EndDraw());return;}
        const bool close=s.poses.size()==1;
        float left=close?994.f:1058.f,top=s.keys?84.f:24.f,w=1256-left,R=close?93.f:68.f;
        P center{left+w*.5f,top+77+R};
        float bottom=center.y+R+94;
        auto local=[&](const RimSample& p){
            return P{center.x+p.local.x()*R,center.y-p.local.y()*R};
        };
        auto spot=[&](P q,float r,unsigned c){
            circle(q,r+2,night,.95f);circle(q,r,c);
        };
        const int now=std::max(0,s.tick-1);
        const auto& current=tr.current;
        float radial=std::hypot(current.local.x(),current.local.y());
        // Trail samples come from actual solver ticks, never interpolated across flight.
        for(int i=48;i>=0;--i){
            if(i>now)continue;
            auto& p=tr.tail[(now-i)%tr.tail.size()];
            if(p.impulse<=0 || p.tick!=now-i || std::hypot(p.local.x(),p.local.y())<.85f)continue;
            circle(project(p.world),3.3f,sea,.85f-i*.016f);
        }
        bool distributed=tr.count>=3 && tr.tilt<3.f;
        if(!distributed && current.impulse>0){
            auto q=project(current.world);
            ring(q,12,night,3,.82f);ring(q,12,0xffeda4,1.6f);
            spot(q,6.3f,gold);
        }else if(distributed){
            for(int i=0;i<tr.count;++i)spot(project(tr.points[i].world),2.8f,sea);
        }
        draw->FillRoundedRectangle(RoundedRect(RectF(left,top,1256,bottom),13,13),color(night,.935f));
        label(left+18,top+13,L"Plate contact",title.Get(),white);
        label(1197,top+16,L"C  Hide",captionFont.Get(),sea);
        label(left+18,top+39,L"Plate coordinates",captionFont.Get(),muted);
        circle(center,R,0x1b3039);
        ring(center,R,0x7ca9b8,1.3f);
        ring(center,R*.545f,0x50717d,3);
        for(int j=0;j<12;++j){
            float a=float(j*pi/6);
            auto tickPoint=[&](float r){return P{center.x+r*std::cos(a),center.y+r*std::sin(a)};};
            draw->DrawLine(tickPoint(R+2),tickPoint(R+(j%3==0?8:5)),color(j==0?gold:0x86a8af),1.6f);
        }
        circle(center,2.2f,muted);
        for(int i=119;i>=0;--i){
            if(i>now)continue;
            auto& p=tr.tail[(now-i)%tr.tail.size()];
            if(p.impulse<=0 || p.tick!=now-i)continue;
            circle(local(p),3.3f,sea,.92f-i*.0075f);
        }
        for(int j=0;j<tr.count;++j)spot(local(tr.points[j]),3.f,sea);
        if(current.impulse>0 && !distributed)spot(local(current),5.7f,gold);
        auto status=current.impulse==0?L"Airborne":distributed?L"Supported":radial>.85f?L"Rim":L"Foot ring";
        float row=center.y+R+20;
        label(left+18,row,status,title.Get(),current.impulse==0?muted:distributed?sea:gold);
        wchar_t t[48];swprintf_s(t,L"%.0f\u00b0",tr.tilt);
        label(1196,row,t,value.Get(),white);
        swprintf_s(t,L"%.2f s",(s.tick-tr.start)/double(hz));
        label(left+18,row+34,t,captionFont.Get(),muted);
        label(1189,row+34,L"Tilt",captionFont.Get(),muted);
        ok(draw->EndDraw());
    }
};
