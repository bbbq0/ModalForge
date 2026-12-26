        // Fixed markings use metric world coordinates. Labels stay legible at grazing angles.
        auto banner=[&](P pos,const std::wstring& text,float w,unsigned fg,unsigned bg){
            auto rect=RectF(pos.x-w/2,pos.y-12,pos.x+w/2,pos.y+12);
            draw->FillRoundedRectangle(RoundedRect(rect,5,5),color(bg,.94f));
            captionFont->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            draw->DrawText(text.c_str(),UINT(text.size()),captionFont.Get(),
                RectF(rect.left,rect.top+3,rect.right,rect.bottom),color(fg));
            captionFont->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        };
        if(s.poses.size()>1 && s.splitDesk){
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
            for(int j:{-1,1}){
                auto p=project(B(j*.66f,-.645f,.003f));
                if(p.y<height-24)banner(p,j<0?L"POLISHED STONE":L"ROUGH LEATHER",129,
                                    j<0?0xbdecfa:0xffd69b,night);
            }
        }
        if(s.tags){
            std::vector<P> placed;
            for(size_t i=0;i<s.poses.size();i++){
                P tip=project(s.poses[i].getOrigin());
                if(tip.x<0 || tip.x>1280 || tip.y<0 || tip.y>720)continue;
                std::string desc=s.names[i]+"  /  "+s.materials[i];
                std::wstring note(desc.begin(),desc.end());
                float w=std::clamp(7.0f*float(note.size())+17,96.f,176.f);
                P p{std::clamp(tip.x,s.acoustics.visible?376.f:96.f,
                        s.gong.visible?891.f:tr.visible && tr.id>=0?954.f:1184.f),std::clamp(tip.y-45,85.f,652.f)};
                for(int j=0;j<20;++j){
                    bool clash=false;
                    for(auto last:placed)if(std::abs(last.y-p.y)<28 && std::abs(last.x-p.x)<162)clash=true;
                    if(!clash)break;
                    p.y+=29;if(p.y>650)p.y=86;
                }
                placed.push_back(p);
                float level=s.paused?0:s.levels[i];
                bool active=level>.00016f;
                unsigned tint=active?(level>.035f?gold:sea):0xcbdadf;
                draw->DrawLine(p,tip,color(tint,.88f),1.25f);
                circle(tip,3,tint);
                banner(p,note,w,active?night:tint,active?tint:night);
            }
        }
        if(s.keys){
            draw->FillRectangle(RectF(0,0,1280,56),color(0x081218,.965f));
            auto rowText=[&](float x,float y,const std::wstring& text,unsigned tint){
                draw->DrawText(text.c_str(),UINT(text.size()),captionFont.Get(),RectF(x,y,1278,y+23),color(tint));
            };
            rowText(16,6,L"Right-click   Strike      [  ]   Strength      Drag   Move      Shift + drag   Slide      Wheel   Depth      ← →   Orbit      ↑ ↓   Tilt ears      M   Modes      I   Tags      Space   Pause      R   Replay      F11   Full screen      F1   Hide",white);
            rowText(16,31,L"A   Acoustics     L   Walls     B   Size     T   Room     F   Radiation     H   Ears     D   Desk     N   Nonlinear     V   Coupling     C   Contacts     P   Spin",muted);
            const wchar_t* rooms[]={L"Castle",L"Lodge",L"Gallery",L"Curtains",L"Cave"};
            auto& env=s.acoustics.room;
            wchar_t info[132]{};
            swprintf_s(info,L"%s  %.1f m   ·   %s   ·   %s   ·   %.2f N·s   %s",
                env.reflections?rooms[int(env.walls)]:L"Dry",env.size.x(),s.headphones?L"KEMAR":L"Stereo",
                s.twoWay?L"Two-way":L"One-way",s.strength,s.paused?L"PAUSED":L"");
            rowText(867,31,info,sea);
        }
