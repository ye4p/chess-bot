#include "../include/Engine.h"

template<Color side_to_move>
uint32_t Board::generate_moves(uint32_t offset) {

    const auto king_ind, your_color, enemy_color = [] -> std::tuple<uint8_t, uint8_t, uint8_t> {
        if constexpr (side_to_move == Color::White)
            return {11, 0, 6};
        else
            return {5, 6, 0};
    }();

    uint64_t occupancies_no_king = 0ULL;

    for (uint8_t i = 0; i < 12; ++i) {
        if (i == king_ind) continue;
        occupancy_no_king |= bbs_[i];
    }

    uint8_t moves_count = 0;

    uint8_t king_sq = get_lsb(bbs_[kind_ind]);

    uint64_t checkers = 0ULL;
    checkers |= engine_.knight_masks_[king_sq] & bbs_[1 + enemy_color];
    checkers |= engine_.king_masks_[king_sq] & bbs_[5 + enemy_color];
    checkers |= engine_.pawn_masks_[!static_cast<uint8_t>(side_to_move)][king_ind] & bbs_[enemy_color];
    checkers |= engine_.get_rook_attacks(king_sq, occupancies_no_king) & (bbs_[3 + enemy_color] & bbs_[4 + enemy_color]);
    checkers |= engine_.get_bishop_attacks(king_sq, occupancies_no_king) & (bbs_[2 + enemy_color] & bbs_[4 + enemy_color]);


    // generate king moves
    uint8_t from = get_lsb(bbs_[king_ind]);
    uint64_t pseudolegal = engine_.king_masks_[from] & // not white your color pieces.


    uint8_t checkers_popcount = std::popcount_checkers;
    if (checkers_popcount > 1) { // only king moves are available cause 2 pieces are attacking king
        return moves_count;
    }

    if (checkers_popcount == 0) { // generate castlings only if not undercheck

    }

    uint64_t pinned;
    uint64_t occupancy;
}
