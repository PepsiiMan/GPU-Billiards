#include <iostream>
#include <cstdlib>
#include <fstream>

#include <omp.h>

#include "./util/cuda-util.hpp"
#include "./util/general-util.hpp"
#include "./util/simulation-util.hpp"
#include "./util/game-util.hpp"

#include "./timestepping.hpp"

//#define DEBUG_2

using namespace std;

int main(int argc, char** argv){
    #if not defined(BENCHMARK)
        clear_terminal();
        cout << "** Interactive Pool DEM Simulation **" << endl;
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

    //Initialize JSON writer
    debug_print("Initializing JSON Writer", Color::PURPLE);
    CURLHandler curlhandler("http://localhost:3000/update-position");
    curlhandler.updateSimulation(balls_h, num_balls);

    // Initialize VTK writer
    debug_print("Initializing VTK Writer", Color::BLUE);
    VTKBallWriter vtkwriter("./" + config.get_string("output_dir"));
    vtkwriter.write_table(table);
    vtkwriter.write_pockets(table);

    // Initialize Timers
    Timer total_timer;
    Timer output_timer;

    // Start timestepping
    debug_print("Starting Timestepping", Color::BLUE);

    GPU_ERROR(cudaDeviceSynchronize());

    // ==================== Initizalize Game ==================== //

    debug_print("Initializing Players", Color::BLUE);
    Player* players;
    init_players(&players);

    debug_print("Initializing Ball Counter", Color::BLUE);
    Counter* counter;
    init_counter(&counter, num_balls);

    #pragma omp parallel
    {
    #pragma omp single
    {

    // ==================== Begin Game ==================== //
    // TODO: Add some kind of terminal output to guide through the game

    // Play first shot
    announce_first_round(players, *counter);
    int next_player = playFirstShot(players, counter,
                            balls, balls_h, num_balls, 
                            sp, table,
                            output_timer, total_timer, 
                            curlhandler, vtkwriter,
                            balls_int, cells,
                            numBlocks, numThreadsPerBlock);


    announce_colour_selection(players);
    // Play remaining shots
    while(next_player != -1){
        announce_next_round(players, *counter);
        next_player = playShot(players, counter,
                            balls, balls_h, num_balls, 
                            sp, table,
                            output_timer, total_timer, 
                            curlhandler, vtkwriter,
                            balls_int, cells,
                            numBlocks, numThreadsPerBlock);

    } 
    announce_winner(players, *counter);
    } // end of single
    } // end of parallel

    GPU_ERROR(cudaDeviceSynchronize());
 
    #if defined(BENCHMARK)
        cout << num_balls << " " << timer.middled_duration() / timesteps << " " << (num_balls * timesteps) / timer.middled_duration() << endl;
    #else
        cout << endl;
        cout << "Measured Time per timestep: " << scientific << total_timer.middled_duration() << "s" << endl;
        cout << "         time per output: " << scientific << output_timer.middled_duration() << "s" << endl;
    #endif

    cudaFree(balls);
    cudaFree(balls_h);
    cudaFree(table);
    cudaFree(cells);
    cudaFree(balls_int);
    cudaFree(counter);
    delete[] players;
    #if defined(DEBUG)
        cudaFree(total_energy);
        cudaFree(total_energy_h);
    #endif

    return 0;
}