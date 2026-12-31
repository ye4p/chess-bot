#include "../include/Engine.h"
#include <iostream>

static_assert(
    std::atomic<uint64_t>::is_always_lock_free,
    "64-bit atomics must be lock-free"
);
static_assert(sizeof(TTEntry) == 16);
static_assert(alignof(TTEntry) == 16);
static_assert(std::is_trivially_copyable_v<TTEntry>);
static_assert(
    std::atomic<TTEntry>::is_always_lock_free,
    "128-bit TTEntry must be lock-free"
);

static_assert(
    std::atomic<u128>::is_always_lock_free,
    "128-bit atomics must be lock-free"
);

static_assert(std::is_trivially_copyable_v<std::chrono::time_point<std::chrono::steady_clock>>);
static_assert(
    std::atomic<std::chrono::time_point<std::chrono::steady_clock>>::is_always_lock_free,
    "time entries must be lock-free"
);

int main() {
    std::ios_base::sync_with_stdio(false);
    // std::cin.tie(nullptr);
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

    // e->set_FEN("8/7p/5k2/5p2/p1p2P2/Pr1pPK2/1P1R3P/8 b - - 0 1");
    // Rxb2 - not achieved

    // e->set_FEN("5rk1/1ppb3p/p1pb4/6q1/3P1p1r/2P1R2P/PP1BQ1P1/5RKN w - -");
    // e3g3

    // e->set_FEN("r1bq2rk/pp3pbp/2p1p1pQ/7P/3P4/2PB1N2/PP3PPR/2KR4 w - -");
    // h6h7
 
    // e->set_FEN("5k2/6pp/p1qN4/1p1p4/3P4/2PKP2Q/PP3r2/3R4 b - -");
    // c6c4

    //e->set_FEN("7k/p7/1R5K/6r1/6p1/6P1/8/8 w - -");
    // b6b7

    //e->set_FEN("rnbqkb1r/pppp1ppp/8/4P3/6n1/7P/PPPNPPP1/R1BQKBNR b KQkq -");
    // g4e3

    e->uci_loop();

    return 0;
}
