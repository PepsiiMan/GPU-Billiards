#pragma once

#include <assert.h>

#include "./util/timestepping-util.hpp"
//#include "./util/obstacles.hpp"

__global__ 
void firstIntegrationStep(Ball *b, const size_t num_balls, const double dt){
    // first Integration step following the Velocity Verlet/ Leapfrog Algorithm:

    // For each particle:
    for(int i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < num_balls; 
        i += blockDim.x * gridDim.x) {

        if(b[i].pocketed){ continue; }
        
        integrate_ball_preforce_Euler(b[i], dt);
    }
}

__global__
void updateNeighborList(Ball* b, size_t num_balls, const Table* table, 
                            int* balls_int, int* cells, int3 num_cells, double3 cell_side_length_inv){
    // Update the neighbor list
    for(int i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < num_balls; 
        i += blockDim.x * gridDim.x){

            if(b[i].pocketed){ continue; }
            // particle belongs to cell number c
            // int c = b[i].x / cell_size + b[i].y / cell_size + b[i].z / cell_size I will think about this tomorrow with pen and paper

            int c = __double2int_rd((b[i].x - table->xmin) * cell_side_length_inv.x) 
                    + __double2int_rd((b[i].y - table->ymin) * cell_side_length_inv.y) * num_cells.x 
                    + __double2int_rd((b[i].z - table->zmin) * cell_side_length_inv.z) * num_cells.x * num_cells.y;

            // Swap the particle with the first particle in the cell atomically
            // atomicExch returns the value that was in the cell before the exchange
            // writing the old value of the cell into the particle does not have to be atomic
            balls_int[i] = atomicExch(&cells[c], i);
        }
}

__global__
void secondIntegrationStep(Ball* b, size_t num_balls, const double dt, 
                                        const double spring_const, const double dissipation_const, 
                                        const double friction_const, const double rolling_friction_const,  
                                        const double restitution_const,
                                        const Table* table, 
                                        //Obsatcle** obstacles, int num_obstacles,
                                        int* balls_int, int* cells, const int3 num_cells, double3 cell_side_length_inv, 
                                        [[maybe_unused]] double* inner_energies = nullptr){
    // Update the particles accelerations for t + dt
    // From recalculated forces on the particles
    // Here only particle-particle (Point Masses) forces: Leanard-Jones Potential
    // AND:
    // Second Integration step following the Velocity Verlet/ Leapfrog Algorithm:

    // For each particle:
    for(int my_part_idx = threadIdx.x + blockIdx.x * blockDim.x; 
        my_part_idx < num_balls; 
        my_part_idx += blockDim.x * gridDim.x) {

        if(b[my_part_idx].pocketed){ continue; }
        
    // Update the particles accelerations for t + dt
        double ax = 0.; double ay = 0.; double az = 0.;
        double Tx = 0.; double Ty = 0.; double Tz = 0.;
    
    // ------- Interaction with other particles ------- //

    // Compute the cell index of the cell that the particle belongs to
        int own_cell_x = __double2int_rd((b[my_part_idx].x - table->xmin) * cell_side_length_inv.x);
        int own_cell_y = __double2int_rd((b[my_part_idx].y - table->ymin) * cell_side_length_inv.y);
        int own_cell_z = __double2int_rd((b[my_part_idx].z - table->zmin) * cell_side_length_inv.z);
        
    // Loop over all neighboring cells
        for (int k : {-1, 0, 1}){
            int next_cell_z = own_cell_z + k;
            if (next_cell_z < 0 || next_cell_z >= num_cells.z){ continue;}
            for (int j : {-1, 0, 1}){
                int next_cell_y = own_cell_y + j;
                if (next_cell_y < 0 || next_cell_y >= num_cells.y){ continue;}
                for (int i : {-1, 0, 1}){
                    int next_cell_x = own_cell_x + i;
                    if (next_cell_x < 0 || next_cell_x >= num_cells.x){ continue;}
                    
                    int cell = next_cell_x + next_cell_y * num_cells.x + next_cell_z * num_cells.x * num_cells.y;
                    int curr = cells[cell];
                    while (curr != -1){
                        if (my_part_idx != curr){
                            #if defined(DEBUG)
                                add_collsion_force_torque_pair(b[my_part_idx], b[curr], 
                                                                spring_const, dissipation_const, 
                                                                friction_const, restitution_const,
                                                                ax, ay, az, 
                                                                Tx, Ty, Tz, dt, 
                                                                &inner_energies[my_part_idx], &inner_energies[curr]);
                            #else
                                add_collsion_force_torque_pair(b[my_part_idx], b[curr], 
                                                                spring_const, dissipation_const, 
                                                                friction_const, restitution_const,
                                                                ax, ay, az,
                                                                Tx, Ty, Tz);
                            #endif
                        }
                        curr = balls_int[curr];
                    }
                }
            }
        }
        // ------- Interaction with the walls ------- //
        #if defined(DEBUG)
            add_boundary_collision(b[my_part_idx], table, 
                                            spring_const, dissipation_const, 
                                            friction_const, rolling_friction_const, restitution_const,
                                            ax, ay, az, 
                                            Tx, Ty, Tz,
                                            dt, &inner_energies[my_part_idx]);
        #else
            add_boundary_collision(b[my_part_idx], table, 
                                            spring_const, dissipation_const, 
                                            friction_const, rolling_friction_const, restitution_const,
                                            ax, ay, az, 
                                            Tx, Ty, Tz);
        #endif

        // ------- Interaction with obstacles ------- //
        /* Not functional at moment
        for (int i = 0; i < num_obstacles; i++)
            *obstacles[i].compute_normal_force(b[my_part_idx], spring_const, dissipation_const, dt, ax, ay, az);
        */
        // Addjust Forces to Accelerations (Multiply by inverse mass of particle)
        ax *= b[my_part_idx].m_inv; ay *= b[my_part_idx].m_inv; az *= b[my_part_idx].m_inv;
        
        // ----------------- Gravity ----------------- //
        ax += table->gravity.x; ay += table->gravity.y; az += table->gravity.z;

        // Update the particles quantities for t + dt    
            integrate_ball_postforce_Euler(b[my_part_idx], dt, ax, ay, az, Tx, Ty, Tz);

        // Introduce a velocity cutoff for transversal movement
            //enforce_velocity_cutoff(b[my_part_idx]);

        // Handle pocketed Ball
        if(b[my_part_idx].z + b[my_part_idx].r < table->zmin){
            b[my_part_idx].pocketed = true;
            if(my_part_idx != 0) b[my_part_idx].r = 0.0;
            b[my_part_idx].x = -1.0; b[my_part_idx].y = 0.0; b[my_part_idx].z = 0.0;
        }
    }
}
/*
__global__
void update_orientations(Ball* b, size_t nParts){
    // Update the particles orientations
    for(int i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < nParts; 
        i += blockDim.x * gridDim.x) {
            //b[i].ox = 0.0; b[i].oy = 0.0; b[i].oz = 1.0;
            //rotate_orientation(b[i].q0, b[i].q1, b[i].q2, b[i].q3, b[i].ox, b[i].oy, b[i].oz);
            rotate_ball_orientation(b[i].q0, b[i].q1, b[i].q2, b[i].q3, b[i].ox, b[i].oy, b[i].oz);
    }
}
*/

__global__
void enforce_velocity_cutoff(Ball* balls, size_t num_balls){
    // Set translational and angular velocities to zero if they are below a certain threshold
    // For each particle:
    for(int i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < num_balls; 
        i += blockDim.x * gridDim.x) {

        Ball& b = balls[blockIdx.x];    
        if (b.vx*b.vx+b.vy*b.vy+b.vz*b.vz < CUTOFF_VELOCITY*CUTOFF_VELOCITY 
                //&& b.ax*b.ax+b.ay*b.ay < 1e-3
                //&& b.wx*b.wx+b.wy*b.wy+b.wz*b.wz < CUTOFF_VELOCITY*CUTOFF_VELOCITY 
        ){
            b.vx = 0.0; b.vy = 0.0;
            b.wx = 0.0; b.wy = 0.0; b.wz = 0.0;
        }
    }
}



inline void compute_timestep(Ball* b, size_t num_balls, 
                                const SimulationParameters& sp, const Table* table, 
                                int* balls_int, int* cells,
                                const size_t& numBlocks, const size_t& numThreadsPerBlock, [[maybe_unused]] double* inner_energies = nullptr){
    // Update positions (Fullstep) and velocities (Halfstep)
    firstIntegrationStep<<<numBlocks, numThreadsPerBlock>>>(b, num_balls, sp.dt);
    GPU_ERROR(cudaPeekAtLastError());
    // reset cells array to -1
    GPU_ERROR(cudaMemset(cells, -1, sizeof(int) * sp.num_cells_total));
    // recompute neighborlist
    updateNeighborList<<<numBlocks, numThreadsPerBlock>>>(b, num_balls, table, balls_int, cells, sp.num_cells, sp.cell_side_length_inv);
    // compute forces
    #if defined(DEBUG)
        secondIntegrationStep<<<numBlocks, numThreadsPerBlock>>>(b, num_balls, sp.dt, 
                                                                sp.spring_const, sp.dissipation_const, 
                                                                sp.friction_const, sp.rolling_friction_const, sp.restitution_const,
                                                                table, 
                                                                //obstacles, num_obstacles,
                                                                balls_int, cells, sp.num_cells, sp.cell_side_length_inv, inner_energies);
    #else
        secondIntegrationStep<<<numBlocks, numThreadsPerBlock>>>(b, num_balls, sp.dt, 
                                                                sp.spring_const, sp.dissipation_const,  
                                                                sp.friction_const, sp.rolling_friction_const, sp.restitution_const,
                                                                table,
                                                                //obstacles, num_obstacles,
                                                                balls_int, cells, sp.num_cells, sp.cell_side_length_inv);
    #endif
    GPU_ERROR(cudaPeekAtLastError());
}