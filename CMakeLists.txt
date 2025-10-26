cmake_minimum_required(VERSION 3.21)
project(Billiard VERSION 1.0
                    DESCRIPTION "GPU accelerated Billiard game" 
                    LANGUAGES CXX CUDA)


option(DEBUG_MODE "Build with debug mode" OFF)
option(USE_OPENMP "Use OpenMP parallelization" ON)
option(LIVE_VIS "Visualize the simulation in real time" OFF)
option(VTK_OUTPUT "Print out .vtp files for replay with ParaView" ON)

if(DEBUG_MODE)
    add_compile_definitions(DEBUG)
endif()

if(LIVE_VIS)
    add_compile_definitions(LIVE_VIS)
endif()

if(VTK_OUTPUT)
    add_compile_definitions(VTK_OUTPUT)
endif()

if(USE_OPENMP)
    find_package(OpenMP REQUIRED)
    if (OPENMP_FOUND)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${OpenMP_CXX_FLAGS}")
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${OpenMP_C_FLAGS}")
        set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler=${OpenMP_CXX_FLAGS}")
        add_compile_definitions(USE_OPENMP)
    endif()
endif()


set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/build)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_BUILD_TYPE Release)

add_subdirectory(src)