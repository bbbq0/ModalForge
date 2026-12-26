struct Inverse {
    using Scalar=double;
    const Sparse& A;
    SimplicialLDLT<Sparse> factor;
    explicit Inverse(const Sparse& a):A(a){}
    int rows()const{return int(A.rows());}
    int cols()const{return rows();}
    void set_shift(double shift){
        Sparse shifted=A;
        shifted.diagonal().array()-=shift;
        factor.compute(shifted);
        if(factor.info()!=Success) throw std::runtime_error("Sparse factorization failed.");
    }
    void perform_op(const double* x,double* y) const {
        Map<VectorXd> result(y,rows());
        result=factor.solve(Map<const VectorXd>(x,rows()));
    }
};
