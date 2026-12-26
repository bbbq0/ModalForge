        // Fixed markings use metric world coordinates. Labels stay legible at grazing angles.
        auto banner=[&](P pos,const std::wstring& text,float w,unsigned fg,unsigned bg){
            auto rect=RectF(pos.x-w/2,pos.y-12,pos.x+w/2,pos.y+12);
            draw->FillRoundedRectangle(RoundedRect(rect,5,5),color(bg,.94f));
            captionFont->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            draw->DrawText(text.c_str(),UINT(text.size()),captionFont.Get(),
                RectF(rect.left,rect.top+3,rect.right,rect.bottom),color(fg));
            captionFont->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        };
        if(s.splitDesk){
            // A brass scale seated on the near rail, zero at the left end.
            for(int j=0;j<=264;j++){
                float x=-1.32f+j*.01f;
                P a=project(B(x,-.819f,.04f));
                P b=project(B(x,-.819f-(j%10==0?.048f:j%5==0?.033f:.016f),.04f));
                draw->DrawLine(a,b,color(j%5==0?0xffdf9a:0xdcc895,.96f),j%10?1.f:2.f);
                if((j%20==0 && j<260) || j==264){
                    P t=project(B(x,-.877f,.022f));
                    label(t.x-10,t.y-5,std::to_wstring(j)+(j==0 || j==264?L" cm":L""),captionFont.Get(),0xffe1ad);
                }
            }
            if(s.tags)for(int j:{-1,1}){
                auto p=project(B(j*.66f,-.645f,.003f));
                if(p.y<2*vy-24)banner(p,j<0?L"POLISHED STONE":L"ROUGH LEATHER",129,
                                    j<0?0xbdecfa:0xffd69b,night);
            }
        }
        // Compact pitch badges instead of overlapping leaders for adjacent keys.
        bool rack=std::any_of(s.notes.begin(),s.notes.end(),[](int v){return v!=0;});
        bool playing=false;
        if(s.tags)for(size_t i=0;i<s.poses.size();i++)if(s.notes[i]){
            auto& pose=s.poses[i];
            B center=pose.getOrigin();
            B top(center.x(),center.y(),1.015f);
            P p=project(top);
            // Stagger badges in oblique views.
            if(std::abs(s.orbit)>12 && (i&1))p.y+=24.f;
            if(p.x<0 || p.x>1280 || p.y<80 || p.y>700)continue;
            std::wstring name(s.names[i].begin(),s.names[i].end());
            bool ringing=!s.paused && s.levels[i]>.00016f;
            playing|=ringing;
            banner(p,name,26,ringing?night:white,ringing?gold:night);
        }
        if(s.tags){
            std::vector<P> placed;
            if(rack){
                auto p=project(B(.755f,.545f,1.165f));
                p.y=std::max(p.y,s.keys?89.f:15.f);
                banner(p,L"Xylophone  /  Wood",145,playing?night:white,playing?gold:night);
                placed.push_back(p);
            }
            for(size_t i=0;i<s.poses.size();i++){
                if(s.notes[i])continue;
                P tip=project(s.poses[i].getOrigin());
                if(tip.x<0 || tip.x>1280 || tip.y<0 || tip.y>2*vy)continue;
                std::string desc=(s.names[i]=="gong"?"Gong":s.names[i])+"  /  "+s.materials[i];
                std::wstring note(desc.begin(),desc.end());
                float w=std::clamp(7.0f*float(note.size())+17,96.f,176.f);
                P p{std::clamp(tip.x,s.acoustics.visible?376.f:96.f,
                        s.gong.visible?891.f:tr.visible && tr.id>=0?954.f:1184.f),std::clamp(tip.y-55,90.f,2*vy-38.f)};
                for(int j=0;j<20;++j){
                    bool clash=false;
                    for(auto last:placed)if(std::abs(last.y-p.y)<28 && std::abs(last.x-p.x)<162)clash=true;
                    if(!clash)break;
                    p.y+=29;if(p.y>2*vy-34)p.y=90;
                }
                placed.push_back(p);
                float level=s.paused?0:s.levels[i];
                bool active=level>.00016f;
                unsigned tint=active?(level>.035f?gold:sea):0xcbdadf;
                P end=tip;
                bool marble=s.names[i]=="marble";
                if(marble)end.y-=8;
                draw->DrawLine(p,end,color(tint,.88f),1.25f);
                if(!marble)circle(tip,3,tint);
                banner(p,note,w,active?night:tint,active?tint:night);
            }
        }
        if(s.keys){
            draw->FillRectangle(RectF(640-vx,0,640+vx,74),color(0x081218,.96f));
            auto rowText=[&](float x,float y,const std::wstring& text,unsigned tint){
                draw->DrawText(text.c_str(),UINT(text.size()),captionFont.Get(),RectF(x,y,1278,y+23),color(tint));
            };
            rowText(16,4,s.held?L"Right-click   Throw":L"Right-click   Strike",s.held?gold:white);
            rowText(144,4,L"[ ]   Strength      Drag   Move      Shift + drag   Slide      Wheel   Depth      Drag + right-click   Throw      ← →   Orbit      ↑ ↓   Tilt      Home   Reset view",white);
            rowText(1010,4,L"Space   Pause     F11  Full screen    F1  Hide",white);
            rowText(16,27,L"M  Modes      I  Tags      A  Acoustics      L  Walls      B  Size      T  Room      H  Ears      V  Coupling      C  Plate panel      P  Spin      R  Replay",muted);
            if(rack)rowText(857,27,L"Shift + 1–8   Xylophone",gold);
            if(s.hasMarble)rowText(1050,27,s.marbleDelay?L"O   Waiting for plate…":L"O   Roll marble",gold);
            const wchar_t* rooms[]={L"Castle",L"Lodge",L"Gallery",L"Curtains",L"Cave"};
            auto& env=s.acoustics.room;
            draw->FillRectangle(RectF(640-vx,49,640+vx,74),color(0x18303a));
            rowText(16,52,env.radiation?L"F   Radiation":L"F   Pickup",env.radiation?sea:gold);
            rowText(145,52,s.desk?L"D   Desk on":L"D   Desk off",s.desk?sea:gold);
            if(s.hasGong)rowText(280,52,s.nonlinear?L"N   Nonlinear gong":L"N   Linear gong",s.nonlinear?sea:gold);
            wchar_t info[144]{};
            swprintf_s(info,L"%s   %.1f m       /       %s       /       Pitch  %+.0f°       /       %s       /       Strike  %.2f N·s",
                env.reflections?rooms[int(env.walls)]:L"Dry",env.size.x(),s.headphones?L"KEMAR":L"Stereo",
                s.acoustics.head.pitch,s.twoWay?L"Two-way":L"One-way",s.strength);
            rowText(465,52,info,white);
            rowText(1050,52,s.acceleration?L"U   Accel noise on":L"U   Accel noise off",s.acceleration?sea:gold);
            if(s.paused)rowText(1198,52,L"PAUSED",gold);
        }
