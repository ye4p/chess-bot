#include "../include/Engine.h"



constexpr int MAX_DEPTH = 256;
constexpr int MAX_MOVES = 256;
constexpr int INF = 10'000'000;
constexpr int MATE_SCORE = 100'000;

//
//  Undo
//

Undo::Undo() : undo_(0) {}

Undo::Undo(uint8_t castling_rights, int8_t captured_piece, int8_t en_passant_square, uint8_t ply_counter) 
    : undo_(
            (static_cast<uint32_t>(casting_rights) << 24) |
            (static_cast<uint32_t>(captured_piece) << 16) | 
            (statis_cast<uint32_t>(en_passant_square) << 8) | 
            (static_cast<uint32_t>(ply_counter))
        ) {}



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
        (casting_rights << 16) |
        ((captured_piece & 0xF) << 20) |
        ((en_passant_square & 0xFF) << 28) |
        (ply_counter << 36) |
        (half_move_clock << 44)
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


uint8_t Move::get_castling_right() const {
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
    return static_cast<uint8_t>((data >> 48) & 0xFF);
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

constexpr Board::Board() : castling_right(0b0000), en_passant_square(-1), half_move_clock(0), full_move_clock(1), side_to_move(false) {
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

constexpr Engine::Engine() {
    generate_king_moves();
    generate_pawn_moves();
    generate_knight_moves();
    generate_bishop_moves();
    generate_rook_moves();

}


//
//  Move pregeneration
//

uint64_t Engine::mask_pawn_attacks(int side, int square)
{
    uint64_t attack = 0ULL;

    int rank = square / 8;
    int file = square % 8;

    int f1 = file + 1;
    int f2 = file - 1;
    int r = rank + (!side ? +1 : -1);

    if (r >= 0 && r < 8 && f1 >= 0 && f1 < 8)
    {
        attack |= (1ULL << (r * 8 + f1));
    }
    if (r >= 0 && r < 8 && f2 >= 0 && f2 < 8)
    {
        attack |= (1ULL << (r * 8 + f2));
    }
    // if (attack > 0)
    // {
    //     displayBB(attack);
    // }
    return attack;
}

uint64_t Engine::mask_pawn_push(int side, int square, int push)
{
    uint64_t attack = 0ULL;
    int rank = square / 8;
    int file = square % 8;
    int dir = (side ? -1 : 1);
    int r = rank + (push * dir);
    if (r >= 0 && r < 8)
    {
        attack |= (1ULL << (r * 8 + file));
    }
    // if (attack)
    // {
    //     displayBB(attack);
    // }

    return attack;
}

uint64_t Engine::mask_knight_attacks(int square)
{
    uint64_t attacks = 0ULL;

    int rank = square / 8;
    int file = square % 8;

    int dr[] = {-2, -1, 1, 2, 2, 1, -1, -2};
    int df[] = {1, 2, 2, 1, -1, -2, -2, -1};

    for (int i = 0; i < 8; i++)
    {
        int r = rank + dr[i];
        int f = file + df[i];

        if (r >= 0 && r < 8 && f >= 0 && f < 8)
        {
            attacks |= (1ULL << (r * 8 + f));
        }
    }
    // if (attacks > 0)
    // {
    //     displayBoard(attacks);
    // }
    return attacks;
}
uint64_t Engine::mask_king_attacks(int square)
{
    uint64_t attacks = 0ULL;

    int rank = square / 8;
    int file = square % 8;

    int dr[] = {-1, 0, 1, -1, 1, -1, 0, 1};
    int df[] = {-1, -1, -1, 0, 0, 1, 1, 1};

    for (int i = 0; i < 8; i++)
    {
        int r = rank + dr[i];
        int f = file + df[i];
        if (r >= 0 && r < 8 && f >= 0 && f < 8)
        {
            attacks |= (1ULL << (r * 8 + f));
        }
    }
    // if (attacks > 0)
    // {
    //     displayBoard(attacks);
    // }
    return attacks;
}
uint64_t Engine::mask_bishop_attacks(int square)
{
    uint64_t attacks = 0ULL;

    int rank = square / 8;
    int file = square % 8;

    int dr[] = {-1, -1, 1, 1};
    int df[] = {-1, 1, -1, 1};

    for (int i = 0; i < 4; i++)
    {
        int r = rank + dr[i];
        int f = file + df[i];
        while (r > 0 && r < 7 && f > 0 && f < 7)
        {
            attacks |= (1ULL << (r * 8 + f));
            r += dr[i];
            f += df[i];
        }
    }
    // if (attacks>0) {
    //     displayBoard(attacks);
    // }
    return attacks;
}

uint64_t Engine::mask_rook_attacks(int square)
{
    uint64_t attacks = 0ULL;

    int rank = square / 8;
    int file = square % 8;

    int dr[] = {0, 0, -1, 1};
    int df[] = {-1, 1, 0, 0};

    for (int i = 0; i < 4; i++)
    {
        int r = rank + dr[i];
        int f = file + df[i];
        while (((r > 0 && r < 7) || ((rank == 0 || rank == 7) && df[i] != 0)) && ((f > 0 && f < 7) || ((file == 0 || file == 7) && dr[i] != 0)))
        {
            attacks |= (1ULL << (r * 8 + f));
            r += dr[i];
            f += df[i];
        }
    }
    // if (attacks>0) {
    //     displayBoard(attacks);
    // }
    return attacks;
}

void Engine::generate_knight_moves()
{
    for (int i = 0; i < 64; i++)
    {
        knight_masks_[i] = mask_knight_attacks(i);
    }
}

void Engine::generate_king_moves()
{
    for (int i = 0; i < 64; i++)
    {
        king_masks_[i] = mask_king_attacks(i);
    }
}

void Engine::generate_pawn_moves()
{
    for (int i = 0; i < 64; i++)
    {
        pawn_masks_[0][i] = mask_pawn_attacks(0, i);
        pawn_masks_[1][i] = mask_pawn_attacks(1, i);
        pawn_push_[0][i] = mask_pawn_push(0, i, 1);
        pawn_push_[1][i] = mask_pawn_push(1, i, 1);
        pawn_double_push_[0][i] = mask_pawn_push(0, i, 2);
        pawn_double_push_[1][i] = mask_pawn_push(1, i, 2);
    }
}



//
//  Magic
//



uint64_t Engine::get_bishop_attacks(int square, uint64_t board_occupancy)
{
    board_occupancy &= bishop_masks_[square];

    int index = (board_occupancy * BISHOP_MAGICS[square]) >> (64 - bishop_relevant_bits_[square]);
    return bishop_attacks_[square][index];
}

uint64_t Engine::get_rook_attacks(int square, uint64_t board_occupancy)
{
    board_occupancy &= rook_masks_[square];

    int index = (board_occupancy * ROOK_MAGICS[square]) >> (64 - rook_relevant_bits_[square]);
    return rook_attacks_[square][index];
}

void Engine::generate_bishop_moves()
{
    for (int i = 0; i < 64; i++)
    {
        bishop_masks_[i] = mask_bishop_attacks(i);
        bishop_relevant_bits_[i] = popcount(bishop_masks_[i]);

        int occupancy_count = 1 << bishop_relevant_bits_[i];

        // Generating all occupancies and attacks
        for (int j = 0; j < occupancy_count; j++)
        {
            uint64_t occupancy = set_occupancy(j, bishop_relevant_bits_[i], bishop_masks_[i]);

            // Computing exact attacks for this occupancy (smhw related to ray tracing)
            uint64_t attacks = bishop_attacks_from_occupancy(i, occupancy);

            // Filling magic attack table
            int magic_index = (occupancy * BISHOP_MAGICS[i]) >> (64 - bishop_relevant_bits_[i]);
            bishop_attacks_[i][magic_index] = attacks;
        }
    }
}

void Engine::generate_rook_moves()
{
    for (int i = 0; i < 64; i++)
    {
        // gen all attack masks and relevant bits
        rook_masks_[i] = mask_rook_attacks(i);
        rook_relevant_bits_[i] = popcount(rook_masks_[i]);

        int occupancy_count = 1 << rook_relevant_bits_[i];

        for (uint64_t j = 0; j < occupancy_count; j++)
        {
            uint64_t occupancy = set_occupancy(j, rook_relevant_bits_[i], rook_masks_[i]);
            uint64_t attacks = rook_attacks_from_occupancy(i, occupancy);

            int magic_index = (occupancy * ROOK_MAGICS[i]) >> (64 - rook_relevant_bits_[i]);
            rook_attacks_[i][magic_index] = attacks;
        }
    }
}
uint64_t Engine::mask_bishop_attacks(int square)
{
    uint64_t attacks = 0ULL;

    int rank = square / 8;
    int file = square % 8;

    int dr[] = {-1, -1, 1, 1};
    int df[] = {-1, 1, -1, 1};

    for (int i = 0; i < 4; i++)
    {
        int r = rank + dr[i];
        int f = file + df[i];
        while (r > 0 && r < 7 && f > 0 && f < 7)
        {
            attacks |= (1ULL << (r * 8 + f));
            r += dr[i];
            f += df[i];
        }
    }
    // if (attacks>0) {
    //     displayBoard(attacks);
    // }
    return attacks;
}

uint64_t Engine::mask_rook_attacks(int square)
{
    uint64_t attacks = 0ULL;

    int rank = square / 8;
    int file = square % 8;

    int dr[] = {0, 0, -1, 1};
    int df[] = {-1, 1, 0, 0};

    for (int i = 0; i < 4; i++)
    {
        int r = rank + dr[i];
        int f = file + df[i];
        while (((r > 0 && r < 7) || ((rank == 0 || rank == 7) && df[i] != 0)) && ((f > 0 && f < 7) || ((file == 0 || file == 7) && dr[i] != 0)))
        {
            attacks |= (1ULL << (r * 8 + f));
            r += dr[i];
            f += df[i];
        }
    }
    // if (attacks>0) {
    //     displayBoard(attacks);
    // }
    return attacks;
}

uint64_t Engine::set_occupancy(int index, int bits, uint64_t mask)
{
    uint64_t occupancy = 0ULL;
    for (int i = 0; i < bits; i++)
    {
        int square = get_lsb_index(mask);
        mask &= mask - 1;
        if (index & (1 << i))
        {
            occupancy |= (1ULL << square);
        }
    }
    return occupancy;
}

uint64_t Engine::bishop_attacks_from_occupancy(int square, uint64_t blockers)
{
    uint64_t attacks = 0ULL;
    int r = square / 8;
    int f = square % 8;

    // NE
    for (int i = r + 1, j = f + 1; i <= 7 && j <= 7; i++, j++)
    {
        attacks |= (1ULL << (i * 8 + j));
        if (blockers & (1ULL << (i * 8 + j)))
            break;
    }
    // NW
    for (int i = r + 1, j = f - 1; i <= 7 && j >= 0; i++, j--)
    {
        attacks |= (1ULL << (i * 8 + j));
        if (blockers & (1ULL << (i * 8 + j)))
            break;
    }
    // SE
    for (int i = r - 1, j = f + 1; i >= 0 && j <= 7; i--, j++)
    {
        attacks |= (1ULL << (i * 8 + j));
        if (blockers & (1ULL << (i * 8 + j)))
            break;
    }
    // SW
    for (int i = r - 1, j = f - 1; i >= 0 && j >= 0; i--, j--)
    {
        attacks |= (1ULL << (i * 8 + j));
        if (blockers & (1ULL << (i * 8 + j)))
            break;
    }
    return attacks;
}

uint64_t Engine::rook_attacks_from_occupancy(int square, uint64_t blockers)
{
    uint64_t attacks = 0ULL;
    int r = square / 8;
    int f = square % 8;
    // N
    for (int i = r + 1; i <= 7; i++)
    {
        attacks |= (1ULL << (i * 8 + f));
        if (blockers & (1ULL << (i * 8 + f)))
            break;
    }
    // S
    for (int i = r - 1; i >= 0; i--)
    {
        attacks |= (1ULL << (i * 8 + f));
        if (blockers & (1ULL << (i * 8 + f)))
            break;
    }
    // E
    for (int j = f + 1; j <= 7; j++)
    {
        attacks |= (1ULL << (r * 8 + j));
        if (blockers & (1ULL << (r * 8 + j)))
            break;
    }
    // W
    for (int j = f - 1; j >= 0; j--)
    {
        attacks |= (1ULL << (r * 8 + j));
        if (blockers & (1ULL << (r * 8 + j)))
            break;
    }
    return attacks;
}
