#pragma once

#include <cmath>

// --------- Helpers ------------ //

__host__ __device__ 
inline void normalize(double3& v)
{
    double length = sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
    v.x /= length;
    v.y /= length;
    v.z /= length;
}

// --------- Virtual Obstacle Class ------------ //
class Obstacle {
public:
    Obstacle();
    virtual ~Obstacle();
    __device__ virtual inline double compute_overlap(Particle &p) = 0;
    __device__ virtual inline void compute_normal_force(Particle &p, double spring_const, double dissipation_const, double& Fx, double& Fy, double& Fz) = 0;
};

// ---------- Plane Obsatcle ------------ //
class Plane : public Obstacle {
public:
    Plane();
    Plane(double3 _origin, double3 _normal) : origin(_origin), normal(_normal) {
        normalize_h(normal);
        normal_signs = make_double3(copysign(1.,normal.x), copysign(1.,normal.y), copysign(1.,normal.y));
    }
    ~Plane();
    void set_params(double3 _origin, double3 _normal) {
        origin = _origin;
        normal = _normal;
        normalize_h(normal);
        normal_signs = make_double3(copysign(1.,normal.x), copysign(1.,normal.y), copysign(1.,normal.y));
    }

    __device__ inline double compute_overlap(Particle &p) override
    {
        // Compute shortest distance between particle center and plane
        double dx = p.x - origin.x;
        double dy = p.y - origin.y;
        double dz = p.z - origin.z;
        double dist = dx*normal.x + dy*normal.y + dz*normal.z;
        // Compute the overlap between the particle and the plane
        return p.r - abs(dist);
    }
    __device__ inline void compute_normal_force(Particle &p, double spring_const, double dissipation_const, double& Fx, double& Fy, double& Fz) override
    {
    // Compute shortest distance between particle center and plane
        double3 d = make_double3(p.x - origin.x, p.y - origin.y, p.z - origin.z);
        d = Multiply(d,normal);
        double overlap = p.radius - abs(d.x+d.y+d.z);
    // Check if the particle is in contact
        if (overlap < 0) return;
    // Compute the normal force
    // Elastic part
        //Normalize d and make it normal direction independent (plane -> particle)
        d = d * normal_signs;
        normalize(d);
        double3 Fn = spring_const*overlap*d;
    // Dissipative part
        double vn = p.vx*normal.x + p.vy*normal.y + p.vz*normal.z;
        Fn -= dissipation_const*vn*normal;
    // Update the forces
        Fx += Fn.x;
        Fy += Fn.y;
        Fz += Fn.z;
    }

// Parameters
    double3 origin;
    double3 normal;
    double3 normal_signs;
};

// --------- Initializer  ------------ //
void init_obstacles(Domain d, Obstacle** obstacles, Obstacle** obstacles_h, int n_obstacles)
{
    if (n_obstacles > 6) {
        std::cerr << "Error: More obstacles than boundary handling currently not implemented! " << std::endl;
        exit(1);
    }
    // allocate memory for boundaries
    double * buf;
    double * buf_h;
    GPU_ERROR(cudaMalloc(&buf, sizeof(Plane)*6));
    GPU_ERROR(cudaMallocHost(&buf_h, sizeof(Plane)*6));
    *obstacles = (Plane*)buf;
    *obstacles_h = (Plane*)buf_h;

    // Initialize the boundaries
    Plane* p = *obstacles;
    Plane* p_h = *obstacles_h;
    // Bottom
    p_h[0].set_params(make_double3(0,0,d.zmin), make_double3(0,0,1));
    // Top
    p_h[1].set_params(make_double3(0,0,d.zmax), make_double3(0,0,-1));
    // Left
    p_h[2].set_params(make_double3(d.xmin,0,0), make_double3(1,0,0));
    // Right
    p_h[3].set_params(make_double3(d.xmax,0,0), make_double3(-1,0,0));
    // Front
    p_h[4].set_params(make_double3(0,d.ymin,0), make_double3(0,1,0));
    // Back
    p_h[5].set_params(make_double3(0,d.ymax,0), make_double3(0,-1,0));
}