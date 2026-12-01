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
private:
    constinit uint64_t BISHOP_MAGICS[] = {10415965774840320, 289360158742577153, 361423018515501088, 1130325870650113, 1140605891706882, 571771950465056, 9656281805703372800, 577027559150723074, 578787387895840904, 288265594891993168, 216177218848948232, 288234894466220418, 432488509601751040, 2242008581504, 20833548538742784, 288515154101035008, 2884625999062960144, 9876535279798782976, 40532439621177600, 2402679208066236420, 144713339591721216, 9259963925572256768, 633464744315200, 4902744342806006016, 171171970279836160, 13983681241065980424, 289395961690604544, 2312624796942336002, 149181875196297280, 577025901550669824, 4613944692638352899, 595602704286370848, 4653150659152896, 158398396302356, 76605178459456004, 4630903284805664896, 2955496060151177224, 4847157439369379968, 14641114015498368, 2306026637405258752, 21691199853273088, 9372063401183830049, 5188164571357024256, 86975906718991106, 9227880038991465473, 668641666269312, 72624954958676992, 2886885435068383264, 10448633194663151888, 583271702987800705, 88100584833344, 4627484181667250194, 9007251084017664, 4757701682303926784, 2260699279794240, 580982498172896001, 565158246351876, 55178467666436114, 4362667072, 9224779411875301377, 12685232776803387904, 602678472278528, 2382439395874702340, 18158469983043616};
    constinit uint64_t ROOK_MAGICS[] = {9259401108821016592, 18014467231055937, 72067489913110592, 36034947420532736, 36033195199725634, 144117387166320688, 1333101224383218176, 2341872905780478080, 2891592586085302272, 844566806675456, 5764748329311273088, 1162210247558365217, 10376856531882746368, 2814838226027008, 1516024233154085124, 1153202981227758848, 72198881420509216, 45040669200502784, 1267187419521028, 144680337901881408, 141287311292416, 4223224300961930, 13194273886241, 9572348239872068, 598694818824192, 45036274373885984, 281754151682576, 40536804358094912, 144415359045470208, 5068750759920640, 564410242860560, 6917670873232212036, 5908793150863835168, 720787115369046016, 9009694647525392, 141252926377986, 7322861794509202448, 1190076270285815816, 9592672713588082704, 76561760701644873, 1152991892714061824, 4652230785117732864, 585608964226547748, 937032577150156832, 9381006819972907136, 563517024501776, 289637897072607236, 36029099831066628, 288512401454678528, 4665742545555329152, 1301826067579136, 35220074070272, 5228687964074180736, 42977985921550337, 864708725070496768, 576482764154749440, 4689444031338389762, 1450722174938648706, 90142499166752898, 7066174342404571205, 587157420298470434, 281492157104657, 36047523345989764, 9346390164234};
 
    // Bitboard masks with attacks:
    uint64_t pawn_masks_[2][64];
    uint64_t pawn_push_[2][64];
    uint64_t pawn_double_push_[2][64];
    uint64_t knight_masks_[64];
    uint64_t king_masks_[64];
    uint64_t bishop_masks_[64];
    uint64_t rook_masks_[64];


    uint64_t bishop_relevant_bits_[64];
    uint64_t rook_relevant_bits_[64];

    //  Magic bbs
    uint64_t bishop_attacks_[64][512];
    uint64_t rook_attacks_[64][4096];

    friend Board b;
};
