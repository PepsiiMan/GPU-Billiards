#pragma once
#include <cstdlib>
#include <filesystem>
namespace fs = std::filesystem;
#include <iostream>
#include <fstream>
#include <string>
#include <assert.h>

#include "general-util.hpp"
#include "cuda-util.hpp"

//===================== Ball Class =====================
typedef struct Ball { 
    // -- Positional Quantities -- //
    double x, y, z; // position
    double vx, vy, vz; // velocity
    double ax, ay, az; // acceleration 
    // -- Orientational Quantities -- //
    //double ox, oy, oz;  // orientation
    double q0, q1, q2, q3; // quaternion for orientation
    double wx, wy, wz; // angular velocity
    // -- Physical Quantities -- //
    double r, m_inv, I_inv; // scalar radius and inverse mass
    // -- Game Quantities -- //
    bool pocketed = false; // flag for sunken balls 

    std::string to_string() const { 
        return "Postion: (" + std::to_string(x) + ", " + std::to_string(y) + ", " + std::to_string(z) + ")\n"
             + "Velocity: (" + std::to_string(vx) + ", " + std::to_string(vy) + ", " + std::to_string(vz) + ")\n"
             + "Acceleration: (" + std::to_string(ax) + ", " + std::to_string(ay) + ", " + std::to_string(az) + ")\n"
             + "Quaternion: (" + std::to_string(q0) + ", " + std::to_string(q1) + ", " + std::to_string(q2) + ", " + std::to_string(q3) + ")\n"
             + "Angular Velocity: (" + std::to_string(wx) + ", " + std::to_string(wy) + ", " + std::to_string(wz) + ")\n"
             + "Radius: " + std::to_string(r) + "\n"
             + "Mass: " + std::to_string(1.0/m_inv);
    }    
} Ball;

void init_balls(Ball **__restrict__ balls, Ball **__restrict__ balls_h, size_t& num_balls, double& max_ball_radius, const ConfigReader& config){
    // retrieve parameter file name
    std::string filename = "./ball_setups/" + config.get_string("balls_file");
    // open parameter file
    std::ifstream file(filename);
    if (!file.is_open()) {throw std::runtime_error("Failed to open file: " + filename); }
    // read first commented lines away
    std::string line;
    while(std::getline(file, line))
        if(line[0] != '#') break;
    
    // read number of balls
    size_t pos = line.find(' ');
    if(line.substr(0, pos) != "BALLS") {throw std::runtime_error("Expected BALLS in parameter file: " + filename); }
    num_balls = std::stoi(line.substr(pos+1));

    // allocate memory for balls
    double * buf;
    double * buf_h;
    GPU_ERROR(cudaMalloc(&buf, sizeof(Ball)*num_balls));
    GPU_ERROR(cudaMallocHost(&buf_h, sizeof(Ball)*num_balls));
    *balls = (Ball*)buf;
    *balls_h = (Ball*)buf_h;

    // read Ball positions
    std::getline(file, line);
    if(line != "POSITIONS") {throw std::runtime_error("Expected POSITIONS in parameter file: " + filename + "\nGot indstead: " + line); }
    for(int i = 0; i < num_balls; i++) {
        file >> (*balls_h)[i].x >> (*balls_h)[i].y >> (*balls_h)[i].z;
        // set orientation to default (0,0,1)T
        //(*balls_h)[i].ox = 0.0; (*balls_h)[i].oy = 0.0; (*balls_h)[i].oz = 1.0;
        (*balls_h)[i].q0 = 0.0; (*balls_h)[i].q1 = 0.0; (*balls_h)[i].q2 = 0.0; (*balls_h)[i].q3 = 1.0;
    }
    // read Ball velocities
    std::getline(file, line);
    std::getline(file, line);
    if(line != "VELOCITIES") {throw std::runtime_error("Expected VELOCITIES in parameter file: " + filename + "\nGot indstead: " + line); }
    for(int i = 0; i < num_balls; i++)
        file >> (*balls_h)[i].vx >> (*balls_h)[i].vy >> (*balls_h)[i].vz;

    // read Ball masses and setting initial forces to 0
    std::getline(file, line);
    std::getline(file, line);
    double m;
    if(line != "MASSES") {throw std::runtime_error("Expected MASSES in parameter file: " + filename + "\nGot indstead: " + line); }
    for(int i = 0; i < num_balls; i++){
        file >> m;
        (*balls_h)[i].m_inv = 1.0 / m;
        (*balls_h)[i].ax = 0.; (*balls_h)[i].ay = 0.; (*balls_h)[i].az = 0.;
    }

    // read Ball radii
    std::getline(file, line);
    std::getline(file, line);
    if(line != "RADII") {throw std::runtime_error("Expected RADII in parameter file: " + filename + "\nGot indstead: " + line); }
    for(int i = 0; i < num_balls; i++) {
        file >> (*balls_h)[i].r; 
        max_ball_radius = std::max(max_ball_radius, (*balls_h)[i].r);
    }

    // compute inverse inertia (Solid Sphere: I = 2/5 * m * r^2)
    for(int i = 0; i < num_balls; i++)
        (*balls_h)[i].I_inv = ((5.0 / 2.0) * (*balls_h)[i].m_inv) / ((*balls_h)[i].r * (*balls_h)[i].r);

    // copy balls to device
    cudaMemcpy(*balls, *balls_h, sizeof(Ball)*num_balls, cudaMemcpyHostToDevice);
    // close file
    file.close();

    debug_print(std::string("Number of Balls: " + std::to_string(num_balls)));
    debug_print(std::string("Maximal Ball Radius: " + std::to_string(max_ball_radius)));
}
//===================== Pocket Class =====================
typedef struct Pocket {
    double x, y;
    double r;
} Pocket;

//===================== Boundary Base Class and Helper Funcitons =====================
typedef struct Table {
    double xmin, ymin, zmin;
    double xmax, ymax, zmax;
    double lx, ly, lz;
    double lx_inv, ly_inv, lz_inv;

    double3 gravity;

    size_t num_pockets;
    double force_field_reach;
    double force_field_strength;
    Pocket* pockets;

    std::string to_string() const {
        std::string msg = "-- Table:\n";
             + "Min: (" + std::to_string(xmin) + ", " + std::to_string(ymin) + ", " + std::to_string(zmin) + ")\n"
             + "Max: (" + std::to_string(xmax) + ", " + std::to_string(ymax) + ", " + std::to_string(zmax) + ")\n"
             + "L: (" + std::to_string(lx) + ", " + std::to_string(ly) + ", " + std::to_string(lz) + ")\n"
             + "Gravity: (" + std::to_string(gravity.x) + ", " + std::to_string(gravity.y) + ", " + std::to_string(gravity.z) + ")"
             + "Number of Pockets: " + std::to_string(num_pockets) + "\n"
             + "Force Field Reach: " + std::to_string(force_field_reach) + "\n"
             + "Force Field Strength: " + std::to_string(force_field_strength) + "\n";
        for(int i = 0; i < num_pockets; i++)
            msg += "Pocket " + std::to_string(i) + ": (" 
                + std::to_string(pockets[i].x) + ", " + std::to_string(pockets[i].y)
                + ") r = " + std::to_string(pockets[i].r) + "\n";
        return msg;
    }

} Table;

void init_table(Table ** t, const ConfigReader& config){

    // allocate memory for Tables
    double* buf;
    GPU_ERROR(cudaMallocManaged(&buf, sizeof(Table)));
    *t = (Table*)buf;

    // init scalar values from config file
    double3 min = config.get_double3("table_min");
    double3 max = config.get_double3("table_max");

    (**t).xmin = min.x; (**t).ymin = min.y; (**t).zmin = min.z;
    (**t).xmax = max.x; (**t).ymax = max.y; (**t).zmax = max.z;
    (**t).lx = max.x - min.x; (**t).ly = max.y - min.y; (**t).lz = max.z - min.z;
    (**t).lx_inv = 1.0 / (**t).lx; (**t).ly_inv = 1.0 / (**t).ly; (**t).lz_inv = 1.0 / (**t).lz;

    (**t).gravity = config.get_double3("gravity");

    (**t).force_field_reach = config.get_double("force_field_reach");
    (**t).force_field_strength = config.get_double("force_field_strength");

    // read pockets
    std::string filename = "./pockets_setups/" + config.get_string("pockets_file");
    std::ifstream
    file(filename);
    if (!file.is_open()) {throw std::runtime_error("Failed to open file: " + filename); }
    // read first commented lines away
    std::string line;
    while(std::getline(file, line))
        if(line[0] != '#') break;
    // read number of pockets
    size_t pos = line.find(' ');
    if(line.substr(0, pos) != "POCKETS") {throw std::runtime_error("Expected POCKETS in parameter file: " + filename); }
    (**t).num_pockets = std::stoi(line.substr(pos+1));
    // allocate memory for pockets
    GPU_ERROR(cudaMallocManaged(&buf, sizeof(Pocket)*(**t).num_pockets));
    (**t).pockets = (Pocket*)buf;
    // read positions 
    std::getline(file, line);
    if(line != "POSITIONS") {throw std::runtime_error("Expected POSITIONS in parameter file: " + filename + "\nGot indstead: " + line); }
    for(int i = 0; i < (**t).num_pockets; i++)
        file >> (**t).pockets[i].x >> (**t).pockets[i].y;
    // read radii
    std::getline(file, line);
    std::getline(file, line);
    if(line != "RADII") {throw std::runtime_error("Expected RADII in parameter file: " + filename + "\nGot indstead: " + line); }
    for(int i = 0; i < (**t).num_pockets; i++)
        file >> (**t).pockets[i].r;
    // close file
    file.close();

    debug_print((*t)->to_string());

    // prefetch table to device
    int deviceId;
    cudaGetDevice(&deviceId);
    cudaMemPrefetchAsync((**t).pockets, sizeof(Pocket) * (**t).num_pockets, deviceId);
    cudaMemPrefetchAsync(*t, sizeof(Table), deviceId);    
}

//===================== Simulation parameter Class and Helper Functions =====================

typedef struct SimulationParameters {
    double dt;
    size_t timesteps;
    size_t vtksteps;

    double spring_const;
    double dissipation_const;
    double friction_const;
    double rolling_friction_const;
    double restitution_const;

    int3 num_cells;
    int num_cells_total;
    double3 cell_side_length;
    double3 cell_side_length_inv;

    SimulationParameters() = default;

} SimulationParameters;

void init_SimulationParameters_Neighborlists(SimulationParameters& sp, 
                                                int** cells, int** particles_int, 
                                                const ConfigReader& config, const Table& d_h, 
                                                const size_t& n_particles, const double& max_part_radius){

    // read simulation parameters
    sp.dt = config.get_double("delta_timestep");
    sp.timesteps = config.get_int("timesteps");
    sp.vtksteps = config.get_int("vtksteps");

    sp.spring_const = config.get_double("spring_const");
    sp.dissipation_const = config.get_double("dissipation_const");
    sp.friction_const = config.get_double("friction_const");
    sp.rolling_friction_const = config.get_double("rolling_friction_const");
    sp.restitution_const = config.get_double("restitution_const");

    // calculate number of cells for neighborlist (at least 1.1 * max_part_diameter)
    sp.num_cells = {static_cast<int>(d_h.lx / (2.2*max_part_radius)), 
                            static_cast<int>(d_h.ly / (2.2*max_part_radius)), 
                            static_cast<int>(d_h.lz / (2.2*max_part_radius))};
    sp.num_cells_total = sp.num_cells.x * sp.num_cells.y * sp.num_cells.z;
    sp.cell_side_length = {d_h.lx / sp.num_cells.x, d_h.ly / sp.num_cells.y, d_h.lz / sp.num_cells.z};
    sp.cell_side_length_inv = {1.0 / sp.cell_side_length.x, 1.0 / sp.cell_side_length.y, 1.0 / sp.cell_side_length.z};

    debug_print(std::string("Number of cells: " + std::to_string(sp.num_cells.x) + " " + std::to_string(sp.num_cells.y) + " " + std::to_string(sp.num_cells.z)));
    debug_print(std::string("Cell side length: " + std::to_string(sp.cell_side_length.x) + " " + std::to_string(sp.cell_side_length.y) + " " + std::to_string(sp.cell_side_length.z)));

    if(sp.cell_side_length.x < 2 * max_part_radius || sp.cell_side_length.y < 2 * max_part_radius || sp.cell_side_length.z < 2 * max_part_radius){
        std::cout << "Cells do not fullfill requirements" << std::endl;
        std::cout << "Table size: " << d_h.lx << " " << d_h.ly << " " << d_h.lz << std::endl;
        std::cout << "Number of cells: " << sp.num_cells.x << " " << sp.num_cells.y << " " << sp.num_cells.z << std::endl;
        std::cout << "Cell side lengths: " << sp.cell_side_length.x << " " << sp.cell_side_length.y << " " << sp.cell_side_length.z << std::endl;
        exit(EXIT_FAILURE);
    }
    if(sp.num_cells.x < 3 || sp.num_cells.y < 3 || sp.num_cells.z < 3){
        std::cout << "Number of cells is too small, decrease cutoff radius or increase Table size" << std::endl;
        exit(EXIT_FAILURE);
    }

    GPU_ERROR(cudaMalloc(cells, sizeof(int) * sp.num_cells_total));
    // Using cudaMemset to initialize the cells array with -1 
    GPU_ERROR(cudaMemset(*cells, -1, sizeof(int) * sp.num_cells_total));
    int check;
    GPU_ERROR(cudaMemcpy(&check, *cells, sizeof(int), cudaMemcpyDeviceToHost));
    debug_print(std::string("First element of cells array: " + std::to_string(check)));
    GPU_ERROR(cudaMalloc(particles_int, sizeof(int) * n_particles));
}


//===================== VTK-UTILS =====================

class VTKBallWriter {
private:
    std::string out_dir_name;
    std::string vtk_dir_name;
    std::ofstream pvdfile;
    size_t curr_timestep = 0;
public:
    VTKBallWriter(const std::string out_dir_name) : out_dir_name(out_dir_name){
        // create directories
        vtk_dir_name = out_dir_name + "/balls";
        if(fs::exists(vtk_dir_name)) {fs::remove_all(vtk_dir_name); }
        if(!fs::create_directories(vtk_dir_name)) {throw std::runtime_error("Failed to create directory: " + vtk_dir_name); }

        // open pvd file
        pvdfile.open(out_dir_name + "/balls.pvd");
        if (!pvdfile.is_open()) {throw std::runtime_error("Failed to open file: " + out_dir_name + "/balls.pvd"); }

        // write header
        pvdfile << "<?xml version=\"1.0\"?>" << std::endl;
        pvdfile << "<VTKFile type=\"Collection\" version=\"0.1\" byte_order=\"LittleEndian\">" << std::endl;
        pvdfile << " <Collection>" << std::endl;
    }

    ~VTKBallWriter(){
        // write footer
        pvdfile << " </Collection>" << std::endl;
        pvdfile << "</VTKFile>" << std::endl;
        // close file
        pvdfile.close();
        if(pvdfile.is_open()) {std::cerr << "Failed to close file: " << out_dir_name + "/balls.pvd" << std::endl; }
    }

    void write_table(const Table* t){
        std::ofstream vtkfile;
        std::string vtk_file_name = out_dir_name + "/table.vtp";
        vtkfile.open(vtk_file_name);
        if (!vtkfile.is_open()) {throw std::runtime_error(vtk_file_name); }
        // write header
        vtkfile << "<?xml version=\"1.0\"?>" << std::endl;
        vtkfile << "<VTKFile type=\"PolyData\" version=\"0.1\" byte_order=\"LittleEndian\">" << std::endl;
        vtkfile << " <PolyData>" << std::endl;
        // write Table vertices
        vtkfile << "  <Piece NumberOfPoints=\"8\">" << std::endl;
        vtkfile << "   <Points>" << std::endl;
        vtkfile << "    <DataArray type=\"Float64\" NumberOfComponents=\"3\" format=\"ascii\">" << std::endl;
        vtkfile << t->xmin << " " << t->ymin << " " << t->zmin << std::endl;
        vtkfile << t->xmax << " " << t->ymin << " " << t->zmin << std::endl;
        vtkfile << t->xmin << " " << t->ymax << " " << t->zmin << std::endl;
        vtkfile << t->xmax << " " << t->ymax << " " << t->zmin << std::endl;
        vtkfile << t->xmin << " " << t->ymin << " " << t->zmax << std::endl;
        vtkfile << t->xmax << " " << t->ymin << " " << t->zmax << std::endl;
        vtkfile << t->xmin << " " << t->ymax << " " << t->zmax << std::endl;
        vtkfile << t->xmax << " " << t->ymax << " " << t->zmax << std::endl;
        vtkfile << "    </DataArray>" << std::endl;
        vtkfile << "   </Points>" << std::endl;
        // write Table cells
        vtkfile << "   <Cells>" << std::endl;
        vtkfile << "    <DataArray type=\"Int32\" Name=\"connectivity\" format=\"ascii\">" << std::endl;
        vtkfile << "0 1 3 2 4 5 7 6" << std::endl;
        vtkfile << "    </DataArray>" << std::endl;
        vtkfile << "   </Cells>" << std::endl;
        vtkfile << "  </Piece>" << std::endl;
        vtkfile << " </PolyData>" << std::endl;
        vtkfile << "</VTKFile>" << std::endl;
        // close vtk file
        vtkfile.close();
        if(vtkfile.is_open()) {std::cerr << "Failed to close file: " << vtk_file_name << std::endl; }
    }

    void write_pockets(const Table* t) {
        std::ofstream vtkfile;
        std::string vtk_file_name = out_dir_name + "/pockets.vtp";
        vtkfile.open(vtk_file_name);
        if (!vtkfile.is_open()) {
            throw std::runtime_error("Failed to open file: " + vtk_file_name);
        }
        // write header
        vtkfile << "<?xml version=\"1.0\"?>" << std::endl;
        vtkfile << "<VTKFile type=\"PolyData\" version=\"0.1\" byte_order=\"LittleEndian\">" << std::endl;
        vtkfile << " <PolyData>" << std::endl;
        // write Pocket positions
        vtkfile << "  <Piece NumberOfPoints=\"" << t->num_pockets << "\">" << std::endl;
        vtkfile << "   <Points>" << std::endl;
        vtkfile << "    <DataArray type=\"Float64\" NumberOfComponents=\"3\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < t->num_pockets; i++) {
            vtkfile << t->pockets[i].x << " " << t->pockets[i].y << " " << t->zmin << std::endl;
        }
        vtkfile << "    </DataArray>" << std::endl;
        vtkfile << "   </Points>" << std::endl;
        // write Pocket radii
        vtkfile << "   <PointData Scalars=\"radius\">" << std::endl;
        vtkfile << "    <DataArray type=\"Float64\" Name=\"radius\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < t->num_pockets; i++) {
            vtkfile << t->pockets[i].r << std::endl;
        }
        vtkfile << "    </DataArray>" << std::endl;
        //vtkfile << "   </PointData>" << std::endl;
        // write Pocket orientation as normal vector
        //vtkfile << "   <PointData Vectors=\"orientation\">" << std::endl;
        vtkfile << "    <DataArray type=\"Float64\" Name=\"orientation\" NumberOfComponents=\"3\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < t->num_pockets; i++) {
            vtkfile << 0.0 << " " << 0.0 << " " << 1.0 << std::endl;
        }
        vtkfile << "    </DataArray>" << std::endl;
        vtkfile << "   </PointData>" << std::endl;
        
        vtkfile << "  </Piece>" << std::endl;
        vtkfile << " </PolyData>" << std::endl;
        vtkfile << "</VTKFile>" << std::endl;
        // close vtk file
        vtkfile.close();
        if (vtkfile.is_open()) {
            std::cerr << "Failed to close file: " << vtk_file_name << std::endl;
        }
    }

    void increment_timestep(size_t i){
        curr_timestep += i;
    }

    void write_step(const Ball* balls, const int num_balls, const int timestep){
        write_step_xml(balls, num_balls, timestep);
    }

    void write_step(const Ball* balls, const int num_balls){
        write_step_xml(balls, num_balls, curr_timestep);
    }

    inline void write_step_legacy(const Ball* balls, const int num_balls,const int timestep){
        std::ofstream vtkfile;
        std::string vtk_file_name = vtk_dir_name + "/simulation_step_" + std::to_string(timestep) + ".vtk";
        vtkfile.open(vtk_file_name);
        if (!vtkfile.is_open()) {throw std::runtime_error("Failed to open file: " + vtk_file_name); }
        // write header
        vtkfile << "# vtk DataFile Version 4.0" << std::endl;
        vtkfile << "hesp visualization file" << std::endl;
        vtkfile << "ASCII" << std::endl;
        vtkfile << "DATASET UNSTRUCTURED_GRID" << std::endl;
        // write Ball positions
        vtkfile << "POINTS " << num_balls << " double" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].x << " " << balls[i].y << " " << balls[i].z << "\n";
        vtkfile << "CELLS 0 0" << std::endl;
        vtkfile << "CELL_TYPES 0" << std::endl;
        // write Ball mass
        vtkfile << "POINT_DATA " << num_balls << std::endl;
        vtkfile << "SCALARS mass double" << std::endl;
        vtkfile << "LOOKUP_TABLE default" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << 1.0 / balls[i].m_inv << "\n";
        // write Ball radius
        vtkfile << "SCALARS radius double" << std::endl;
        vtkfile << "LOOKUP_TABLE default" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].r << "\n";
        // write Ball velocity
        vtkfile << "VECTORS velocity double" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].vx << " " << balls[i].vy << " " << balls[i].vz << "\n";
        // write Ball orientation
        /*
        vtkfile << "VECTORS orientation double" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].ox << " " << balls[i].oy << " " << balls[i].oz << "\n";
        */
        // write Ball quaternion
        // Legacy format does not support quaternions
        // close vtk file
        vtkfile.close();
        if(vtkfile.is_open()) {std::cerr << "Failed to close file: " << vtk_file_name; }
        
        // write pvd entry
        pvdfile << "  <DataSet timestep=\"" << timestep << "\" group=\"\" part=\"0\" file=\"" << vtk_file_name << "\"/>" << std::endl;
    }

    inline void write_step_xml(const Ball* balls, const int num_balls, const int timestep){
        std::ofstream vtkfile;
        std::string vtk_file_name = vtk_dir_name + "/simulation_step_" + std::to_string(timestep) + ".vtp";
        // write file into pvd file
        pvdfile << "  <DataSet timestep=\"" << timestep << "\" group=\"\" part=\"0\" file=\"balls/simulation_step_" << timestep << ".vtp\"/>" << std::endl;
        // open vtk file
        vtkfile.open(vtk_file_name);
        if (!vtkfile.is_open()) {throw std::runtime_error(vtk_file_name); }
        // write header
        vtkfile << "<?xml version=\"1.0\"?>" << std::endl;
        vtkfile << "<VTKFile type=\"PolyData\" version=\"0.1\" byte_order=\"LittleEndian\">" << std::endl;
        vtkfile << " <PolyData>" << std::endl;
        // write Ball positions
        vtkfile << "  <Piece NumberOfPoints=\"" << num_balls << "\">" << std::endl;
        vtkfile << "   <Points>" << std::endl;
        vtkfile << "    <DataArray type=\"Float64\" NumberOfComponents=\"3\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].x << " " << balls[i].y << " " << balls[i].z << "\n";
        vtkfile << "    </DataArray>" << std::endl;
        vtkfile << "   </Points>" << std::endl;
        // write Ball mass
        vtkfile << "   <PointData Scalars=\"mass\">" << std::endl;
        vtkfile << "    <DataArray type=\"Float64\" Name=\"mass\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << 1.0 / balls[i].m_inv << "\n";
        vtkfile << "    </DataArray>" << std::endl;
        // write Ball radius
        vtkfile << "    <DataArray type=\"Float64\" Name=\"radius\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].r << "\n";
        vtkfile << "    </DataArray>" << std::endl;
        // write Ball velocity
        vtkfile << "    <DataArray type=\"Float64\" Name=\"velocity\" NumberOfComponents=\"3\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].vx << " " << balls[i].vy << " " << balls[i].vz << "\n";
        vtkfile << "    </DataArray>" << std::endl;
        // write Ball orientation as quaternion
        vtkfile << "    <DataArray type=\"Float64\" Name=\"orientation\" NumberOfComponents=\"4\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < num_balls; i++)
            vtkfile << balls[i].q0 << " " << balls[i].q1 << " " << balls[i].q2 << " " << balls[i].q3 << "\n";
        vtkfile << "    </DataArray>" << std::endl;
        // write Ball colours

        vtkfile << "    <DataArray type=\"Int32\" Name=\"colour\" NumberOfComponents=\"1\" format=\"ascii\">" << std::endl;
        for (int i = 0; i < num_balls; i++) {
            if (i == 0) {
                vtkfile << "0\n"; // White
            } else if (i == num_balls - 1) {
                vtkfile << "3\n"; // Black
            } else if (i % 2 == 0) {
                vtkfile << "2\n"; // Red
            } else {
                vtkfile << "1\n"; // Blue
            }
        }
        vtkfile << "    </DataArray>" << std::endl;
        vtkfile << "   </PointData>" << std::endl;
        vtkfile << "  </Piece>" << std::endl;
        vtkfile << " </PolyData>" << std::endl;
        vtkfile << "</VTKFile>" << std::endl;
        // close vtk file
        vtkfile.close();
        if(vtkfile.is_open()) {std::cerr << "Failed to close file: " << vtk_file_name; }
    }
};


//===================== CURL/JSON-UTILS =====================

class CURLHandler{
    private:
        std::string endpoint;
    public:
        CURLHandler(const std::string endpoint) : endpoint(endpoint){}

        void updateSimulation(Ball *ball_h, size_t num_balls){
            std::string command = "curl -s -o /dev/null -X POST " + endpoint + " -H \"Content-Type: application/json\" -d \'{\"positions\":[";
            // Writing JSON payload
            for(int i = 0; i < num_balls - 1; i++){
                command += "{\"x\":" + std::to_string(ball_h[i].x) + ",\"y\":" + std::to_string(ball_h[i].y) + ",\"z\":" + std::to_string(ball_h[i].z) + "},";
            }
            command += "{\"x\":" + std::to_string(ball_h[num_balls - 1].x) + ",\"y\":" + std::to_string(ball_h[num_balls - 1].y) + ",\"z\":" + std::to_string(ball_h[num_balls - 1].z) + "}"; 
            command += "]}\'";

            // std::cout << "######## JSON ###########" << std::endl << command << std::endl; Optional if you want to keep track of the requests being sent
            system(command.c_str());
        }
};