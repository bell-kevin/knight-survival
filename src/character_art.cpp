// Original player sprites. Each row contains the front, right and back views of one outfit.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "character_art.h"
#include "characters.h"

#include <array>

namespace
{
constexpr int WIDTH = 22, HEIGHT = 18;
enum View { Front, Profile, Back };
constexpr View views[] = {Back, Back, Profile, Front, Front, Front, Profile, Back};

// '.' is transparent and 'x' outlines a shape. Each outfit has dark, medium and light body
// colours, a pair of accents, two face shades and a highlight, in the order given below.
constexpr char INKS[] = "dmhABsSw";
struct Sprite
{
    std::array<Uint32, sizeof(INKS) - 1> rgb;
    char rows[HEIGHT][3 * (WIDTH + 1)];
};
constexpr Sprite sprites[] = {
    { // Tux
        {0x233247, 0x354b63, 0x526d85, 0xb65d21, 0xffa731, 0xb8d2d9, 0xe3ede6, 0xfff8de},
        {
            "........xxxx.......... .........xxxx......... ........xxxx..........",
            ".......xdhmdx......... ........xdhmdx........ .......xdhhdx.........",
            "......xdhmmmdx........ .......xdhmmmdx....... ......xdhhmmdx........",
            "......xdSwmSwx........ .......xdmmSwwx....... ......xdhmmmmdx.......",
            "......xdwxmwxx........ .......xdmmSwxx....... ......xdmmmmmdx.......",
            "......xddSBBBx........ .......xdmmSBBBBx..... ......xddmmmmdx.......",
            ".....xdmdwAAxdx....... ......xddmdSAAxx...... .....xdmdmmmdmdx......",
            ".....xmdSwwwwSdx...... ......xdmmdSwwx....... .....xmdhmmmmhmdx.....",
            "....xmdSwwwwSwmdx..... ......xdmmdSwwwx...... ....xmdhhmmmmmhmdx....",
            "....xmdSwwwwwwSdx..... .....xdhmmdSSwwx...... ....xmdhmmmmmmhmdx....",
            "...xmdxSwwwwwwSxmx.... .....xdhmmdSSwwwx..... ...xmdxhmmmmmmdxmdx...",
            "...xmdxSwwwwwwSxmx.... .....xdmmmddSwwwx..... ...xmdxmmmmmmmdxmdx...",
            "...xdx.SSwwwwwSxdx.... ....xdmmmxmdSSwwx..... ...xdx.dmmmmmmd.xdx...",
            "...xx..xSSSSSSx.x..... ....xddmxxmdSSSx...... ...xx..dmmmmddd..xx...",
            ".......xSSSSSdx....... .....xdxxmddSSSx...... .......xddmdddx.......",
            "......xABxxxABAx...... ......xxxxddxxx....... ......xABxxxABAx......",
            ".....xBBBBAxBBBBx..... .......xABxABBBBx..... .....xABBBxABBBBx.....",
            ".....xAAAAx.xAAAx..... .......xAAxAAAAAx..... .....xAAAx.xAAAx......",
        },
    },
    { // Konrad
        {0x582733, 0x953d3a, 0xdc5f42, 0x795133, 0xedba59, 0xbe8060, 0xf4c69a, 0xf9e6aa},
        {
            "......x..x..x......... .......x...x.......... ......x..x..x.........",
            ".....xBxBBxxBx........ ......xBxxBBx......... .....xBxBBxxBx........",
            ".....xBBBBBBBx........ ......xBBBBBx......... .....xBBBBBBBx........",
            ".....xAAAABBx......... ......xAAABBBx........ .....xAAABBBx.........",
            ".....xAAsssAAx........ ......xAAAsSSx........ .....xAAAAAAx.........",
            "....xxASxSSxAx........ .....xxAAAsxSx........ ....xxAAAAAAAx........",
            "....xAAsSSSSx......... .....xAAAAsSSSx....... ....xAAAABAAAx........",
            "....xmdxsssxx......... .....xmdAAsssxx....... ....xmdxAAAxmx........",
            "...xhhhmBBmmhx...x.... ....xhhmdmmhhx..x..... ...xhhhmmmmmhhx...x...",
            "...xhmmdmBmmmhx.xwx... ....xhhmdmBhhx.xwx.... ...xhmmmmmmmhmx.xwx...",
            "..xdhhdmBmmmBdx.xwx... ....xhmmdmBBhx.xwx.... ..xhhmmmmmmmhmx.xwx...",
            "..xdssdmBmmBBmsxxwx... ...xmhmdmBBmsx.xwx.... ..xhhmmmmmmmdmx.xwx...",
            "..xdssxdBBBBBssBBAx... ...xmmdmBBxxssBBAx.... ..xhmmmmmmmmdmx.......",
            "..xdmmxdmdmdmx.xsAx... ...xmmdmmmdx.sxAx..... ..xhmmmmmmmmdmx.......",
            "..xdmxdAAxdAAx..xx.... ...xmdmmAAAx..xx...... ..xmmmmmmmmdmdx..xx...",
            "..xdddxAAx.AAx........ ...xdddxxAAx.......... ..xmmmmmmmmdmdx.......",
            "...x.xAAAx.AAAx....... .....xAAAxxAAx........ ...xddmddmdddx........",
            ".....xxxxx.xxxx....... .....xxxx.xxxx........ .....xAAAx.AAAx.......",
        },
    },
    { // Dorothy Gale
        {0x203b64, 0x4384bf, 0x8bc5de, 0x753d35, 0xb7623e, 0xcb8c75, 0xf2c4a0, 0xfff5d8},
        {
            "........xxxxx......... ........xxxxx......... ........xxxxx.........",
            ".......xABBBAx........ .......xABBBAx........ .......xABBBAx........",
            "......xABBBBBAx....... ......xABBBBBAx....... ......xABBBBBAx.......",
            "......xBAAsAABx....... ......xABBAssAx....... ......xABAAABAx.......",
            ".....xBAsSSSSABx...... ......xABBSSSSx....... .....xBABABABABx......",
            ".....xABsxSSxABx...... .....xABBAsSxSx....... .....xABBABABABx......",
            ".....xAAsSSSSAAx...... .....xABBAssSSSx...... .....xABAAAABAAx......",
            "....xmBBAsssABBmx..... ....xmABBAAssx........ ....xmBBAAAABBmx......",
            ".....xAxwwwwwwxAx..... .....xAxwwwwwx........ .....xAxmwwwwmxAx.....",
            "......xwmhmmhmwx...... ......xwmhmmhmx....... ......xwmhmmhmwx......",
            ".....xwSmhmhhmSwx..... .....xwSmhmhhmx....... .....xwSmhmhhmSwx.....",
            ".....xsSxmdmhxsSx..... .....xsSxmdmmx........ .....xsSxmdmmxsSx.....",
            ".....xsxdhmhmdxsx..... .....xsxdhmhmdx....... .....xsxmdhhmdxsx.....",
            ".....x.xhmhmhmx.x..... ......xdhmhmhmx....... .....x.xhmhmhmx.x.....",
            "......xmhmhmhmhx...... .....xmhmhmhmhmx...... ......xmhmhmhmhx......",
            ".....xwwwSwwwSwwx..... .....xwwwSwwwSwwx..... .....xwwwSwwwSwwx.....",
            ".......xSSx.xSSx...... .......xSSx.xSSx...... .......xSSx.xSSx......",
            "......xhwwx.xwwhx..... .......xhwwx.xhwx..... ......xhwwx.xwwhx.....",
        },
    },
    { // Captain Nemo
        {0x213a51, 0x28556b, 0x467b82, 0x674337, 0xedb85b, 0x985c43, 0xd9916a, 0xf2e4b4},
        {
            "......xxxxxxxx........ .....xxxxxxx.......... ......xxxxxxxx........",
            ".....xwwwwwBwwx....... ....xwwwwwBwwx........ .....xwwwwwwwwx.......",
            ".....xdmmmmBmmdx...... ....xdmmmmBmmdx....... .....xdmmmmmmmdx......",
            "......xdddddddx....... .....xddddddddx....... ......xdddddddx.......",
            "......xAssSSssx....... .....xAAssSSx......... ......xAAAAAAAx.......",
            "......xAsxSSxAx....... .....xAAssxSx......... ......xAAAsAAAx.......",
            "......xAAsSsAAx....... .....xAAsssSSx........ ......xAAAAAAAx.......",
            "......xAAABAAAx....... .....xAAAAsssAx....... ......xAAAAAAAx.......",
            ".....xwBxdAAdxBwx..... ....xwBxAAAAxx........ .....xwBxdddBxBwx.....",
            "....xBmmxBmmdxmmBx.... ...xBmmxBmmdx......... ....xBmmhmmmhmmBx.....",
            "....xhdmxmBBmxdmhx.... ...xhdmxmBBmx..xx..... ....xhdmmmhmmdmhx.....",
            "....xdmmxBmBmxdmmx.... ...xdmmxBmBmxxxBBx.... ....xdmmmhmmmdmmx.....",
            "....xBBmxmmBmxxBBx.... ...xBBmxmmBxsBBBBx.... ....xBBmhhhhmmBBx.....",
            "....xsSsxdBBdxsSsx.... ...xsSsxdBBdsxBxx..... ....xsSsmmmmmxsSsx....",
            ".....xx.dmddmd.xx..... ....xx.dmddmx......... .....xx.dmddmd.xx.....",
            "......xdddxxdddx...... .....xddddddx......... ......xdddxxdddx......",
            "......xdddxxdddx...... .....xddddddx......... ......xdddxxdddx......",
            ".....xxxxxx.xxxxx..... ....xxxxxx.xxxx....... .....xxxxxx.xxxxx.....",
        },
    },
    { // Sherlock Holmes
        {0x4d4037, 0x82664e, 0xb49266, 0x554651, 0xaa7751, 0xbd8c75, 0xe8b796, 0xf4e9c9},
        {
            ".......xxx............ ........xxx........... .........xxx..........",
            ".....xxhmmxx.......... ......xxhmmxx......... .......xxhmmxx........",
            "....xhmhmhmmx......... .....xhmhmhmmx........ ......xhmhmhmmx.......",
            "...xmdmhmhmdmx........ ....xmdmhmhmdmx....... .....xmdmhmhmdmx......",
            "..xmmddddddmmmx....... ...xmmddddmmmmmmx..... ....xmmddddddmmmx.....",
            "...xdBssSSsBdx........ ....xdBBssSSx......... .....xdBBBBBBddx......",
            "....xBsxSSxBx......... .....xBBsssxx......... ......xBBBBBBBx.......",
            "....xAssSSssx......... .....xABsssSSSx....... ......xABBBBBBx.......",
            ".....xsssSsx.......... ......xAssssx......... .......xABBBBx........",
            "....xdhmwwmhx......... .....xdhmwsx.......... ......xdhhmmmhx.......",
            "...xhmhmAAmhmx........ ....xhmhmmAAx..xxx.... .....xhmhmhmhmhx......",
            "..xmdmhmhAmhmdx..xxx.. ...xmdmhmhAmx.xhwwx... ....xmdmhmhmhmmdx.....",
            ".xmdmhmhmAhmhmdxxhwwx. ..xmdmhmhmAmx.xmwxx... ...xmdmhmhmhmhmmdx....",
            ".xdddmdmddmdmddxxmwxx. ..xdddmdmddmx..xBx.... ...xdddmdmddmdmddx....",
            "...xSsxmdhmdxxSsBBx... ....xSsxmdhmxxsSBx.... .....xSsxmdhmdxsSx....",
            "....xx.hmhmhxx..xx.... .....xx.hmhmdx.xx..... ......xx.hmhmhx.xx....",
            "......xAAxxAAx........ .......xAAAAx......... ........xAAxxAAx......",
            ".....xdddxxdddx....... ......xdddxxdddx...... .......xdddxxdddx.....",
        },
    },
    { // Robot Maria
        {0x504349, 0x94794d, 0xcca96a, 0x8b6745, 0xe6bb70, 0x87786a, 0xe9c796, 0xfff4d3},
        {
            "........xxxxx......... ........xxxxx......... ........xxxxx.........",
            ".......xdhwhmdx....... .......xdhwhmdx....... .......xdhwhmdx.......",
            "......xdhwhhmmdx...... ......xdhwhhmmdx...... ......xdhwhhmmdx......",
            "......xmmBBBBmmx...... ......xmmBBBBmmx...... ......xmmBBBBmmx......",
            ".....xBhmSSSSmhBx..... .....xBhmmSSSmBx...... .....xBhmmhmhmhBx.....",
            ".....xBhmxwwxmhBx..... .....xBhmmdwwxBx...... .....xBhmdmmmdhBx.....",
            "......xBhsSSshBx...... ......xBhmssSSx....... ......xBhmmmmdBx......",
            ".......xShmmhSx....... .......xShmmsx........ .......xShmmdSx.......",
            ".......xdBwwBdx....... .......xdBwwBx........ .......xBBhhBBx.......",
            ".....xBwhmdmdhwBx..... ......xwhmmdhwBx...... .....xBwhmdmdhwBx.....",
            "....xwhmhmwwmhmhwx.... .....xwhmhwmmdhx...... ....xwhmhmddmhmhwx....",
            "....xmmxddBBddxmmx.... .....xmmxBBmdhmx...... ....xmmxdhwwhdxmmx....",
            "....xhBxmhwwhmxBhx.... .....xhBxhmddhx....... ....xhBxmhBBhmxBhx....",
            "....xmhx.BhhB.xhmx.... .....xmhx.BhhBx....... ....xmhx.BwwB.xhmx....",
            ".....xBxhmddmhxBx..... ......xBxhmddmx....... .....xBxhmddmhxBx.....",
            ".......xBhxxhBx....... .......xBhxxhBx....... .......xBhxxhBx.......",
            ".......xhmxxmhx....... .......xhmxxmhx....... .......xhmxxmhx.......",
            "......xhhBx.xBhhx..... .......xhBBx.xBBx..... ......xhhBx.xBhhx.....",
        },
    },
    { // Count Orlok
        {0x27283a, 0x453e54, 0x716884, 0x5b4c49, 0x8f8078, 0x92a49b, 0xccdbbb, 0xf1dec1},
        {
            ".........xxxx......... ..........xxxx........ .........xxxx.........",
            "........xsSSSx........ .........xsSSSx....... ........xsSSSx........",
            ".......xsSSSSSx....... ........xsSSSSSx...... .......xsSSSSSx.......",
            ".....x.xsSSSSsx.x..... ......x.xsSSSSsx...... .....x.xsSSSSsx.x.....",
            ".....xsxsSSSSsxsx..... ......xsxsSSSSsx...... .....xsxsSSSSsxsx.....",
            ".....xsSxddxdxSsx..... ......xsSxssxdx....... .....xsSssssssSsx.....",
            "......xSswsswsSx...... .......xSsSswSSx...... ......xSssssssSx......",
            ".......xssSSssx....... ........xsssSSSSx..... .......xssssssx.......",
            ".....x.xSwxxwSx.x..... ......x.xSsswwx....... .....x.xssssssx.x.....",
            ".....xdx.swSw.xdx..... ......xdx.ssSx........ .....xdx.ssss.xdx.....",
            ".....xmdhxmmdhmdx..... ......xmdhxmmdx....... .....xmdhxmmxhmdx.....",
            "....xmdmhmmhdmhmdx.... .....xmdmhmmhmdx...... ....xmdmhmmhdmhmdx....",
            "....xmddmmdBmmddmx.... .....xmddmmdBmmx...... ....xmddmmdhmmddmx....",
            "....xsSxmmmdmmxSsx.... .....xsSxmmmdmmx...... ....xsSxmmmdmmxSsx....",
            "....sxsxmmmBmmxsxs.... .....sxsxmmmBmmx...... ....sxsxmmmdmmxsxs....",
            ".......xmmmdmmx....... ........xmmmdmmx...... .......xmmmdmmx.......",
            "......xmdmdddmdx...... .......xmdmdddmdx..... ......xmdmdddmdx......",
            "......xdddxxdddx...... .......xdddxxdddx..... ......xdddxxdddx......",
        },
    },
    { // Bea Bell
        {0x79634d, 0xd7b76c, 0xf8df94, 0x38494a, 0x708680, 0xc3804a, 0xecbc78, 0xfcf0c7},
        {
            "......xxxxxx.......... .......xxxxxx......... ........xxxxxx........",
            ".....xmhhhmmdx........ ......xmhhhmmdx....... .......xmhhhmmdx......",
            "....xmhwwwwhmx........ .....xmhwwwwhmx....... ......xmhwwwwhmx......",
            "..xmmhhwwwwhhmmx...... ...xmmhhwwwwhhmmx..... ....xmmhhwwwwhhmmx....",
            ".xmmmmmmhhmmmmmmx..... ..xmmmmmmhhmmmmmmx.... ...xmmmmmmhhmmmmmmx...",
            "...xBABBABBABAx....... ....xBABBABBABAx...... .....xBABBABBABAx.....",
            "...xABsBsBsBBAx....... ....xABsBsBsBBAx...... .....xABhBhBmBBAx.....",
            "...xBABBABsABAx....... ....xBABBABsABAx...... .....xBAhBAhBABAx.....",
            "...xABABsBABBAx....... ....xABABsBABBAx...... .....xABhBhBABBAx.....",
            "....xmBABAABmx........ .....xmBABAABmx....... ......xmBABAABmx......",
            "...xhwhhmmhhwhx....... ....xhwhhmmhmx........ .....xhwhhhhhhwhx.....",
            "..xhwmhhmhmhmwhx...... ...xhwmhhmhmhmx....... ....xhwmhhmmhhmwhx....",
            "..xsSxmhmdmhxsSx..B... ...xsSxmhmdmhx..B..... ....xsSxmhmmmhxsSx....",
            "..xsSxhhmdhhxsSx.Bx... ...xsSxhhmdhhx.Bx..... ....xsSxhhmmhhxsSx....",
            "...xx.dmmmmmd.xBBBx... ....xx.dmmmmmxBBBx.... .....xx.dmmmmmd.xx....",
            ".....xmhxxxhmxxABBAx.. ......xmhxxhmxABBAx... .......xmhxxxhmx......",
            ".....xmmx.xmmxxAmmAx.. ......xmmx.mmxAmmAx... .......xmmx.xmmx......",
            "....xdddxx.ddddx.xx... .....xdddxxdddx.xx.... ......xdddxxdddx......",
        },
    },
    { // Rosa Vale
        {0x263f48, 0x42616b, 0x66848a, 0x9c392e, 0xe9603d, 0x8e543d, 0xcc8664, 0xffd874},
        {
            ".........xxx.......... .........xxx.......... .........xxx..........",
            ".......xxBABxx........ .......xxBABxx........ .......xxBABxx........",
            "......xABBBBBAx....... ......xABBBBBAx....... ......xABBBBBAx.......",
            ".....xABBwBwBBAx...... .....xABBBBwBBAx...... .....xABBBBwBBAx......",
            ".....xABBBwwBBAx...... .....xABBBBwwBAx...... .....xABBABABBAx......",
            "....xBBBBBwwBBBBx..... ....xBBBBBwwBBBBBx.... ....xBBBBBBBwBBBx.....",
            "...xAAAAAAAAAAAAAx.... ...xAAAAAAAAAAAAAAx... ...xAAAAAAAAAAAAAx....",
            ".....xAAsssSSAAx...... .....xAAsssSSAx....... .....xAAAdddAAAx......",
            ".....xAAsxSSxAAx...... .....xAAsssxSSx....... .....xAAdddddAAx......",
            "......xAssSSsAx....... ......xAAsssSSx....... ......xAdddddAx.......",
            "......xdmBssBmdx...... ......xdmBssBmdx...... ......xdmmwwmmdx......",
            ".....xhmwmddmwmhx..... .....xhmwmddmwxxwwx... .....xhmwmddmwmhx.....",
            "....xdmwwmddmwwmdx.... ....xdmwwmddmwxdhhx... ....xdmwwmddmwwmdx....",
            "....xwwxmmmmmmxwwx.... ....xwwxmmmmmmxdhhx... ....xwwxwwwwwwxwwx....",
            "....xdSxwwwwwwxSdx.... ....xdSxwwwwwwxdhhx... ....xdSxmmmmmmxSdx....",
            ".....xx.mmddmm.xx..... .....xx.mmddmmx.hhx... .....xx.mmddmm.xx.....",
            ".......xwwx.xwwx...... .......xwwx.xwwx...... .......xwwx.xwwx......",
            "......xdddxx.ddddx.... ......xdddxxdddx...... ......xdddxxdddx......",
        },
    },
};
static_assert(std::size(sprites) + 1 == CHARACTER_COUNT);
}

SDL_Surface *makeCharacterSurface(int character, int face)
{
    if (!validCharacter(character) || character == 0 || face < 0 || face >= 8)
        return nullptr;
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, WIDTH, WIDTH, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surface)
        return nullptr;
    SDL_FillRect(surface, nullptr, 0);

    const Sprite &sprite = sprites[character - 1];
    std::array<Uint32, 128> palette{};
    palette['x'] = SDL_MapRGB(surface->format, 23, 26, 37);
    for (size_t i = 0; i < sprite.rgb.size(); ++i)
    {
        Uint32 rgb = sprite.rgb[i];
        palette[static_cast<size_t>(INKS[i])] = SDL_MapRGB(surface->format, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
    }

    // Front and back three-quarter views turn the cheek in profile and lead with the shoulder.
    bool diagonal = face % 2 == 1;
    View pose = views[face];
    int cheekStart = WIDTH / 2 + (pose == Back ? 1 : -2);
    for (int y = 0; y < HEIGHT; ++y)
    {
        auto *row = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(surface->pixels) +
                                              (y + (WIDTH - HEIGHT) / 2) * surface->pitch);
        for (int x = 0; x < WIDTH; ++x)
        {
            bool cheek = diagonal && y < 9 && x >= cheekStart;
            char ink = sprite.rows[y][(cheek ? Profile : pose) * (WIDTH + 1) + x];
            int column = x + (diagonal && y < 13 ? 1 : 0);
            if (ink != '.' && column < WIDTH)
                row[face >= 5 ? WIDTH - 1 - column : column] = palette[static_cast<size_t>(ink)];
        }
    }
    return surface;
}
