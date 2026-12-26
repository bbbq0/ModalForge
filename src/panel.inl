p.label(L"ModalForge",73,38,24,text,true);
        p.label(L"EIGENMODE INSPECTOR     /     F11  FULL SCREEN",236,41,12,quiet,false,0,true);
        button(1,793,20,129,38,L"Open mesh",false,!drop&&!workshop);
        button(2,934,20,140,38,L"Export WAV",true,ready()&&!drop&&!workshop&&!ultrasonic);
        p.stroke(26,78,1074,78,line);
        p.box(26,94,752,393,panel);
        for(int y=162;y<452;y+=20)for(int x=42;x<771;x+=20)p.dot(float(x),float(y),.85f,0xff324048);
        wstring title=model?file.filename().wstring():L"Solid";
        if(title.size()>23)title=title.substr(0,20)+L"...";
        p.label(title,46,119,19,text,true);
        if(model)p.label((model->grid.section.empty()?std::to_wstring(model->grid.cells.size())+L" bricks   /   ":std::to_wstring(model->grid.faces.size())+L" triangles   /   ")+std::to_wstring(model->phi.rows())+L" DOF",47,142,12,quiet,false,0,true);
        button(8,470,107,199,36,workshop?L"Choose live object  ▾":L"Choose object  ▾",false,true);
        button(9,679,107,78,36,L"Next  ›");
        if(model)sceneView(p);
        p.label(ultrasonic?L"Visual only   /   Right-drag to rotate":drop?L"Desk contacts   /   Gold points drive sound":L"Click to hit   /   Right-drag to rotate",46,465,13,quiet);
        p.label(L"Node",535,465,12,quiet);
        for(int i=0;i<60;++i){
            int a=std::min(i,30),b=std::max(0,i-30);
            p.box(576.f+2*i,461,2,8,Color(255,BYTE(43+36*a/30+173*b/30),BYTE(90+130*a/30-43*b/30),BYTE(142+53*a/30-116*b/30)).GetValue());
        }
        p.label(L"Peak",708,465,12,quiet);
        if(pending.valid()){
            p.box(26,94,752,393,0xdd101519);
            p.label(L"Solving vibration modes…",402,285,21,text,true,1);
        }
        modes(p);
        bool on=ready();
        button(30,46,526,33,39,L"‹",false,on);button(31,283,526,33,39,L"›",false,on);
        button(32,333,526,104,39,ultrasonic?L"Visual only":L"Hear mode",false,on && !ultrasonic);
        button(33,446,526,76,39,solo?L"Solo on":L"Solo",solo,on && !ultrasonic);
        button(34,531,526,126,39,response?L"Impact motion":L"Mode shape",response,on && !ultrasonic);
        button(35,666,526,91,39,freeze?L"Animate":L"Freeze",freeze,on);
        p.box(797,94,277,704,panel);
        if(workshop){
            p.label(L"Live workshop",817,124,18,text,true);
            p.label(paused?L"PAUSED":L"LIVE",1053,125,12,paused?amber:teal,true,2,true);
            auto& spec=workshop->script.objects[watch];
            button(45,817,157,34,38,L"‹");
            button(46,1020,157,34,38,L"›");
            p.label(widen(spec.name.substr(0,14)),936,175,16,text,true,1);
            p.label(widen(ctl.mat.name)+L"   /   "+fmt(ctl.length*1000,0)+L" mm",936,217,14,quiet,false,1);
            p.stroke(817,244,1054,244,line);
            p.label(L"Simulation time",817,273,14,quiet);
            p.label(fmt(sceneTick/240.,2)+L" s",1054,273,14,text,true,2,true);
            p.label(L"Collisions",817,311,14,quiet);
            p.label(std::to_wstring(contactCount),1054,311,15,text,true,2,true);
            p.label(L"Added decay",817,349,14,quiet);
            p.label(fmt(contactLoss)+L" /s",1054,349,14,text,true,2,true);
            p.label(L"Last excitation",817,387,14,quiet);
            p.label(impactTick<0?L"—":fmt(impactTick/240.,3)+L" s",1054,387,14,amber,true,2,true);
            p.stroke(817,418,1054,418,line);
            p.label(L"Drag or tap in the workshop",817,451,15,text,true);
            p.label(L"to follow a different object.",817,476,15,quiet);
            p.label(ultrasonic?L"Modes exceed the audible range.":L"Solo isolates this body and mode.",817,518,14,quiet);
            p.label(ultrasonic?L"Hear the surface the marble hits.":L"Hear mode pauses the scene.",817,542,14,quiet);
            button(43,817,583,113,38,L"Top hit  −Z");button(42,941,583,113,38,L"Side hit  Y");
            button(36,817,640,237,45,L"Toss object",true);
            button(38,817,710,113,41,paused?L"Resume":L"Pause");button(44,941,710,113,41,L"Replay");
        }else if(drop){
            auto& f=drop->frames[frame];
            p.label(L"Desk drop",817,123,18,text,true);
            p.label(fmt(frame/double(scene::hz),3)+L" s",1053,123,15,teal,false,2,true);
            auto map=[&](bool local,float y){
                p.label(local?L"On the object":L"On the desk",817,y,14,text,true);
                p.label(L"TOP VIEW",1053,y,11,quiet,false,2,true);
                p.box(817,y+19,237,131,0xff101619);
                V ext=model->grid.extent*drop->length;
                double factor=local?std::min(208./ext.x(),109./ext.y()):std::min(205./(drop->length+.32),110./(ext.y()+.22));
                auto pt=[&](scene::B q){
                    if(local)q-=scene::B(float(ext.x()/2),float(ext.y()/2),0);
                    return PointF(float(935.5+q.x()*factor),float(y+84-q.y()*factor));
                };
                auto saved=p.g.Save();p.g.SetClip(RectF(817,y+19,237,131));
                p.g.SetSmoothingMode(SmoothingModeNone);
                SolidBrush brush(0xff283f4b);
                for(auto& quad:model->grid.faces)if(quad.axis<0 || (quad.axis==2 && quad.sign==1)){
                    PointF pts[4];
                    for(int j=0;j<4;++j){
                        V v=model->grid.nodes[quad.nodes[j]]*drop->length;
                        scene::B b(float(v.x()),float(v.y()),float(v.z()));
                        pts[j]=pt(local?b:f.pose*(b-drop->center));
                    }
                    p.g.FillPolygon(&brush,pts,4);
                }
                p.g.SetSmoothingMode(SmoothingModeAntiAlias);
                for(int t=0;t<=frame;++t)for(auto& c:drop->frames[t].points){
                    if(c.other!=-1 || c.impulse<1e-5f || (t!=frame && !c.sounding && t%8))continue;
                    auto q=pt(local?c.local:c.world);
                    if(t==frame){p.dot(q.X,q.Y,6,bg);p.dot(q.X,q.Y,4,c.sounding?amber:teal);}
                    else p.dot(q.X,q.Y,c.sounding?3.f:1.2f,c.sounding?0xffc18b53:0xff427a78);
                }
                p.g.Restore(saved);
            };
            map(false,160);map(true,332);
            int count=0;double force=0;
            for(auto& q:f.points)if(q.other==-1 && q.impulse>=1e-5f){++count;force+=q.impulse;}
            p.label(std::to_wstring(count)+(count==1?L" loaded point":L" loaded points"),817,508,14,text,true);
            p.label(fmt(force,3)+L" N·s",1054,508,13,teal,false,2,true);
            p.label(L"Tick "+std::to_wstring(frame)+L"    /    240 Hz physics",817,534,13,quiet);
            double loss=(*drop->track)[frame].loss[selected];
            p.label(L"Mode loss  +"+fmt(loss)+L" /s",817,557,13,quiet);
            button(38,817,581,113,37,paused?L"Resume":L"Pause");
            button(39,941,581,113,37,slow?L"1/8 speed":L"1× speed",slow);
            button(40,817,628,113,37,L"‹  One tick");button(41,941,628,113,37,L"One tick  ›");
            button(36,817,685,237,41,L"Replay drop",true);
            button(37,817,738,237,39,L"Back to strikes");
        }else{
            p.label(L"Object",817,121,18,text,true);
            auto row=[&](int key,float y,wstring name,wstring value){
                p.label(name,817,y,13,quiet);
                button(key,817,y+15,35,32,L"−");button(key+1,1019,y+15,35,32,L"+");
                p.label(value,936,y+30,15,text,true,1);
            };
            row(10,155,L"Material",widen(ctl.mat.name));
            row(12,220,L"Longest dimension",fmt(ctl.length*1000,ctl.length<.1?1:0)+L" mm");
            row(14,285,L"Grid resolution",std::to_wstring(grid)+L" cells");
            p.stroke(817,350,1054,350,line);
            p.label(L"Impact",817,374,18,text,true);
            row(16,404,L"Contact softness",fmt(ctl.softness,3)+L" ms");
            row(18,469,L"Damping",fmt(ctl.loss,2)+L" ×");
            row(20,534,L"Output gain",fmt(20*std::log10(ctl.gain),1)+L" dB");
            if(ultrasonic){
                p.label(L"Above 20 kHz",817,631,16,amber,true);
                p.label(L"The glass vibrates above hearing.",817,667,14,quiet);
                p.label(L"Open Marble.cmd to hear",817,711,14,text);
                p.label(L"the ceramic plate respond.",817,735,14,text);
            }else{
            button(43,817,608,113,35,L"Top hit  −Z",false,on);
            button(42,941,608,113,35,L"Side hit  Y",false,on);
            button(3,817,663,237,44,L"Strike    [ Space ]",true,on);
            button(36,817,724,237,45,L"Drop on desk",false,on);
            }
        }
        if(!message.empty())p.label(message.substr(0,73),29,819,12,amber);
        else if(on){
            p.dot(32,819,3,teal);
            p.label(L"48 kHz   /   "+std::to_wstring(bank.tones.size())+L" modes   /   "+(ultrasonic?L"Visual only":solo?L"Solo":L"Full mix")+L"   /   "+(workshop?L"Live workshop":drop?L"Bullet contacts":L"Free body"),44,819,12,quiet,false,0,true);
        }
        p.label(L"DISPLAY   0.72 Hz   /   MOTION MAGNIFIED",1074,819,12,quiet,false,2,true);
    }
