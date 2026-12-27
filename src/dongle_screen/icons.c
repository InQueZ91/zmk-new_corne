/*
 * 1-bit icons for the bottom bar (LV_IMG_CF_ALPHA_1BIT: a set bit is drawn in the image's
 * recolor colour). Each row is padded to whole bytes, leftmost pixel in the highest bit.
 */
#include <dongle_screen/dongle_screen.h>

#define ICON(name, width, height)                                                                  \
    {                                                                                              \
        .header = {.cf = LV_IMG_CF_ALPHA_1BIT, .always_zero = 0, .w = (width), .h = (height)},     \
        .data_size = sizeof(name), .data = (name),                                                 \
    }

static const uint8_t typing_map[] = {
    0x00, 0x00, /* ............. */
    0xff, 0xf8, /* ############# */
    0x80, 0x08, /* #...........# */
    0xaa, 0xa8, /* #.#.#.#.#.#.# */
    0x80, 0x08, /* #...........# */
    0xaa, 0xa8, /* #.#.#.#.#.#.# */
    0x80, 0x08, /* #...........# */
    0x9f, 0xc8, /* #..#######..# */
    0x80, 0x08, /* #...........# */
    0xff, 0xf8, /* ############# */
    0x00, 0x00, /* ............. */
};

static const uint8_t gaming_map[] = {
    0x00, 0x00, /* ............. */
    0x3f, 0xe0, /* ..#########.. */
    0x7f, 0xf0, /* .###########. */
    0xef, 0xb8, /* ###.#####.### */
    0xc7, 0x58, /* ##...###.#.## */
    0xef, 0xb8, /* ###.#####.### */
    0xff, 0xf8, /* ############# */
    0xff, 0xf8, /* ############# */
    0xf0, 0x78, /* ####.....#### */
    0xe0, 0x38, /* ###.......### */
    0x40, 0x10, /* .#.........#. */
};

static const uint8_t numrow_map[] = {
    0x00, 0x00, /* ............. */
    0x23, 0x30, /* ..#...##..##. */
    0x64, 0x88, /* .##..#..#...# */
    0x20, 0x90, /* ..#.....#..#. */
    0x21, 0x08, /* ..#....#....# */
    0x22, 0x08, /* ..#...#.....# */
    0x77, 0xb0, /* .###.####.##. */
    0x00, 0x00, /* ............. */
    0xff, 0xf8, /* ############# */
    0x00, 0x00, /* ............. */
    0x00, 0x00, /* ............. */
};

static const uint8_t navpad_map[] = {
    0x02, 0x00, /* ......#...... */
    0x07, 0x00, /* .....###..... */
    0x0f, 0x80, /* ....#####.... */
    0x02, 0x00, /* ......#...... */
    0x22, 0x20, /* ..#...#...#.. */
    0x7f, 0xf0, /* .###########. */
    0x22, 0x20, /* ..#...#...#.. */
    0x02, 0x00, /* ......#...... */
    0x0f, 0x80, /* ....#####.... */
    0x07, 0x00, /* .....###..... */
    0x02, 0x00, /* ......#...... */
};

static const uint8_t mousefn_map[] = {
    0x1f, 0xc0, /* ...#######... */
    0x22, 0x20, /* ..#...#...#.. */
    0x22, 0x20, /* ..#...#...#.. */
    0x22, 0x20, /* ..#...#...#.. */
    0x3f, 0xe0, /* ..#########.. */
    0x20, 0x20, /* ..#.......#.. */
    0x20, 0x20, /* ..#.......#.. */
    0x20, 0x20, /* ..#.......#.. */
    0x20, 0x20, /* ..#.......#.. */
    0x10, 0x40, /* ...#.....#... */
    0x0f, 0x80, /* ....#####.... */
};

static const uint8_t setting_map[] = {
    0x07, 0x00, /* .....###..... */
    0x27, 0x20, /* ..#..###..#.. */
    0x7f, 0xf0, /* .###########. */
    0x3d, 0xe0, /* ..####.####.. */
    0x30, 0x60, /* ..##.....##.. */
    0xf0, 0x78, /* ####.....#### */
    0x30, 0x60, /* ..##.....##.. */
    0x3d, 0xe0, /* ..####.####.. */
    0x7f, 0xf0, /* .###########. */
    0x27, 0x20, /* ..#..###..#.. */
    0x07, 0x00, /* .....###..... */
};

static const uint8_t gamerow_map[] = {
    0x00, 0x00, /* ............. */
    0x3f, 0xe0, /* ..#########.. */
    0x77, 0x50, /* .###.###.#.#. */
    0x63, 0xe0, /* .##...#####.. */
    0x77, 0x50, /* .###.###.#.#. */
    0x7f, 0xf0, /* .###########. */
    0x70, 0x70, /* .###.....###. */
    0x20, 0x20, /* ..#.......#.. */
    0x00, 0x00, /* ............. */
    0xff, 0xf8, /* ############# */
    0x00, 0x00, /* ............. */
};

static const uint8_t caps_map[] = {
    0x20, /* ..#.. */
    0x50, /* .#.#. */
    0x88, /* #...# */
    0xf8, /* ##### */
    0x88, /* #...# */
    0x88, /* #...# */
    0x88, /* #...# */
};

static const uint8_t num_map[] = {
    0x20, /* ..#.. */
    0x60, /* .##.. */
    0x20, /* ..#.. */
    0x20, /* ..#.. */
    0x20, /* ..#.. */
    0x20, /* ..#.. */
    0x70, /* .###. */
};

const lv_img_dsc_t dongle_layer_icons[LAYER_COUNT] = {
    [LAYER_TYPING] = ICON(typing_map, 13, 11),
    [LAYER_GAMING] = ICON(gaming_map, 13, 11),
    [LAYER_NUMROW] = ICON(numrow_map, 13, 11),
    [LAYER_NAVPAD] = ICON(navpad_map, 13, 11),
    [LAYER_MOUSEFN] = ICON(mousefn_map, 13, 11),
    [LAYER_SETTING] = ICON(setting_map, 13, 11),
    [LAYER_GAMEROW] = ICON(gamerow_map, 13, 11),
};

const lv_img_dsc_t dongle_icon_caps = ICON(caps_map, 5, 7);
const lv_img_dsc_t dongle_icon_num = ICON(num_map, 5, 7);
