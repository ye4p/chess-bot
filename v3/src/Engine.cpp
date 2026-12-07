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

//
//  Board
//

constexpr Board::Board(Engine& parent) : castling_rights_(0b0000), en_passant_square_(-1), half_move_clock_(0), side_to_move_(Color::White), engine_(parent) {
    bbs_.fill(0ULL);
    occupancies_.fill(0ULL);
    mailbox_.fill(-1);
    castling_rights_ = 0b0000;

    // init_zobrist();
    // initTT();
    // historyCount = 0;
}

void Board::set_bit(uint64_t& bb, uint8_t sq) {
    bb |= 1ULL << sq;
}

void Board::clear_bit(uint64_t& bb, uint8_t sq) {
    bb &= ~(1ULL << sq);
}








//
//  Engine
//

uint64_t Engine::get_bishop_attacks(uint8_t square, uint64_t board_occupancy)
{
    board_occupancy &= bishop_masks_[square];

    int index = (board_occupancy * BISHOP_MAGICS[square]) >> (64 - bishop_relevant_bits_[square]);
    return bishop_attacks_[square][index];
}

uint64_t Engine::get_rook_attacks(uint8_t square, uint64_t board_occupancy)
{
    board_occupancy &= rook_masks_[square];

    int index = (board_occupancy * ROOK_MAGICS[square]) >> (64 - rook_relevant_bits_[square]);
    return rook_attacks_[square][index];
}

void Engine::generate_between() {
    auto get_sq = [](size_t ver, size_t hor) {
        return ver * 8 + hor;
    };

    for (size_t i = 0; i < 64; ++i) {
        for (size_t j = 0; j < 64; ++j) {
            if (i == j) {
                between_[i][j] = 0ULL;
                continue;
            }

            uint64_t bb = 0ULL;

            size_t ver_i = i / 8;
            size_t hor_i = i % 8;

            size_t ver_j = j / 8;
            size_t hor_j = j % 8;

            // Rooks
            if (ver_i == ver_j || hor_i == hor_j) {
                bool ver_same = ver_i == ver_j;

                size_t smaller = 0;
                size_t bigger = 0;
                if (ver_same) {
                    smaller = std::min(hor_i, hor_j);
                    bigger = std::max(hor_i, hor_j);
                } else {
                    smaller = std::min(ver_i, ver_j);
                    bigger = std::max(ver_i, ver_j);
                }

                for (size_t ind = smaller + 1; ind < bigger; ++ind) {
                    if (ver_same)
                        bb |= 1ULL << get_sq(ver_i, ind);
                    else
                        bb |= 1ULL << get_sq(ind, hor_i);
                }
            }

            // Bishops
            int r = i / 8; // ver
            int f = i % 8; // hor

            // NE
            uint64_t NE = 0ULL;
            for (int ii = r + 1, jj = f + 1; ii <= 7 && jj <= 7; ii++, jj++)
            {
                if (get_sq(ii,jj) == j) {
                    bb |= NE;
                    break;
                }
                NE |= 1ULL << get_sq(ii,jj);
            }
            // NW
            uint64_t NW = 0ULL;
            for (int ii = r + 1, jj = f - 1; ii <= 7 && jj >= 0; ii++, jj--)
            {
                if (get_sq(ii,jj) == j) {
                    bb |= NW;
                    break;
                }
                NW |= 1ULL << get_sq(ii,jj);
            }
            // SE
            uint64_t SE = 0ULL;
            for (int ii = r - 1, jj = f + 1; ii >= 0 && jj <= 7; ii--, jj++)
            {
                if (get_sq(ii,jj) == j) {
                    bb |= SE;
                    break;
                }
                SE |= 1ULL << get_sq(ii,jj);
            }
            // SW
            uint64_t SW = 0ULL;
            for (int ii = r - 1, jj = f - 1; ii >= 0 && jj >= 0; ii--, jj--)
            {
                if (get_sq(ii,jj) == j) {
                    bb |= SW;
                    break;
                }
                SW |= 1ULL << get_sq(ii,jj);
            }

            between_[i][j] = bb;
        }
    }
}


