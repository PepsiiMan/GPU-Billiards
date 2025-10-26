#pragma once

#include <stdio.h>


#define GPU_ERROR(ans)                                                         \
  { gpuAssert((ans), __FILE__, __LINE__); }
inline void gpuAssert(cudaError_t code, const char *file, int line,
                      bool abort = true) {
  if (code != cudaSuccess) {
    printf( "GPUassert: %s in %s:%d\n", cudaGetErrorString(code), file, line);

    if (abort)
      exit(code);
  }
}