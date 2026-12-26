    struct Example {const wchar_t* title;const wchar_t* mesh;int res,mat;};
    static constexpr Example examples[]={
        {L"Tuning fork    /    Brass",L"fork.obj",48,2},
        {L"Dinner plate    /    Ceramic",L"plate.obj",56,6},
        {L"Hoop    /    Steel",L"ring.obj",32,1},
        {L"Bar    /    Aluminum",L"bar.obj",32,0},
        {L"Bar    /    Wood",L"bar.obj",32,4},
        {L"Ball    /    Steel",L"ball.obj",10,1},
        {L"Flexible strip    /    Polymer",L"flex.obj",64,5},
        {L"Flat gong    /    Bronze",L"gong.obj",32,7},
        {L"56 cm shell    /    Bronze",L"bronze.shell",32,7},
        {L"100 cm tam-tam    /    Bronze",L"tam-tam.shell",32,7},
        {L"Xylophone blank    /    Wood",L"xylophone.obj",32,4},
        {L"30 mm marble    /    Glass",L"ball.obj",10,3}
    };
    void choose(int index){
        if(workshop){
            {std::lock_guard guard(workshop->mutex);workshop->selected=index;}
            observe();polys.clear();
        }else{
            auto& obj=examples[index];
            dropEnd();analyze(root/L"examples"/obj.mesh,obj.res,obj.mat);
        }
        if(win)InvalidateRect(win,nullptr,FALSE);
    }
    void catalog(bool next){
        int n=workshop?int(workshop->bodies.size()):int(std::size(examples));
        int current=workshop?watch:-1;
        HMENU menu=CreatePopupMenu();
        for(int i=0;i<n;i++){
            wstring name;
            if(workshop){
                auto& spec=workshop->bodies[i]->spec;
                name=widen(spec.name)+L"    /    "+widen(presets[spec.material].name);
            }else{
                auto& obj=examples[i];name=obj.title;
                if(file.filename()==obj.mesh && material==obj.mat)current=i;
            }
            AppendMenuW(menu,MF_STRING|(i==current?MF_CHECKED:0),i+1,name.c_str());
        }
        POINT p{LONG(ox+470*scale),LONG(oy+144*scale)};
        ClientToScreen(win,&p);
        int pick=next?(current+1)%n+1:TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,win,nullptr);
        DestroyMenu(menu);
        if(pick>0 && pick<=n)choose(pick-1);
    }
