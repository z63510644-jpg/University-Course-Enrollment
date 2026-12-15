CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra

enrollment: main.cpp data_structures.hpp models.hpp simulator.hpp
	$(CXX) $(CXXFLAGS) -o enrollment main.cpp

clean:
	rm -f enrollment enrollment.exe
