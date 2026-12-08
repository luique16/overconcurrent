CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -pthread -MMD -MP
SRCS = $(wildcard *.cpp)
OBJS = $(SRCS:.cpp=.o)

overconcurrent: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $<

clean:
	rm -f overconcurrent *.o *.d

-include $(OBJS:.o=.d)
