#include <iostream>
#include <fstream>

#include <omp.h>

#include "./util/cuda-util.hpp"
#include "./util/general-util.hpp"
#include "./util/simulation-util.hpp"

#include "./timestepping.hpp"

//#define DEBUG_2

using namespace std;

int main(int argc, char** argv){
    #if not defined(BENCHMARK)
        cout << "** Particle Dynamics Simulation **" << endl;
    #endif
    // Read in Config File
    debug_print("Reading in Config File");
    if(argc < 2 || argc > 3){
        std::cerr << "Usage: " << argv[0] << " <config_file> (<numThreadsPerBlock>)" << std::endl;
        return 1;
    }
    ConfigReader config("./configs/" + std::string(argv[1]));

    // Initialize domain
    debug_print("Initializing Domain", Color::BLUE);
    Table * table;
    init_table(&table, config);

    // Initialize CUDA and omp
    debug_print("Initializing CUDA and OMP", Color::BLUE);
    cudaDeviceProp deviceProp;
    cudaGetDeviceProperties(&deviceProp, 0);
    #ifdef USE_OMP
        omp_set_num_threads(omp_get_max_threads());
        debug_print("Using OpenMP", Color::GREEN);
        debug_print("Number of OpenMP threads: " + to_string(omp_get_max_threads()), Color::GREEN);
    #endif
  
    //auto numThreadsPerBlock = deviceProp.maxThreadsPerBlock;
    auto numThreadsPerBlock = 128;
    if(argc == 3){
        numThreadsPerBlock = atoi(argv[2]);
    }
    auto numBlocks = deviceProp.multiProcessorCount * 20;


    // Initialize Balls
    debug_print("Initializing Balls", Color::BLUE);
    size_t num_balls = 0;
    double max_ball_radius = 0;
    Ball* balls , * balls_h;
    init_balls(&balls, &balls_h, num_balls, max_ball_radius, config);

    #ifdef DEBUG
        double* total_energy; 
        double* total_energy_h;
        GPU_ERROR(cudaMalloc(&total_energy, sizeof(double)));
        GPU_ERROR(cudaMallocHost(&total_energy_h, sizeof(double)));
        double * inner_energies;
        GPU_ERROR(cudaMalloc(&inner_energies, sizeof(double) * num_balls));
        GPU_ERROR(cudaMemset(inner_energies, 0, sizeof(double) * num_balls));
    #endif

    // Initialize Simulation Parameters and Neighbor Lists
    debug_print("Initializing Acceleration Structure and Simulation Parameters", Color::BLUE);

    int* cells = nullptr; 
    int* balls_int = nullptr;
    SimulationParameters sp;
    init_SimulationParameters_Neighborlists(sp,
                                            &cells, &balls_int, 
                                            config, *table, 
                                            num_balls, max_ball_radius);

    // Initialize VTK writer
    debug_print("Initializing VTK Writer", Color::BLUE);
    VTKBallWriter vtkwriter("./" + config.get_string("output_dir"));
    vtkwriter.write_table(table);
    vtkwriter.write_pockets(table);

    // Initialize Timers
    Timer timer;
    Timer output_timer;

    // Start timestepping
    debug_print("Starting Timestepping", Color::BLUE);

    GPU_ERROR(cudaDeviceSynchronize());
    timer.start();

    #pragma omp parallel
    {
    #pragma omp single
    {

    for(size_t i = 0; i <= sp.timesteps; i++){
        if(i % sp.vtksteps == 0 && sp.vtksteps < sp.timesteps){
            // Print out positions with VTK writer
            debug_print(string("* Writing VTK File at Timestep " + to_string(i)));
            // Update orientation vector of balls from the quaternions
            //update_orientations<<<numBlocks, numThreadsPerBlock>>>(balls, num_balls);
            // Introduce a cutoff of for the translational and rotational velocities
            enforce_velocity_cutoff<<<numBlocks, numThreadsPerBlock>>>(balls, num_balls);

            GPU_ERROR(cudaDeviceSynchronize());
            output_timer.start();

            // Compute total energy for debugging purposes (overlapping with generating VTK-Output)
            #ifdef DEBUG
                GPU_ERROR(cudaMemset(total_energy, 0, sizeof(double)));
                calc_total_energy<<<numBlocks, numThreadsPerBlock>>>(balls, num_balls, 
                                                                    sp.spring_const, inner_energies, 
                                                                    table, total_energy);
                GPU_ERROR(cudaPeekAtLastError());
            #endif

            #ifdef VTK_OUTPUT
                #pragma omp taskwait
                GPU_ERROR(cudaMemcpy(balls_h, balls, num_balls * sizeof(Ball), cudaMemcpyDeviceToHost));
                #pragma omp task shared(vtkwriter, balls_h, num_balls, i)
                vtkwriter.write_step(balls_h, num_balls, i);
            #endif

            // Print out total energy for debugging purposes
            #ifdef DEBUG
                GPU_ERROR(cudaDeviceSynchronize());
                GPU_ERROR(cudaMemcpy(total_energy_h, total_energy, sizeof(double), cudaMemcpyDeviceToHost));
                cout << "* Ball 0: " << std::endl;
                cout << balls_h[0].to_string() << std::endl;
                cout << "current total energy: " << *total_energy_h << endl;
            #endif

            GPU_ERROR(cudaDeviceSynchronize());
            output_timer.stop();
            output_timer.add_duration();
        }
        #if defined(DEBUG)
            compute_timestep(balls, num_balls,
                            sp, table,
                            balls_int, cells,
                            numBlocks, numThreadsPerBlock, inner_energies);
        #else
            compute_timestep(balls, num_balls, 
                            sp, table,
                            balls_int, cells,
                            numBlocks, numThreadsPerBlock);
        #endif
    }

    } // end of single
    } // end of parallel

    GPU_ERROR(cudaDeviceSynchronize());
    timer.stop();
    timer.add_duration();
    debug_print("Finished Timestepping", Color::BLUE);

    #if defined(BENCHMARK)
        cout << num_balls << " " << timer.middled_duration() / timesteps << " " << (num_balls * timesteps) / timer.middled_duration() << endl;
    #else
        cout << endl;
        cout << "Measured Overall Time: " << scientific << timer.middled_duration() << "s" << endl;
        cout << "         Time per Timestep: " << scientific << timer.middled_duration() / sp.timesteps << "s" << endl;
        cout << "         Performance: " << scientific << (num_balls * sp.timesteps) / timer.middled_duration() << "PUP/s" << endl;
        cout << "         time per VTK-output: " << scientific << output_timer.middled_duration() << "s" << endl;
    #endif

    cudaFree(balls);
    cudaFree(balls_h);
    cudaFree(table);
    cudaFree(cells);
    cudaFree(balls_int);
    #if defined(DEBUG)
        cudaFree(total_energy);
        cudaFree(total_energy_h);
    #endif

    return 0;
}
