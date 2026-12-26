// Iron-banded oak workbench in a timber and fieldstone hall.
        auto beam=[&](B a,B b,float w,float depth,int mat){
            B z=(b-a).normalized();
            B x=z.cross(B(0,1,0));
            if(x.length2()<.0001f)x=B(1,0,0);else x.normalize();
            B y=z.cross(x);int first=int(verts.size());
            box(B(0,0,0),B(w,depth,(b-a).length()*.5f),mat);
            auto turn=[&](F v){return x*v.x+y*v.y+z*v.z;};
            for(size_t k=first;k<verts.size();k++){
                auto& v=verts[k];v.p=ft((a+b)*.5f+turn(v.p));v.n=ft(turn(v.n));v.half={0,0,0};
            }
        };
        auto arch=[&](float cx,float y,float z,float r,float w,float depth,int mat){
            for(int j=0;j<13;++j){
                float t=float((j+.5)*pi/13);
                B center(cx+std::cos(t)*r,y,z+std::sin(t)*r);
                B tng(-std::sin(t),0,std::cos(t));
                float s=(r+w*.3f)*.120f;
                beam(center-tng*s,center+tng*s,j==6?1.22f*w:w,depth,j==6?15:mat);
            }
        };
        for(int j=-5;j<=5;++j){
            box(B(j*.24f,-.824f,-.12f),B(.112f,.044f,.053f),7);
            box(B(j*.24f,-.875f,-.103f),B(.017f,.015f,.017f),2);
        }
        for(float side:{-1.f,1.f}){
            box(B(0,.777f*side,.0001f),B(1.296f,.014f,.0005f),17);
            box(B(1.294f*side,0,.0001f),B(.014f,.762f,.0005f),17);
        }
        box(B(0,0,-1.01f),B(10,10,.07f),8);
        auto sideStart=verts.size();
        for(float sign:{-1.f,1.f})box(B(3.28f*sign,0,1),B(.08f,10,2.5f),31);
        for(size_t j=sideStart;j<verts.size();++j)verts[j].key.y=18;
        // Separate rooms share the work surface, lamps and rigid bodies.
        // Only the selected backdrop is submitted to either rendering pass.
        stage[0]=UINT(verts.size());
        auto finishRoom=[&](int ix){
            for(size_t j=stage[ix];j<verts.size();++j)verts[j].key.y=17;
            stage[ix+1]=UINT(verts.size());
        };
        // The chimney has projecting voussoirs and a recessed emissive firebox.
        box(B(0,1.99f,0),B(4.f,.12f,2.25f),8);
        for(int j=-5;j<11;++j)for(int k=-9;k<=9;++k){
            float offset=.019f*std::sin(23.f*j+57.f*k);
            box(B(.376f*k+.188f*(j%2),1.81f+offset,j*.181f),B(.186f,.158f,.088f),8);
        }
        for(int j=-4;j<10;++j)for(int k=-1;k<=1;++k)
            box(B(k*.342f,1.492f,j*.16f),B(.169f,.145f,.078f),8);
        fixtures.push_back({Source::Fire,B(0,1.23f,.29f),0});
        box(B(0,1.321f,.245f),B(.366f,.017f,.425f),11);
        box(B(0,1.20f,-.02f),B(.54f,.22f,.066f),8);
        arch(0,1.283f,.322f,.425f,.082f,.098f,8);
        for(int j=0;j<3;++j){
            float z=.063f+j*.042f;
            beam(B(-.28f,1.225f,z),B(.245f,1.225f,z+.036f),.022f,.045f,16);
        }
        for(int k=-3;k<=3;k++)box(B(.09f*k,1.16f,.104f),B(.007f,.01f,.085f),6);
        box(B(0,1.156f,.14f),B(.32f,.012f,.01f),6);
        box(B(0,1.252f,.88f),B(.61f,.195f,.052f),7);
        box(B(0,1.253f,.81f),B(.56f,.17f,.018f),15);
        for(float side:{-1.f,1.f}){
            for(int j=0;j<3;++j)box(B(.428f*side,1.26f,.061f+j*.107f),B(.077f,.122f,.052f),8);
            // Oak mullions, leaded glass, slate sills and woven wall hangings.
            float cx=1.37f*side;
            fixtures.push_back({Source::Glass,B(cx,1.485f,.463f),0});
            box(B(cx,1.594f,.463f),B(.325f,.032f,.535f),12);
            for(int j=-2;j<=2;++j)
                box(B(cx+j*.163f,1.539f,.464f),B(j%2?.011f:.018f,.023f,.55f),6);
            for(int j=0;j<3;++j)box(B(cx,1.53f,.19f+j*.30f),B(.338f,.024f,.012f),6);
            box(B(cx,1.49f,-.014f),B(.40f,.118f,.055f),8);
            arch(cx,1.53f,.70f,.343f,.04f,.033f,8);
            for(float bx:{.57f,.94f,1.8f,2.72f}){
                box(B(side*bx,1.505f,.44f),B(.074f,.092f,1.39f),7);
                for(float z:{.035f,.82f,1.17f}){
                    box(B(side*bx,1.503f,z),B(.079f,.098f,.032f),6);
                    box(B(side*bx,1.398f,z),B(.011f,.009f,.011f),2);
                }
            }
            box(B(.755f*side,1.443f,.519f),B(.139f,.011f,.45f),13);
            beam(B(side*.58f,1.394f,.979f),B(side*.928f,1.394f,.979f),.019f,.023f,2);
            beam(B(side*1.79f,1.389f,.495f),B(side*2.44f,1.389f,1.135f),.061f,.068f,7);
            beam(B(side*1.78f,1.39f,.723f),B(side*1.34f,1.39f,1.148f),.038f,.048f,7);
            // Candles clustered at different heights along the hearth.
            for(int j=0;j<3;j++){
                float x=side*(.323f+.066f*j),y=1.151f+.048f*(j%2);
                float h=.067f+.039f*((j+(side>0?1:0))%3);
                lathe(B(x,y,.936f),.034f,0,.009f,2);
                lathe(B(x,y,.942f+h*.5f),.023f,0,h*.5f,14);
                B flame(x,y,.968f+h);
                lathe(flame,.009f,0,.02f,9);
                fixtures.push_back({Source::Wick,flame,0});
            }
            B keg(side*2.04f,1.22f,-.49f);
            lathe(keg,.305f,0,.446f,7);
            for(float z:{-.39f,-.24f,.24f,.39f})lathe(keg+B(0,0,z),.313f,.297f,.024f,6);
            lathe(keg+B(0,0,.445f),.312f,.29f,.013f,6);
            lathe(keg+B(0,0,.46f),.081f,0,.014f,2);
            lathe(keg+B(0,0,.546f),.046f,0,.072f,14);
            B flame=keg+B(0,0,.643f);
            lathe(flame,.012f,0,.026f,9);
            fixtures.push_back({Source::Wick,flame,0});
        }
        box(B(0,1.40f,1.19f),B(3.2f,.111f,.084f),7);
        for(int j=0;j<2;++j)box(B(0,1.28f,1.15f+.08f*j),B(3.2f,.01f,.01f),15);
        finishRoom(0);
        // Pine lodge with horizontal log courses, braces, brass bands and a pair of windows.
        for(int j=-5;j<18;++j){
            box(B(0,1.76f,.207f*j),B(9,.12f,.101f),28);
            box(B(0,1.67f,.207f*j-.102f),B(9,.015f,.004f),16);
        }
        for(int j=-7;j<=7;++j){
            float x=j*1.12f;
            box(B(x,1.50f,.65f),B(.076f,.12f,1.62f),7);
            for(float z:{-.3f,.32f,1.18f,1.32f})box(B(x,1.5f,z),B(.082f,.127f,.028f),6);
            for(float sign:{-1.f,1.f})beam(B(x,1.50f,.68f),B(x+sign*.52f,1.50f,1.3f),.047f,.068f,7);
        }
        for(float side:{-1.f,1.f}){
            float cx=side*1.37f;
            fixtures.push_back({Source::Glass,B(cx,1.24f,.53f),1});
            box(B(cx,1.35f,.53f),B(.33f,.035f,.49f),12);
            for(int j=-2;j<=2;++j)box(B(cx+j*.165f,1.30f,.53f),B(.014f,.035f,.49f),7);
            for(int j=0;j<4;++j)box(B(cx,1.30f,.05f+j*.31f),B(.34f,.043f,.02f),7);
            arch(cx,1.31f,.70f,.343f,.04f,.04f,7);
            box(B(cx,1.291f,.006f),B(.38f,.086f,.037f),7);
        }
        box(B(0,1.35f,1.29f),B(9,.15f,.075f),7);
        finishRoom(1);
        // Limewash gallery and plaster arcades.
        box(B(0,1.78f,1),B(9,.14f,2.5f),23);
        for(int j=-6;j<=6;j++){
            float x=j*1.35f;
            box(B(x,1.49f,.34f),B(.095f,.15f,1.35f),29);
            for(int k=0;k<3;k++)box(B(x,1.49f,.58f+.045f*k),B(.13f+.012f*k,.18f,.020f),29);
            arch(x+.675f,1.49f,.676f,.675f,.069f,.10f,29);
            box(B(x+.675f,1.6f,-.04f),B(.602f,.035f,.04f),15);
        }
        finishRoom(2);
        // Deep red concert curtains, layered pelmets and brass rails.
        box(B(0,1.636f,.7f),B(9,.05f,1.75f),24);
        for(int j=-9;j<=9;j++){
            float x=.94f*j;
            box(B(x,1.488f,.71f),B(.12f,.069f,1.68f),24);
            for(float z:{.28f,.34f})box(B(x,1.488f,z),B(.128f,.074f,.015f),2);
            for(int i=0;i<16;++i){
                float z=1.117f-.155f*sinf(float(pi)*(i+.5f)/16);
                box(B(x+(i+.5f)*.05875f,1.321f,z+.28f),B(.0295f,.031f,.28f),24);
                box(B(x+(i+.5f)*.05875f,1.321f,z),B(.0295f,.032f,.012f),2);
            }
        }
        finishRoom(3);
        // Faceted limestone overhangs and tapered stalactites.
        auto rock=[&](B p,B q,B r){
            B n=(q-p).cross(r-p).normalized();
            if(n.y()>0){n=-n;std::swap(q,r);}
            for(auto v:{p,q,r})verts.push_back({ft(v),ft(n),ft(v),{0,0,0},{30,0}});
        };
        auto stone=[](int x,int z){
            float a=sinf(x*143.47f+z*83.21f),b=cosf(x*49.748f-z*42.53f);
            return B(.252f*x+.055f*a,1.72f+.22f*b+.13f*a-.22f*cosf(x*.64f),.33f*z+.09f*b);
        };
        for(int x=-36;x<36;++x)for(int j=-4;j<11;++j){
            B a=stone(x,j),b=stone(x+1,j),c=stone(x+1,j+1),d=stone(x,j+1);
            rock(a,b,c);rock(c,d,a);
        }
        for(int i=-48;i<=48;++i){
            float x=i*.16f+.03f*sinf(i*19.32f),z=1.26f-.54f*cosf(i*19.4f)-.21f*sinf(i*21.4f);
            for(int j=0;j<7;j++){
                auto point=[&](int k){float a=float(k*2*pi/7);return B(x+.115f*cosf(a),1.28f+.14f*sinf(a),1.95f);};
                rock(point(j),point(j+1),B(x+.07f*sinf(i*23.f),1.16f,z));
            }
        }
        finishRoom(4);
        box(B(0,1.64f,.87f),B(10,.031f,2.4f),25);
        finishRoom(5);
