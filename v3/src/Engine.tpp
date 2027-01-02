#include "../include/Engine.h"

template<Color side_to_move>
uint32_t Board::generate_moves(uint32_t count) {

    const auto [king_ind, your_color, enemy_color, beg_id, end_id] = [] -> std::tuple<uint8_t, uint8_t, uint8_t, uint8_t, uint8_t> {
        if constexpr (side_to_move == Color::White)
            return {5, 0, 6, 0, 6};
        else
            return {11, 6, 0, 6, 12};
    }();

    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    int64_t occupancies_no_our_king = occupancies_all_ & ~bbs_[king_ind];

    uint8_t king_sq = get_lsb(bbs_[king_ind]);

    uint64_t checkers = 0ULL;
    checkers |= engine_.knight_masks_[king_sq] & bbs_[1 + enemy_color];
    checkers |= engine_.king_masks_[king_sq] & bbs_[5 + enemy_color];
    checkers |= engine_.pawn_masks_[static_cast<uint8_t>(side_to_move)][king_sq] & bbs_[enemy_color];
    checkers |= engine_.get_rook_attacks(king_sq, occupancies_all_) & (bbs_[3 + enemy_color] | bbs_[4 + enemy_color]);
    checkers |= engine_.get_bishop_attacks(king_sq, occupancies_all_) & (bbs_[2 + enemy_color] | bbs_[4 + enemy_color]);

    // Finding which squares are safe for our king to go to
    uint64_t king_danger = 0ULL;

    uint64_t enemy_pawns = bbs_[enemy_color];
    while (enemy_pawns) {
        uint8_t from = pop_lsb(enemy_pawns);
        king_danger |= engine_.pawn_masks_[(side_to_move == Color::White ? 1 : 0)][from];
    }

    uint64_t enemy_knights = bbs_[1 + enemy_color];
    while (enemy_knights) {
        king_danger |= engine_.knight_masks_[pop_lsb(enemy_knights)];
    }

    uint64_t enemy_bishops = bbs_[2 + enemy_color];
    while (enemy_bishops) {
        king_danger |= engine_.get_bishop_attacks(pop_lsb(enemy_bishops), occupancies_no_our_king);
    }

    uint64_t enemy_rooks = bbs_[3 + enemy_color];
    while (enemy_rooks) {
        king_danger |= engine_.get_rook_attacks(pop_lsb(enemy_rooks), occupancies_no_our_king);
    }

    uint64_t enemy_queens = bbs_[4 + enemy_color];
    while (enemy_queens) {
        king_danger |= engine_.get_rook_attacks(get_lsb(enemy_queens), occupancies_no_our_king) | engine_.get_bishop_attacks(pop_lsb(enemy_queens), occupancies_no_our_king);
    }

    uint64_t enemy_king = bbs_[5 + enemy_color];
    king_danger |= engine_.king_masks_[get_lsb(enemy_king)];

    // generate king moves
    uint8_t from = get_lsb(bbs_[king_ind]);
    uint64_t moves = engine_.king_masks_[from] & ~occupancies_[side_to_move] & ~king_danger;
    while (moves) {
        uint8_t to = pop_lsb(moves);
        if ((1ULL << to) & occupancies_[enemy]) {
            move_list_[count] = Move(from, to, MoveStatus::Capture);
        } else {
            move_list_[count] = Move(from, to, MoveStatus::Quiet);
        }
        ++count;
    }

    uint64_t check_mask = ~0ULL;

    uint8_t checkers_popcount = std::popcount(checkers);
    if (checkers_popcount > 1) { // only king moves are available cause 2 pieces are attacking king
        return count;
    } else if (checkers_popcount == 1) {
        check_mask = checkers | engine_.between_[king_sq][get_lsb(checkers)];
        // not to generate moves for pieces that can block check, we just use this 
        // mask with mask of where piece can go from its location
    }

    if (checkers_popcount == 0) { // generate castlings only if not under check

        // Queen side castling
        constexpr uint8_t rook_square_queen_side = side_to_move == Color::White ? static_cast<uint8_t>(Squares::a1) : static_cast<uint8_t>(Squares::a8);
        constexpr uint8_t queen_castling_rights = side_to_move == Color::White ? 0b0100 : 0b0001;
        constexpr uint64_t empty_squares_queen_castling = side_to_move == Color::White ? 0xE : 0xE00000000000000;
        constexpr uint8_t needed_king_sq = side_to_move == Color::White ? static_cast<uint8_t>(Squares::e1) : static_cast<uint8_t>(Squares::e8);

        if (
                needed_king_sq == from &&
                !is_square_attacked<side_to_move>(occupancies_all_, from - 1) && !is_square_attacked<side_to_move>(occupancies_all_, from - 2) &&
                (castling_rights_ & queen_castling_rights) &&
                (bbs_[3 + your_color] & (1ULL << rook_square_queen_side)) && // check if rook is there
                ((occupancies_all_ & empty_squares_queen_castling) == 0)      // check if squares between them are empty.

            ) {
            move_list_[count] = Move(from, from - 2, MoveStatus::QueenCastle);
            ++count;
        }

        // King side castling
        constexpr uint8_t king_castling_rights = side_to_move == Color::White ? 0b1000 : 0b0010;
        constexpr uint8_t rook_square_king_side = side_to_move == Color::White ? static_cast<uint8_t>(Squares::h1) : static_cast<uint8_t>(Squares::h8);
        constexpr uint64_t empty_squares_king_castling = side_to_move == Color::White ? 0x60 : 0x6000000000000000;

        if (
                needed_king_sq == from &&
                !is_square_attacked<side_to_move>(occupancies_all_, from + 1) && !is_square_attacked<side_to_move>(occupancies_all_, from + 2) &&
                (castling_rights_ & king_castling_rights) &&
                (bbs_[3 + your_color] & (1ULL << rook_square_king_side)) &&
                ((occupancies_all_ & empty_squares_king_castling) == 0)      // check if squares between them are empty.
            ) {
            move_list_[count] = Move(from, from + 2, MoveStatus::KingCastle);
            ++count;
        }
    }

    uint64_t potential_pinners = (
        (engine_.get_rook_attacks(from, occupancies_[enemy]) & (bbs_[3 + enemy_color] | bbs_[4 + enemy_color])) |
        (engine_.get_bishop_attacks(from, occupancies_[enemy]) & (bbs_[2 + enemy_color] | bbs_[4 + enemy_color]))
    );

    uint64_t pinned = 0ULL;
    while (potential_pinners) {
        uint8_t pinner = pop_lsb(potential_pinners);
        uint64_t blockers = engine_.between_[from][pinner] & occupancies_[side_to_move];

        if (std::popcount(blockers) == 1) { // only 1 piece blocking is an actual pin
            pinned |= blockers;

            pin_ray_[get_lsb(blockers)] = engine_.between_[from][pinner] | (1ULL << pinner);
        }
        // this allows to know immediately which moves are legal when the piece is pinned
    }

    auto mask_moves = [&](uint64_t moves, uint8_t from) {
        if (checkers_popcount) {
            moves &= check_mask;
        }
        if (pinned & (1ULL << from)) {
            moves &= pin_ray_[from];
        }
        return moves;
    };

    // Pawns
    uint64_t pawns = bbs_[your_color];

    constexpr uint64_t top_row = side_to_move == Color::White ? 0xFF00000000000000 : 0x00000000000000FF;

    while (pawns) {
        from = pop_lsb(pawns);
        uint64_t moves =
            engine_.pawn_masks_[static_cast<uint8_t>(side_to_move)][from]
            & (occupancies_[enemy] |
               (en_passant_square_ == -1
                    ? 0ULL
                    : (1ULL << en_passant_square_)));

        const uint64_t ep_moves = en_passant_square_ == -1
            ? 0ULL
            : moves & (1ULL << en_passant_square_);

        moves = mask_moves(moves & ~ep_moves, from) | ep_moves;

        while (moves) {
            uint8_t to = pop_lsb(moves);

            if (to == en_passant_square_) {
                uint64_t occupancies_all__copy = occupancies_all_;
                occupancies_all__copy &= ~(1ULL << from);
                const uint8_t captured_pawn_sq = to + (side_to_move == Color::White ? -8 : +8);
                occupancies_all__copy &= ~(1ULL << captured_pawn_sq);
                occupancies_all__copy |= 1ULL << to;

                uint64_t remaining_enemy_pawns = bbs_[enemy_color] & ~(1ULL << captured_pawn_sq);

                uint64_t attackers = 0ULL;
                attackers |= engine_.knight_masks_[king_sq] & bbs_[1 + enemy_color];
                attackers |= engine_.king_masks_[king_sq] & bbs_[5 + enemy_color];
                attackers |= engine_.pawn_masks_[static_cast<uint8_t>(side_to_move)][king_sq] & remaining_enemy_pawns;
                attackers |= engine_.get_rook_attacks(king_sq, occupancies_all__copy) & (bbs_[3 + enemy_color] | bbs_[4 + enemy_color]);
                attackers |= engine_.get_bishop_attacks(king_sq, occupancies_all__copy) & (bbs_[2 + enemy_color] | bbs_[4 + enemy_color]);

                if (!attackers) {
                    move_list_[count++] = Move(from, to, MoveStatus::EnPassant);
                }
            } else if (top_row  & (1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::KnightPromotionCapture);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::BishopPromotionCapture);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::RookPromotionCapture);
                ++count;
                move_list_[count++] = Move(from, to, MoveStatus::QueenPromotionCapture);
            } else {
                move_list_[count++] = Move(from, to, MoveStatus::Capture);
            }
        }

        moves = engine_.pawn_push_[static_cast<uint8_t>(side_to_move)][from] & ~occupancies_all_;
        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if (top_row & (1ULL << to)) {
                move_list_[count] = Move(from, to, MoveStatus::KnightPromotion);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::BishopPromotion);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::RookPromotion);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::QueenPromotion);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }

        constexpr uint64_t starting_pawn_row = side_to_move == Color::White ? 0xFF00 : 0x00FF000000000000;
        if ((1ULL << from) & starting_pawn_row) {
            moves = engine_.pawn_double_push_[static_cast<uint8_t>(side_to_move)][from] & ~occupancies_all_;
            moves = mask_moves(moves, from);

            while (moves) {
                uint8_t to = pop_lsb(moves);

                if (
                    ((
                    engine_.pawn_push_[static_cast<uint8_t>(side_to_move)][from] |
                    engine_.pawn_double_push_[static_cast<uint8_t>(side_to_move)][from]
                    ) & occupancies_all_) == 0
                ) {
                    move_list_[count] = Move(from, to, MoveStatus::DoublePush);
                    ++count;
                }
            }
        }
    }

    // Knights (if pinned they can't do anything)
    uint64_t knights = bbs_[1 + your_color];
    knights &= ~pinned;
    while (knights) {
        from = pop_lsb(knights);
        uint64_t moves = engine_.knight_masks_[from] & ~occupancies_[side_to_move];
        moves = mask_moves(moves, from);
        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::Capture);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }
    }

    // Bishops
    uint64_t bishops = bbs_[2 + your_color];
    while (bishops) {
        uint8_t from = pop_lsb(bishops);

        uint64_t moves = engine_.get_bishop_attacks(from, occupancies_all_) & ~occupancies_[side_to_move];
        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::Capture);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }

    }

    // Rooks
    uint64_t rooks = bbs_[3 + your_color];
    while (rooks) {
        uint8_t from = pop_lsb(rooks);

        uint64_t moves = engine_.get_rook_attacks(from, occupancies_all_) & ~occupancies_[side_to_move];

        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::Capture);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }
    }

    // Queens
    uint64_t queens = bbs_[4 + your_color];
    while (queens) {
        uint8_t from = pop_lsb(queens);

        uint64_t moves = (engine_.get_bishop_attacks(from, occupancies_all_) | engine_.get_rook_attacks(from, occupancies_all_)) & ~occupancies_[side_to_move];

        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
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
uint32_t Board::generate_captures(uint32_t count) {

    const auto [king_ind, your_color, enemy_color, beg_id, end_id] = [] -> std::tuple<uint8_t, uint8_t, uint8_t, uint8_t, uint8_t> {
        if constexpr (side_to_move == Color::White)
            return {5, 0, 6, 0, 6};
        else
            return {11, 6, 0, 6, 12};
    }();

    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    int64_t occupancies_no_our_king = occupancies_all_ & ~bbs_[king_ind];

    uint8_t king_sq = get_lsb(bbs_[king_ind]);

    uint64_t checkers = 0ULL;
    checkers |= engine_.knight_masks_[king_sq] & bbs_[1 + enemy_color];
    checkers |= engine_.king_masks_[king_sq] & bbs_[5 + enemy_color];
    checkers |= engine_.pawn_masks_[static_cast<uint8_t>(side_to_move)][king_sq] & bbs_[enemy_color];
    checkers |= engine_.get_rook_attacks(king_sq, occupancies_all_) & (bbs_[3 + enemy_color] | bbs_[4 + enemy_color]);
    checkers |= engine_.get_bishop_attacks(king_sq, occupancies_all_) & (bbs_[2 + enemy_color] | bbs_[4 + enemy_color]);

    // Finding which squares are safe for our king to go to
    uint64_t king_danger = 0ULL;

    uint64_t enemy_pawns = bbs_[enemy_color];
    while (enemy_pawns) {
        uint8_t from = pop_lsb(enemy_pawns);
        king_danger |= engine_.pawn_masks_[(side_to_move == Color::White ? 1 : 0)][from];
    }

    uint64_t enemy_knights = bbs_[1 + enemy_color];
    while (enemy_knights) {
        king_danger |= engine_.knight_masks_[pop_lsb(enemy_knights)];
    }

    uint64_t enemy_bishops = bbs_[2 + enemy_color];
    while (enemy_bishops) {
        king_danger |= engine_.get_bishop_attacks(pop_lsb(enemy_bishops), occupancies_no_our_king);
    }

    uint64_t enemy_rooks = bbs_[3 + enemy_color];
    while (enemy_rooks) {
        king_danger |= engine_.get_rook_attacks(pop_lsb(enemy_rooks), occupancies_no_our_king);
    }

    uint64_t enemy_queens = bbs_[4 + enemy_color];
    while (enemy_queens) {
        king_danger |= engine_.get_rook_attacks(get_lsb(enemy_queens), occupancies_no_our_king) | engine_.get_bishop_attacks(pop_lsb(enemy_queens), occupancies_no_our_king);
    }

    uint64_t enemy_king = bbs_[5 + enemy_color];
    king_danger |= engine_.king_masks_[get_lsb(enemy_king)];

    // generate king moves
    uint8_t from = get_lsb(bbs_[king_ind]);
    uint64_t moves = engine_.king_masks_[from] & ~occupancies_[side_to_move] & ~king_danger;
    moves &= occupancies_[enemy];
    while (moves) {
        uint8_t to = pop_lsb(moves);
        if ((1ULL << to) & occupancies_[enemy]) {
            move_list_[count] = Move(from, to, MoveStatus::Capture);
            ++count;
        }
    }

    uint64_t check_mask = ~0ULL;

    uint8_t checkers_popcount = std::popcount(checkers);
    if (checkers_popcount > 1) { // only king moves are available cause 2 pieces are attacking king
        return 0;
    } else if (checkers_popcount == 1) {
        check_mask = checkers | engine_.between_[king_sq][get_lsb(checkers)];
        // not to generate moves for pieces that can block check, we just use this 
        // mask with mask of where piece can go from its location
    }

    uint64_t potential_pinners = (
        (engine_.get_rook_attacks(from, occupancies_[enemy]) & (bbs_[3 + enemy_color] | bbs_[4 + enemy_color])) |
        (engine_.get_bishop_attacks(from, occupancies_[enemy]) & (bbs_[2 + enemy_color] | bbs_[4 + enemy_color]))
    );

    uint64_t pinned = 0ULL;
    while (potential_pinners) {
        uint8_t pinner = pop_lsb(potential_pinners);
        uint64_t blockers = engine_.between_[from][pinner] & occupancies_[side_to_move];

        if (std::popcount(blockers) == 1) { // only 1 piece blocking is an actual pin
            pinned |= blockers;

            pin_ray_[get_lsb(blockers)] = engine_.between_[from][pinner] | (1ULL << pinner);
        }
        // this allows to know immediately which moves are legal when the piece is pinned
    }

    auto mask_moves = [&](uint64_t moves, uint8_t from) {
        if (checkers_popcount) {
            moves &= check_mask;
        }
        if (pinned & (1ULL << from)) {
            moves &= pin_ray_[from];
        }
        return moves;
    };

    // Pawns
    uint64_t pawns = bbs_[your_color];

    constexpr uint64_t top_row = side_to_move == Color::White ? 0xFF00000000000000 : 0x00000000000000FF;

    while (pawns) {
        from = pop_lsb(pawns);
        uint64_t moves =
            engine_.pawn_masks_[static_cast<uint8_t>(side_to_move)][from]
            & (occupancies_[enemy] |
               (en_passant_square_ == -1
                    ? 0ULL
                    : (1ULL << en_passant_square_)));

        const uint64_t ep_moves = en_passant_square_ == -1
            ? 0ULL
            : moves & (1ULL << en_passant_square_);

        moves = mask_moves(moves & ~ep_moves, from) | ep_moves;

        while (moves) {
            uint8_t to = pop_lsb(moves);

            if (to == en_passant_square_) {
                uint64_t occupancies_all__copy = occupancies_all_;
                occupancies_all__copy &= ~(1ULL << from);
                const uint8_t captured_pawn_sq = to + (side_to_move == Color::White ? -8 : +8);
                occupancies_all__copy &= ~(1ULL << captured_pawn_sq);
                occupancies_all__copy |= 1ULL << to;

                uint64_t remaining_enemy_pawns = bbs_[enemy_color] & ~(1ULL << captured_pawn_sq);

                uint64_t attackers = 0ULL;
                attackers |= engine_.knight_masks_[king_sq] & bbs_[1 + enemy_color];
                attackers |= engine_.king_masks_[king_sq] & bbs_[5 + enemy_color];
                attackers |= engine_.pawn_masks_[static_cast<uint8_t>(side_to_move)][king_sq] & remaining_enemy_pawns;
                attackers |= engine_.get_rook_attacks(king_sq, occupancies_all__copy) & (bbs_[3 + enemy_color] | bbs_[4 + enemy_color]);
                attackers |= engine_.get_bishop_attacks(king_sq, occupancies_all__copy) & (bbs_[2 + enemy_color] | bbs_[4 + enemy_color]);

                if (!attackers) {
                    move_list_[count++] = Move(from, to, MoveStatus::EnPassant);
                }
            } else if (top_row  & (1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::KnightPromotionCapture);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::BishopPromotionCapture);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::RookPromotionCapture);
                ++count;
                move_list_[count++] = Move(from, to, MoveStatus::QueenPromotionCapture);
            } else {
                move_list_[count++] = Move(from, to, MoveStatus::Capture);
            }
        }

        moves = engine_.pawn_push_[static_cast<uint8_t>(side_to_move)][from] & ~occupancies_all_;
        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if (top_row & (1ULL << to)) {
                move_list_[count] = Move(from, to, MoveStatus::KnightPromotion);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::BishopPromotion);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::RookPromotion);
                ++count;
                move_list_[count] = Move(from, to, MoveStatus::QueenPromotion);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }

        // constexpr uint64_t starting_pawn_row = side_to_move == Color::White ? 0xFF00 : 0x00FF000000000000;
        if (constexpr uint64_t starting_pawn_row = side_to_move == Color::White ? 0xFF00 : 0x00FF000000000000; (1ULL << from) & starting_pawn_row) {
            moves = engine_.pawn_double_push_[static_cast<uint8_t>(side_to_move)][from] & ~occupancies_all_;
            moves = mask_moves(moves, from);

            while (moves) {
                uint8_t to = pop_lsb(moves);

                if (
                    ((
                    engine_.pawn_push_[static_cast<uint8_t>(side_to_move)][from] |
                    engine_.pawn_push_[static_cast<uint8_t>(side_to_move)][from]
                    ) & occupancies_all_) == 0
                ) {
                    move_list_[count] = Move(from, to, MoveStatus::DoublePush);
                    ++count;
                }
            }
        }
    }

    // Knights (if pinned they can't do anything)
    uint64_t knights = bbs_[1 + your_color];
    knights &= ~pinned;
    while (knights) {
        from = pop_lsb(knights);
        uint64_t moves = engine_.knight_masks_[from] & ~occupancies_[side_to_move];
        moves = mask_moves(moves, from);
        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::Capture);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }
    }

    // Bishops
    uint64_t bishops = bbs_[2 + your_color];
    while (bishops) {
        uint8_t from = pop_lsb(bishops);

        uint64_t moves = engine_.get_bishop_attacks(from, occupancies_all_) & ~occupancies_[side_to_move];
        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::Capture);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }

    }

    // Rooks
    uint64_t rooks = bbs_[3 + your_color];
    while (rooks) {
        uint8_t from = pop_lsb(rooks);

        uint64_t moves = engine_.get_rook_attacks(from, occupancies_all_) & ~occupancies_[side_to_move];

        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
                move_list_[count] = Move(from, to, MoveStatus::Capture);
            } else {
                move_list_[count] = Move(from, to, MoveStatus::Quiet);
            }
            ++count;
        }
    }

    // Queens
    uint64_t queens = bbs_[4 + your_color];
    while (queens) {
        uint8_t from = pop_lsb(queens);

        uint64_t moves = (engine_.get_bishop_attacks(from, occupancies_all_) | engine_.get_rook_attacks(from, occupancies_all_)) & ~occupancies_[side_to_move];

        moves = mask_moves(moves, from);

        while (moves) {
            uint8_t to = pop_lsb(moves);
            if ((1ULL << to) & occupancies_[enemy]) {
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
bool Board::is_square_attacked(uint64_t occupancies, uint8_t square) {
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
    bool res4 = engine_.get_rook_attacks(square, occupancies) & (bbs_[3 + color_offset] | bbs_[4 + color_offset]);   // rooks + queens
    bool res5 = engine_.get_bishop_attacks(square, occupancies) & (bbs_[2 + color_offset] | bbs_[4 + color_offset]); // bishops + queens
    return res1 || res2 || res3 || res4 || res5;
}

template<Color side_to_move>
void Board::make_move(Move& m) {
    uint8_t p = mailbox_[m.from()];
    mailbox_[m.from()] = -1;
    key_ ^= engine_.piece_keys_[p][m.from()];
    clear_bit_bbs<side_to_move>(p, m.from());

    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    uint8_t old_castling_rights = castling_rights_;

    int8_t pc = -1;

    if (m.is_en_passant()) {
        pc = side_to_move == Color::White ? 6 : 0;
        constexpr int captured_pawn_addition = (side_to_move == Color::White ? -8 : +8);
        clear_bit_bbs<enemy>(side_to_move == Color::White ? 6 : 0, m.to() + captured_pawn_addition);
        mailbox_[m.to() + captured_pawn_addition] = -1;
        key_ ^= engine_.piece_keys_[side_to_move == Color::White ? 6 : 0][m.to() + captured_pawn_addition];
    } else if (m.is_capture()) {
        pc = mailbox_[m.to()];

        clear_bit_bbs<enemy>(pc, m.to());

        mailbox_[m.to()] = -1;
        key_ ^= engine_.piece_keys_[pc][m.to()];

        if (pc == 3 && m.to() == 0) {
            key_ ^= engine_.castling_keys_[castling_rights_];
            castling_rights_ &= 0b1011;
            key_ ^= engine_.castling_keys_[castling_rights_];
        } else if (pc == 3 && m.to() == 7) {
            key_ ^= engine_.castling_keys_[castling_rights_];
            castling_rights_ &= 0b0111;
            key_ ^= engine_.castling_keys_[castling_rights_];
        } else if (pc == 9 && m.to() == 56) {
            key_ ^= engine_.castling_keys_[castling_rights_];
            castling_rights_ &= 0b1110;
            key_ ^= engine_.castling_keys_[castling_rights_];
        } else if (pc == 9 && m.to() == 63) {
            key_ ^= engine_.castling_keys_[castling_rights_];
            castling_rights_ &= 0b1101;
            key_ ^= engine_.castling_keys_[castling_rights_];
        }
    }

    if (m.is_promotion()) {
        uint8_t promoted_status = m.status() & 0b11;
        if (promoted_status == 3)
            promoted_status = 4;
        else if (promoted_status == 2)
            promoted_status = 3;
        else if (promoted_status == 1)
            promoted_status = 2;
        else
            promoted_status = 1;

        set_bit_bbs<side_to_move>(promoted_status + (side_to_move == Color::Black ? +6 : +0), m.to());
        mailbox_[m.to()] = promoted_status + (side_to_move == Color::Black ? +6 : +0);
        key_ ^= engine_.piece_keys_[promoted_status + (side_to_move == Color::Black ? 6 : 0)][m.to()];
    } else {
        set_bit_bbs<side_to_move>(p, m.to());
        mailbox_[m.to()] = p;
        key_ ^= engine_.piece_keys_[p][m.to()];
    }

    if (m.status() == static_cast<uint8_t>(MoveStatus::QueenCastle) || m.status() == static_cast<uint8_t>(MoveStatus::KingCastle)) {
        uint8_t king_new = get_lsb(bbs_[5 + (side_to_move == Color::Black ? 6 : 0)]);

        if (m.status() == static_cast<uint8_t>(MoveStatus::KingCastle))
        {                                                         // King castle
            clear_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), king_new + 1);

            mailbox_[king_new + 1] = -1;
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][king_new + 1];

            set_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), king_new - 1);
            mailbox_[king_new - 1] = 3 + (side_to_move == Color::Black ? 6 : 0);
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][king_new - 1];
        }
        else
        {                                                         // Queen castling
            clear_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), king_new - 2);
            mailbox_[king_new - 2] = -1;
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][king_new - 2];

            set_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), king_new + 1);
            mailbox_[king_new + 1] = 3 + (side_to_move == Color::Black ? 6 : 0);
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][king_new + 1];
        }
    }

    m.save_undo(old_castling_rights, pc, en_passant_square_, half_move_clock_);

    if (m.status() == static_cast<uint8_t>(MoveStatus::DoublePush)) {
        if (en_passant_square_ != -1)
            key_ ^= engine_.en_passant_keys_[en_passant_square_ % 8];
        en_passant_square_ = m.to() + (side_to_move == Color::Black ? +8 : -8);
        key_ ^= engine_.en_passant_keys_[en_passant_square_ % 8];
    } else {
        if (en_passant_square_ != -1) {
            key_ ^= engine_.en_passant_keys_[en_passant_square_ % 8];
            en_passant_square_ = -1;
        }
    }

    if (p == (side_to_move == Color::White ? 5 : 11)) {
        key_ ^= engine_.castling_keys_[castling_rights_];
        castling_rights_ &= (side_to_move == Color::Black ? 0b1100 : 0b0011);
        key_ ^= engine_.castling_keys_[castling_rights_];
    }

    if (castling_rights_ & (side_to_move == Color::White ? 0b1100 : 0b0011) && (p == (side_to_move == Color::White ? 3 : 9))) {
        if (m.from() == (side_to_move == Color::White ? 0 : 56)) {
            key_ ^= engine_.castling_keys_[castling_rights_];
            castling_rights_ &= (side_to_move == Color::White ? 0b1011 : 0b1110);
            key_ ^= engine_.castling_keys_[castling_rights_];
        }
        else if (m.from() == (side_to_move == Color::White ? 7 : 63)) {
            key_ ^= engine_.castling_keys_[castling_rights_];
            castling_rights_ &= (side_to_move == Color::White ? 0b0111 : 0b1101);
            key_ ^= engine_.castling_keys_[castling_rights_];
        }
    }

    if (p == (side_to_move == Color::White ? 0 : 6) || m.is_capture())
        half_move_clock_ = 0;
    else
        ++half_move_clock_;

    side_to_move_ = side_to_move == Color::White ? Color::Black : Color::White;
    key_ ^= engine_.side_key_;

    push_position();
}

template<Color side_to_move>
void Board::undo_move(const Move m) {
    if (en_passant_square_ != -1)
        key_ ^= engine_.en_passant_keys_[en_passant_square_ % 8];
    en_passant_square_ = m.get_en_passant_square();
    if (en_passant_square_ != -1)
        key_ ^= engine_.en_passant_keys_[en_passant_square_ % 8];
    key_ ^= engine_.castling_keys_[castling_rights_];
    castling_rights_ = m.get_castling_rights();
    key_ ^= engine_.castling_keys_[castling_rights_];
    half_move_clock_ = m.get_half_move_clock();
    side_to_move_ = side_to_move;
    key_ ^= engine_.side_key_;

    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    int8_t p = mailbox_[m.to()];
    mailbox_[m.to()] = -1;
    key_ ^= engine_.piece_keys_[p][m.to()];

    clear_bit_bbs<side_to_move>(p, m.to());

    if (m.status() == static_cast<uint8_t>(MoveStatus::EnPassant)) {
        set_bit_bbs<enemy>(m.get_captured_piece(), m.to() + (side_to_move == Color::Black ? +8 : -8));
        mailbox_[m.to() + (side_to_move == Color::Black ? +8 : -8)] = m.get_captured_piece();
        key_ ^= engine_.piece_keys_[m.get_captured_piece()][m.to() + (side_to_move == Color::Black ? +8 : -8)];
    } else if (m.get_captured_piece() != -1) {

        set_bit_bbs<enemy>(m.get_captured_piece(), m.to());
        mailbox_[m.to()] = m.get_captured_piece();
        key_ ^= engine_.piece_keys_[m.get_captured_piece()][m.to()];
    }

    if (m.is_castling()) {
        if (m.status() == static_cast<uint8_t>(MoveStatus::KingCastle)) {
            clear_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), m.to() - 1);
            mailbox_[m.to() - 1] = -1;
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][m.to() - 1];

            set_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), m.to() + 1);
            mailbox_[m.to() + 1] = 3 + (side_to_move == Color::Black ? 6 : 0);
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][m.to() + 1];
        } else {
            clear_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), m.to() + 1);

            mailbox_[m.to() + 1] = -1;
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][m.to() + 1];

            set_bit_bbs<side_to_move>(3 + (side_to_move == Color::Black ? 6 : 0), m.to() - 2);
            mailbox_[m.to() - 2] = 3 + (side_to_move == Color::Black ? 6 : 0);
            key_ ^= engine_.piece_keys_[3 + (side_to_move == Color::Black ? 6 : 0)][m.to() - 2];
        }
    }

    // Handle promotion
    if (!m.is_promotion()) // PUTS ORIGINAL PIECE ON THE OLD POSITION
    {
        set_bit_bbs<side_to_move>(p, m.from());
        mailbox_[m.from()] = p;
        key_ ^= engine_.piece_keys_[p][m.from()];
    }
    else // if IS promotion, but the pawn back.
    {
        set_bit_bbs<side_to_move>(side_to_move == Color::Black ? 6 : 0, m.from());
        mailbox_[m.from()] = (side_to_move == Color::Black ? 6 : 0);
        key_ ^= engine_.piece_keys_[side_to_move == Color::Black ? 6 : 0][m.from()];
    }

    pop_position();
}

template <Color side_to_move>
uint64_t Board::perft_divide(uint8_t depth) {
    if (!depth) return 1ULL;

    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    uint64_t total_nodes = 0ULL;

    const uint32_t offset = ply_counter_ * MAX_MOVES;

    uint32_t num = generate_moves<side_to_move>(offset);

    for (uint32_t i = offset; i < (num); ++i) {
        ++ply_counter_;

        make_move<side_to_move>(move_list_[i]);

        uint64_t nodes = perft<enemy>(depth - 1);
        std::cout << move_to_code(move_list_[i]) << ": " << nodes << '\n';
        total_nodes += nodes;

        undo_move<side_to_move>(move_list_[i]);
        --ply_counter_;
    }

    return total_nodes;
}

template <Color side_to_move>
uint64_t Board::perft(uint8_t depth) {
    if (!depth) return 1ULL;

    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    uint64_t nodes = 0ULL;

    const uint32_t offset = ply_counter_ * MAX_MOVES;

    uint32_t num = generate_moves<side_to_move>(offset);
    // if (depth == 1) return num - offset;

    for (uint32_t i = offset; i < (num); ++i) {
        ++ply_counter_;

        make_move<side_to_move>(move_list_[i]);

        nodes += perft<enemy>(depth - 1);

        undo_move<side_to_move>(move_list_[i]);
        --ply_counter_;
    }

    return nodes;
}

template <Color side_to_move, ThreadType thread_type>
Move Board::root_search(uint8_t depth) {
    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    const uint32_t offset = ply_counter_ * MAX_MOVES;

    uint32_t num = generate_moves<side_to_move>(offset);

    int best = -INF;
    int alpha = -INF;
    int beta = INF;

    Move best_move = move_list_[offset];

    for (uint32_t i = offset; i < num; ++i) {
        make_move<side_to_move>(move_list_[i]);
        ++ply_counter_;

        int score = -search<enemy, thread_type>(depth - 1, -beta, -alpha);
        // std::cout << "searching move " << move_to_code(move_list_[i]) << " with its score: " << score << '\n';

        undo_move<side_to_move>(move_list_[i]);
        --ply_counter_;

        if (engine_.stop_search_.load(std::memory_order_relaxed)) break;

        if (score > best) {
            best = score;
            best_move = move_list_[i];
        }

        if (score > alpha)
            alpha = score;
    }

    if (offset == num) {
        // if no legal moves are found
    }


    return best_move;
}

template <Color side_to_move, ThreadType thread_type>
int Board::search(uint8_t depth, int alpha, int beta) {
    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    if constexpr (thread_type == ThreadType::Main) {
        ++engine_.time_nodes_;
        // std::cout << "time nodes: " << engine_.time_nodes_ << '\n';
        // if ((engine_.time_nodes_ & 2047) == 0) {
        if ((engine_.time_nodes_ & 31) == 0) {
            int elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - engine_.start_clock_).count();
            // std::cout << "elapsed " << elapsed << " ms\n";

            if (elapsed >= engine_.time_limit_ms_.load(std::memory_order_relaxed)) {
                // engine_.search_requested_.store(false, std::memory_order_relaxed);
                engine_.stop_search_.store(true, std::memory_order_relaxed);
            }
        }
    }

    if (engine_.stop_search_.load(std::memory_order_relaxed))
        return 0;

    uint8_t repetitions = repetition_count();

    if (repetitions >= 2) {
        constexpr int contempt = 10000;  // the repetition penalty
        return (ply_counter_ % 2 == 0) ? -contempt : contempt;
    }

    // if (ply_counter_ > 0 && repetition >= 1) return 0;

    int best = -INF;
    Move best_move = Move();

    int orig_alpha = alpha;

    std::optional<TTEntry> entry = engine_.probeTT(key_);

    if (entry) {
        best_move = Move(entry->move);

        if (entry->depth >= depth) {
            int score = score_from_TT(entry->score, ply_counter_);

            if (entry->flag == TTFlag::Exact)
                return score;

            if (entry->flag == TTFlag::LowerBound && score >= beta)
                return score;

            if (entry->flag == TTFlag::UpperBound && score <= alpha)
                return score;
        }
    }

    if (!depth) {
        // return evaluate();
        return quiescence<side_to_move, thread_type>(alpha, beta, 8); // 8 because it is enough.
    }

    uint32_t offset = ply_counter_ * MAX_MOVES;

    uint32_t num = generate_moves<side_to_move>(offset);

    if (num == offset)
        return is_square_attacked<side_to_move>(occupancies_all_, get_lsb(bbs_[side_to_move == Color::White ? 5 : 11])) ? -MATE_SCORE + ply_counter_ : 0;

    score_moves<true>(offset, num, best_move);
    sort_moves(offset, num);

    for (uint32_t i = offset; i < num; ++i) {
        make_move<side_to_move>(move_list_[i]);
        ++ply_counter_;

        int score = -search<enemy, thread_type>(depth - 1, -beta, -alpha);

        undo_move<side_to_move>(move_list_[i]);
        --ply_counter_;

        if (engine_.stop_search_.load(std::memory_order_relaxed))
            return 0;

        if (score > best) {
            best = score;
            best_move = move_list_[i];
        }

        if (score >= beta) {
            engine_.storeTT(key_, score_to_TT(best, ply_counter_), best_move.get_from_to(), static_cast<int8_t>(depth), TTFlag::LowerBound);
            return best;
        }

        if (score > alpha)
            alpha = score;
    }

    TTFlag flag;

    if (best <= orig_alpha)
        flag = TTFlag::UpperBound;
    else if (best >= beta)
        flag = TTFlag::LowerBound;
    else
        flag = TTFlag::Exact;

    engine_.storeTT(key_, score_to_TT(best, ply_counter_), best_move.get_from_to(), static_cast<int8_t>(depth), flag);

    return best;
}

template <Color side_to_move, ThreadType thread_type>
int Board::quiescence(int alpha, int beta, uint8_t depth) {
    constexpr Color enemy = static_cast<Color>(!static_cast<bool>(side_to_move));

    if constexpr (thread_type == ThreadType::Main) {
        ++engine_.time_nodes_;
        if ((engine_.time_nodes_ & 31) == 0) {
            int elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - engine_.start_clock_).count();

            if (elapsed >= engine_.time_limit_ms_.load(std::memory_order_relaxed)) {
                // engine_.search_requested_.store(false, std::memory_order_relaxed);
                engine_.stop_search_.store(true, std::memory_order_relaxed);
            }
        }
    }

    if (engine_.stop_search_.load(std::memory_order_relaxed))
        return 0;

    uint8_t repetitions = repetition_count();

    if (repetitions >= 2) {
        constexpr int contempt = 10000;  // the repetition penalty
        return (ply_counter_ % 2 == 0) ? -contempt : contempt;
    }

    if (ply_counter_ >= MAX_PLY) return evaluate<side_to_move>();

    const bool in_check = is_square_attacked<side_to_move>(occupancies_all_, get_lsb(bbs_[side_to_move == Color::White ? 5 : 11]));

    int best = -INF;

    if (!in_check) {
        int stand_pat = evaluate<side_to_move>();

        best = stand_pat;

        if (stand_pat >= beta) return stand_pat;

        if (stand_pat > alpha) alpha = stand_pat;

        if (!depth) return stand_pat;
    }

    const uint32_t offset = MAX_MOVES * ply_counter_;

    const uint32_t num = in_check ? generate_moves<side_to_move>(offset) : generate_captures<side_to_move>(offset);

    if (in_check && num == offset)
        return -MATE_SCORE + ply_counter_;

    score_moves<false>(offset, num);
    sort_moves(offset, num);

    for (uint32_t i = offset; i < num; ++i) {
        ++ply_counter_;
        make_move<side_to_move>(move_list_[i]);

        int score = -quiescence<enemy, thread_type>(-beta, -alpha, depth > 0 ? depth - 1 : 0);

        --ply_counter_;
        undo_move<side_to_move>(move_list_[i]);

        if (engine_.stop_search_.load(std::memory_order_relaxed))
            return 0;

        if (score > best)
            best = score;
        if (score >= beta)
            return best;
        if (score > alpha)
            alpha = score;
    }

    return best;
}

template <bool has_tt_move>
void Board::score_moves(uint32_t offset, uint32_t num, const Move& tt_move) {
    for (uint32_t i = offset; i < num; ++i) {
        Move& move = move_list_[i];

        if constexpr (has_tt_move) {
            if (move == tt_move) {
                move.save_score(255);
                continue;
            }
        }

        if (move.status() == static_cast<uint8_t>(MoveStatus::QueenPromotion) ||
            move.status() == static_cast<uint8_t>(MoveStatus::QueenPromotionCapture)) {
            move.save_score(200);
        } else if (move.is_capture()) {
            const int attacker = mailbox_[move.from()] % 6;
            const int victim = move.is_en_passant() ? 0 : mailbox_[move.to()] % 6;
            move.save_score(engine_.mvv_lva[attacker][victim]);
        }
    }
}

template <Color side_to_move>
int Board::evaluate() {
    int val = eval_side<Color::White>() + eval_side<Color::Black>();

    if constexpr (side_to_move == Color::White)
        return val;
    else
        return -val;
}

template <Color side_to_move>
int Board::eval_side() {
    int val = 0;

    if constexpr (side_to_move == Color::White) {
        val += eval_piece<side_to_move, 0>();
        val += eval_piece<side_to_move, 1>();
        val += eval_piece<side_to_move, 2>();
        val += eval_piece<side_to_move, 3>();
        val += eval_piece<side_to_move, 4>();
        val += eval_piece<side_to_move, 5>();
    } else {
        val += eval_piece<side_to_move, 6>();
        val += eval_piece<side_to_move, 7>();
        val += eval_piece<side_to_move, 8>();
        val += eval_piece<side_to_move, 9>();
        val += eval_piece<side_to_move, 10>();
        val += eval_piece<side_to_move, 11>();
    }

    return val;

    // constexpr std::array<int, 3> sides = {-1, 0, 1};
    // constexpr std::array<int, 2> up = {1, 2};

    //     // evaluate king safety
    //     int rank = sq / 8;
    //     int file = sq % 8;

    //     for (size_t side = 0; side < sides.size(); ++side) {
    //         for (size_t j = 0; j < up.size(); ++j) {
    //             int new_rank = rank + sign * up[j];
    //             int new_file = file + sides[side];

    //             if (new_rank < 0 || new_rank >= 8 || new_file < 0 || new_file >= 8) continue;

    //             int new_sq = new_rank * 8 + new_file;

    //             // Encourage presence of friendly pawns before king
    //             if (bbs_[black ? 6 : 0] & (1ULL << new_sq))
    //                 val += sign * 4 * (3 - up[j]); // * static_cast<int>(stage);

    //             // Discourage presence of enemy pawns before king
    //             if (bbs_[black ? 0 : 6] & (1ULL << new_sq))
    //                 val += -sign * 4 * (3 - up[j]);
    //         }
    //     }
}

template <Color c, uint8_t piece>
int Board::eval_piece() const noexcept {
    constexpr uint8_t p = piece % 6;
    uint64_t bb = bbs_[piece];
    constexpr int sign = c == Color::Black ? -1 : 1;

    int val = 0;

    if constexpr (p == 0) {
        val += -sign * 20 * std::popcount(bbs_[piece] & (bbs_[piece] << 8));
        uint8_t sq;
        while (bb) {
            sq = pop_lsb(bb);
            val += sign * engine_.PST[p][c == Color::Black ? 63 - sq : sq];
        }
    } else if (p >= 1 && p < 5) {
        uint8_t sq;
        while (bb) {
            sq = pop_lsb(bb);
            if constexpr (p == 1) {
                val += sign * 4 * std::popcount(engine_.knight_masks_[sq] & ~occupancies_[c]);
            } else if (p == 2) {
                val += sign * 3 * std::popcount(engine_.get_bishop_attacks(sq, occupancies_all_) & ~occupancies_[c]);
            } else if (p == 3) {
                val += sign * 2 * std::popcount(engine_.get_rook_attacks(sq, occupancies_all_) & ~occupancies_[c]);
            } else if (p == 4) {
                val += sign * std::popcount((engine_.get_bishop_attacks(sq, occupancies_all_) | engine_.get_rook_attacks(sq, occupancies_all_)) & ~occupancies_[c]);
            }

            val += sign * engine_.PST[p][c == Color::Black ? 63 - sq : sq];
        }
    } else { // p == 5

    }


    if constexpr (p < 5) {
        val += std::popcount(bbs_[piece]) * engine_.piece_value_arr[piece];
    }

    return val;
}



template <ThreadType tt>
void Board::run() {
    unsigned last_generation = 0;
    while (true) {
        // engine_.search_requested_.wait(false);
        engine_.search_generation_.wait(last_generation);
        last_generation = engine_.search_generation_.load();

        // setting the board
        *this = *engine_.main_board_;

        // std::cout << "started search on thread " << id_ << std::endl;
        Move best_move{};
        Move candidate{};

        uint8_t starting_idx;
        if constexpr (tt == ThreadType::Main) 
            starting_idx = 1;
        else
            starting_idx = id_;
        // Now we do the search
        for (uint8_t i = starting_idx; i < 255; ++i) {
            if constexpr (tt == ThreadType::Main)
                candidate = side_to_move_ == Color::White ? root_search<Color::White, tt>(i) : root_search<Color::Black, tt>(i);
            else 
                side_to_move_ == Color::White ? root_search<Color::White, tt>(i) : root_search<Color::Black, tt>(i);
            
            if (engine_.stop_search_.load()) break;

            best_move = candidate;
        }

        engine_.finished_search_.fetch_add(1, std::memory_order_relaxed);
        engine_.finished_search_.notify_all();

        if constexpr (tt == ThreadType::Main) {
            unsigned int old = engine_.finished_search_.load(std::memory_order_acquire);
            while (old != engine_.threads_) {
                //std::this_thread::yield();
                engine_.finished_search_.wait(old, std::memory_order_relaxed);
                // std::cout << "currently " << old << " threads finished\n";
                old = engine_.finished_search_.load(std::memory_order_acquire);
            }
            engine_.finished_search_.store(0);
            // int elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - engine_.start_clock_).count();
            // std::cout << "elapsed " << elapsed << " seconds before returned move\n";
            std::cout << "bestmove " << (best_move == Move{} ? move_to_code(candidate) : move_to_code(best_move)) << std::endl;
        }
    }
}