#include <vector>
#include <array>
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>

class Move {
public:
    // First 16 bits - move.
    //  Next 32 bits - undo
    //

    // 6 - from
    // 6 - to
    // 4 - status
    //
    // 8(4) - castling rights
    // 8 signed(4) - captured piece
    // 8 signed(4) - en passant square
    // 8 - ply counter
    // 8 - half move clock

    // NEW WAY - 4 bits for variations:
    // 0000 - quiet
    // 0001 - pawn double push
    // 0010 - king castle
    // 0011 - queen castle
    // 0100 - capture
    // 0101 - en passant
    // 1000 - knight promotion
    // 1001 - bishop promotion
    // 1010 - rook promotion
    // 1011 - queen promotion
    // 1100 - knight promotion + capture
    // 1101 - bishop promotion + capture
    // 1110 - rook promotion + capture
    // 1111 - queen promotion + capture


    constexpr Move();
    constexpr Move(uint8_t from, uint8_t to, uint8_t status);
    constexpr Move(uint8_t from, uint8_t to, uint8_t status, uint8_t castling_rights, int8_t captured_piece, int8_t en_passant_square, uint8_t ply_counter, uint8_t half_move_clock);

    uint16_t get_data() const;
    uint8_t from() const;
    uint8_t to() const;
    uint8_t status() const;

    uint8_t get_castling_rights() const;
    int8_t get_captured_piece() const;
    int8_t get_en_passant_square() const;
    uint8_t get_ply_counter() const;
    uint8_t get_half_move_clock() const;

    bool is_promotion() const;
    bool is_en_passant() const;
    bool is_castling() const;
    bool is_capture() const;

private:
    uint64_t data_;
};

class Board {
public:
    Board();
    inline void set_bit(uint8_t bb_index, uint8_t sq);
    inline void clear_bit(uint8_t bb_index, uint8_t sq);
    inline bool is_big_set(uint8_t bb_index, uint8_t sq);
    inline int8_t piece_on(uint8_t sq);


    // Initialization
    uint64_t mask_pawn_attacks(int side, int square);
    uint64_t mask_pawn_push(int side, int square, int push);
    uint64_t mask_knight_attacks(int square);
    uint64_t mask_king_attacks(int square);
    uint64_t mask_bishop_attacks(int square);
    uint64_t mask_rook_attacks(int square);

    void generate_knight_moves();
    void generate_king_moves();
    void generate_pawn_moves();
    // void generate_bishop_moves();
    // void generate_rook_moves();

private:
    // a1 = 0, h8 - 63;
    std::array<uint64_t, 12> bbs_;
    // 0-5 - white pieces. 0 - pawns, 1 - knights, 2 - bishops, 3 - rooks, 4 - queen, 5 - king
    // 6-11 - black pieces. 6 - pawns, 7 - knights, 8 - bishops, 9 - rooks, 10 - queen, 11 - king
    std::array<uint64_t, 3> occupancies_;
    // 0 - all white pieces, 1 - all black pieces, 2 - all pieces

    std::array<int8_t, 64> mailbox_;

    uint8_t castling_rights_; // = 0b0000; // 1st - white king, 2nd - white queen, 3rd - black king, 4th - black queen

    int8_t en_passant_square_; // = -1;

    uint8_t ply_counter_; // = 0;

    uint8_t half_move_clock_;

    bool side_to_move_; // = 0;

    std::array<Move, MAX_MOVES * MAX_DEPTH> move_list_;
};

class Engine {
public:
    constexpr Engine();
};
