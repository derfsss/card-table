# Third-party notices

Card Table is distributed under the BSD 3-Clause License (see `LICENSE`). It
uses, or contains, the following third-party software, each under its own
licence.

- **tabletop-kit** (the `kit/` submodule): BSD 3-Clause License, same
  author. <https://github.com/derfsss/tabletop-kit>
- **SDL 3** (Simple DirectMedia Layer): zlib License.
  <https://www.libsdl.org/> · <https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt>
  On Windows it is built from the SDL 3.4.20 release source and linked into
  the program, without the system iconv; on Linux the system's SDL is used;
  on AmigaOS 4 it is linked statically.
- **DejaVu Sans** and **DejaVu Sans Bold** fonts: Bitstream Vera licence,
  with the DejaVu changes in the public domain. Glyphs from these fonts are
  rendered into the font atlases (`font*.qoi`, from tabletop-kit) and into
  the card faces (`card_*.qoi`, made by `tools/art/make_cards.py`) in
  `assets/`. See `kit/assets/FONT-LICENSE.txt` (copied into the built
  `assets` folder) and
  <https://dejavu-fonts.github.io/License.html>.
- **Colorful Poker Card Back** by jeffshee
  (<https://opengameart.org/users/jeffshee>): the six ornate card backs,
  `assets/card_back_ornate_*.qoi`, resized and given the cards' rounded
  corners from the originals in `tools/art/backs/`. CC BY 3.0,
  <https://creativecommons.org/licenses/by/3.0/>; from
  <https://opengameart.org/content/colorful-poker-card-back>.

## Windows builds

`CardTable.exe` is linked statically with these parts of the MSYS2 (UCRT64)
toolchain, unmodified:

| Part | Project | Licence |
|---|---|---|
| libgcc, libstdc++ | GCC runtime libraries | GPL-3.0 with the GCC Runtime Library Exception |
| winpthreads | mingw-w64 | MIT and BSD-style licences |

The GCC Runtime Library Exception allows this without applying the GPL to
Card Table. The winpthreads licences ask that their copyright notices
accompany binary copies; they are at
<https://github.com/mingw-w64/mingw-w64/blob/master/mingw-w64-libraries/winpthreads/COPYING>.
No LGPL library (such as libiconv) is linked in.
