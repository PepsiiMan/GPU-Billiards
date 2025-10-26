# configuration
TARGET = billiard
BUILD_DIR = ../build
HEADERS = ./util/general-util.hpp ./util/cuda-util.hpp ./util/$(TARGET)-timestepping-util.hpp
#HEADERS += ./util/obstacles.hpp
HEADERS += ./timestepping.hpp
LDFLAGS = -lstdc++fs

.PHONY: all
all: mk-target-dir $(TARGET)


mk-target-dir:
	mkdir -p $(BUILD_DIR)


# build rules

$(BUILD_DIR)/$(TARGET): $(TARGET).cu $(HEADERS)
	 nvcc -DBASE -DDEBUG -arch=sm_80 -O3 -o $(BUILD_DIR)/$(TARGET) $(TARGET).cu $(LDFLAGS)


# aliases without build directory

.PHONY: $(TARGET)
$(TARGET): $(BUILD_DIR)/$(TARGET)


# clean target

.PHONY: clean
clean:
	rm $(targets)