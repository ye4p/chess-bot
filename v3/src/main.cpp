#include "../include/Engine.h"
#include <iostream>

int main() {
    Engine e;
    e.set_FEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    std::cout << "Hello world\n";
    e.launch_perft(1);
    return 0;
}
