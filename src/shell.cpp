// Rotation-free triangular shell, normalized diameter, E and density.
#include "model.hpp"
#include <Eigen/SparseCholesky>
#include <Eigen/Eigenvalues>
#include <Spectra/SymEigsShiftSolver.h>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
namespace mf {
using namespace Eigen;
using Sparse=SparseMatrix<double>;
#include "inverse.inl"
Grid shellGrid(const fs::path& file,int grid){
    if(grid<16 || grid>48)throw std::runtime_error("Shell resolution must be 16 to 48");
    Grid g; std::ifstream in(file); std::string line;
    std::vector<V> profile;
    double lastRadius=0,lo=1e6,hi=-lo,radius=0;
    while(std::getline(in,line)){
        std::istringstream row(line.substr(0,line.find('#')));
        row>>std::ws;if(row.eof())continue;
        double r,z,h;
        if(!(row>>r>>z>>h) || !std::isfinite(r+z+h) || r<0 || h<=0 || profile.size()>=60 ||
            (profile.empty()?r!=0:r<=0) || (!profile.empty() && std::hypot(r-lastRadius,z-profile.back().y())<.01))
            throw std::runtime_error("Invalid shell section");
        profile.emplace_back(r,z,h);lastRadius=r;
        radius=std::max(radius,r+h*.5);lo=std::min(lo,z-h*.5);hi=std::max(hi,z+h*.5);
    }
    if(profile.size()<6 || radius<1 || hi-lo>radius)throw std::runtime_error("Invalid shell dimensions");
    g.sourceLength=.002*radius;g.extent=V(1,1,(hi-lo)/(2*radius));
    g.dims=Vector3i(grid,grid,1);g.step=g.extent.cwiseQuotient(g.dims.cast<double>());
    for(auto& p:profile){p.y()-=lo;p/=2*radius;}
    g.section=profile;
    auto node=[&](V p,double a){
        g.nodes.emplace_back(.5+p.x()*cos(a),.5+p.x()*sin(a),p.y());
        g.thickness.push_back(p.z());
    };
    auto tri=[&](int a,int b,int c){g.faces.push_back({{a,b,c,c},-1,1});};
    node(profile.front(),0);
    int prev=0,m=1;
    for(int k=1;k<int(profile.size());++k){
        V a=profile[k-1],b=profile[k];
        int steps=std::max(1,int(std::ceil((b-a).head<2>().norm()*grid)));
        for(int j=1;j<=steps;++j){
            V p=a+(b-a)*(double(j)/steps);
            int n=std::max(8,8*int(std::round(2*pi*p.x()*grid/8)));
            int first=int(g.nodes.size());
            for(int i=0;i<n;++i)node(p,2*pi*i/n);
            if(m==1){for(int i=0;i<n;++i)tri(0,first+i,first+(i+1)%n);}
            else {
                int u=0,v=0;
                while(u<m || v<n){
                    int inner=prev+u%m,outer=first+v%n;
                    if((v+1)*m<=(u+1)*n){++v;tri(inner,outer,first+v%n);}
                    else {++u;tri(inner,outer,prev+u%m);}
                }
            }
            prev=first;m=n;
        }
    }
    if(g.nodes.size()>5500)throw std::runtime_error("Lower shell grid resolution");
    return g;
}
namespace {
struct Facet {
    int a[3];
    V ex,ey,n;
    double area,h;
    Matrix<double,3,2> deriv;
    Matrix<double,3,9> B;
    Facet(const Grid& g,const Face& f){
        for(int i=0;i<3;++i)a[i]=f.nodes[i];
        V u=g.nodes[a[1]]-g.nodes[a[0]],v=g.nodes[a[2]]-g.nodes[a[0]];
        ex=u.normalized();n=u.cross(v);area=n.norm()*.5;
        if(!(area>1.e-10))throw std::runtime_error("Degenerate shell element");
        n.normalize();ey=n.cross(ex);
        h=(g.thickness[a[0]]+g.thickness[a[1]]+g.thickness[a[2]])/3;
        deriv.row(1)<<1/u.norm(),-v.dot(ex)/(v.dot(ey)*u.norm());
        deriv.row(2)<<0,1/v.dot(ey);
        deriv.row(0)=-deriv.row(1)-deriv.row(2);
        for(int i=0;i<3;++i){
            double x=deriv(i,0),y=deriv(i,1);
            B.block<1,3>(0,3*i)=x*ex.transpose();B.block<1,3>(1,3*i)=y*ey.transpose();
            B.block<1,3>(2,3*i)=y*ex.transpose()+x*ey.transpose();
        }
    }
};
using Edge=std::pair<int,int>;
struct Hinge {std::map<int,V> grad;int sides=0;};
struct Assembly {
    std::vector<Facet> tris;
    VectorXd mass;
    Sparse stiffness;
    Matrix3d D;
    Assembly(Grid& g,double nu){
        D<<1,nu,0,nu,1,0,0,0,.5*(1-nu); D/=1-nu*nu;
        int n=int(g.nodes.size())*3;
        mass=VectorXd::Zero(n);stiffness.resize(n,n);
        std::vector<Triplet<double>> trip;
        std::map<Edge,Hinge> edges;
        for(auto& f:g.faces){
            auto& t=tris.emplace_back(g,f);
            double vol=t.area*t.h;
            Matrix<double,9,9> ke=vol*t.B.transpose()*D*t.B;
            for(int i=0;i<9;i++)for(int j=0;j<9;j++)
                trip.emplace_back(3*t.a[i/3]+i%3,3*t.a[j/3]+j%3,ke(i,j));
            for(int k=0;k<3;++k){
                int a=t.a[k],b=t.a[(k+1)%3],c=t.a[(k+2)%3];
                mass.segment<3>(a*3).array()+=vol/3;
                V e=g.nodes[b]-g.nodes[a];
                double r=e.dot(g.nodes[c]-g.nodes[a])/e.squaredNorm();
                V dn=t.n*(e.norm()/(2*t.area));
                auto& hinge=edges[std::minmax(a,b)];hinge.sides++;
                auto add=[&](int i,double s){hinge.grad.emplace(i,V::Zero()).first->second+=s*dn;};
                add(c,1);add(a,r-1);add(b,-r);
            }
        }
        // Reconstruct the change of the curvature tensor from dihedral
        // angle increments on the three edges. Boundary edges are free.
        for(auto& t:tris){
            std::map<int,Matrix3d> terms;
            for(int k=0;k<3;++k){
                int a=t.a[k],b=t.a[(k+1)%3];auto& e=edges.at(std::minmax(a,b));
                if(e.sides!=2)continue;
                V edge=g.nodes[b]-g.nodes[a],m=t.n.cross(edge).normalized();
                double u=m.dot(t.ex),v=m.dot(t.ey);
                V curv=V(u*u,v*v,2*u*v)*(edge.norm()/(2*t.area));
                for(auto& [idx,dn]:e.grad)
                    terms.emplace(idx,Matrix3d::Zero()).first->second.noalias()+=curv*dn.transpose();
            }
            double w=t.area*t.h*t.h*t.h/12;
            for(auto& [i,P]:terms)for(auto& [j,Q]:terms){
                Matrix3d K=w*P.transpose()*D*Q;
                for(int r=0;r<3;r++)for(int c=0;c<3;c++)trip.emplace_back(3*i+r,3*j+c,K(r,c));
            }
        }
        stiffness.setFromTriplets(trip.begin(),trip.end());
        double vol=mass.sum()/3;
        for(int i=0;i<n/3;++i)g.centroid+=g.nodes[i]*(mass[3*i]/vol);
        for(int i=0;i<n/3;++i){
            V d=g.nodes[i]-g.centroid;
            g.inertia+=mass[3*i]*(V::Constant(d.squaredNorm())-d.cwiseProduct(d));
        }
    }
};
// Condense the second-order displacement response of omitted coordinates.
// Split the remaining energy into mixed linear/quadratic squares and
// pure quadratic squares. The mixed terms supply the quadratic force.
std::shared_ptr<Gong> reduce(const Assembly& el,const Modes& out,const Sparse& A,const VectorXd& inv){
    auto law=std::make_shared<Gong>();
    constexpr int n=Gong::order,pairs=n*(n+1)/2;
    int rows=int(A.rows());
    MatrixXd rhs=MatrixXd::Zero(rows,pairs);
    MatrixXd gram=MatrixXd::Zero(pairs,pairs);
    MatrixXd G(3,pairs);
    for(auto& t:el.tris){
        Matrix<double,3,n> x=Matrix<double,3,n>::Zero(),y=x;
        for(int k=0;k<3;k++){
            auto U=out.phi.block<3,n>(3*t.a[k],0);
            x+=t.deriv(k,0)*U;y+=t.deriv(k,1)*U;
        }
        int col=0;
        for(int i=0;i<n;i++)for(int j=0;j<=i;j++){
            V g(x.col(i).dot(x.col(j)),y.col(i).dot(y.col(j)),x.col(i).dot(y.col(j))+y.col(i).dot(x.col(j)));
            G.col(col++)=g*((i==j?.5:1.)/std::sqrt(out.lambda[i]*out.lambda[j]));
        }
        MatrixXd stress=(t.area*t.h*el.D)*G;
        gram.noalias()+=G.transpose()*stress;
        for(int k=0;k<3;k++)
            rhs.middleRows(3*t.a[k],3).noalias()+=t.B.middleCols<3>(3*k).transpose()*stress;
    }
    MatrixXd mixed=out.phi.leftCols(n).transpose()*rhs;
    for(int i=0;i<n;i++)mixed.row(i)/=std::sqrt(out.lambda[i]);
    rhs=inv.asDiagonal()*rhs;
    Sparse H=A;H.diagonal().array()+=1e-8;
    SimplicialLDLT<Sparse> factor(H);
    if(factor.info()!=Success)throw std::runtime_error("Shell static correction failed");
    MatrixXd relax=factor.solve(rhs);
    gram.noalias()-=rhs.transpose()*relax;
    gram=(.5*(gram+gram.transpose())).eval();
    SelfAdjointEigenSolver<MatrixXd> ev(gram);
    if(ev.info()!=Success)throw std::runtime_error("Shell strain reduction failed");
    law->mixed=n;
    auto unpack=[&](int r,const VectorXd& v){
        int k=0;
        for(int i=0;i<n;i++)for(int j=0;j<=i;j++){
            double s=v[k++]*std::sqrt(out.lambda[i]*out.lambda[j])*(i==j?1:.5);
            law->K[r][i][j]=law->K[r][j][i]=s;
        }
    };
    for(int i=0;i<n;i++){
        law->linear[i]=std::sqrt(out.lambda[i]);
        unpack(Gong::rank+i,mixed.row(i).transpose());
    }
    for(int r=0;r<Gong::rank;++r){
        int col=pairs-1-r;
        unpack(r,ev.eigenvectors().col(col)*std::sqrt(std::max(0.,ev.eigenvalues()[col])));
    }
    law->retained=ev.eigenvalues().tail(Gong::rank).sum()/ev.eigenvalues().sum();
    return law;
}
}
Modes solveShell(Grid g,double nu,int count){
    if(count<Gong::order || count>maxModes || g.section.empty())throw std::runtime_error("Shell needs 16-96 modes");
    Assembly el(g,nu);
    VectorXd inv=el.mass.array().sqrt().inverse();
    Sparse& A=el.stiffness;
    for(int j=0;j<int(A.cols());++j)for(Sparse::InnerIterator it(A,j);it;++it)
        it.valueRef()*=inv[j]*inv[it.row()];
    int nev=count+6;
    if(A.rows()<=nev)throw std::runtime_error("Shell grid too small");
    Inverse op(A);
    Spectra::SymEigsShiftSolver<Inverse> eig(op,nev,std::min(int(A.rows()),2*nev+12),-.002);
    eig.init();
    if(eig.compute(Spectra::SortRule::LargestMagn,600,1e-10,Spectra::SortRule::SmallestAlge)<nev)
        throw std::runtime_error("Shell eigenproblem did not converge");
    VectorXd vals=eig.eigenvalues();
    if(!vals.allFinite() || vals.head(6).cwiseAbs().maxCoeff()>1.e-6 || vals[6]<1.e-8)
        throw std::runtime_error("Expected six rigid shell modes");
    Modes out;
    out.rigid=6;out.volume=el.mass.sum()/3;
    out.lambda=vals.tail(count);out.phi=eig.eigenvectors().rightCols(count);
    for(int i=0;i<count;++i){
        auto v=out.phi.col(i);
        out.maxResidual=std::max(out.maxResidual,(A*v-out.lambda[i]*v).norm()/out.lambda[i]);
        v.array()*=inv.array();
    }
    if(!out.phi.allFinite() || out.maxResidual>1.e-4)throw std::runtime_error("Inaccurate shell modes");
    out.gong=reduce(el,out,A,inv);
    out.grid=std::move(g);
    return out;
}
}
