#pragma once

#include <vector>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <fstream>
#include <string>
#include <stdexcept>
#include <chrono>
#include <numeric>

//===================== Paramter file Reader =====================
class ConfigReader {
private:
    std::ifstream configFile;
    std::string filename;
    std::vector<std::string> keys;
    std::vector<std::string> values;

    std::string get_value(const std::string& key) const {
        for (size_t i = 0; i < keys.size(); ++i) {
            if (keys[i] == key) {
                return values[i];
            }
        }
        throw std::runtime_error("Key not found in config file: " + key);
    }
public:
    ConfigReader(const std::string filename) : configFile(filename), filename(filename), keys(), values(){

        if (!configFile.is_open()) {throw std::runtime_error("Failed to open file: " + filename); }
        // read all key-value pairs into a map
        std::string line;
        std::string key;
        std::string value;
        while (std::getline(configFile, line)) {
            if(line.empty()) continue;
            if (line[0] == '#' || (line[0] == '/' && line[1] == '/')) continue;
            size_t pos = line.find('=');
            if (pos == std::string::npos) continue;
            key = line.substr(0, pos);
            value = line.substr(pos+1);
            // remove whitespaces
            key.erase(std::remove_if(key.begin(), key.end(), ::isspace), key.end());
            value.erase(std::remove_if(value.begin(), value.end(), ::isspace), value.end());
            // add key, values to vectors
            keys.push_back(key);
            values.push_back(value);
        }
        keys.shrink_to_fit();
        values.shrink_to_fit();
        if (keys.size() != values.size()) {throw std::runtime_error("Number of keys and values do not match in config file: " + filename); }
    }
    
    ~ConfigReader(){
        configFile.close();
        if(configFile.is_open()) {std::cerr << "Failed to close file: " << filename << std::endl; }
    }

    double get_double(const std::string& key) const {
        std::istringstream iss(get_value(key));
        double value;
        iss >> value;
        if (iss.fail()) {
            throw std::runtime_error("Failed to convert value to type: " + std::to_string(value));
        }
        return value;
    }

    int get_int(const std::string& key) const {
        std::istringstream iss(get_value(key));
        int value;
        iss >> value;
        if (iss.fail()) {
            throw std::runtime_error("Failed to convert value to type: " + std::to_string(value));
        }
        return value;
    }

    size_t get_size_t(const std::string& key) const {
        std::istringstream iss(get_value(key));
        size_t value;
        iss >> value;
        if (iss.fail()) {
            throw std::runtime_error("Failed to convert value to type: " + std::to_string(value));
        }
        return value;
    }

    std::string get_string(const std::string& key) const {
        return get_value(key);
    }

    double3 get_double3(const std::string& key) const {
        std::istringstream iss(get_value(key));
        double3 value;
        char c;
        iss >> c; if(c != '<') throw std::runtime_error("Specify double3 in config as < x, x, x >");
        iss >> value.x;
        iss >> c; if(c != ',') throw std::runtime_error("Specify double3 in config as < x, x, x >");
        iss >> value.y;
        iss >> c; if(c != ',') throw std::runtime_error("Specify double3 in config as < x, x, x >");
        iss >> value.z;
        iss >> c; if(c != '>') throw std::runtime_error("Specify double3 in config as < x, x, x >");
        
        if (iss.fail()) throw std::runtime_error("Failed to convert value to type: " + get_value(key));
            
        return value;
    }

    std::string configfile_to_string() const {
        std::string result;
        for (size_t i = 0; i < keys.size(); ++i) {
            result += keys[i] + " = " + values[i] + "\n";
        }
        return result;
    }
    
};


//===================== Timer Class =====================

typedef decltype(std::chrono::high_resolution_clock::now()) ti;
class Timer {
private:
  ti t1; // start time
  ti t2; // end time
  std::vector<double> t;
public:
  Timer() : t1(), t2(), t(0) {}
  inline void start() {
    t1 = std::chrono::high_resolution_clock::now();
  }
  inline void stop() {
    t2 = std::chrono::high_resolution_clock::now();
  }
  double add_duration() {
    t.push_back(std::chrono::duration<double>(t2 - t1).count());
    return t.back();
  }
  double add_tpt(size_t steps) {
    t.push_back(std::chrono::duration<double>(t2 - t1).count() / steps);
    return t.back();
  }

  double middled_duration() {
    return std::accumulate(t.begin(),t.end(),0.0) / t.size();
  }
};

//===================== Debug printer =====================
// Output generation only compiled if DEBUG is defined at compiletime

enum class Color {
    RED,
    GREEN,
    BLUE,
    WHITE,
    YELLOW,
    PURPLE
};

inline void debug_print([[maybe_unused]] const std::string& msg, [[maybe_unused]] Color color = Color::WHITE) {
    #ifdef DEBUG
        std::string colorCode;
        switch (color) {
            case Color::RED:
                colorCode = "\033[31m"; // Red color code
                break;
            case Color::GREEN:
                colorCode = "\033[32m"; // Green color code
                break;
            case Color::BLUE:
                colorCode = "\033[34m"; // Blue color code
                break;
            case Color::WHITE:
                colorCode = "\033[37m"; // White color code
                break;
            case Color::YELLOW:
                colorCode = "\033[33m"; // Yellow color code
                break;
            case Color::PURPLE:
                colorCode = "\033[35m"; // Purple color code
                break;
        }
        std::cout << colorCode << msg << "\033[0m" << std::endl; // Reset color code
    #endif
}

// ===================== Terminal I/O ========================

void clear_terminal() {
    #ifdef DEBUG
        return;
    #endif
    std::cout << "\033[2J\033[1;1H";
    std::cout.flush();
}


// ===================== MATH ========================

// ---------------------- 3D Vector ----------------------
// ------- double3 -------

__host__ __device__
inline double length(const double3& v) {
    return sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
}

__host__ __device__
inline double dot(const double3& a, const double3& b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

// ---------------------- Quaternions ----------------------

__host__ __device__ 
inline void quaternion_multiply(const double& a0, const double& a1, const double& a2, const double& a3,
                                const double& b0, const double& b1, const double& b2, const double& b3,
                                double& c0, double& c1, double& c2, double& c3){
    c0 = a0*b0 - a1*b1 - a2*b2 - a3*b3;
    c1 = a0*b1 + a1*b0 + a2*b3 - a3*b2;
    c2 = a0*b2 - a1*b3 + a2*b0 + a3*b1;
    c3 = a0*b3 + a1*b2 - a2*b1 + a3*b0;
}

__host__ __device__
inline void normalize_quaternion(double& a0, double& a1, double& a2, double& a3){
    double norm = sqrt(a0*a0 + a1*a1 + a2*a2 + a3*a3);
    a0 /= norm;
    a1 /= norm;
    a2 /= norm;
    a3 /= norm;
}

__host__ __device__
inline void quaternion_conjugate(const double& a0, const double& a1, const double& a2, const double& a3,
                                double& c0, double& c1, double& c2, double& c3){
    c0 = a0;
    c1 = -a1;
    c2 = -a2;
    c3 = -a3;
}

__host__ __device__
inline void quaternion_inverse(const double& a0, const double& a1, const double& a2, const double& a3,
                                double& c0, double& c1, double& c2, double& c3){
    double norm = sqrt(a0*a0 + a1*a1 + a2*a2 + a3*a3);
    c0 = a0 / norm;
    c1 = -a1 / norm;
    c2 = -a2 / norm;
    c3 = -a3 / norm;
}
// Rotate 3D orientation vector by unit quaternion
__host__ __device__
inline void rotate_orientation(const double& q0, const double& q1, const double& q2, const double& q3,
                                double& v0, double& v1, double& v2){
    // Rotates te given vector by the given quaternion
    double q0q0 = q0*q0;
    double q1q1 = q1*q1;
    double q2q2 = q2*q2;
    double q3q3 = q3*q3;
    double q0q1 = q0*q1;
    double q0q2 = q0*q2;
    double q0q3 = q0*q3;
    double q1q2 = q1*q2;
    double q1q3 = q1*q3;
    double q2q3 = q2*q3;

    double v0_ = (q0q0 + q1q1 - q2q2 - q3q3) * v0 + 2 * (q1q2 - q0q3) * v1 + 2 * (q1q3 + q0q2) * v2;
    double v1_ = 2 * (q1q2 + q0q3) * v0 + (q0q0 - q1q1 + q2q2 - q3q3) * v1 + 2 * (q2q3 - q0q1) * v2;
    double v2_ = 2 * (q1q3 - q0q2) * v0 + 2 * (q2q3 + q0q1) * v1 + (q0q0 - q1q1 - q2q2 + q3q3) * v2;
    v0 = v0_; v1 = v1_; v2 = v2_;
}

__host__ __device__
inline void rotate_ball_orientation(const double& q0, const double& q1, const double& q2, const double& q3,
                                    double& v0, double& v1, double& v2){
    //Overwrites a vector computed by rotating (0,0,1)T by the given quaternion
    v0 = 2 * (q1*q3 + q0*q2);
    v1 = 2 * (q2*q3 - q0*q1);
    v2 = q0*q0 - q1*q1 - q2*q2 + q3*q3;
}

