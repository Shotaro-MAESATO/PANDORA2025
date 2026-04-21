# Compiler and main executable name.
CXX = g++
TARGET = deco.mpv

# ROOT dictionary-related output names.
DICT_BASE = Myclass
DICT_SRC = $(DICT_BASE)Dict.cpp
DICT_OBJ = $(DICT_BASE)Dict.o
DICT_LIB = lib$(DICT_BASE).so
DICT_PCM = lib$(DICT_BASE)_rdict.pcm
DICT_ROOTMAP = lib$(DICT_BASE).rootmap

# ROOT compile/link flags from root-config.
ROOT_CFLAGS = $(shell root-config --cflags)
ROOT_LIBS = $(shell root-config --libs) -lRHTTP

# DEBUG = -Wall
# Common C++ compile flags.
CXXFLAGS = -std=c++17 -O3 -fPIC $(DEBUG) $(ROOT_CFLAGS)

.PHONY: all clean Myclass

# Default target: build both the analyzer executable and dictionary library.
all: $(TARGET) $(DICT_LIB)

# Link the main executable.
$(TARGET): $(TARGET).o
	$(CXX) $(TARGET).o $(ROOT_LIBS) -o $(TARGET) -w

# Build shared library for ROOT dictionary symbols.
$(DICT_LIB): $(DICT_OBJ)
	$(CXX) -shared $(DEBUG) $(DICT_OBJ) $(ROOT_LIBS) -o $(DICT_LIB)

# Rebuild executable object if code, dictionary source, or local headers change.
$(TARGET).o: $(TARGET).cpp $(DICT_SRC) DaqConfig.h segidlist.h DigitalFilter.cpp
	$(CXX) -c $(TARGET).cpp $(CXXFLAGS) -o $(TARGET).o

# Compile generated dictionary source.
$(DICT_OBJ): $(DICT_SRC)
	$(CXX) -c $(DICT_SRC) $(CXXFLAGS) -o $(DICT_OBJ)

# Generate ROOT dictionary source and companion files.
# This ensures clean -> make recreates all dictionary artifacts.
$(DICT_SRC) $(DICT_PCM) $(DICT_ROOTMAP): LinkDef.h
	@echo "Generating dictionary $@..."
	rootcling -f $(DICT_SRC) -s $(DICT_LIB) -rmf $(DICT_ROOTMAP) -rml $(DICT_LIB) -c LinkDef.h

# Compatibility target for manual dictionary generation.
Myclass: $(DICT_SRC)

# Remove all build outputs, including generated dictionary files.
clean:
	rm -f $(TARGET) $(TARGET).o
	rm -f $(DICT_SRC) $(DICT_OBJ) $(DICT_LIB)
	rm -f $(DICT_PCM) $(DICT_ROOTMAP)
