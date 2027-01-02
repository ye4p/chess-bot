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

Move::Move(uint16_t from_to) : data_(from_to) {}

void Move::save_undo(uint8_t castling_rights, int8_t captured_piece, int8_t en_passant_square, uint8_t half_move_clock) {
    data_ |= (castling_rights << 16) |
        ((static_cast<uint64_t>(captured_piece) & 0xFF) << 24) |
        ((static_cast<uint64_t>(en_passant_square) & 0xFF) << 32) |
        (static_cast<uint64_t>(half_move_clock) << 40);
}

void Move::save_score(uint8_t score) {
    data_ |= static_cast<uint64_t>(score) << 56;
}

bool Move::operator==(const Move& other) {
    return (data_ & 0xFFFF) == (other.data_ & 0xFFFF);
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

uint16_t Move::get_from_to() const {
    return data_ & 0xFFFF;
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

// Board::Board(const Board& other) : bbs_(other.bbs_), occupancies_(other.occupancies), occupancies_all_(other.occupancies_all) {}

void Board::operator=(const Board& other) {
    bbs_ = other.bbs_;
    occupancies_ = other.occupancies_;
    occupancies_all_ = other.occupancies_all_;
    mailbox_ = other.mailbox_;
    castling_rights_ = other.castling_rights_;
    en_passant_square_ = other.en_passant_square_;

    ply_counter_ = other.ply_counter_;  // Might not have to actually check it, might just always be 0
    half_move_clock_ = other.half_move_clock_;
    side_to_move_ = other.side_to_move_;

    // move list is not set cause it is not necessary. Engine is set during construction
    hash_history_ = other.hash_history_;
    history_size_ = other.history_size_;

    key_ = other.key_;
}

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
    occupancies_ = Occupancies{};
    occupancies_all_ = 0ULL;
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

    key_ = compute_hash();
    history_size_ = 0;
    push_position();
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

Move Board::code_to_move(std::string s) {
    int s1 = s[0] - 'a';
    int s2 = s[1] - '0';
    int e1 = s[2] - 'a';
    int e2 = s[3] - '0';
    int squareStart = (s2 - 1) * 8 + s1;
    int squareEnd = (e2 - 1) * 8 + e1;
    int status = 0b0000;
    if ((mailbox_[squareEnd] > 5) && !static_cast<bool>(side_to_move_))
    {
        status |= 0b0100;
    }
    else if ((mailbox_[squareEnd] > -1) && (mailbox_[squareEnd] < 6) && static_cast<bool>(side_to_move_))
    {
        status |= 0b0100;
    }
    if ((mailbox_[squareStart] % 6) == 5 && std::abs(squareEnd - squareStart) == 2)
    {
        status = (squareEnd > squareStart) ? 0b0010 : 0b0011;
    }
    if (squareEnd == en_passant_square_ && ((mailbox_[squareStart] % 6) == 0))
    {
        status = 0b0101;
    }
    else if (((mailbox_[squareStart] % 6) == 0) && (std::abs(squareEnd - squareStart) == 16))
    {
        status = 0b0001;
    }
    else if (s.length() > 4)
    {
        char promotion = s[4];
        if (mailbox_[squareEnd] != -1)
        {
            status |= 0b0100;
        }
        if (promotion == 'q')
        {
            status |= 0b1011;
        }
        else if (promotion == 'r')
        {
            status |= 0b1010;
        }
        else if (promotion == 'b')
        {
            status |= 0b1001;
        }
        else
        {
            status |= 0b1000;
        }

    }
    return Move(squareStart, squareEnd, static_cast<MoveStatus>(status));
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

std::optional<TTEntry> Engine::probeTT(uint64_t key) {
    constexpr uint64_t mask = TT_SIZE - 1;
    TTEntry entry = TT_[key & mask].load(std::memory_order_relaxed);

    if (entry.depth >= 0 && entry.key == key)
        return entry;

    return std::nullopt;
}

void Engine::storeTT(uint64_t key, int score, uint16_t from_to, int8_t depth, TTFlag flag) {
    constexpr uint64_t mask = TT_SIZE - 1;
    TTEntry entry = TT_[key & mask].load(std::memory_order_relaxed);

    if (entry.key != key || depth >= entry.depth || entry.depth < 0) {
        TT_[key & mask].store(
            { key, score, from_to, depth, flag },
            std::memory_order_relaxed
        );
    }
}

void Engine::uci_loop() {
    main_board_->uci_loop();
}

void Engine::update_threads(unsigned int num) {
    pool_.set_threads(num, *this);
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

void Board::sort_moves(uint32_t offset, uint32_t num) {
    std::sort(move_list_.begin() + offset, move_list_.begin() + num, [](const Move& lhs, const Move& rhs) {
        return lhs.get_score() > rhs.get_score();
    });
}

void Board::uci_loop()
{
    std::string line, token;

    while (std::getline(std::cin, line))
    {
        std::istringstream iss(line);
        iss >> token;

        if (token == "uci")
        {
            std::cout << "id name chess_engine\n";
            std::cout << "id author ye4p\n";

            std::cout << "option name Hash type spin default 16 min 1 max 4096\n";
            std::cout << "option name Threads type spin default 12 min 1 max 64\n";
            std::cout << "option name Move Overhead type spin default 100 min 0 max 5000\n";
            std::cout << "option name SyzygyPath type string default \n";

            std::cout << "uciok" << std::endl;
        }
        else if (token == "isready")
        {
            std::cout << "readyok" << "\n";
        }
        else if (token == "position")
        {
            parse_position(iss);
        }
        else if (token == "go")
        {
            parse_go(iss);
        }
        else if (token == "ucinewgame")
        {
            clean();
        }
        else if (token == "stop")
        {
            // engine_.search_requested_.store(false, std::memory_order_relaxed);
            engine_.stop_search_.store(true, std::memory_order_relaxed);
        }
        else if (token.starts_with("setoption"))
        {
            // if (token.find("Hash") != std::string::npos)
            // {
            //     size_t pos = input.find("value");

            //     if (pos != std::string::npos)
            //         hashSize = std::stoi(input.substr(pos + 6));
            // }

            if (token.find("Threads") != std::string::npos) {
                size_t pos = token.find("value");

                if (pos != std::string::npos)
                    engine_.update_threads(std::stoi(token.substr(pos + 6)));
            }

            // else if (input.find("Move Overhead") != std::string::npos)
            // {
            //     size_t pos = input.find("value");

            //     if (pos != std::string::npos)
            //         moveOverhead = std::stoi(input.substr(pos + 6));
            // }
        }
        else if (token == "quit") {
            break;
        } else if (token == "d") {
            display_mailbox();
        }
    }
}

void Board::parse_position(std::istream &iss)
{
    std::string token;
    iss >> token;
    if (token == "startpos")
    {
        pos(1);
    }
    else if (token == "fen")
    {
        std::string fen, part;
        for (int i = 0; i < 6 && iss >> part; i++)
        {
            fen += part + " ";
        }
        set_FEN(fen);
    }
    else if (token == "0" || token == "1" || token == "2" || token == "3" || token == "4" || token == "5" || token == "6")
    {
        int n = std::stoi(token);
        pos(n);
    }
    std::string m;
    iss >> m;
    if (m == "moves")
        parse_moves(iss);
}

void Board::parse_moves(std::istream &iss)
{
    std::string move;
    while (iss >> move) {
        Move m = code_to_move(move);
        side_to_move_ == Color::White ? make_move<Color::White>(m) : make_move<Color::Black>(m);
    }
}

void Board::parse_go(std::istream &iss)
{
    std::string token;

    while (iss >> token)
    {
        if (token == "depth")
        {
            //int engine_.depth_;
            //engine_.time_limit_ms_ = 999'999;
            //Move best_move = start_search<SearchType::Depth>();
            //std::cout << "bestmove " << move_to_code(best_move) << "\n";
        }
        else if (token == "movetime")
        {
            int temp;
            iss >> temp;
            engine_.time_limit_ms_.store(temp);
            start_game();
        }
        else if (token == "perft")
        {
            uint16_t temp;
            iss >> temp;
            uint8_t depth = static_cast<uint8_t>(temp);
            auto start = std::chrono::steady_clock::now();
            uint64_t nodes = side_to_move_ == Color::White ? perft<Color::White>(depth) : perft<Color::Black>(depth);
            auto end = std::chrono::steady_clock::now();

            std::chrono::duration<double> time = end - start;
            double seconds = time.count();

            std::cout << "Total nodes: " << nodes << "\n";
            std::cout << "It took " << seconds << "\n";
            std::cout << "NPS: " << (nodes / seconds) << "\n";
        }
        else if (token == "wtime")
        {
            parse_time(iss);
        }
    }
}

void Board::parse_time(std::istream &iss)
{
    std::vector<std::string> vec;
    std::string temp;
    while (iss >> temp)
    {
        vec.push_back(temp);
    }
    int full_time_white = std::stoi(vec[0]);
    int full_time_black = std::stoi(vec[2]);
    int my_inc = 0;
    if (vec.size() > 3) {
        int inc_time_white = std::stoi(vec[4]);
        int inc_time_black = std::stoi(vec[6]);
        my_inc = side_to_move_ == Color::Black ? inc_time_black : inc_time_white;
    }
    int my_time = side_to_move_ == Color::Black ? full_time_black : full_time_white;

    int limit;
    if (my_time < 20) 
        limit = 1;
    else
        limit = (my_time / 20) + (my_inc / 2);

    engine_.time_limit_ms_.store(limit);
    // std::cout << "my limit is " << limit << '\n';

    start_game();
}

void Board::startpos()
{
    set_FEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

void Board::pos(int position) {
    switch (position)
    {
    case (1):
        startpos();
        break;
    case (2):
        set_FEN("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
        break;
    case (3):
        set_FEN("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1 ");
        break;
    case (4):
        set_FEN("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8  ");
        break;
    case (5):
        set_FEN("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8  ");
        break;
    case (6):
        set_FEN("r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10 ");
        break;
    }
}

void Board::start_game()
{
    main_run();
}

void Board::main_run() {
    // engine_.start_clock_.store(std::chrono::steady_clock::now());
    engine_.start_clock_ = std::chrono::steady_clock::now(); 
    // std::cout << "side: " << (side_to_move_ == Color::White ? "white" : "black") << '\n';

    engine_.stop_search_.store(false);
    engine_.search_generation_.fetch_add(1);
    engine_.search_generation_.notify_all();
    // engine_.search_requested_.store(true);
    // engine_.search_requested_.notify_all();


    // while (engine_.board_copies_done_.load(std::memory_order_acquire) != engine_.pool_.get_worker_threads()) {
    //     std::this_thread::yield();
    // }
}




void Board::clean() {
    bbs_.fill(0ULL);
    occupancies_ = Occupancies();
    occupancies_all_ = 0ULL;
    mailbox_.fill(-1);
    castling_rights_ = 0;
    en_passant_square_ = -1;
    ply_counter_ = 0;
    half_move_clock_ = 0;
    side_to_move_ = Color::White;
    key_ = compute_hash();
    hash_history_.fill(0);
    history_size_ = 0;
}

Worker::Worker(Engine& engine, size_t id) : board(std::make_unique<Board>(engine, id)) {
    thread = std::thread([this, id] {
        // std::cout << "making thread with id " << id << '\n';
        if (id == 1) {
            // std::cout << "making main thread with id " << id << '\n';
            board->run<ThreadType::Main>();
        }
        else 
            board->run<ThreadType::Worker>();
    });
}

Worker::~Worker() {
    // boards are released by default due to unique ptr
    if (thread.joinable()) {
        thread.join();
    }
}

ThreadPool::ThreadPool(std::size_t count, Engine& engine) {
    workers_.reserve(count);

    for (size_t i = 0; i < count; ++i) {
        workers_.emplace_back(std::make_unique<Worker>(engine, i + 1));
    }

    // std::cout << "Launched " << count << " extra threads\n";
}

int ThreadPool::get_worker_threads() const {
    return workers_.size();
}

void ThreadPool::set_threads(unsigned int num, Engine& engine) {
    workers_.clear();

    for (size_t i = 0; i < (num - 1); ++i) {
            workers_.emplace_back(std::make_unique<Worker>(engine, i + 1));
    }
}

