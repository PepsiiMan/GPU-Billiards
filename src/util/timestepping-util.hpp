#pragma once

#include "./general-util.hpp"
#include "./simulation-util.hpp"

#define CUTOFF_VELOCITY 1e-2

// ===================== Device Function for Ball Force addaption =====================
__device__
inline void add_collsion_force_torque_pair(const Ball& p1, const Ball& p2, 
                                        const double& spring_const, const double& dissipation_const,
                                        const double& friction_const, const double& restitution_const, 
                                        double& Fx, double& Fy, double& Fz, 
                                        double& Tx, double& Ty, double& Tz, [[maybe_unused]] double dt = 0.0, 
                                        [[maybe_unused]] double* inner_energy1 = nullptr, [[maybe_unused]] double* inner_energy2 = nullptr){
    // Compute distance between the Balls
    double dx = p1.x - p2.x;
    double dy = p1.y - p2.y;
    double dz = p1.z - p2.z;
    double d = sqrt(dx*dx + dy*dy + dz*dz);
   
    // ---------- Calculate Normal Force ----------
    // Compute overlap
    double overlap = (p1.r + p2.r) - d;
    if (overlap > 0){
        // Nomralize the distance vector
        double d_inv = 1. / d;
        dx *= d_inv; dy *= d_inv; dz *= d_inv;
        // Compute Spring force
        double Fn_x = spring_const * overlap * dx;
        double Fn_y = spring_const * overlap * dy;
        double Fn_z = spring_const * overlap * dz;
        // Compute Damping force
        double dvx = p1.vx - p2.vx;
        double dvy = p1.vy - p2.vy;
        double dvz = p1.vz - p2.vz;
        double dot_product = dx*dvx + dy*dvy + dz*dvz;
        Fn_x -= dissipation_const * dot_product * dx;
        Fn_y -= dissipation_const * dot_product * dy;
        Fn_z -= dissipation_const * dot_product * dz;

        #ifdef DEBUG
            // Compute Inner Energy
            double inner_energy_half = 0.5 * 0.5 * dissipation_const * dot_product * dot_product * dt;
            *inner_energy1 += inner_energy_half;
            *inner_energy2 += inner_energy_half;
        #endif

        // ---------- Calculate Tangential Force ----------
        // Compute relative surface velocity
        double v_surf_x = dvx - dx * dot_product 
                                + dy * (p1.r * p1.wz + p2.r * p2.wz) 
                                - dz * (p1.r * p1.wy + p2.r * p2.wy);
        double v_surf_y = dvy - dy * dot_product
                                + dz * (p1.r * p1.wx + p2.r * p2.wx) 
                                - dx * (p1.r * p1.wz + p2.r * p2.wz);
        double v_surf_z = dvz - dz * dot_product
                                + dx * (p1.r * p1.wy + p2.r * p2.wy) 
                                - dy * (p1.r * p1.wx + p2.r * p2.wx);
        double v_surf = sqrt(v_surf_x*v_surf_x + v_surf_y*v_surf_y + v_surf_z*v_surf_z);
        double v_surf_inv = 1./v_surf;
        // Compute Tangential force  
        double tmp = min(restitution_const * v_surf, friction_const * sqrt(Fn_x*Fn_x + Fn_y*Fn_y + Fn_z*Fn_z));
        double Ft_x = -tmp * v_surf_x * v_surf_inv;
        double Ft_y = -tmp * v_surf_y * v_surf_inv;
        double Ft_z = -tmp * v_surf_z * v_surf_inv;

        // ---------- Add Forces to Balls ----------
        Fx += Fn_x + Ft_x;
        Fy += Fn_y + Ft_y;
        Fz += Fn_z + Ft_z;

        // ---------- Calculate Torque and Add to Balls ----------
        Tx -= p1.r * (dy * Ft_z - dz * Ft_y);
        Ty -= p1.r * (dz * Ft_x - dx * Ft_z);
        Tz -= p1.r * (dx * Ft_y - dy * Ft_x);
    }
}

// ===================== Device Functions for Particle quantity Integration =====================

__device__
inline void integrate_ball_preforce_VelVer(Ball& b, const double& dt){
    // Update the particles positions for t + dt
        b.x += b.vx * dt + (b.ax * dt * dt) * 0.5;
        b.y += b.vy * dt + (b.ay * dt * dt) * 0.5;
        b.z += b.vz * dt + (b.az * dt * dt) * 0.5;
    // Update the particles velocities for t + dt/2 
        b.vx += (b.ax*0.5)*dt; b.vy += (b.ay*0.5)*dt; b.vz += (b.az*0.5)*dt;
}

__device__
inline void integrate_ball_preforce_Euler(Ball& b, const double& dt){
    // Update the particles positions for t + dt
        b.x += b.vx * dt;
        b.y += b.vy * dt;
        b.z += b.vz * dt;
}

__device__
inline void integrate_ball_postforce_VelVer(Ball& b, const double& dt, 
                                            const double& ax, const double& ay, const double& az,
                                            const double& Tx, const double& Ty, const double& Tz){
    // Update the particles accelerations for t + dt    
        b.ax = ax; b.ay = ay; b.az = az;
    // Update the particles velocities for t + dt from previous intermittened step and new acceleration
        b.vx += (ax*0.5)*dt; b.vy += (ay*0.5)*dt; b.vz += (az*0.5)*dt;
    // Update the particles angular velocities for t + dt from previous step and new torque
        b.wx += (Tx*b.I_inv)*dt; b.wy += (Ty*b.I_inv)*dt; b.wz += (Tz*b.I_inv)*dt;
    // Update the particles quaternions for t + dt from previous step and new angular velocities
        double wq0, wq1, wq2, wq3;
        quaternion_multiply(0.0, b.wx, b.wy, b.wz, b.q0, b.q1, b.q2, b.q3, wq0, wq1, wq2, wq3);
        b.q0 += 0.5*wq0*dt; b.q1 += 0.5*wq1*dt; b.q2 += 0.5*wq2*dt; b.q3 += 0.5*wq3*dt;
        // Normalize the quaternion
        normalize_quaternion(b.q0, b.q1, b.q2, b.q3);
}

__device__
inline void integrate_ball_postforce_Euler(Ball& b, const double& dt, 
                                            const double& ax, const double& ay, const double& az,
                                            const double& Tx, const double& Ty, const double& Tz){
    // Update the particles accelerations for t    
        b.ax = ax; b.ay = ay; b.az = az;
    // Update the particles velocities for t + dt from previous step and new acceleration
        b.vx += ax*dt; b.vy += ay*dt; b.vz += az*dt;
    // Update the particles angular velocities for t + dt from previous step and new torque
        b.wx += (Tx*b.I_inv)*dt; b.wy += (Ty*b.I_inv)*dt; b.wz += (Tz*b.I_inv)*dt;
    // Update the particles quaternions for t + dt from previous step and new angular velocities
        double wq0, wq1, wq2, wq3;
        quaternion_multiply(0.0, b.wx, b.wy, b.wz, b.q0, b.q1, b.q2, b.q3, wq0, wq1, wq2, wq3);
        b.q0 += 0.5*wq0*dt; b.q1 += 0.5*wq1*dt; b.q2 += 0.5*wq2*dt; b.q3 += 0.5*wq3*dt;
        // Normalize the quaternion
        normalize_quaternion(b.q0, b.q1, b.q2, b.q3);
}

//===================== Boundray handling =====================

__device__
inline void compute_force_torque_particle_to_plane(const Ball& b, 
                                        const double& spring_const, const double& dissipation_const,
                                        const double& friction_const, const double& rolling_friction_const,  
                                        const double& restitution_const,
                                        const double3& contact_normal, const double3& v_surf_components, const double& overlap,
                                        double& Fx, double& Fy, double& Fz, 
                                        double& Tx, double& Ty, double& Tz,
                                        [[maybe_unused]] double dt = 0.0, [[maybe_unused]] double* inner_energy = nullptr){
        // - Compute normal force -
        // Fn = k * overlap - c * v_n
        double dot_product = b.vx * contact_normal.x + b.vy * contact_normal.y + b.vz * contact_normal.z;
        double Fn_x = (spring_const * overlap - dissipation_const * dot_product) * contact_normal.x;
        double Fn_y = (spring_const * overlap - dissipation_const * dot_product) * contact_normal.y;
        double Fn_z = (spring_const * overlap - dissipation_const * dot_product) * contact_normal.z;
        Fx += Fn_x; Fy += Fn_y; Fz += Fn_z;
        // - Compute tangential force -
            // - Compute relative surface velocity
            // v_surf = v_t - dx x rw
        double rw_x = b.r * b.wx; double rw_y = b.r * b.wy; double rw_z = b.r * b.wz;
        double v_surf_x = b.vx * v_surf_components.x + contact_normal.y * rw_z - contact_normal.z * rw_y;
        double v_surf_y = b.vy * v_surf_components.y + contact_normal.z * rw_x - contact_normal.x * rw_z;
        double v_surf_z = b.vz * v_surf_components.z + contact_normal.x * rw_y - contact_normal.y * rw_x;
        double v_surf_norm = sqrt(v_surf_x*v_surf_x + v_surf_y*v_surf_y + v_surf_z*v_surf_z); 
        double v_ball_norm = sqrt(b.vx*b.vx + b.vy*b.vy + b.vz*b.vz);
            // - Compute tangential force -
            double Ft_x = 0.0, Ft_y = 0.0, Ft_z = 0.0;
            double Fn_norm = sqrt(Fn_x*Fn_x + Fn_y*Fn_y + Fn_z*Fn_z);
        if(v_surf_norm > 1e-16){
            // Static Friction
            // F_t = - v_surf * min(restitution_const * |v_surf|, friction_const * |Fn|)
            double v_surf_inv = 1./v_surf_norm;
            double min_Ft_coeff = min(restitution_const * v_surf_norm, friction_const * Fn_norm);
            Ft_x -= min_Ft_coeff * v_surf_x * v_surf_inv;
            Ft_y -= min_Ft_coeff * v_surf_y * v_surf_inv;
            Ft_z -= min_Ft_coeff * v_surf_z * v_surf_inv;
        }
        double torque_dir = -1.0;
        
        if(v_ball_norm > 1e-16){
            // Rolling Resistance
            double v_ball_inv = 1./v_ball_norm;
            double tmp_x = -rolling_friction_const * Fn_norm * b.vx * v_ball_inv;
            double tmp_y = -rolling_friction_const * Fn_norm * b.vy * v_ball_inv;
            double tmp_z = -rolling_friction_const * Fn_norm * b.vz * v_ball_inv;

            if(tmp_x*tmp_x+tmp_y*tmp_y+tmp_z*tmp_z > Ft_x*Ft_x+Ft_y*Ft_y+Ft_z*Ft_z){
                Ft_x = tmp_x; Ft_y = tmp_y; Ft_z = tmp_z;
                torque_dir = 1.0;
            }
        }
        
        Fx += Ft_x; Fy += Ft_y; Fz += Ft_z;

        // - Compute torque -
        // T = -/+ r * (dx x F_t)
        Tx += torque_dir * b.r * (contact_normal.y * Ft_z - contact_normal.z * Ft_y);
        Ty += torque_dir * b.r * (contact_normal.z * Ft_x - contact_normal.x * Ft_z);
        Tz += torque_dir * b.r * (contact_normal.x * Ft_y - contact_normal.y * Ft_x);        

        #ifdef DEBUG
            // - Compute Inner Energy -
                // through dissipation
            double tmp = b.vx * contact_normal.x + b.vy * contact_normal.y + b.vz * contact_normal.z;
            *inner_energy += 0.5 * dissipation_const * tmp * tmp * dt;
                // through tangential forces
            double Ft_norm = sqrt(Ft_x*Ft_x + Ft_y*Ft_y + Ft_z*Ft_z);
            v_ball_norm = sqrt(b.vx*b.vx + b.vy*b.vy + b.vz*b.vz);
            *inner_energy += 0.5 * Ft_norm * v_ball_norm * dt; 
        #endif
}

__device__
inline void add_boundary_collision(const Ball& b, const Table* t, 
                                            const double& spring_const, const double& dissipation_const,
                                            const double friction_const, const double rolling_friction_const,  
                                            const double restitution_const, 
                                            double& Fx, double& Fy, double& Fz, 
                                            double& Tx, double& Ty, double& Tz,
                                            [[maybe_unused]] double dt = 0.0, [[maybe_unused]] double* inner_energy = nullptr){
    
    static const double3 xy_components = {1.0, 1.0, 0.0};
    static const double3 xz_components = {1.0, 0.0, 1.0};
    static const double3 yz_components = {0.0, 1.0, 1.0};

    static const double3 x_normal = {1.0, 0.0, 0.0};
    static const double3 y_normal = {0.0, 1.0, 0.0};
    static const double3 z_normal = {0.0, 0.0, 1.0};
    static const double3 x_normal_neg = {-1.0, 0.0, 0.0};
    static const double3 y_normal_neg = {0.0, -1.0, 0.0};
    static const double3 z_normal_neg = {0.0, 0.0, -1.0};

    double overlap;
    // Xmin
    overlap = b.r - (b.x - t->xmin);
    if (overlap > 0){
        #ifdef DEBUG
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    x_normal, yz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz, dt, inner_energy);
        #else
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    x_normal, yz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz);
        #endif
        
    }
    // Xmax
    overlap = b.r - (t->xmax - b.x);
    if (overlap > 0){
        #ifdef DEBUG
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    x_normal_neg, yz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz, dt, inner_energy);
        #else
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    x_normal_neg, yz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz);
        #endif
    }
    // Ymin
    overlap = b.r - (b.y - t->ymin);
    if (overlap > 0){
        #ifdef DEBUG
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    y_normal, xz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz, dt, inner_energy);
        #else
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    y_normal, xz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz);
        #endif
    }
    // Ymax
    overlap = b.r - (t->ymax - b.y);
    if (overlap > 0){
        #ifdef DEBUG
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    y_normal_neg, xz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz, dt, inner_energy);
        #else
            compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                    friction_const, rolling_friction_const, restitution_const, 
                                                    y_normal_neg, xz_components, overlap,
                                                    Fx, Fy, Fz, Tx, Ty, Tz);
        #endif
    }
    
    // Zmax
    overlap = b.r - (t->zmax - b.z);
    if (overlap > 0){
            #ifdef DEBUG
                compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                        friction_const, rolling_friction_const, restitution_const, 
                                                        z_normal_neg, xy_components, overlap,
                                                        Fx, Fy, Fz, Tx, Ty, Tz, dt, inner_energy);
            #else
                compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                        friction_const, rolling_friction_const, restitution_const, 
                                                        z_normal_neg, xy_components, overlap,
                                                        Fx, Fy, Fz, Tx, Ty, Tz);
            #endif
    }    

    // Handle Pockets
    // 1. Apply attracting force to balls close to a pocket
    // 2. Check if the ball is over a pocket
    // If it is, no zmin boundary is applied
    bool over_pocket = false;
    for(int i = 0; i < t->num_pockets; ++i){
        const Pocket& pocket = t->pockets[i];
        double dx = pocket.x - b.x;
        double dy = pocket.y - b.y;
        double d = sqrt(dx*dx + dy*dy);
        //Check if the ball is close to a pocket
        if (d < pocket.r * t->force_field_reach && d > 1e-2){
            Fx += t->force_field_strength * dx/(d*d);
            Fy += t->force_field_strength * dy/(d*d);
        }
        //Check if the ball is over a pocket
        double h = b.z - t->zmin;
        if (d < pocket.r - sqrt(b.r*b.r - h*h) || b.z < t->zmin)
            over_pocket = true;
    }

    // Zmin
    if (!over_pocket){
        overlap = b.r - (b.z - t->zmin);
        if (overlap > 0){
            #ifdef DEBUG
                compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                        friction_const, rolling_friction_const, restitution_const, 
                                                        z_normal, xy_components, overlap,
                                                        Fx, Fy, Fz, Tx, Ty, Tz, dt, inner_energy);
            #else
                compute_force_torque_particle_to_plane(b, spring_const, dissipation_const, 
                                                        friction_const, rolling_friction_const, restitution_const, 
                                                        z_normal, xy_components, overlap,
                                                        Fx, Fy, Fz, Tx, Ty, Tz);
            #endif
        }
    }

    
}

//===================== Kernel for Total Energy Computation =====================

__global__
void calc_total_energy(Ball* balls, size_t n_parts, double spring_const, const double* inner_energies, const Table* t, double* total_energy) {
    double part_energy;

    for(size_t i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < n_parts; 
        i += blockDim.x * gridDim.x) {
        double m = 1.0 / balls[i].m_inv;
        // Compute kinetic energy for each Ball
        // E_kin = 0.5 * m * v^2
        part_energy = 0.5 * m
                    * (balls[i].vx * balls[i].vx + balls[i].vy * balls[i].vy + balls[i].vz * balls[i].vz);

        // Compute potential energy for each Ball
        // E_pot = m * g * h
        part_energy += m * abs(t->gravity.x * (balls[i].x - t->xmin) + t->gravity.y * (balls[i].y - t->ymin) + t->gravity.z * (balls[i].z - t->zmin));

        // Compute rotational energy for each Ball
        // E_rot = 0.5 * I * w^2
        part_energy += 0.5 * (balls[i].wx * balls[i].wx + balls[i].wy * balls[i].wy + balls[i].wz * balls[i].wz) / balls[i].I_inv;

        // Compute spring energy for each Ball pair
        // E_spring = 0.5 * spring_const * D^2 (D -> defromation of spring)
        // E_spring = 0.5 * spring_const * (r1 + r2 - d)^2
        for(size_t j = i+1; j < n_parts; ++j) {
            double dx = balls[i].x - balls[j].x;
            double dy = balls[i].y - balls[j].y;
            double dz = balls[i].z - balls[j].z;
            double d = sqrt(dx*dx + dy*dy + dz*dz);
            double overlap = balls[i].r + balls[j].r - d;
            if (overlap > 0)
                part_energy += 0.5 * spring_const * overlap * overlap;
        }
        // Add inner energy
        // E_inner = F_dissipation(x) dx
        part_energy += inner_energies[i];

        // Reduce All computed Energies into one global variable
        atomicAdd(total_energy, part_energy);
    }
}