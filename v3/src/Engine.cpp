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

    generateKingMoves();
    generatePawnMoves();
    generateKnightMoves();
    generateBishopMoves();
    generateRookMoves();
    // init_zobrist();
    // initTT();
    // historyCount = 0;
}



//
//  Initialization
//

uint64_t Board::mask_pawn_attacks(int side, int square)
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

uint64_t Board::mask_pawn_push(int side, int square, int push)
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

uint64_t Board::mask_knight_attacks(int square)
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
uint64_t Board::mask_king_attacks(int square)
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
uint64_t Board::mask_bishop_attacks(int square)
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

uint64_t Board::mask_rook_attacks(int square)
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

void Board::generate_knight_moves()
{
    for (int i = 0; i < 64; i++)
    {
        knight_masks[i] = mask_knight_attacks(i);
    }
}

void Board::generate_king_moves()
{
    for (int i = 0; i < 64; i++)
    {
        king_masks[i] = mask_king_attacks(i);
    }
}

void Board::generate_pawn_moves()
{
    for (int i = 0; i < 64; i++)
    {
        pawn_masks[0][i] = mask_pawn_attacks(0, i);
        pawn_masks[1][i] = mask_pawn_attacks(1, i);
        pawn_push[0][i] = mask_pawn_push(0, i, 1);
        pawn_push[1][i] = mask_pawn_push(1, i, 1);
        pawn_double_push[0][i] = mask_pawn_push(0, i, 2);
        pawn_double_push[1][i] = mask_pawn_push(1, i, 2);
    }
}


//
//  Engine
//

constexpr Engine::Engine() {

}
