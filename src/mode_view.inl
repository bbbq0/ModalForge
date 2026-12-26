// Each displaced quad is picked as two triangles, then mapped back to rest UVs.
    bool pick(float x,float y){
        if(pending.valid() || drop || !model || x<27 || x>777 || y<154 || y>454)return false;
        for(auto i=polys.rbegin();i!=polys.rend();++i){
            auto p=i->p;
            for(int k:{1,3}){
                double a=p[k].X-p[0].X,b=p[2].X-p[0].X,c=p[k].Y-p[0].Y,d=p[2].Y-p[0].Y;
                double rx=x-p[0].X,ry=y-p[0].Y,det=a*d-b*c;
                if(std::abs(det)<1e-8)continue;
                double u=(d*rx-b*ry)/det,v=(a*ry-c*rx)/det;
                if(u>=0 && v>=0 && u+v<=1){
                    if(!model->grid.section.empty()){
                        hit=faceHit(model->grid,i->id,v<1?u/(1-v):0,v);return true;
                    }
                    hit=faceHit(model->grid,i->id,k==1?u+v:v,k==1?v:u+v);return true;
                }
            }
        }
        return false;
    }
    void sceneView(Paint& p){
        const auto& mesh=model->grid;
        const double a=std::cos(yaw),b=std::sin(yaw),c=std::cos(pitch),s=std::sin(pitch);
        V right(a,-b,0),down(b*s,a*s,-c),front(b*c,a*c,s);
        V center=mesh.extent*.5;
        double zoom=std::min(654./(right.cwiseAbs().dot(mesh.extent)+.085),274./(down.cwiseAbs().dot(mesh.extent)+.085));
        auto project=[&](const V& v){return PointF(float(402+zoom*v.dot(right)),float(303+zoom*v.dot(down)));};
        double amp=shape.empty()?0:.042*std::sin(2*pi*phase);
        if(response && !shape.empty())amp*=std::clamp(levels[selected]/std::max(peak,1e-18),0.,1.);
        std::vector<V> pos(mesh.nodes.size());
        auto state=p.g.Save();p.g.SetClip(Rect(27,155,750,297));
        auto convert=[](scene::B v){return V(v.x(),v.y(),v.z());};
        if(drop){
            auto& pose=drop->frames[frame].pose;
            V origin(0,0,.14);
            double L=drop->length;
            zoom=std::min(630.,std::min(645./(L*1.35+.4),265./(L*.85+.29)));
            for(int j=-14;j<=14;++j)for(int k:{0,1}){
                V v=V::Unit(k)*(.1*j)-origin,d=V::Unit(1-k)*1.5;
                auto l=project(v+d),r=project(v-d);
                p.stroke(l.X,l.Y,r.X,r.Y,0xff29373d);
            }
            for(int i=0;i<int(pos.size());++i){
                V v=(mesh.nodes[i]+amp*shape[i])*L;
                pos[i]=convert(pose*(scene::B(float(v.x()),float(v.y()),float(v.z()))-drop->center))-origin;
            }
        }else{
            for(int i=0;i<int(pos.size());++i){
                pos[i]=mesh.nodes[i]-center;
                if(!shape.empty())pos[i]+=amp*shape[i];
            }
        }
        polys.clear();
        for(int i=0;i<int(mesh.faces.size());++i){
            auto& f=mesh.faces[i];auto& n=f.nodes;
            V normal=(pos[n[1]]-pos[n[0]]).cross(pos[n[3]]-pos[n[0]]).normalized()*f.sign;
            if(front.dot(normal)<.00001)continue;
            Quad q{};q.id=i;
            for(int j=0;j<4;++j){
                auto& v=pos[n[j]];
                q.p[j]=project(v);q.depth+=v.dot(front);
                if(!shape.empty())q.heat+=shape[n[j]].norm()*.25;
            }
            q.light=std::clamp(.63+.34*normal.dot(front)-.14*normal.dot(down)-.1*normal.dot(right),.38,1.);
            polys.push_back(q);
        }
        std::sort(polys.begin(),polys.end(),[](auto& x,auto& y){return x.depth<y.depth;});
        Pen edge(Color(0x890f2530),.85f);
        SolidBrush shade(Color(0xff000000));
        for(auto& q:polys){
            double f=q.light,x=std::clamp(q.heat*2.,0.,1.),y=std::max(0.,q.heat*2-1);
            shade.SetColor(Color(255,BYTE((43+36*x+173*y)*f),BYTE((90+130*x-43*y)*f),BYTE((142+53*x-116*y)*f)));
            p.g.FillPolygon(&shade,q.p,4);p.g.DrawPolygon(&edge,q.p,4);
        }
        if(drop){
            for(int t=std::max(0,frame-30);t<=frame;++t)for(auto& pt:drop->frames[t].points){
                if(pt.impulse<.00001f || (t!=frame && !pt.sounding && t%4))continue;
                auto h=project(convert(pt.world)-V(0,0,.14));
                if(t==frame)p.dot(h.X,h.Y,8,bg);
                p.dot(h.X,h.Y,t==frame?5.5f:2.f,pt.sounding?amber:teal);
            }
        }else{
            auto& n=mesh.faces[hit.face].nodes;double u=hit.u,v=hit.v;
            auto h=project((1-v)*((1-u)*pos[n[0]]+u*pos[n[1]])+v*((1-u)*pos[n[3]]+u*pos[n[2]]));
            float decay=float(std::min(1.,(GetTickCount64()-lastHit)/340.));
            if(decay<1){
                Pen pulse(Color(BYTE(220*(1-decay)),255,185,100),2.f);
                float r=11+decay*42;p.g.DrawEllipse(&pulse,h.X-r,h.Y-r,2*r,2*r);
            }
            p.dot(h.X,h.Y,9,bg);p.dot(h.X,h.Y,6,amber);p.dot(h.X,h.Y,2,bg);
        }
        p.g.Restore(state);
    }
    void modes(Paint& p){
        p.box(26,503,752,295,panel);
        if(!ready())return;
        auto& t=bank.tones[selected];
        p.label(L"Mode "+std::to_wstring(t.column+1)+L"    "+(ultrasonic?fmt(t.hz/1000,1)+L" kHz":fmt(t.hz)+L" Hz"),90,540,17,text,true);
        p.label(ultrasonic?L"Natural frequency":L"Free T60  "+fmt(std::log(1000.)/t.decay,2)+L" s",90,563,12,quiet,false,0,true);
        p.stroke(46,586,758,586,line);
        p.label(L"Excitation by mode",46,611,16,text,true);
        p.box(247,605,9,10,teal);p.label(L"Ringing",263,610,13,quiet);
        p.box(328,608,12,3,amber);p.label(L"Last hit",348,610,13,quiet);
        int focus=hover>=0 && hover<int(bank.tones.size())?hover:selected;
        double total=0;
        for(double x:drive)total+=x*x;
        double share=total?100*drive[focus]*drive[focus]/total:0;
        wstring pct=share>0 && share<.01?L"<0.01":fmt(share,2);
        p.label(L"#"+std::to_wstring(bank.tones[focus].column+1)+L"   "+fmt(bank.tones[focus].hz)+L" Hz   "+pct+L"% of hit",757,611,13,amber,false,2,true);
        constexpr float x0=84,width=675;
        for(int db:{0,20,40,60}){
            float y=645+db*1.57f;
            p.stroke(x0,y,759,y,line);
            p.label(db?L"−"+std::to_wstring(db):L"0 dB",76,y,11,quiet,false,2,true);
        }
        int n=int(bank.tones.size());float stride=width/n;
        double ref=std::max(1e-16,peak);
        if(audition)ref=std::abs(soloNote(selected)[selected]);
        auto height=[&](double z){return float(1.57*std::clamp(60.+20*std::log10(std::max(1e-8,std::abs(z)/ref)),0.,60.));};
        for(int i=0;i<n;++i){
            float x=x0+stride*i,w=std::min(stride*.67f,24.f),mid=x+stride*.5f;
            if(i==selected || i==hover)p.box(x,634,stride,129,i==selected?0xff374c56:0xff283740);
            if(!pending.valid())buttons.push_back({RectF(x,633,stride,131),100+i});
            float h=height(levels[i]),k=height(drive[i]);
            p.box(mid-w/2,739-h,w,h,i==selected?0xffb7ffef:teal);
            p.box(mid-w/2,737-k,w,2,k>0?amber:0xff475b65);
            int id=bank.tones[i].column+1;
            if(n<28 || i==selected || id%5==0 || i==0)
                p.label(std::to_wstring(id),mid,754,11,i==selected?text:quiet,i==selected,1,true);
        }
        p.label(ultrasonic?L"Ultrasonic modes   /   Use ← → to inspect the shapes. The contacting surface produces the audible sound.":audition?L"Reference tone   /   Level matched, independent of hit position":L"Select a bar or use ← →     /     Enter to hear mode     /     S to solo",46,780,13,quiet);
    }
