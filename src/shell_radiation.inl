// Static unbaffled screen approximation on the curved triangular mesh.
// Weak Laplace hypersingular operator W = curl^T V curl. A continuous
// piecewise-linear jump goes to zero at the open edge of the return lip.
static void shellRadiation(const Body& body,std::vector<FaceSample>& faces){
    auto& m=*body.modes;auto& g=m.grid;
    int modes=int(body.bank.tones.size()),n=int(g.nodes.size());
    double size=body.spec.size;
    struct Panel {B center,curl[3];int id[3];double area;};
    std::vector<Panel> panels;
    std::vector<int> id(n,-1);
    int free=0;
    // Vertices are ordered by profile ring. A different ring can share the lip's depth.
    int lip=n;
    while(lip>0){
        auto& v=g.nodes[lip-1];
        if(std::abs(v.z()-g.section.back().y())>1.e-10 ||
            std::abs(std::hypot(v.x()-.5,v.y()-.5)-g.section.back().x())>1.e-10)break;
        --lip;
    }
    for(int k=0;k<lip;k++)id[k]=free++;
    Eigen::MatrixXd H=Eigen::MatrixXd::Zero(free,free),rhs=Eigen::MatrixXd::Zero(free,modes);
    auto xyz=[](V p){return B(float(p.x()),float(p.y()),float(p.z()));};
    for(auto& f:g.faces){
        auto& t=panels.emplace_back();
        V v[3];
        for(int i=0;i<3;++i){t.id[i]=id[f.nodes[i]];v[i]=(g.nodes[f.nodes[i]]-g.centroid)*size;}
        V normal=(v[1]-v[0]).cross(v[2]-v[0]);t.area=normal.norm()/2;normal.normalize();
        t.center=xyz((v[0]+v[1]+v[2])/3);
        auto& patch=faces.emplace_back();patch.p=t.center;patch.normal=xyz(normal);
        // Integral of the curl of a hat function is half its opposite edge.
        for(int i=0;i<3;++i)t.curl[i]=xyz((v[(i+1)%3]-v[(i+2)%3])*.5);
        for(int j=0;j<modes;++j){
            V velocity=V::Zero();
            for(int i=0;i<3;++i)velocity+=m.phi.col(body.bank.tones[j].column).segment<3>(3*f.nodes[i]);
            double load=t.area*velocity.dot(normal)/9;
            for(int k:t.id)if(k>=0)rhs(k,j)+=load;
        }
    }
    for(int i=0;i<int(panels.size());++i){
        auto& a=panels[i];
        for(int j=0;j<=i;++j){
            auto& b=panels[j];
            // Finite panel radius regularizes the singular centroid kernel.
            double kernel=1/(4*pi*std::sqrt((a.center-b.center).length2()+.055*(a.area+b.area)));
            for(int k=0;k<3;++k)if(a.id[k]>=0)for(int l=0;l<3;++l)if(b.id[l]>=0){
                double h=kernel*a.curl[k].dot(b.curl[l]);
                H(a.id[k],b.id[l])+=h;
                if(i!=j)H(b.id[l],a.id[k])+=h;
            }
        }
    }
    Eigen::LLT<Eigen::MatrixXd> factor(H);
    if(factor.info()!=Eigen::Success)throw std::runtime_error("Shell radiation solve failed");
    factor.solveInPlace(rhs);
    for(int i=0;i<int(panels.size());++i){
        auto& t=panels[i];
        for(int j=0;j<modes;++j){
            double jump=0;
            for(int k:t.id)if(k>=0)jump+=rhs(k,j);
            faces[i].flux[j]=float(t.area*jump/3);
        }
    }
}
