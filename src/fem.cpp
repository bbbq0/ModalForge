#include "model.hpp"
#include <Eigen/SparseCholesky>
#include <Eigen/Eigenvalues>
#include <Spectra/SymEigsShiftSolver.h>
#include <algorithm>

namespace mf {
using namespace Eigen;
using Sparse = SparseMatrix<double>;
using Mat24 = Matrix<double,24,24>;

// Trilinear 8-node brick in scaled coordinates. E = rho = longest dimension = 1.
// Full 2x2x2 Gauss integration avoids the spurious zero modes of one-point bricks.
static Mat24 brick(const V& h, double nu) {
    const double mu=.5/(1+nu), lam=2*mu*nu/(1-2*nu);
    Matrix<double,6,6> D=Matrix<double,6,6>::Zero();
    D.topLeftCorner<3,3>().setConstant(lam);
    D.diagonal()<<lam+2*mu,lam+2*mu,lam+2*mu,mu,mu,mu;
    Mat24 K=Mat24::Zero();
    auto signs=[](int i){return V((i&1)?1:-1,(i&2)?1:-1,(i&4)?1:-1);};
    for(int k=0;k<8;++k){
        V r=signs(k)/std::sqrt(3.);
        Matrix<double,6,24> B;
        for(int i=0;i<8;++i){
            V s=signs(i), a=V::Ones()+s.cwiseProduct(r);
            double x=.25*s.x()*a.y()*a.z()/h.x();
            double y=.25*s.y()*a.z()*a.x()/h.y();
            double z=.25*s.z()*a.x()*a.y()/h.z();
            B.block<6,3>(0,3*i)<<x,0,0, 0,y,0, 0,0,z, y,x,0, 0,z,y, z,0,x;
        }
        K.noalias()+=B.transpose()*D*B;
    }
    return K*(h.prod()/8.);
}

#include "inverse.inl"

Modes solve(Grid g, double nu, int count){
    if(!(nu>-.95 && nu<.495) || count<1 || count>maxModes)
        throw std::runtime_error("Invalid Poisson ratio or number of modes.");
    Mat24 K=brick(g.step,nu);
    int n=int(3*g.nodes.size());
    VectorXd mass=VectorXd::Zero(n);
    std::vector<Triplet<double>> entries;
    entries.reserve(g.cells.size()*576);
    for(auto& cell:g.cells){
        for(int i=0;i<24;++i){
            int row=3*cell[i/3]+i%3;
            mass[row]+=g.step.prod()/8;
            for(int j=0;j<24;++j)
                entries.emplace_back(row,3*cell[j/3]+j%3,K(i,j));
        }
    }
    Sparse A(n,n);
    A.setFromTriplets(entries.begin(),entries.end());
    entries.clear(); entries.shrink_to_fit();
    VectorXd inv=mass.array().sqrt().inverse();
    for(int j=0;j<n;++j) for(Sparse::InnerIterator it(A,j);it;++it)
        it.valueRef()*=inv[it.row()]*inv[j];

    VectorXd lambda; MatrixXd vectors;
    int nev=std::min(count+6,n);
    if(n<320 || nev>=n/2){
        SelfAdjointEigenSolver<MatrixXd> eig{MatrixXd(A)};
        if(eig.info()!=Success) throw std::runtime_error("Dense eigensolve failed.");
        lambda=eig.eigenvalues().head(nev);
        vectors=eig.eigenvectors().leftCols(nev);
    } else {
        Inverse op(A);
        Spectra::SymEigsShiftSolver<Inverse> eig(op,nev,std::min(n,2*nev+12),-.01);
        eig.init();
        if(eig.compute(Spectra::SortRule::LargestMagn,600,1e-10,Spectra::SortRule::SmallestAlge)<nev)
            throw std::runtime_error("Incomplete mode convergence. Change resolution or request fewer modes.");
        lambda=eig.eigenvalues();
        vectors=eig.eigenvectors();
    }
    Modes out;
    out.volume=mass.sum()/3;
    out.rigid=int((lambda.array().abs()<1e-7).count());
    if(out.rigid!=6 || lambda[0]<-1e-7 || !lambda.allFinite() || !vectors.allFinite())
        throw std::runtime_error("Expected six free rigid modes. Check thickness and connections.");
    out.lambda=lambda.tail(nev-6);
    out.phi=vectors.rightCols(nev-6);
    for(int j=0;j<nev-6;++j){
        auto v=out.phi.col(j);
        double err=(A*v-out.lambda[j]*v).norm()/out.lambda[j];
        out.maxResidual=std::max(out.maxResidual,err);
        v.array()*=inv.array();
    }
    if(out.maxResidual>1e-4) throw std::runtime_error("Residual too large. Try a different resolution.");
    out.grid=std::move(g);
    return out;
}
}
