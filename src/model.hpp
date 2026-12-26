#pragma once
#include <Eigen/Core>
#include <array>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <vector>
#include <memory>

namespace mf {
namespace fs = std::filesystem;
using V = Eigen::Vector3d;
using Cell = std::array<int,8>;
constexpr double pi = 3.141592653589793;
constexpr int rate = 48000, maxModes = 96;
struct Face {
    std::array<int,4> nodes;
    int axis, sign;
};
struct Grid {
    V extent, step;
    // Non-empty only for triangulated mid-surfaces. Profile is (r,z,h).
    std::vector<V> section;
    std::vector<double> thickness;
    V centroid=V::Zero(),inertia=V::Zero();
    Eigen::Vector3i dims;
    double sourceLength;
    std::vector<V> nodes;
    std::vector<Cell> cells;
    std::vector<Face> faces;
    // Bounds of small groups of voxel faces for moving contact queries.
    struct FaceBin { V lo,hi; std::vector<int> indices; };
    std::vector<FaceBin> bins;
};
struct Material {
    const char* name;
    double young, density, poisson, alpha, beta;
};
inline constexpr Material presets[] = {
    {"Aluminum",69e9,2700,.33,5,1.2e-8},
    {"Steel",200e9,7850,.30,3,8e-9},
    {"Brass",100e9,8500,.34,6,1.4e-8},
    {"Glass",68e9,2500,.22,8,2e-8},
    {"Wood",11e9,700,.32,28,1.8e-7},
    {"Polymer",2.4e9,1150,.36,55,3e-7},
    {"Ceramic",65e9,2400,.23,11,2.6e-8},
    {"Bronze",108e9,8800,.34,1.45,7.5e-9}
};
struct Gong {
    static constexpr int order=16,rank=24;
    // Each extra square contains a linear strain from shell curvature.
    int mixed=0;
    double linear[order]{};
    double retained=0;
    alignas(16) double K[rank+order][order][order]{};
};
struct Modes {
    std::shared_ptr<Gong> gong;
    Grid grid;
    Eigen::VectorXd lambda;
    Eigen::MatrixXd phi;
    double maxResidual=0, volume=0;
    int rigid=0;
};
struct Hit {
    V point, direction;
    int face;
    double u,v;
};
Grid voxelize(const fs::path&, int resolution);
Grid shellGrid(const fs::path&,int grid);
Modes solveShell(Grid,double poisson,int count);
Modes solveGong(Grid,double poisson,int count);
Modes solve(Grid, double poisson, int count);
Hit nearest(const Grid&, V normalized);
Hit faceHit(const Grid&, int face, double u, double v);
}
