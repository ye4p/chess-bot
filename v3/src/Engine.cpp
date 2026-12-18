#include "../include/Engine.h"





//
//  Move
//

Move::Move() : data_(0ULL) {}

// The captured piece is left empty on purpose so it can be updated later when making a move
Move::Move(uint8_t from, uint8_t to, MoveStatus status)
    : data_(0ULL |
        (from) |
        (to << 6) |
        (static_cast<uint8_t>(status) << 12)
        ) {}

void Move::save_undo(uint8_t castling_rights, int8_t captured_piece, int8_t en_passant_square, uint8_t half_move_clock) {
    data_ |= (castling_rights << 16) |
        ((captured_piece & 0xFF) << 24) |
        ((static_cast<uint64_t>(en_passant_square) & 0xFF) << 32) |
        (static_cast<uint64_t>(half_move_clock) << 40);
}

void Move::save_score(uint8_t score) {
    data_ |= static_cast<uint64_t>(score) << 56;
}

bool Move::operator==(const Move& other) {
    return data_ == other.data_;
}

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

bool Move::empty() const {
    return !data_;
}


uint8_t Move::get_castling_rights() const {
    return static_cast<uint8_t>((data_ >> 16) & 0xF);
}

int8_t Move::get_captured_piece() const {
    return static_cast<int8_t>((data_ >> 24) & 0xFF);
}

int8_t Move::get_en_passant_square() const {
    return static_cast<int8_t>((data_ >> 32) & 0xFF);
}

uint8_t Move::get_half_move_clock() const {
    return static_cast<uint8_t>((data_ >> 40) & 0xFF);
}

uint8_t Move::get_score() const {
    return data_ >> 56;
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

void Board::set_bit(uint64_t& bb, uint8_t sq) {
    bb |= 1ULL << sq;
}

void Board::clear_bit(uint64_t& bb, uint8_t sq) {
    bb &= ~(1ULL << sq);
}

Color Board::get_side_to_move() const {
    return side_to_move_;
}

void Board::display_mailbox() const
{
    std::cout << "\n";
    for (int rank = 7; rank > -1; rank--)
    {
        for (int file = 0; file < 8; file++)
        {
            int square = rank * 8 + file;
            if (!file)
            {
                printf(" %d ", rank + 1);
            }
            printf(" %d", mailbox_[square]);
        }
        std::cout << "\n";
    }
    printf("\n    a b c d e f g h\n\n");
}


//
// FEN PROCESSING
//

std::vector<std::string> Board::split_string(std::string str, char delimiter)
{
    std::vector<std::string> tokens;
    std::string token;
    std::stringstream ss(str);
    while (std::getline(ss, token, delimiter))
    {
        tokens.push_back(token);
    }
    return tokens;
}

void Board::set_FEN(std::string s)
{
    std::vector<std::string> vec = split_string(s, ' ');
    std::vector<std::string> rows = split_string(vec[0], '/');

    // Clear prev position:
    bbs_.fill(0ULL);
    castling_rights_ = 0b0000;
    en_passant_square_ = -1;
    half_move_clock_ = 0;
    side_to_move_ = Color::White;
    // whiteToMove = true;

    int rank = 7;
    int file = 0;
    std::unordered_map<char, int> pieceMap =
    {
        {'p', 0},
        {'n', 1},
        {'b', 2},
        {'r', 3},
        {'q', 4},
        {'k', 5}
    };

    for (std::string row : rows)
    {
        for (char let : row)
        {
            if (std::isalpha(let))
            {
                int color = (std::isupper(let) ? 0 : 6);
                char letConverted = std::tolower(let);
                int piece = pieceMap.at(letConverted);
                set_bit(bbs_[piece + color], rank * 8 + file);
                mailbox_[rank * 8 + file] = piece + color;
                file++;
            }
            if (std::isdigit(let))
            {
                int letConverted = let - '0';
                for (int i = 0; i < letConverted; i++)
                {
                    mailbox_[rank * 8 + file + i] = -1;
                }
                file += letConverted;
            }
        }
        rank--;
        file = 0;
    }
    if (vec[1] == "w")
    {
        side_to_move_ = Color::White;
    }
    else
    {
        side_to_move_ = Color::Black;
    }

    for (char let : vec[2])
    {
        switch (let)
        {
        case 'K':
        {
            castling_rights_ |= (1 << 3);
            break;
        }
        case 'Q':
        {
            castling_rights_ |= (1 << 2);
            break;
        }
        case 'k':
        {
            castling_rights_ |= (1 << 1);
            break;
        }
        case 'q':
        {
            castling_rights_ |= (1);
            break;
        }
        }
    }
    int squareEnPassant = code_to_index(vec[3]);
    if (vec[3] == "-")
    {
        en_passant_square_ = -1;
    }
    else
    {
        en_passant_square_ = static_cast<int8_t>(squareEnPassant);
    }
    if (vec.size() > 4)
    {
        if (vec[4] == "-" || vec[5] == "-")
        {
            half_move_clock_ = 0;
        }
        else
        {
            half_move_clock_ = std::stoi(vec[4]);
        }
    }

    for (size_t i = 0; i < 6; ++i) {
        occupancies_[Color::White] |= bbs_[i];
    }

    for (size_t i = 6; i < 12; ++i) {
        occupancies_[Color::Black] |= bbs_[i];
    }

    occupancies_all_ = occupancies_[Color::White] | occupancies_[Color::Black];
}

int Board::code_to_index(std::string code)
{
    char file = code[0] - 'a';
    char rank = code[1] - '1';
    return rank * 8 + file;
}

std::string Board::move_to_code(Move m)
{
    int r1 = m.from() / 8;
    int f1 = m.from() % 8;
    int r2 = m.to() / 8;
    int f2 = m.to() % 8;
    std::string s = "";
    std::unordered_map<int, char> fileMap = {
        {0, 'a'},
        {1, 'b'},
        {2, 'c'},
        {3, 'd'},
        {4, 'e'},
        {5, 'f'},
        {6, 'g'},
        {7, 'h'}
    };
    // s += char('a' + f1) + char('1' + r1);
    // s += char('a' + f2) + char('1' + r2);
    auto l1 = fileMap.find(f1);
    auto l2 = fileMap.find(f2);
    s += char(l1->second);
    s += char('1' + r1);
    s += char(l2->second);
    s += char('1' + r2);
    if (m.is_promotion())
    {
        int stat = m.status();
        if (stat == 0b1100 || stat == 0b1000)
        {
            s += 'n';
        }
        else if (stat == 0b1001 || stat == 0b1101)
        {
            s += 'b';
        }
        else if (stat == 0b1010 || stat == 0b1110)
        {
            s += 'r';
        }
        else
        {
            s += 'q';
        }
    }
    return s;
}

uint8_t Board::get_castling_rights() const {
    return castling_rights_;
}

int8_t Board::get_en_passant_square() const {
    return en_passant_square_;
}

uint8_t Board::get_ply_counter() const {
    return ply_counter_;
}

uint8_t Board::get_half_move_clock() const {
    return half_move_clock_;
}


uint64_t Board::compute_hash() const {
    uint64_t hash = 0ULL;

    for (size_t i = 0; i < 64; ++i) {
        int8_t piece = mailbox_[i];

        if (piece != -1)
            hash ^= engine_.piece_keys_[piece][i];
    }

    hash ^= engine_.castling_keys_[castling_rights_];

    if (en_passant_square_ != -1)
        hash ^= engine_.en_passant_keys_[en_passant_square_ % 8];

    if (side_to_move_ == Color::Black)
        hash ^= engine_.side_key_;

    return hash;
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

    uint32_t index = (board_occupancy * ROOK_MAGICS[square]) >> (64 - rook_relevant_bits_[square]);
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

void Engine::set_FEN(std::string fen) {
    main_board_->set_FEN(fen);
}

void Engine::launch_perft(uint16_t depth) {
    main_board_->display_mailbox();
    auto start = std::chrono::steady_clock::now();
    uint64_t nodes = main_board_->get_side_to_move() == Color::White ? main_board_->perft_divide<Color::White>(depth) : main_board_->perft_divide<Color::Black>(depth);
    auto end = std::chrono::steady_clock::now();

    std::chrono::duration<double> elapsed = end - start;
    double seconds = elapsed.count();

    std::cout << "Time: " << seconds << "s\n";
    std::cout << "NPS: " << (nodes / (seconds)) << "\n";
    std::cout << "total nodes at depth " << depth << " is " << nodes << '\n';
}

void Engine::init_zobrist() {
    std::mt19937_64 rng(123456789);
    for (auto& piece : piece_keys_) {
        for (auto& square : piece) {
            square = rng();
        }
    }

    for (auto& key : castling_keys_) {
        key = rng();
    }

    for (auto& key : en_passant_keys_) {
        key = rng();
    }

    side_key_ = rng();
}

TTEntry* Engine::probeTT(uint64_t key) {
    TTEntry& entry = TT_[key & (TT_SIZE - 1)];

    if (entry.depth >= 0 && entry.key == key)
        return &entry;

    return nullptr;
}

void Engine::storeTT(uint64_t key, int16_t depth, int score, TTFlag flag, Move best_move) {
    TTEntry& entry = TT_[key & (TT_SIZE - 1)];

    if (entry.key != key || depth >= entry.depth || entry.depth < 0) {
        entry = {
            best_move, key, score, depth, flag
        };
    }
}

int Board::score_to_TT(int score, uint8_t ply) {
    if (score >= MATE_THRESHOLD)
        return score + ply;

    if (score <= -MATE_THRESHOLD)
        return score - ply;

    return score;
}

int Board::score_from_TT(int score, uint8_t ply) {
    if (score >= MATE_THRESHOLD)
        return score - ply;

    if (score <= -MATE_THRESHOLD)
        return score + ply;

    return score;
}

void Board::score_moves(uint32_t offset, uint32_t num, const Move& tt_move) {
    if (tt_move == Move()) {
        for (uint32_t i = offset; i < num; ++i) {
            if (move_list_[i].status() == static_cast<uint8_t>(MoveStatus::QueenPromotion) ||
                move_list_[i].status() == static_cast<uint8_t>(MoveStatus::QueenPromotionCapture)) {
                move_list_[i].save_score(200);
            } else if (move_list_[i].is_capture()) {
                move_list_[i].save_score(engine_.mvv_lva[mailbox_[move_list_[i].from()] % 6][mailbox_[move_list_[i].to()] % 6]);
            }
        }

    } else {
        for (uint32_t i = offset; i < num; ++i) {
            if (move_list_[i] == tt_move) {
                move_list_[i].save_score(255);
            } else if (move_list_[i].status() == static_cast<uint8_t>(MoveStatus::QueenPromotion) ||
                       move_list_[i].status() == static_cast<uint8_t>(MoveStatus::QueenPromotionCapture)) {
                move_list_[i].save_score(200);
            } else if (move_list_[i].is_capture()) {
                move_list_[i].save_score(engine_.mvv_lva[mailbox_[move_list_[i].from()] % 6][mailbox_[move_list_[i].to()] % 6]);
            }
        }
    {
}

void Board::sort_moves(uint32_t offset, uint32_t num) {
    std::sort(move_list_.begin() + offset, move_list_.begin() + num, [](const Move& lhs, const Move& rhs) {
        return lhs.get_score() > rhs.get_score();
    });
}

int Board::evaluate() {
    int val = 0;

    GameStage stage;
    if (ply_counter_ < 25)      stage = GameStage::Opening;
    else if (ply_counter_ < 70) stage = GameStage::Middlegame;
    else                        stage = GameStage::Endgame;

    for (size_t i = 0; i < 12; ++i) {
        uint64_t bb = bbs_[i];

        const bool black = i > 5;
        const uint8_t pst_idx = black ? i - 6 : i;
        const int sign = black ? -1 : 1;
        const Color c = black ? Color::Black : Color::White;

        const uint8_t friendly_pawn_idx = black ? 6 : 0;
        const uint8_t enemy_pawn_idx = black ? 0 : 6;

        const uint8_t piece_num = i % 6;

        // Discourages double pawns
        if (!piece_num)
            val += -sign * 20 * std::popcount(bbs_[i] & (bbs_[i] << 8));

        uint8_t sq;
        while (bb) {
            sq = pop_lsb(bb);

            switch (piece_num) {
                case 1:
                    val += sign * 4 * std::popcount(engine_.knight_masks_[sq] & ~occupancies_[c]);
                    break;
                case 2:
                    val += sign * 4 * std::popcount(engine_.get_bishop_attacks(sq, occupancies_all_) & ~occupancies_[c]);
                    break;
                case 3:
                    val += sign * 2 * std::popcount(engine_.get_rook_attacks(sq, occupancies_all_) & ~occupancies_[c]);
                    break;
                case 4:
                    val += sign * std::popcount((engine_.get_bishop_attacks(sq, occupancies_all_) | engine_.get_rook_attacks(sq, occupancies_all_)) & ~occupancies_[c]);
                    break;
                case 5:
                                        // evaluate king safety
                    int rank = sq / 8;
                    int file = sq % 8;

                    const std::array<int, 3> sides = {-1, 0, 1};
                    const std::array<int, 2> up = {1, 2};

                    for (size_t i = 0; i < sides.size(); ++i) {
                        for (size_t j = 0; j < up.size(); ++j) {
                            int new_rank = rank + sign * up[j];
                            int new_file = file + sides[i];

                            if (new_rank < 0 || new_rank > 8 || new_file < 0 || new_file > 8) continue;

                            int new_sq = new_rank * 8 + new_file;

                            // Encourage presence of friendly pawns before king
                            if (bbs_[friendly_pawn_idx] & (1ULL << new_sq))
                                val += sign * 8 * (3 - up[j]) * static_cast<int>(stage);

                            // Discourage presence of enemy pawns before king
                            if (bbs_[enemy_pawn_idx] & (1ULL << new_sq))
                                val += -sign * 8 * (3 - up[j]);
                        }
                    }
                    break;
            }

            val += engine_.piece_value_arr[i];

            val += sign * engine_.PST[pst_idx][black ? 63 - sq : sq];
        }
    }

    return val;
}
