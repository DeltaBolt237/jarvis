SRC = ../lib/snapcore/snapcore.cpp ../lib/snapcore/endpoint.cpp
replay: replay.cpp $(SRC) ../lib/snapcore/*.h
	$(CXX) -std=c++17 -O2 -Wall -o $@ replay.cpp $(SRC)

sweep: sweep.cpp $(SRC) ../lib/snapcore/*.h ../test/synth.h
	$(CXX) -std=c++17 -O2 -Wall -o $@ sweep.cpp $(SRC)
