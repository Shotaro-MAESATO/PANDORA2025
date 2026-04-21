CXX = g++
TARGET = deco.mpv

DICT_BASE = Myclass
DICT_SRC = $(DICT_BASE)Dict.cpp
DICT_OBJ = $(DICT_BASE)Dict.o
DICT_LIB = lib$(DICT_BASE).so
DICT_PCM = lib$(DICT_BASE)_rdict.pcm
DICT_ROOTMAP = lib$(DICT_BASE).rootmap

ROOT_CFLAGS = $(shell root-config --cflags)
ROOT_LIBS = $(shell root-config --libs) -lRHTTP

# DEBUG = -Wall
CXXFLAGS = -std=c++17 -O3 -fPIC $(DEBUG) $(ROOT_CFLAGS)

.PHONY: all clean Myclass

all: $(TARGET) $(DICT_LIB)

$(TARGET): $(TARGET).o
	$(CXX) $(TARGET).o $(ROOT_LIBS) -o $(TARGET) -w

$(DICT_LIB): $(DICT_OBJ)
	$(CXX) -shared $(DEBUG) $(DICT_OBJ) $(ROOT_LIBS) -o $(DICT_LIB)

$(TARGET).o: $(TARGET).cpp $(DICT_SRC) DaqConfig.h segidlist.h DigitalFilter.cpp
	$(CXX) -c $(TARGET).cpp $(CXXFLAGS) -o $(TARGET).o

$(DICT_OBJ): $(DICT_SRC)
	$(CXX) -c $(DICT_SRC) $(CXXFLAGS) -o $(DICT_OBJ)

$(DICT_SRC) $(DICT_PCM) $(DICT_ROOTMAP): LinkDef.h
	@echo "Generating dictionary $@..."
	rootcling -f $(DICT_SRC) -s $(DICT_LIB) -rmf $(DICT_ROOTMAP) -rml $(DICT_LIB) -c LinkDef.h

# Compatibility target for manual dictionary generation.
Myclass: $(DICT_SRC)

clean:
	rm -f $(TARGET) $(TARGET).o
	rm -f $(DICT_SRC) $(DICT_OBJ) $(DICT_LIB)
	rm -f $(DICT_PCM) $(DICT_ROOTMAP)
