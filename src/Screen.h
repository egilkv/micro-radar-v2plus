
constexpr int SCREEN_SIZE = 240;
constexpr int SCREEN_RADIUS = SCREEN_SIZE / 2;
constexpr int SCREEN_CENTRE  = SCREEN_RADIUS - 1;
constexpr int SCREEN_OUTER = SCREEN_RADIUS - 1;

// levels for RGB332
enum {
    R0 = 0,
    R1 = 32,
    R2 = 64,
    R3 = 96,
    R4 = 128,
    R5 = 160,
    R6 = 192,
    R7 = 255
};
enum {
    G0 = 0,
    G1 = 32,
    G2 = 64,
    G3 = 96,
    G4 = 128,
    G5 = 160,
    G6 = 192,
    G7 = 255
};
enum {
    BZ = 0,
    B2 = 64,
    B4 = 128,
    B7 = 255
};