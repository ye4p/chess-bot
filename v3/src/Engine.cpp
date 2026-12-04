#include "../include/Engine.h"



constexpr int INF = 10'000'000;
constexpr int MATE_SCORE = 100'000;


//
//  Move
//

constexpr Move::Move() : data_(0) {}

constexpr Move::Move(uint8_t from, uint8_t to, uint8_t status) 
    : data_(
            (from) |
            (to << 6) |
            (status << 12)
        ) {}

constexpr Move::Move(uint8_t from, uint8_t to, uint8_t status, uint8_t castling_rights, int8_t captured_piece, int8_t en_passant_square, uint8_t ply_counter, uint8_t half_move_clock) 
    : data_(
        (from) |
        (to << 6) |
        (status << 12) |
        (castling_rights << 16) |
        ((captured_piece & 0xF) << 20) |
        ((en_passant_square & 0xFF) << 28) |
        (static_cast<uint64_t>(ply_counter) << 36) |
        (static_cast<uint64_t>(half_move_clock) << 44)
        ) {}

uint64_t Move::get_data() const {
    return data_;
}

uint8_t Move::from() const {
    return static_cast<uint8_t>(data_ & 0b111111);
}

uint8_t Move::to() const {
    return static_cast<uint8_t>((data_ >> 6) & 0b111111);
}

uint8_t Move::status() const {
    return static_cast<uint8_t>((data_ >> 12) & 0b1111);
}


uint8_t Move::get_castling_rights() const {
    return static_cast<uint8_t>((data_ >> 16) & 0xF);
}

int8_t Move::get_captured_piece() const {
    return static_cast<int8_t>((data_ >> 24) & 0xF);
}

int8_t Move::get_en_passant_square() const {
    return static_cast<int8_t>((data_ >> 32) & 0xF);
}

uint8_t Move::get_ply_counter() const {
    return static_cast<uint8_t>((data_ >> 40) & 0xFF);
}

uint8_t Move::get_half_move_clock() const {
    return static_cast<uint8_t>((data_ >> 48) & 0xFF);
}


bool Move::is_promotion() const {
    return (data_ >> 12) & 0b1000;
}

bool Move::is_en_passant() const {
    return ((data_ >> 12) & 0xF) == 0b0101;
}

bool Move::is_castling() const {
    return ((data_ >> 12) & 0xF) == 0b0010 || ((data_ >> 12) & 0xF) == 0b0011;
}

bool Move::is_capture() const {
    return (data_ >> 12) & 0b0100;
}

constexpr Board::Board() : castling_rights_(0b0000), en_passant_square_(-1), half_move_clock_(0), side_to_move_(false) {
    bbs_.fill(0ULL);
    occupancies_.fill(0ULL);
    mailbox_.fill(-1);
    castling_rights_ = 0b0000;
    en_passant_square_ = -1;
    half_move_clock_ = 0;
    side_to_move_ = 0;

        // init_zobrist();
    // initTT();
    // historyCount = 0;
}





//
//  Engine
//


