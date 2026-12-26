// Free-edge, rectangular MITC4 elements on the flat gong's mid-surface.
// Coordinates, density, E and diameter are normalized as in fem.cpp.
#include "model.hpp"
#include <Eigen/Eigenvalues>
#include <Eigen/SparseCholesky>
#include <Spectra/SymEigsShiftSolver.h>
#include <map>
#include <iostream>
#include <algorithm>
namespace mf {
using namespace Eigen;
using Sparse=SparseMatrix<double>;
#include "inverse.inl"
namespace {
using Quad=std::array<int,4>;
struct Point {
    double N[4],x[4],y[4];
    Matrix<double,3,8> B=Matrix<double,3,8>::Zero();
    Matrix<double,2,12> shear=Matrix<double,2,12>::Zero();
    Point(double a,double b,int k){
        double u=(k&1?1:-1)/std::sqrt(3.),v=(k&2?1:-1)/std::sqrt(3.);
        for(int i=0;i<4;i++){
            double r=i&1?1:-1,s=i&2?1:-1;
            N[i]=(1+r*u)*(1+s*v)/4;
            x[i]=r*(1+s*v)/(2*a);y[i]=s*(1+r*u)/(2*b);
            B(0,2*i)=B(2,2*i+1)=x[i];
            B(1,2*i+1)=B(2,2*i)=y[i];
            // Tie the two transverse shear components at edge midpoints.
            shear(0,3*i)=x[i];shear(0,3*i+1)=-(1+s*v)/4;
            shear(1,3*i)=y[i];shear(1,3*i+2)=-(1+r*u)/4;
        }
    }
};
// Free the in-plane field by minimizing the plane-stress membrane energy
// for each pair of bending coordinates. Only three in-plane gauges are fixed.
std::shared_ptr<Gong> membrane(const std::vector<Quad>& cells,const std::vector<Point>& pts,
                     const Matrix3d& D,double vol,const MatrixXd& modes,const VectorXd& lambda){
    auto law=std::make_shared<Gong>();
    int n=std::min(int(lambda.size()),Gong::order),pairs=n*(n+1)/2;
    int nodes=int(modes.rows()/3);
    const int rows=int(cells.size())*12;
    Sparse B(rows,2*nodes);
    std::vector<Triplet<double>> coeff;
    coeff.reserve(rows*8);
    MatrixXd G(rows,pairs);
    Matrix3d root=D.llt().matrixU();
    root*=std::sqrt(vol/4);
    int k=0;
    int p0=cells.front()[0],p1=cells.front()[1];
    for(auto& c:cells)for(auto& pt:pts){
        double x[Gong::order]{},y[Gong::order]{};
        for(int i=0;i<4;i++){
            int p=c[i];
            for(int j=0;j<n;++j){
                x[j]+=pt.x[i]*modes(3*p,j);
                y[j]+=pt.y[i]*modes(3*p,j);
            }
            for(int d=0;d<2;d++){
                if(p==p0 || (p==p1 && d==1))continue;
                Vector3d col=root*pt.B.col(2*i+d);
                for(int r=0;r<3;r++)coeff.emplace_back(k+r,2*p+d,col[r]);
            }
        }
        int idx=0;
        for(int i=0;i<n;++i)for(int j=0;j<=i;++j){
            Vector3d e(x[i]*x[j],y[i]*y[j],x[i]*y[j]+x[j]*y[i]);
            // Scale for unit modal energy before compressing stress directions.
            G.block<3,1>(k,idx++)=root*e*((i==j?.5:1.)/std::sqrt(lambda[i]*lambda[j]));
        }
        k+=3;
    }
    B.setFromTriplets(coeff.begin(),coeff.end());
    Sparse H=B.transpose()*B;
    for(int i:{2*p0,2*p0+1,2*p1+1})H.coeffRef(i,i)=1;
    SimplicialLDLT<Sparse> factor(H);
    if(factor.info()!=Success)throw std::runtime_error("Gong membrane factorization failed");
    MatrixXd rhs=B.transpose()*G;
    MatrixXd relax=factor.solve(rhs);
    G.noalias()-=B*relax;
    MatrixXd gram=G.transpose()*G;
    SelfAdjointEigenSolver<MatrixXd> ev(gram);
    if(ev.info()!=Success)throw std::runtime_error("Gong stress compression failed");
    int rank=std::min(pairs,Gong::rank);
    law->retained=ev.eigenvalues().tail(rank).sum()/ev.eigenvalues().sum();
    for(int r=0;r<rank;++r){
        int col=pairs-1-r;
        double s=std::sqrt(std::max(0.,ev.eigenvalues()[col]));
        int idx=0;
        for(int i=0;i<n;++i)for(int j=0;j<=i;++j){
            double a=ev.eigenvectors()(idx++,col)*s*std::sqrt(lambda[i]*lambda[j])*(i==j?1:.5);
            law->K[r][i][j]=law->K[r][j][i]=a;
        }
    }
    return law;
}
}
Modes solveGong(Grid g,double nu,int count){
    if(count<1 || count>maxModes || g.dims.z()!=2 || g.extent.z()>.03)
        throw std::runtime_error("Expected a flat XY gong and 1-96 bending modes");
    std::map<std::pair<int,int>,int> ids;
    std::vector<int> mid;
    std::vector<Quad> cells;
    for(auto& p:g.nodes){
        auto key=std::make_pair(int(std::round(p.x()/g.step.x())),int(std::round(p.y()/g.step.y())));
        mid.push_back(ids.emplace(key,int(ids.size())).first->second);
    }
    for(auto& c:g.cells)if(g.nodes[c[0]].z()==0)cells.push_back({mid[c[0]],mid[c[1]],mid[c[2]],mid[c[3]]});
    if(cells.empty() || cells.size()*2!=g.cells.size())throw std::runtime_error("Nonuniform gong section");
    int n=int(ids.size())*3;
    if(n<=count+4)throw std::runtime_error("Increase gong grid resolution");
    double t=g.extent.z(),vol=t*g.step.x()*g.step.y();
    Matrix3d D;D<<1,nu,0,nu,1,0,0,0,.5*(1-nu);
    D/=1-nu*nu;
    std::vector<Point> pts;
    Matrix<double,12,12> K=Matrix<double,12,12>::Zero();
    for(int i=0;i<4;i++){
        pts.emplace_back(g.step.x(),g.step.y(),i);
        auto& p=pts.back();
        Matrix<double,3,12> bend=Matrix<double,3,12>::Zero();
        for(int j=0;j<4;j++)bend.middleCols<2>(3*j+1)=p.B.middleCols<2>(2*j);
        K+=vol/4*((t*t/12)*(bend.transpose()*D*bend)+(5./(12*(1+nu)))*(p.shear.transpose()*p.shear));
    }
    std::vector<Triplet<double>> entries;
    VectorXd mass=VectorXd::Zero(n);
    for(auto& c:cells)for(int i=0;i<12;++i){
        int row=3*c[i/3]+i%3;
        mass[row]+=vol/4*(i%3==0?1:t*t/12);
        for(int j=0;j<12;j++)entries.emplace_back(row,3*c[j/3]+j%3,K(i,j));
    }
    Sparse A(n,n);A.setFromTriplets(entries.begin(),entries.end());
    VectorXd inv=mass.array().sqrt().inverse();
    for(int j=0;j<n;j++)for(Sparse::InnerIterator it(A,j);it;++it)it.valueRef()*=inv[j]*inv[it.row()];
    int nev=count+3;
    Inverse op(A);
    Spectra::SymEigsShiftSolver<Inverse> eig(op,nev,std::min(n,2*nev+16),-.002);
    eig.init();
    if(eig.compute(Spectra::SortRule::LargestMagn,600,1e-10,Spectra::SortRule::SmallestAlge)<nev)
        throw std::runtime_error("Plate modes did not converge");
    Modes out;
    VectorXd lambda=eig.eigenvalues();
    if(!lambda.allFinite() || lambda.head(3).cwiseAbs().maxCoeff()>1e-6 || lambda[3]<=1e-8)
        throw std::runtime_error("Expected three rigid flexural modes");
    out.rigid=3;out.volume=vol*cells.size();out.lambda=lambda.tail(count);
    MatrixXd v=eig.eigenvectors().rightCols(count);
    for(int i=0;i<count;i++){
        auto u=v.col(i);
        out.maxResidual=std::max(out.maxResidual,(A*u-out.lambda[i]*u).norm()/out.lambda[i]);
        u.array()*=inv.array();
    }
    if(!v.allFinite() || out.maxResidual>1e-3)throw std::runtime_error("Gong residual too large");
    out.gong=membrane(cells,pts,D,vol,v,out.lambda);
    out.phi.resize(3*mid.size(),count);
    for(int j=0;j<int(mid.size());++j){
        double z=g.nodes[j].z()-.5*t;
        out.phi.row(3*j)=-z*v.row(3*mid[j]+1);
        out.phi.row(3*j+1)=-z*v.row(3*mid[j]+2);
        out.phi.row(3*j+2)=v.row(3*mid[j]);
    }
    out.grid=std::move(g);
    return out;
}
}
