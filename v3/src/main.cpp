#include "../include/Engine.h"
#include <iostream>

int main() {
    auto e = std::make_unique<Engine>();
    // default position
    // e->set_FEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    // kiwipete
    // e.set_FEN("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");

    // Pos 3
    // e.set_FEN("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1 ");

    // Pos 4
    // e.set_FEN("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");

    // e->launch_perft(6);

    // WAC best move testing.
 
    // e->set_FEN("2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - ");
    // Qg6 

    e->set_FEN("8/7p/5k2/5p2/p1p2P2/Pr1pPK2/1P1R3P/8 b - - 0 1");
    

    e->launch_search(6);

    return 0;
}
