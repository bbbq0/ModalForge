#include "model.hpp"
#include <Eigen/Geometry>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
#include <queue>

namespace mf {
using Tri = std::array<int,3>;
using Key = std::array<double,3>;

Grid voxelize(const fs::path& file, int resolution) {
    if(resolution<4 || resolution>64) throw std::runtime_error("Grid resolution must be 4 to 64.");
    std::ifstream in(file);
    if(!in) throw std::runtime_error("Cannot open OBJ file.");
    std::vector<V> p;
    std::vector<int> index;
    std::map<Key,int> weld;
    std::vector<Tri> tris;
    std::map<std::pair<int,int>,int> edges;
    std::string line;
    int lineno=0;
    auto bad=[&](){ throw std::runtime_error("Malformed OBJ geometry at line "+std::to_string(lineno)); };
    while(std::getline(in,line)){
        ++lineno;
        std::istringstream s(line.substr(0,line.find('#')));
        std::string tag; s>>tag;
        if(tag=="v"){
            V v;
            if(!(s>>v.x()>>v.y()>>v.z()) || !v.allFinite() || v.cwiseAbs().maxCoeff()>1e12) bad();
            auto [it,inserted]=weld.emplace(Key{v.x(),v.y(),v.z()},int(p.size()));
            if(inserted) p.push_back(v);
            index.push_back(it->second);
        } else if(tag=="f"){
            std::vector<int> poly;
            std::string field;
            while(s>>field){
                auto part=field.substr(0,field.find('/'));
                size_t used=0; int i;
                try { i=std::stoi(part,&used); } catch(...) {bad(); return {};}
                if(used!=part.size() || !i) bad();
                i=i<0 ? int(index.size())+i : i-1;
                if(i<0 || i>=int(index.size())) bad();
                poly.push_back(index[i]);
            }
            if(poly.size()<3) bad();
            for(size_t i=0;i<poly.size();++i){
                int a=poly[i], b=poly[(i+1)%poly.size()];
                if(a==b) bad();
                ++edges[std::minmax(a,b)];
            }
            // A planar polygon's fan also works for concavities under even-odd filling.
            for(size_t i=2;i<poly.size();++i) tris.push_back({poly[0],poly[i-1],poly[i]});
        }
    }
    if(tris.empty()) throw std::runtime_error("No faces in OBJ.");
    for(auto& edge:edges) if(edge.second!=2)
        throw std::runtime_error("Expected a closed solid. An edge does not have exactly two incident faces.");
    V lo=p[tris.front()[0]],hi=lo;
    for(auto t:tris) for(int i:t){ lo=lo.cwiseMin(p[i]); hi=hi.cwiseMax(p[i]); }
    Grid g;
    g.sourceLength=(hi-lo).maxCoeff();
    if(g.sourceLength<=0 || (hi-lo).minCoeff()<1e-5*g.sourceLength)
        throw std::runtime_error("Flat or extremely thin mesh. Supply a solid with finite thickness.");
    g.extent=(hi-lo)/g.sourceLength;
    g.dims=(g.extent*resolution).array().round().cast<int>().max(2);
    g.step=g.extent.cwiseQuotient(g.dims.cast<double>());
    for(auto& v:p) v=((v-lo)/g.sourceLength).cwiseQuotient(g.step);
    int nx=g.dims.x(),ny=g.dims.y(),nz=g.dims.z();
    std::vector<std::vector<double>> crossings(nx*ny);
    // Parallel Z rays. Offset avoids double-counting edges on regular grids.
    constexpr double dx=.50000017321, dy=.50000038197;
    for(auto t:tris){
        V a=p[t[0]], b=p[t[1]], c=p[t[2]];
        V mn=a.cwiseMin(b).cwiseMin(c), mx=a.cwiseMax(b).cwiseMax(c);
        b-=a; c-=a;
        double det=b.x()*c.y()-c.x()*b.y();
        if(std::abs(det)<1e-15) continue;
        for(int y=std::max(0,int(mn.y()));y<=std::min(ny-1,int(mx.y()));++y)
        for(int x=std::max(0,int(mn.x()));x<=std::min(nx-1,int(mx.x()));++x){
            double rx=x+dx-a.x(), ry=y+dy-a.y();
            double u=(rx*c.y()-ry*c.x())/det, v=(ry*b.x()-rx*b.y())/det;
            if(u>=0 && v>=0 && u+v<=1) crossings[y*nx+x].push_back(a.z()+u*b.z()+v*c.z());
        }
    }
    const int sy=nx+1, sz=sy*(ny+1), stride[]={1,sy,sz};
    std::vector<int> ids(sz*(nz+1),-1), filled(ids.size(),-1), origin;
    for(int y=0;y<ny;++y) for(int x=0;x<nx;++x){
        auto& ray=crossings[y*nx+x];
        if(ray.size()%2) throw std::runtime_error("Ambiguous surface crossing. Check mesh or change grid resolution.");
        std::sort(ray.begin(),ray.end());
        for(int z=0;z<nz;++z){
            if((std::upper_bound(ray.begin(),ray.end(),z+.5)-ray.begin())%2==0) continue;
            if(g.cells.size()>=5500) throw std::runtime_error("More than 5500 elements. Lower grid resolution.");
            int o=x+y*sy+z*sz;
            origin.push_back(o); filled[o]=int(g.cells.size());
            Cell cell;
            for(int j=0;j<8;++j){
                int i=j&1,k=(j>>1)&1,l=j>>2;
                int& id=ids[o+i+k*sy+l*sz];
                if(id<0){
                    id=int(g.nodes.size());
                    g.nodes.push_back(V(x+i,y+k,z+l).cwiseProduct(g.step));
                }
                cell[j]=id;
            }
            g.cells.push_back(cell);
        }
    }
    if(g.cells.empty()) throw std::runtime_error("Grid missed the surface. Increase resolution.");
    std::queue<int> q; q.push(0);
    std::vector<bool> seen(g.cells.size()); seen[0]=true;
    while(!q.empty()){
        int i=q.front(); q.pop();
        for(int a=0;a<3;++a) for(int s:{-1,1}){
            int t=origin[i]+s*stride[a];
            int j=t<0 || t>=int(filled.size()) ? -1 : filled[t];
            if(j>=0){
                if(!seen[j]){seen[j]=true;q.push(j);}
                continue;
            }
            auto& cell=g.cells[i];
            int b=s>0 ? 1<<a : 0, u=1<<((a+1)%3), v=1<<((a+2)%3);
            g.faces.push_back({{cell[b],cell[b+u],cell[b+u+v],cell[b+v]},a,s});
        }
    }
    if(std::find(seen.begin(),seen.end(),false)!=seen.end())
        throw std::runtime_error("Disconnected volume. Use one solid or resolve narrow joints with a finer grid.");
    std::map<std::array<int,3>,size_t> bins;
    for(int i=0;i<int(g.faces.size());++i){
        const auto& nodes=g.faces[i].nodes;
        V lower=g.nodes[nodes[0]],upper=g.nodes[nodes[2]];
        std::array<int,3> key{};
        for(int k=0;k<3;++k)key[k]=int(std::lround(lower[k]/g.step[k]))/4;
        auto [it,added]=bins.emplace(key,g.bins.size());
        if(added)g.bins.push_back({lower,upper,{}});
        auto& box=g.bins[it->second];
        box.lo=box.lo.cwiseMin(lower);box.hi=box.hi.cwiseMax(upper);
        box.indices.push_back(i);
    }
    return g;
}

Hit faceHit(const Grid& g,int i,double u,double v){
    auto& f=g.faces.at(i);
    auto& a=g.nodes[f.nodes[0]];
    if(f.axis<0){
        V x=g.nodes[f.nodes[1]]-a,y=g.nodes[f.nodes[2]]-a;
        return {a+(1-v)*u*x+v*y,-x.cross(y).normalized(),i,u,v};
    }
    V point=a+u*(g.nodes[f.nodes[1]]-a)+v*(g.nodes[f.nodes[3]]-a);
    return {point,-f.sign*V::Unit(f.axis),i,u,v};
}
Hit nearest(const Grid& g,V normalized){
    V p=normalized.cwiseProduct(g.extent);
    double best=1e100; Hit hit{};
    // Start in the nearest box. Preserve the original face order on ties,
    // including a hit on the shared edge of two cells.
    if(!g.bins.empty()){
        auto bound=[&](const Grid::FaceBin& b){
            return (p-p.cwiseMax(b.lo).cwiseMin(b.hi)).squaredNorm();
        };
        auto visit=[&](const Grid::FaceBin& b){
            for(int i:b.indices){
                const auto& f=g.faces[i];
                V t=(p-g.nodes[f.nodes[0]]).cwiseQuotient(g.step).cwiseMax(0.).cwiseMin(1.);
                Hit h=faceHit(g,i,t[(f.axis+1)%3],t[(f.axis+2)%3]);
                double d=(p-h.point).squaredNorm();
                if(d<best || (d==best && i<hit.face)){hit=h;best=d;}
            }
        };
        auto first=&g.bins.front();
        double minimum=bound(*first);
        for(auto& b:g.bins){
            double d=bound(b);
            if(d<minimum){first=&b;minimum=d;}
        }
        visit(*first);
        for(auto& b:g.bins)if(&b!=first && bound(b)<=best+1.e-14)visit(b);
        return hit;
    }
    for(int i=0;i<int(g.faces.size());++i){
        auto& f=g.faces[i];
        if(f.axis<0){
            // Closest point on triangle, including the curved return lip.
            V a=g.nodes[f.nodes[0]],x=g.nodes[f.nodes[1]]-a,y=g.nodes[f.nodes[2]]-a;
            V d=p-a;
            double xx=x.squaredNorm(),yy=y.squaredNorm(),xy=x.dot(y),dx=x.dot(d),dy=y.dot(d);
            double det=xx*yy-xy*xy;
            auto test=[&](double s,double r){
                double error=(d-s*x-r*y).squaredNorm();
                if(error<best){best=error;hit=faceHit(g,i,r>=1?0:s/(1-r),r);}
            };
            double s=(dx*yy-dy*xy)/det,r=(dy*xx-dx*xy)/det;
            if(s>=0 && r>=0 && s+r<=1)test(s,r);
            else {
                test(std::clamp(dx/xx,0.,1.),0);
                test(0,std::clamp(dy/yy,0.,1.));
                r=std::clamp((dy-dx+xx-xy)/(xx+yy-2*xy),0.,1.);test(1-r,r);
            }
            continue;
        }
        V t=(p-g.nodes[f.nodes[0]]).cwiseQuotient(g.step).cwiseMax(0.).cwiseMin(1.);
        Hit h=faceHit(g,i,t[(f.axis+1)%3],t[(f.axis+2)%3]);
        double d=(p-h.point).squaredNorm();
        if(d<best){hit=h;best=d;}
    }
    return hit;
}
}
