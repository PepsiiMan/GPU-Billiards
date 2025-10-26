#pragma once

#include <string>
#include <iostream>
#include <unistd.h> // for usleep()
#include <termios.h> // for terminal manipulation
#include <math.h>

#include "../timestepping.hpp"
#include "simulation-util.hpp"

#define degToRad(angleInDegrees) ((angleInDegrees) * M_PI / 180.0)
#define radToDeg(angleInRadians) ((angleInRadians) * 180.0 / M_PI)

// --------- Ball colours ------------ //
enum class BallColour {
    White, // -> First ball in array
    BLUE, // -> uneven indizes
    RED, // -> even indizes
    BLACK, // -> Last ball in array
    UNDECIDED // -> Default colour
};

BallColour opposite_colour(BallColour c){
    if(c == BallColour::RED){
        return BallColour::BLUE;
    } else if(c == BallColour::BLUE){
        return BallColour::RED;
    } else {
        return BallColour::UNDECIDED;
    }
}

//output operator for BallColour
std::ostream& operator<<(std::ostream& os, const BallColour& c){
    switch(c){
        case BallColour::White:
            os << "White";
            break;
        case BallColour::BLUE:
            os << "\033[34m" << "Blue" << "\033[0m";
            break;
        case BallColour::RED:
            os << "\033[31m" << "Red" << "\033[0m";
            break;
        case BallColour::BLACK:
            os << "Black";
            break;
        case BallColour::UNDECIDED:
            os << "Undecided";
            break;
    }
    return os;
}

//set terminal colour
std::string terminal_colour(const BallColour& c){
        switch(c){
        case BallColour::BLUE:
            return "\033[94m";
            break;
        case BallColour::RED:
            return "\033[31m";
            break;
        default:
            return "\033[0m";
    }
}

std::string reset_terminal_colour(){
    return "\033[0m";
}

// --------- Player class ------------ //
struct Player {
    int id;
    std::string name;
    BallColour colour = BallColour::UNDECIDED;
};

void init_players(Player** players) {
    *players = new Player[2];
    for (int i = 0; i < 2; i++) {
        (*players)[i].id = i;
        std::cout << "Player " << i + 1 << ", enter your name: ";
        std::string name;
        std::getline(std::cin, name);
        (*players)[i].name = name;

        std::cout << "Hello, " << (*players)[i].name << "!" << std::endl;
        // clear the terminal screen
        clear_terminal();
    }
}

int player_id_from_ball_colour(Player* p, BallColour c) {
    if(p[0].colour == c) {
        return 0;
    } else if(p[1].colour == c) {
        return 1;
    } else {
        throw std::runtime_error("Ball colour not assigned to any player.");
    }
}

// --------- Counter class ------------ //
struct Counter {
    int red_total;
    int red_points = 0;
    int red_points_previous = 0;

    int blue_total;
    int blue_points = 0;
    int blue_points_previous = 0;

    int round = 0;

    int current_player = 1;
    int winner = -1;

    __host__ __device__ void assign_colour(Player& p1, Player& p2) const {
        if(red_points >= blue_points){
            p1.colour = BallColour::RED; 
            p2.colour = BallColour::BLUE;
        } else if(blue_points > red_points){
            p1.colour = BallColour::BLUE;
            p2.colour = BallColour::RED;
        }
    }

    __host__ __device__ bool more_points_than_previous(BallColour colour) const {
        if(colour == BallColour::RED){
            return red_points > red_points_previous;
        } else if(colour == BallColour::BLUE){
            return blue_points > blue_points_previous;
        }
        return false;
    }

    __host__ __device__ int points_for_colour(BallColour colour) const {
        if(colour == BallColour::RED){
            return red_points;
        } else if(colour == BallColour::BLUE){
            return blue_points;
        }
        return -1;
    }
};

void init_counter(Counter** c, size_t num_balls){

    GPU_ERROR(cudaMallocManaged((void**)c, sizeof(Counter)));

    num_balls = num_balls - 2; // remove white and black ball
    (*c)->red_total = num_balls / 2;
    (*c)->blue_total = num_balls - (*c)->red_total;
}

// --------- Game helper functions ------------ //

// Choose direction and velocity of the cue ball
// velocity: 0.0 <= velocity <= 1.0
// angle: 0.0 <= angle <= 360.0
void chooseDirectionAndVelocity(double &velocity, double &angle) {
    velocity = 0.5; // initial velocity
    angle = 0.0; // initial angle

    // save terminal settings
    termios oldt, newt;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    std::cout << "Set direction and velocity:\n";
    std::cout << "  Up/Down arrows: adjust relative velocity (0.0 <= velocity <= 1.0)\n";
    std::cout << "  Left/Right arrows: adjust angle (-180.0 <= angle <= 180.0)\n";
    std::cout << "  Press Enter to confirm\n";

    while (true) {
        // preliminary control output: print velocity and angle
        std::cout << "\rVelocity: " << velocity << "  Angle: " << angle << " degrees";
        std::cout.flush();
        // TODO: Optional: Output to GUI / Live Visualization instead of terminal

        char c;
        read(STDIN_FILENO, &c, 1);

        switch (c) {
            case 0x1B: // escape sequence for arrow keys
                char seq[2];
                read(STDIN_FILENO, seq, 2);
                switch (seq[1]) {
                    case 0x41: // up arrow
                        velocity = std::min(1.0, velocity + 0.1);
                        break;
                    case 0x42: // down arrow
                        velocity = std::max(0.0, velocity - 0.1);
                        break;
                    case 0x44: // left arrow
                        angle = std::max(-180.0, angle - 1.0);
                        break;
                    case 0x43: // right arrow
                        angle = std::min(180.0, angle + 1.0);
                        break;
                }
                break;
            case 0x0A: // Enter key
                std::cout << "\nConfirmed: velocity = " << velocity << ", angle = " << angle << " degrees\n";
                tcsetattr(STDIN_FILENO, TCSANOW, &oldt); // restore terminal settings
                return;
            default:
                break;
        }
        usleep(10000); // wait for 10ms to avoid excessive CPU usage
    }
}

// Kernel: Shoot the cue ball
__global__ void shootCueBall(Ball* b, double velocity, double angle){
    if(threadIdx.x == 0){
        b[0].vx = velocity * cos(degToRad(angle));
        b[0].vy = velocity * sin(degToRad(angle));
    }
}

// Kernel: Count pocketed balls
__global__ void countPocketed(Ball* b, size_t num_balls, Counter* c){
    for(int i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < num_balls; 
        i += blockDim.x * gridDim.x) {
            // return if cue or black ball
            if(i == 0 || i == num_balls-1) return;
            if(b[i].pocketed){
                if(i % 2 == 0) atomicAdd(&c->blue_points, 1);
                else atomicAdd(&c->red_points, 1);
            }
    }
}

// Recount balls after currnt round (Wrapper)
void recountBalls(Ball* b, size_t num_balls, Counter* c, size_t numBlocks, size_t numThreadsPerBlock){
    c->red_points_previous = c->red_points;
    c->blue_points_previous = c->blue_points;
    c->red_points = 0; c->blue_points = 0;

    countPocketed<<<numBlocks, numThreadsPerBlock>>>(b, num_balls, c);
    GPU_ERROR(cudaPeekAtLastError());
    GPU_ERROR(cudaDeviceSynchronize());
}

// Check if a balls are at rest
__global__ void checkIfAllAtRest(Ball* b, size_t num_balls, bool* atRest, double threshold = 1e-5){
    for(int i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < num_balls; 
        i += blockDim.x * gridDim.x) {

        if(b[i].vx*b[i].vx + b[i].vy*b[i].vy > threshold && !b[i].pocketed){
            *atRest = false;
        }    
    }
}

// Set all balls velocities to zero
__global__ void setVelocitiesToZero(Ball* b, size_t num_balls){
    for(int i = threadIdx.x + blockIdx.x * blockDim.x; 
        i < num_balls; 
        i += blockDim.x * gridDim.x) {
        // Set velocities to zero
        b[i].vx = 0.0; b[i].vy = 0.0; b[i].vz = 0.0;
        // Set acceleration to zero
        b[i].ax = 0.0; b[i].ay = 0.0; b[i].az = 0.0;
        // Set angular velocities to zero
        b[i].wx = 0.0; b[i].wy = 0.0; b[i].wz = 0.0;
    }
}

// Reset white ball if sunken
__global__ void resetWhiteBall(Ball* b, const Table* table){
    if(threadIdx.x == 0){
        // Reset to original position
        b[0].x = table->lx/4 + table->xmin;
        b[0].y = table->ly/2 + table->ymin;
        b[0].z = table->zmin + 3 * b[0].r;
        b[0].pocketed = false;
    }
}

// Simulate until all balls are at rest
void simulateUntilRest(Ball* balls, Ball* balls_h, size_t num_balls, 
                                const SimulationParameters& sp, const Table* table, 
                                Timer& output_timer, Timer& total_timer,
                                CURLHandler& curlhandler, VTKBallWriter& vtkwriter,
                                int* balls_int, int* cells,
                                const size_t& numBlocks, const size_t& numThreadsPerBlock){
    //Allocate memory for total energy
    #ifdef DEBUG
        double* total_energy;
        GPU_ERROR(cudaMallocManaged(&total_energy, sizeof(double)));
    //Allocate memory for inner energies
        double* inner_energies;
        GPU_ERROR(cudaMallocManaged(&inner_energies, sizeof(double) * num_balls));
        GPU_ERROR(cudaMemset(inner_energies, 0., sizeof(double) * num_balls));
    #endif

    // Allocate memory for atRest flag
    bool* atRest;
    GPU_ERROR(cudaMallocManaged(&atRest, sizeof(bool)));
    *atRest = true;
    int i = 0;
    total_timer.start();
    // -- Main loop -- //
    for(; true ; i++){
        // -- Compute timestep -- //
        compute_timestep(balls, num_balls, 
                            sp, table,
                            balls_int, cells,
                            numBlocks, numThreadsPerBlock);
        // -- Write Visualizations -- //
        if(i % sp.vtksteps == 0 && sp.vtksteps < sp.timesteps){
            // Print out positions with VTK writer
            GPU_ERROR(cudaDeviceSynchronize());
            output_timer.start();

            // Compute total energy for debugging purposes (overlapping with generating VTK-Output)
            #ifdef DEBUG
                GPU_ERROR(cudaMemset(total_energy, 0, sizeof(double)));
                calc_total_energy<<<numBlocks, numThreadsPerBlock>>>(balls, num_balls, sp.spring_const, inner_energies, table, total_energy);
                GPU_ERROR(cudaPeekAtLastError());
            #endif
            // Befor copying new ball placement to host await finished output (shared memory race condition)
            #pragma omp taskwait
            GPU_ERROR(cudaMemcpy(balls_h, balls, num_balls * sizeof(Ball), cudaMemcpyDeviceToHost));
            //TODO: Write vtk file asynchronously with openmp tasking (#pragma omp task)
            #ifdef LIVE_VIS
                #pragma omp task shared(curlhandler, balls_h, num_balls)
                curlhandler.updateSimulation(balls_h, num_balls);
            #endif
            #ifdef VTK_OUTPUT
                vtkwriter.increment_timestep(sp.vtksteps);
                #pragma omp task shared(vtkwriter, balls_h, num_balls)
                vtkwriter.write_step(balls_h, num_balls);
            #endif
            // Print out total energy for debugging purposes
            #ifdef DEBUG
                GPU_ERROR(cudaDeviceSynchronize());
                std::cout << "current total energy: " << *total_energy << std::endl;
            #endif
            //debug_print(string("Particle 0:\n" + particles_h[0].to_string()));

            GPU_ERROR(cudaDeviceSynchronize());
            output_timer.stop();
            output_timer.add_duration();
            // -- Check if all balls are at rest -- //
            *atRest = true;
            checkIfAllAtRest<<<numBlocks, numThreadsPerBlock>>>(balls, num_balls, atRest);
            GPU_ERROR(cudaPeekAtLastError());
            GPU_ERROR(cudaDeviceSynchronize());
            if((*atRest || i >= sp.timesteps) && i != 0){ 
                // Set velocities to zero	
                setVelocitiesToZero<<<numBlocks, numThreadsPerBlock>>>(balls, num_balls);
                #ifdef DEBUG
                    GPU_ERROR(cudaMemset(inner_energies, 0., sizeof(double) * num_balls));
                #endif
                // Free locally allocated memory
                cudaFree(atRest);
                #ifdef DEBUG
                    cudaFree(total_energy);
                    cudaFree(inner_energies);
                #endif
                GPU_ERROR(cudaDeviceSynchronize());
                break; 
            }
        } 
    }
    total_timer.stop();
    total_timer.add_tpt(i);
}

// Analyze state of the game
// returns -1 if game is over, else id of next player
int decideNextPlayer(Player* players, Counter* counter,
                        Ball* balls, Ball* balls_h, size_t num_balls, 
                        const SimulationParameters& sp, const Table* table,
                        Timer& output_timer, Timer& total_timer,
                        CURLHandler& curlhandler, VTKBallWriter& vtkwriter,
                        int* balls_int, int* cells,
                        const size_t& numBlocks, const size_t& numThreadsPerBlock){
    // Count current pocketed balls
    recountBalls(balls, num_balls, counter, numBlocks, numThreadsPerBlock);
    // Check if Black ball is pocketed
    if(balls_h[num_balls-1].pocketed){
       // Check if a colour was completely pocketed
         if(counter->red_total == counter->red_points){
            counter->winner = player_id_from_ball_colour(players, BallColour::RED);
            return -1;
        } else if(counter->blue_total == counter->blue_points){
            counter->winner = player_id_from_ball_colour(players, BallColour::BLUE);
            return -1;
        } else {
            // If no colour was completely pocketed, the player who pocketed the black ball loses
            counter->winner = (counter->current_player+1) % 2;
            return -1;
        } 
    } else {
        // Check if white ball is pocketed
        if(balls_h[0].pocketed){
            // Reset white ball
            std::cout << "White Ball was pocketed!" << std::endl;
            resetWhiteBall<<<1,1>>>(balls, table);
            GPU_ERROR(cudaPeekAtLastError());
            simulateUntilRest(balls, balls_h, num_balls, 
                                sp, table, 
                                output_timer, total_timer,
                                curlhandler, vtkwriter,
                                balls_int, cells,
                                numBlocks, numThreadsPerBlock);

            std::cout << "Reset Cue Ball" << std::endl;
            // If white ball is pocketed, other player has next turn
            counter->current_player = (counter->current_player+1) % 2;
            return counter->current_player;
        }
        // Check if other colour was pocketed -> next player
        if(counter->more_points_than_previous(opposite_colour(players[counter->current_player].colour))){
            counter->current_player = (counter->current_player+1) % 2;
            return counter->current_player;
        }
        // Check if own colour was pocketed -> same player
        if(counter->more_points_than_previous(players[counter->current_player].colour)){
            return counter->current_player;
        }
        // If nothing was pocketed, other player has next turn
        counter->current_player = (counter->current_player+1) % 2;
        return counter->current_player;
    }
}

// Play first Shot
int playFirstShot(Player* players, Counter* counter,
                Ball* balls, Ball* balls_h, size_t num_balls, 
                const SimulationParameters& sp, const Table* table,
                Timer& output_timer, Timer& total_timer,
                CURLHandler& curlhandler, VTKBallWriter& vtkwriter,
                int* balls_int, int* cells,
                const size_t& numBlocks, const size_t& numThreadsPerBlock){
    // Choose direction and velocity of the cue ball
    double velocity, angle;
    chooseDirectionAndVelocity(velocity, angle);
    // Shoot the cue ball
    shootCueBall<<<1,1>>>(balls, velocity, angle);
    // Simulate until all balls are at rest
    simulateUntilRest(balls, balls_h, num_balls, 
                                sp, table, 
                                output_timer, total_timer,
                                curlhandler, vtkwriter,
                                balls_int, cells,
                                numBlocks, numThreadsPerBlock);
    // Assign ball colour to player
    counter->assign_colour(players[0], players[1]);
    // Check if player has won/lost
    // return id of next player
    return decideNextPlayer(players, counter,
                            balls, balls_h, num_balls, 
                            sp, table,
                            output_timer, total_timer, 
                            curlhandler, vtkwriter,  
                            balls_int, cells,
                            numBlocks, numThreadsPerBlock);
    
}

// play a round
int playShot(Player* players, Counter* counter,
                Ball* balls, Ball* balls_h, size_t num_balls, 
                const SimulationParameters& sp, const Table* table, 
                Timer& output_timer, Timer& total_timer,
                CURLHandler& curlhandler, VTKBallWriter& vtkwriter,
                int* balls_int, int* cells,
                const size_t& numBlocks, const size_t& numThreadsPerBlock){
    // Choose direction and velocity of the cue ball
    double velocity, angle;
    chooseDirectionAndVelocity(velocity, angle);
    // Shoot the cue ball
    shootCueBall<<<1,1>>>(balls, velocity, angle);
    // Simulate until all balls are at rest
    simulateUntilRest(balls, balls_h, num_balls, 
                                sp, table, 
                                output_timer, total_timer,
                                curlhandler, vtkwriter,
                                balls_int, cells,
                                numBlocks, numThreadsPerBlock);
    
    // Check if player has won/lost
    // return id of next player
    return decideNextPlayer(players, counter,
                            balls, balls_h, num_balls, 
                            sp, table,
                            output_timer, total_timer, 
                            curlhandler, vtkwriter,   
                            balls_int, cells,
                            numBlocks, numThreadsPerBlock);
}

// -------------- Terminal Output functions -------------- //

//announce first round
void announce_first_round(Player* p, const Counter& c){
    std::cout << "Welcome to the first round of the game!" << std::endl;
    std::cout << "The first player is " << p[c.current_player].name << std::endl;
    std::cout << "Press Enter to continue..." << std::endl;
    std::cin.ignore();
    clear_terminal();
}

void announce_colour_selection(Player* p){
    std::cout << "The colours have been assigned!" << std::endl;
    std::cout << p[0].name << " plays with " << p[0].colour << " balls." << std::endl;
    std::cout << p[1].name << " plays with " << p[1].colour << " balls." << std::endl;
    std::cout << "Press Enter to continue..." << std::endl;
    std::cin.ignore();
    clear_terminal();
}

//announce next round
void announce_next_round(Player* p, Counter& c){
    std::cout << "Round " << c.round << " is over!" << std::endl;
    std::cout << "The score is: " << terminal_colour(p[0].colour) << p[0].name << " " << c.points_for_colour(p[0].colour) << reset_terminal_colour() 
                << " : " << terminal_colour(p[1].colour) << c.points_for_colour(p[1].colour) << " " << p[1].name << reset_terminal_colour() << std::endl;
    std::cout << "The next round will be played by " << terminal_colour(p[c.current_player].colour) << p[c.current_player].name << reset_terminal_colour() << std::endl;
    std::cout << "Press Enter to continue..." << std::endl;
    c.round += 1;
    std::cin.ignore();
    clear_terminal();
}

//announce winner
void announce_winner(Player* p, const Counter& c){
    std::cout << "The game is over!" << std::endl;
    std::cout << "The winner is " << terminal_colour(p[c.winner].colour) << p[c.winner].name << reset_terminal_colour() << std::endl;
    std::cout << "Press Enter to continue..." << std::endl;
    std::cin.ignore();
    clear_terminal();
}
