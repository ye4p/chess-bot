#include "../include/Engine.h"

template<Color side_to_move>
uint32_t Board::generate_moves(uint32_t offset) {

    const auto [king_ind, your_color, enemy_color, beg_id, end_id] = [] -> std::tuple<uint8_t, uint8_t, uint8_t, uint8_t, uint8_t> {
        if constexpr (side_to_move == Color::White)
            return {5, 0, 6, 0, 6};
        else
            return {11, 6, 0, 6, 12};
    }();

    uint64_t occupancies_your_side = 0ULL;
    uint64_t occupancies_enemy = 0ULL;
    uint64_t occupancies_all = 0ULL;

    for (uint8_t i = 0; i < 12; ++i) {
        occupancies_all |= bbs_[i];
        if (i >= beg_id && i < end_id) {
            occupancies_your_side |= bbs_[i];
        } else {
            occupancies_enemy |= bbs_[i];
        }
    }
    uint64_t occupancies_no_our_king = occupancies_all & ~bbs_[king_ind];

    size_t count = offset;

    uint8_t king_sq = get_lsb(bbs_[king_ind]);

    uint64_t checkers = 0ULL;
    checkers |= engine_.knight_masks_[king_sq] & bbs_[1 + enemy_color];
    checkers |= engine_.king_masks_[king_sq] & bbs_[5 + enemy_color];
    checkers |= engine_.pawn_masks_[!static_cast<uint8_t>(side_to_move)][king_ind] & bbs_[enemy_color];
    checkers |= engine_.get_rook_attacks(king_sq, occupancies_all) & (bbs_[3 + enemy_color] & bbs_[4 + enemy_color]);
    checkers |= engine_.get_bishop_attacks(king_sq, occupancies_all) & (bbs_[2 + enemy_color] & bbs_[4 + enemy_color]);




    // generate king moves
    uint8_t from = get_lsb(bbs_[king_ind]);
    uint64_t moves = engine_.king_masks_[from] & ~occupancies_your_side & ~checkers;
    while (moves) {
        uint8_t to = pop_lsb(moves);
        if ((1ULL << to) & occupancies_enemy) {
            move_list_[count] = Move(from, to, static_cast<uint8_t>(MoveStatus::Capture));
        } else {
            move_list_[count] = Move(from, to, static_cast<uint8_t>(MoveStatus::Quiet));
        }
        ++count;
    }

    uint64_t check_mask = ~0ULL;

    uint8_t checkers_popcount = std::popcount(checkers);
    if (checkers_popcount > 1) { // only king moves are available cause 2 pieces are attacking king
        return count;
    } else if (checkers_popcount == 1) {
        check_mask = checkers | engine_.between_[king_ind][get_lsb(checkers)];
        // not to generate moves for pieces that can block check, we just use this 
        // mask with mask of where piece can go from its location
    }

    if (checkers_popcount == 0) { // generate castlings only if not under check
        // Queen side castling
        constexpr uint8_t rook_square_queen_side = side_to_move == Color::White ? static_cast<uint8_t>(Squares::a1) : static_cast<uint8_t>(Squares::a8);
        constexpr uint8_t queen_castling_rights = 0b0101;
        if (
                !is_square_attacked<side_to_move>(occupancies_all, from - 1) && !is_square_attacked<side_to_move>(occupancies_all, from - 2) &&
                (castling_rights_ & queen_castling_rights) &&
                (bbs_[3 + your_color] & (1ULL << rook_square_queen_side)) && // check if rook is there
                                                                             // check if squares between them are empty.

            ) {
            move_list_[count] = Move(from, from - 2, static_cast<uint8_t>(MoveStatus::QueenCastle));
            ++count;
        }
        // King side castling
        constexpr uint8_t king_castling_rights = 0b1010;
        constexpr uint8_t rook_square_king_side = side_to_move == Color::White ? static_cast<uint8_t>(Squares::h1) : static_cast<uint8_t>(Squares::h8);
        if (
                !is_square_attacked<side_to_move>(occupancies_all, from + 1) && !is_square_attacked<side_to_move>(occupancies_all, from + 2) &&
                (castling_rights_ & king_castling_rights) &&
                (bbs_[3 + your_color] & (1ULL << rook_square_king_side))
            ) {
            move_list_[count] = Move(from, from + 2, static_cast<uint8_t>(MoveStatus::KingCastle));
            ++count;
        }
    }

    uint64_t potential_pinners = (
        (engine_.get_rook_attacks(from, occupancies_enemy) & (bbs_[3 + enemy_color] | bbs_[4 + enemy_color])) |
        (engine_.get_bishop_attacks(from, occupancies_enemy) & (bbs_[2 + enemy_color] | bbs_[4 + enemy_color]))
    );

    uint64_t pinned = 0ULL;
    while (potential_pinners) {
        uint8_t pinner = pop_lsb(potential_pinners);
        uint64_t blockers = engine_.between_[from][pinner] & occupancies_your_side;

        if (std::popcount(blockers) == 1) { // only 1 piece blocking is an actual pin
            pinned |= blockers;

            pin_ray_[get_lsb(blockers)] = engine_.between_[from][pinner] | (1ULL << pinner);
        }
        // this allows to know immediately which moves are legal when the piece is pinned
    }

    // Knights (if pinned they can't do anything)
    uint64_t knights = bbs_[1 + your_color];
    knights &= ~pinned;
    while (knights) {
        from = pop_lsb(knights);
        uint64_t moves = engine_.knight_masks_[from] & ~occupancies_your_side;
        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_enemy) {
                move_list_[count] = Move(from, to, MoveStatus::Capture);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }
    }




    return count;
}

template<Color side_to_move>
bool Board::is_square_attacked(uint64_t occupancies_all, uint8_t square) {
    const uint8_t color_offset = [] {
        if constexpr (side_to_move == Color::White) {
            return 6;
        } else {
            return 0;
        }
    }();

    bool res1 = engine_.knight_masks_[square] & bbs_[1 + color_offset];
    bool res2 = engine_.king_masks_[square] & bbs_[5 + color_offset];
    bool res3 = engine_.pawn_masks_[static_cast<bool>(side_to_move)][square] & bbs_[color_offset];
    bool res4 = engine_.get_rook_attacks(square, occupancies_all) & (bbs_[3 + color_offset] | bbs_[4 + color_offset]);   // rooks + queens
    bool res5 = engine_.get_bishop_attacks(square, occupancies_all) & (bbs_[2 + color_offset] | bbs_[4 + color_offset]); // bishops + queens
    return res1 || res2 || res3 || res4 || res5;
}
