int demo(){
        auto dir=root/L"build/mode-demo";
        fs::create_directories(dir);
        std::ofstream log(root/L"output/mode-test.txt");
        auto drawFile=[&](const fs::path& path){
            Bitmap bmp(W,H,PixelFormat32bppARGB);
            {Graphics g(&bmp);draw(g,W,H);}
            CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
            if(bmp.Save(path.c_str(),&png,nullptr)!=Ok)throw std::runtime_error("Frame write failed");
        };
        auto prepare=[&](fs::path path,int res){
            file=root/L"examples"/path;grid=res;
            material=path==L"plate.obj"?6:0;ctl.mat=presets[material];
            model=std::make_shared<Modes>(solve(voxelize(file,res),ctl.mat.poisson,40));
            ctl.length=model->grid.sourceLength;hit=nearest(model->grid,{.93,.17,1});
            selected=0;refresh();live.reset();
        };
        prepare(L"fork.obj",48);
        std::ofstream audioFile(dir/"stereo.pcm",std::ios::binary);
        std::vector<int16_t> pcm(4000);
        int counter=0;
        auto saveFrame=[&](){
            wchar_t name[36];swprintf_s(name,L"frame-%04d.png",counter++);
            drawFile(dir/name);
        };
        // Demonstrate two modal references and two strikes at one location.
        for(int run=0;run<4;++run){
            selectMode(run==1 || run==2?1:0);
            solo=run<2;
            if(solo)hear();
            else control(run==2?43:42);
            auto k=solo?soloNote(selected):drive;
            log<<"Run "<<run<<" selected "<<selected+1<<" Hz "<<bank.tones[selected].hz
               <<" amplitudes "<<k[0]<<" "<<k[1]<<"\n";
            if(run==2 && std::abs(k[1])<100*std::abs(k[0]))return 13;
            if(run==3 && std::abs(k[0])<3*std::abs(k[1]))return 14;
            if(solo)render(root/(run==0?L"output/mode-1.wav":L"output/mode-2.wav"),bank,k,2);
            Synth gen(bank);gen.add(k);
            for(int i=0;i<36;++i){
                levels=gen.envelope();phase=i/36.;
                gen.block(pcm.data(),2000,solo?selected:-1);
                if(i==35)for(int j=0;j<4000;++j)pcm[j]=int16_t(pcm[j]*std::min(1.,(3999-j)/960.));
                audioFile.write(reinterpret_cast<char*>(pcm.data()),8000);
                saveFrame();
            }
        }
        audioFile.close();
        prepare(L"plate.obj",56);
        slow=true;dropStart();
        if(!drop)return 15;
        if(live){
            Sleep(240);control(38);advance();control(41);
            int testTick=frame;control(40);
            if(testTick!=frame+1 || !paused)return 16;
            control(38);control(39);Sleep(560);
            log<<"Live drop blocks with signal "<<live->signalBlocks()<<"\n";
            if(!live->signalBlocks())return 17;
        }
        live.reset();slow=true;paused=true;
        int first=-1,last=-1,loaded=0;
        for(int j=0;j<int(drop->frames.size());++j){
            auto& f=drop->frames[j];
            if(f.impact>=0){if(first<0)first=j;last=f.impact;}
        }
        for(auto& q:drop->frames.back().points)if(q.impulse>=1e-5f)++loaded;
        log<<"Drop at "<<model->grid.cells.size()<<" elements, "<<model->phi.rows()<<" DOF. First hit "<<first<<", last "<<last<<", loaded "<<loaded<<"\n";
        if(loaded<3 || first<0 || last<=first)return 18;
        showFrame(first);drawFile(root/L"output/plate-impact.png");
        showFrame(480);drawFile(root/L"output/plate-rest.png");
        log<<"PASS\n";return 0;
    }
