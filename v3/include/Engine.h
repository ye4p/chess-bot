#pragma once
#include <vector>
#include <array>
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <bit>
#include <algorithm>
#include <sstream>
#include <memory>
#include <chrono>
#include <random>

#include <atomic>
#include <optional>
#include <thread>
#include <type_traits>
#include <condition_variable>

using u128 = __uint128_t;


constexpr int MATE_SCORE = 29'000;
constexpr int MATE_THRESHOLD = 29'000;
constexpr uint8_t MAX_PLY = ~0;


class Board;
class Engine;

enum class Color : bool {
    White = false,
    Black = true,
};

inline constexpr int MAX_DEPTH = 256;
inline constexpr int MAX_MOVES = 218;
inline constexpr int INF = 100'000'000;

constexpr size_t TT_SIZE = 1ULL << 22;

enum class MoveStatus : uint8_t {
    Quiet                  = 0b0000,
    DoublePush             = 0b0001,
    KingCastle             = 0b0010,
    QueenCastle            = 0b0011,
    Capture                = 0b0100,
    EnPassant              = 0b0101,
    KnightPromotion        = 0b1000,
    BishopPromotion        = 0b1001,
    RookPromotion          = 0b1010,
    QueenPromotion         = 0b1011,
    KnightPromotionCapture = 0b1100,
    BishopPromotionCapture = 0b1101,
    RookPromotionCapture   = 0b1110,
    QueenPromotionCapture  = 0b1111,
};

// 1st - white king, 2nd - white queen, 3rd - black king, 4th - black queen
enum class CastlingRights : uint8_t {
    None = 0b0000,
    All = 0b1111,
};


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
    // 8 signed - captured piece
    // 8 signed - en passant square
    // 8 - half move clock

    Move();
    Move(uint8_t from, uint8_t to, MoveStatus status);
    Move(uint16_t from_to);

    void save_undo(uint8_t castling_rights, int8_t captured_piece, int8_t en_passant_square, uint8_t half_move_clock);
    void save_score(uint8_t score);

    bool operator==(const Move& other);

    uint64_t get_data() const;
    uint8_t from() const;
    uint8_t to() const;
    uint8_t status() const;
    bool empty() const;

    uint8_t get_castling_rights() const;
    int8_t get_captured_piece() const;
    int8_t get_en_passant_square() const;
    uint8_t get_ply_counter() const;
    uint8_t get_half_move_clock() const;
    uint8_t get_score() const;
    uint16_t get_from_to() const;

    bool is_promotion() const;
    bool is_en_passant() const;
    bool is_castling() const;
    bool is_capture() const;
private:
    uint64_t data_;
};

enum class TTFlag : uint8_t {
    Exact,
    LowerBound,
    UpperBound,
};

struct alignas(16) TTEntry {
    uint64_t key = 0ull; // 8 bytes
    int score = 0;  // 4 bytes
    uint16_t move = 0; // 2 bytes
    int8_t depth = -1; // 1 byte
    TTFlag flag = TTFlag::Exact; // 1 byte
};

// struct alignas(16) TTEntry {
//     Move best_move = Move();
//     uint64_t key = 0ULL;
//     int score = 0;
//     int16_t depth = -1;
//     TTFlag flag = TTFlag::Exact;
// };

// struct TTEntry2 {
//     // Move - 12 bits
//     // flag - 2 bits
//     // depth - 7 bits
//     // score - 
//     // key -
//     //MoveFlat best_move = MoveFlat(); // 2 bytes
//     uint16_t score = 0; // 2 bytes
//     int16_t depth = -1; // 2 bytes
//     TTFlag flag = TTFlag::Exact; // 1 byte;
// };

//
//  Helpers
//

constexpr uint8_t get_lsb(uint64_t bb) {
    return std::countr_zero(bb);
}

constexpr uint8_t pop_lsb(uint64_t& bb) {
    uint8_t res = std::countr_zero(bb);
    bb &= bb - 1;
    return res;
}

inline void display_bb(uint64_t bb) {
    uint8_t val = bb & 0b1;
    std::string s;
    for (size_t i = 0; i < 64; ++i) {
        s += val ? '1' : '0';
        if (i % 8 == 7) {
            std::cout << s << '\n';
            s.clear();
        }
        bb = bb >> 1;
        val = bb & 0b1;
    }
    std::cout << '\n';
}


//
//  Thread pool
//

enum class ThreadType {
    Main,
    Worker,
};

struct Worker {
    std::unique_ptr<Board> board;
    std::thread thread;

    explicit Worker(Engine& engine, size_t id);
    ~Worker();
};

class ThreadPool {
public:
    explicit ThreadPool(std::size_t count, Engine& engine); // count is for non main threads
    int get_worker_threads() const;
    void set_threads(unsigned int num, Engine& engine); // with main thread
private:
    std::vector<std::unique_ptr<Worker>> workers_;
};


//
//  Engine
//

#ifdef SINGLE_THREADED
const unsigned int threads = 1;
#else
const unsigned int threads = std::thread::hardware_concurrency();
#endif

class Engine {
public:
    Engine() : main_board_(std::make_unique<Board>(*this, 0)), threads_(threads), pool_(threads_, *this) { // 12 search threads + 1 uci listener(main) thread
        // std::cout << "have " << threads_ << " threads\n";
        generate_king_moves();
        generate_pawn_moves();
        generate_knight_moves();
        generate_bishop_moves();
        generate_rook_moves();
        generate_between();

        init_zobrist();
    }


    //
    //  Move pregeneration
    //

    constexpr uint64_t mask_pawn_attacks(int side, int square)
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
       return attack;
    }

    constexpr uint64_t mask_pawn_push(int side, int square, int push)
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
        return attack;
    }

    constexpr uint64_t mask_knight_attacks(int square)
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
       return attacks;
    }

    constexpr uint64_t mask_king_attacks(int square)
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
        return attacks;
    }

    constexpr uint64_t mask_bishop_attacks(int square)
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
        return attacks;
    }

    constexpr uint64_t mask_rook_attacks(int square)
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
       return attacks;
    }

    constexpr void generate_knight_moves()
    {
        for (int i = 0; i < 64; i++)
        {
            knight_masks_[i] = mask_knight_attacks(i);
        }
    }

    constexpr void generate_king_moves()
    {
        for (int i = 0; i < 64; i++)
        {
            king_masks_[i] = mask_king_attacks(i);
        }
    }

    constexpr void generate_pawn_moves()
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

    constexpr void generate_bishop_moves()
    {
        for (int i = 0; i < 64; i++)
        {
            bishop_masks_[i] = mask_bishop_attacks(i);
            bishop_relevant_bits_[i] = std::popcount(bishop_masks_[i]);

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

    constexpr void generate_rook_moves()
    {
        for (int i = 0; i < 64; i++)
        {
            // gen all attack masks and relevant bits
            rook_masks_[i] = mask_rook_attacks(i);
            rook_relevant_bits_[i] = std::popcount(rook_masks_[i]);

            uint64_t occupancy_count = 1 << rook_relevant_bits_[i];

            for (uint64_t j = 0; j < occupancy_count; j++)
            {
                uint64_t occupancy = set_occupancy(j, rook_relevant_bits_[i], rook_masks_[i]);
                uint64_t attacks = rook_attacks_from_occupancy(i, occupancy);

                int magic_index = (occupancy * ROOK_MAGICS[i]) >> (64 - rook_relevant_bits_[i]);
                rook_attacks_[i][magic_index] = attacks;
            }
        }
    }

    constexpr uint64_t set_occupancy(int index, int bits, uint64_t mask)
    {
        uint64_t occupancy = 0ULL;
        for (int i = 0; i < bits; i++)
        {
            uint8_t square = get_lsb(mask);
            mask &= mask - 1;
            if (index & (1 << i))
            {
                occupancy |= (1ULL << square);
            }
        }
        return occupancy;
    }

    constexpr uint64_t bishop_attacks_from_occupancy(int square, uint64_t blockers)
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

    constexpr uint64_t rook_attacks_from_occupancy(int square, uint64_t blockers)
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

    uint64_t get_bishop_attacks(uint8_t square, uint64_t board_occupancy);
    uint64_t get_rook_attacks(uint8_t square, uint64_t board_occupancy);

    void generate_between();

    void set_FEN(std::string fen);

    void launch_perft(uint16_t depth);

    // TT
    void init_zobrist();
    std::optional<TTEntry> probeTT(uint64_t key);
    void storeTT(uint64_t key, int score, uint16_t from_to, int8_t depth, TTFlag flag);

    void uci_loop();

    void update_threads(unsigned int num);

private:
     inline static constexpr uint64_t BISHOP_MAGICS[] = {
        10415965774840320ULL, 289360158742577153ULL,
        361423018515501088ULL, 1130325870650113ULL,
        1140605891706882ULL, 571771950465056ULL,
        9656281805703372800ULL, 577027559150723074ULL,
        578787387895840904ULL, 288265594891993168ULL,
        216177218848948232ULL, 288234894466220418ULL,
        432488509601751040ULL, 2242008581504ULL,
        20833548538742784ULL, 288515154101035008ULL,
        2884625999062960144ULL, 9876535279798782976ULL,
        40532439621177600ULL, 2402679208066236420ULL,
        144713339591721216ULL, 9259963925572256768ULL,
        633464744315200ULL, 4902744342806006016ULL,
        171171970279836160ULL, 13983681241065980424ULL,
        289395961690604544ULL, 2312624796942336002ULL,
        149181875196297280ULL, 577025901550669824ULL,
        4613944692638352899ULL, 595602704286370848ULL,
        4653150659152896ULL, 158398396302356ULL,
        76605178459456004ULL, 4630903284805664896ULL,
        2955496060151177224ULL, 4847157439369379968ULL,
        14641114015498368ULL, 2306026637405258752ULL,
        21691199853273088ULL, 9372063401183830049ULL,
        5188164571357024256ULL, 86975906718991106ULL,
        9227880038991465473ULL, 668641666269312ULL,
        72624954958676992ULL, 2886885435068383264ULL,
        10448633194663151888ULL, 583271702987800705ULL,
        88100584833344ULL, 4627484181667250194ULL,
        9007251084017664ULL, 4757701682303926784ULL,
        2260699279794240ULL, 580982498172896001ULL,
        565158246351876ULL, 55178467666436114ULL,
        4362667072ULL, 9224779411875301377ULL,
        12685232776803387904ULL, 602678472278528ULL,
        2382439395874702340ULL, 18158469983043616ULL
    };

    inline static constexpr uint64_t ROOK_MAGICS[] = {
        9259401108821016592ULL, 18014467231055937ULL,
        72067489913110592ULL, 36034947420532736ULL,
        36033195199725634ULL, 144117387166320688ULL,
        1333101224383218176ULL, 2341872905780478080ULL,
        2891592586085302272ULL, 844566806675456ULL,
        5764748329311273088ULL, 1162210247558365217ULL,
        10376856531882746368ULL, 2814838226027008ULL,
        1516024233154085124ULL, 1153202981227758848ULL,
        72198881420509216ULL, 45040669200502784ULL,
        1267187419521028ULL, 144680337901881408ULL,
        141287311292416ULL, 4223224300961930ULL,
        13194273886241ULL, 9572348239872068ULL,
        598694818824192ULL, 45036274373885984ULL,
        281754151682576ULL, 40536804358094912ULL,
        144415359045470208ULL, 5068750759920640ULL,
        564410242860560ULL, 6917670873232212036ULL,
        5908793150863835168ULL, 720787115369046016ULL,
        9009694647525392ULL, 141252926377986ULL,
        7322861794509202448ULL, 1190076270285815816ULL,
        9592672713588082704ULL, 76561760701644873ULL,
        1152991892714061824ULL, 4652230785117732864ULL,
        585608964226547748ULL, 937032577150156832ULL,
        9381006819972907136ULL, 563517024501776ULL,
        289637897072607236ULL, 36029099831066628ULL,
        288512401454678528ULL, 4665742545555329152ULL,
        1301826067579136ULL, 35220074070272ULL,
        5228687964074180736ULL, 42977985921550337ULL,
        864708725070496768ULL, 576482764154749440ULL,
        4689444031338389762ULL, 1450722174938648706ULL,
        90142499166752898ULL, 7066174342404571205ULL,
        587157420298470434ULL, 281492157104657ULL,
        36047523345989764ULL, 9346390164234ULL
    };

    // Bitboard masks with attacks:
    uint64_t pawn_masks_[2][64]{};
    uint64_t pawn_push_[2][64]{};
    uint64_t pawn_double_push_[2][64]{};
    uint64_t knight_masks_[64]{};
    uint64_t king_masks_[64]{};
    uint64_t bishop_masks_[64]{};
    uint64_t rook_masks_[64]{};


    uint64_t bishop_relevant_bits_[64]{};
    uint64_t rook_relevant_bits_[64]{};

    //  Magic bbs
    uint64_t bishop_attacks_[64][512]{};
    uint64_t rook_attacks_[64][4096]{};

    uint64_t between_[64][64]{};

    std::unique_ptr<Board> main_board_;

    friend class Board;


    // Zobrist hashing/ TTs
    uint64_t piece_keys_[12][64];
    uint64_t castling_keys_[16];
    uint64_t en_passant_keys_[8];
    uint64_t side_key_;

    std::array<std::atomic<TTEntry>, TT_SIZE> TT_{};

    const int8_t mvv_lva[6][6]= {
//  victim: P    N    B    R    Q    K
          { 15,  25,  35,  45,  55,  65 }, // attacker: P
          { 14,  24,  34,  44,  54,  64 }, // attacker: N
          { 13,  23,  33,  43,  53,  63 }, // attacker: B
          { 12,  22,  32,  42,  52,  62 }, // attacker: R
          { 11,  21,  31,  41,  51,  61 }, // attacker: Q
          { 10,  20,  30,  40,  50,  60 }, // attacker: K 
    };

    const std::array<int, 12> piece_value_arr = {
        100,
        300,
        320,
        500,
        900,
        0,
        -100,
        -300,
        -320,
        -500,
        -900,
        0,
    };

    const int PST[5][64] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 50, 50, 50, 50, 50, 50, 50, 50,
         10, 10, 20, 30, 30, 20, 10, 10,
         5, 5, 10, 25, 25, 10, 5, 5,
         0, 0, 0, 20, 20, 0, 0, 0,
         5, -5, -10, 0, 0, -10, -5, 5,
         5, 10, 10, -20, -20, 10, 10, 5,
         0, 0, 0, 0, 0, 0, 0, 0},
        {-50, -40, -30, -30, -30, -30, -40, -50,
         -40, -20, 0, 0, 0, 0, -20, -40,
         -30, 0, 10, 15, 15, 10, 0, -30,
         -30, 5, 15, 20, 20, 15, 5, -30,
         -30, 0, 15, 20, 20, 15, 0, -30,
         -30, 5, 10, 15, 15, 10, 5, -30,
         -40, -20, 0, 0, 0, 0, -20, -40,
         -50, -40, -30, -30, -30, -30, -40, -50},
        {-20, -10, -10, -10, -10, -10, -10, -20,
         -10, 0, 0, 0, 0, 0, 0, -10,
         -10, 0, 5, 10, 10, 5, 0, -10,
         -10, 5, 5, 10, 10, 5, 5, -10,
         -10, 0, 10, 10, 10, 10, 0, -10,
         -10, 10, 10, 10, 10, 10, 10, -10,
         -10, 5, 0, 0, 0, 0, 5, -10,
         -20, -10, -10, -10, -10, -10, -10, -20},
        {-10, -10, -10, -10, -10, -10, -10, -10,
         -10, 10, 10, 10, 10, 10, 10, -10,
         -10, 10, 10, 10, 10, 10, 10, -10,
         -10, 10, 10, 10, 10, 10, 10, -10,
         -10, 10, 10, 10, 10, 10, 10, -10,
         -10, 10, 10, 10, 10, 10, 10, -10,
         10, 20, 20, 20, 20, 20, 20, 10,
         0, 0, 10, 20, 20, 10, 0, 0},
        {-20, -10, -10, -5, -5, -10, -10, -20,
         -10, 0, 0, 0, 0, 0, 0, -10,
         -10, 0, 5, 5, 5, 5, 0, -10,
         -5, 0, 5, 5, 5, 5, 0, -5,
         0, 0, 5, 5, 5, 5, 0, -5,
         -10, 5, 5, 5, 5, 5, 0, -10,
         -10, 0, 5, 0, 0, 0, 0, -10,
         -20, -10, -10, -5, -5, -10, -10, -20}
    };

    // Multithreading stuff.
    std::atomic<bool> stop_search_{true};

    std::atomic<int> time_limit_ms_{};
    // std::atomic<std::chrono::time_point<std::chrono::steady_clock>> start_clock_{};
    std::chrono::time_point<std::chrono::steady_clock> start_clock_{};

    unsigned int threads_;


    std::atomic<unsigned> search_generation_{};
    std::atomic<unsigned int> finished_search_{};

    // Only main thread reads/writes it
    uint32_t time_nodes_{};

    ThreadPool pool_;
};



class Occupancies {
private:
    std::array<uint64_t, 2> data_;
public:
    constexpr Occupancies() : data_{} {}

    constexpr uint64_t& operator[](Color side_to_move) noexcept {
        return data_[static_cast<uint8_t>(side_to_move)];
    }
    constexpr uint64_t operator[](Color side_to_move) const noexcept {
        return data_[static_cast<uint8_t>(side_to_move)];
    }
};

//
//  Board
//

enum class Squares : uint8_t {
    a1, b1, c1, d1, e1, f1 ,g1, h1,
    a2, b2, c2, d2, e2, f2 ,g2, h2,
    a3, b3, c3, d3, e3, f3 ,g3, h3,
    a4, b4, c4, d4, e4, f4 ,g4, h4,
    a5, b5, c5, d5, e5, f5 ,g5, h5,
    a6, b6, c6, d6, e6, f6 ,g6, h6,
    a7, b7, c7, d7, e7, f7 ,g7, h7,
    a8, b8, c8, d8, e8, f8 ,g8, h8
};

enum class GameStage : uint8_t {
    Opening = 0,
    Middlegame = 1,
    Endgame = 2,
};

class Board {
public:
    constexpr Board(Engine& parent, size_t id) : occupancies_(), occupancies_all_(0ULL), castling_rights_(0b0000), en_passant_square_(-1), ply_counter_(0), half_move_clock_(0), side_to_move_(Color::White), engine_(parent), key_(0ULL), id_(id), hash_history_{}, history_size_(0) {
        bbs_.fill(0ULL);
        mailbox_.fill(-1);
    }

    void operator=(const Board& other); // don't need to chain them

    void set_bit(uint64_t& bb, uint8_t sq);
    void clear_bit(uint64_t& bb, uint8_t sq);
    uint8_t get_castling_rights() const;
    int8_t get_en_passant_square() const;
    uint8_t get_ply_counter() const;
    uint8_t get_half_move_clock() const;

    template<Color side_to_move>
    uint32_t generate_moves(uint32_t count);    // The offset

    template<Color side_to_move>
    uint32_t generate_captures(uint32_t count);

    template<Color side_to_move>
    bool is_square_attacked(uint64_t occupancies_all, uint8_t sq);

    template<Color side_to_move>
    void make_move(Move& m);

    template<Color side_to_move>
    void undo_move(const Move m);


    // FEN processing
    std::vector<std::string> split_string(std::string str, char delimiter);
    void set_FEN(std::string s);
    int code_to_index(std::string code);
    std::string move_to_code(Move m);
    Move code_to_move(std::string s);

    // UCI processing
    void uci_loop();
    void parse_position(std::istream &iss);
    void parse_moves(std::istream &iss);
    void parse_go(std::istream& iss);
    void parse_time(std::istream& iss);

    void startpos();
    void pos(int position);

    template<Color side_to_move>
    uint64_t perft_divide(uint8_t depth);

    template<Color side_to_move>
    uint64_t perft(uint8_t depth);

    Color get_side_to_move() const;

    void display_mailbox() const;


    // TT
    uint64_t compute_hash() const;
    int score_to_TT(int score, uint8_t ply);
    int score_from_TT(int score, uint8_t ply);

    // Search
    template<Color side_to_move, ThreadType thread_type>
    Move root_search(uint8_t depth);

    template<Color side_to_move, ThreadType thread_type>
    int search(uint8_t depth, int alpha, int beta);

    template<Color side_to_move, ThreadType thread_type>
    int quiescence(int alpha, int beta, uint8_t depth);

    template <Color side_to_move>
    inline void set_bit_bbs(uint8_t piece, uint8_t sq) {
        uint64_t mask = 1ULL << sq;

        bbs_[piece] |= mask;
        occupancies_[side_to_move] |= mask;
        occupancies_all_ |= mask;
    }

    template <Color side_to_move>
    inline void clear_bit_bbs(uint8_t piece, uint8_t sq) {
        uint64_t mask = ~(1ULL << sq);

        bbs_[piece] &= mask;
        occupancies_[side_to_move] &= mask;
        occupancies_all_ &= mask;
    }

    template <bool has_tt_move>
    void score_moves(uint32_t offset, uint32_t num, const Move& tt_move = Move());

    void sort_moves(uint32_t offset, uint32_t num);

    template <Color side_to_move>
    int evaluate();

    template <Color side_to_move>
    int eval_side();

    template <Color c, uint8_t piece>
    int eval_piece() const noexcept;


    void start_game();
    
    template <ThreadType tt>
    void run();
    void clean();

    void main_run();

    inline void push_position() {
        hash_history_[history_size_++] = key_;
    }

    inline void pop_position() {
        --history_size_;
    }

    inline uint8_t repetition_count() {
        uint8_t count = 0;
        int earliest = std::max(0, history_size_ - 1 - half_move_clock_);

        for (int i = history_size_ - 3; i >= earliest; i -= 2) {
            if (hash_history_[i] == key_) {
                ++count;
            }
        }
        
        return count;
    }

private:
    // a1 = 0, h8 - 63;
    std::array<uint64_t, 12> bbs_;
    // 0-5 - white pieces. 0 - pawns, 1 - knights, 2 - bishops, 3 - rooks, 4 - queen, 5 - king
    // 6-11 - black pieces. 6 - pawns, 7 - knights, 8 - bishops, 9 - rooks, 10 - queen, 11 - king
    Occupancies occupancies_;

    uint64_t occupancies_all_;

    // 0 - all white pieces, 1 - all black pieces, 2 - all pieces

    std::array<int8_t, 64> mailbox_;

    uint8_t castling_rights_; // 1st - white king, 2nd - white queen, 3rd - black king, 4th - black queen

    int8_t en_passant_square_;

    uint8_t ply_counter_;

    uint8_t half_move_clock_;

    Color side_to_move_;

    std::array<Move, MAX_MOVES * MAX_DEPTH> move_list_{};

    std::array<uint64_t, 64> pin_ray_{};

    Engine& engine_; // Needed to read pregenerated moves and to interact with transposition tables

    uint64_t key_;

    const size_t id_;

    std::array<uint64_t, MAX_PLY + MAX_DEPTH> hash_history_;
    uint16_t history_size_;
};


#include "../src/Engine.tpp"

