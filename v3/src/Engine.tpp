#include "../include/Engine.h"

template<Color side_to_move>
uint32_t Board::generate_moves(uint32_t offset) {

    const auto king_ind, your_color, enemy_color, beg_id, end_id = [] -> std::tuple<uint8_t, uint8_t, uint8_t, uint8_t, uint8_t> {
        if constexpr (side_to_move == Color::White)
            return {5, 0, 6, 0, 6};
        else
            return {11, 6, 0, 6, 12};
    }();

    uint64_t occupancies_your_side = 0ULL;
    uint64_t occupancies_enemy = 0ULL;
    uint64_t occupancies_all = 0ULL;

    for (uint8_t i = 0; i < 12; ++i) {
        occupancies_all |= bbs[i];
        if (i >= beg_id && i < end_id) {
            occupancies_your_side |= bbs_[i];
        } else {
            occupancies_enemy |= bbs_[i];
        }
    }
    uint64_t occupancies_no_our_king = occupancies_all & ~bbs_[kind_ind];

    size_t count = offset;

    uint8_t king_sq = get_lsb(bbs_[kind_ind]);

    uint64_t checkers = 0ULL;
    checkers |= engine_.knight_masks_[king_sq] & bbs_[1 + enemy_color];
    checkers |= engine_.king_masks_[king_sq] & bbs_[5 + enemy_color];
    checkers |= engine_.pawn_masks_[!static_cast<uint8_t>(side_to_move)][king_ind] & bbs_[enemy_color];
    checkers |= engine_.get_rook_attacks(king_sq, occupancies_no_king) & (bbs_[3 + enemy_color] & bbs_[4 + enemy_color]);
    checkers |= engine_.get_bishop_attacks(king_sq, occupancies_no_king) & (bbs_[2 + enemy_color] & bbs_[4 + enemy_color]);




    // generate king moves
    uint8_t from = get_lsb(bbs_[king_ind]);
    uint64_t moves = engine_.king_masks_[from] & ~occupancies_your_side & ~checkers;
    while (moves) {
        uint8_t to = std::pop_lsb(moves);
        if ((1ULL << to) & occupancies_enemy) {
            move_list_[count] = Move(from, to, static_cast<uint8_t>(MoveStatus::Capture));
        } else {
            move_list_[count] = Move(from, to, static_cast<uint8_t>(MoveStatus::Quiet));
        }
    }


    uint8_t checkers_popcount = std::popcount_checkers;
    if (checkers_popcount > 1) { // only king moves are available cause 2 pieces are attacking king
        return moves_count;
    } else if (checkers_popcount == 1) {
        
    }

    if (checkers_popcount == 0) { // generate castlings only if not undercheck
        
    }

    uint64_t pinned;
    uint64_t occupancy;
}
