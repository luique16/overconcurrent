CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -pthread -MMD -MP

# Threads, semaforos e regras do jogo (iguais nas duas versoes)
NUCLEO = estado.cpp cliente.cpp cozinheiro.cpp garcom.cpp comprador.cpp acoes.cpp

# Versao de terminal:  make        -> ./overconcurrent
TERMINAL = main.cpp tela.cpp terminal.cpp

# Versao grafica:      make gui    -> ./overconcurrent_gui
# A raylib ja vem compilada na pasta raylib/ (nao precisa instalar nada)
GUI = gui.cpp
RAYLIB_FLAGS = -isystem raylib/include
RAYLIB_LIBS = raylib/lib/libraylib.a -l:libGL.so.1 -l:libX11.so.6 -lm -ldl -lrt

OBJS_NUCLEO = $(NUCLEO:.cpp=.o)

overconcurrent: $(OBJS_NUCLEO) $(TERMINAL:.cpp=.o)
	$(CXX) $(CXXFLAGS) -o $@ $^

gui: overconcurrent_gui

overconcurrent_gui: $(OBJS_NUCLEO) $(GUI:.cpp=.o)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(RAYLIB_LIBS)

gui.o: gui.cpp
	$(CXX) $(CXXFLAGS) $(RAYLIB_FLAGS) -c $<

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $<

clean:
	rm -f overconcurrent overconcurrent_gui *.o *.d

.PHONY: gui clean

-include $(wildcard *.d)
