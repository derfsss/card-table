# Third-party notices

Card Table is distributed under the BSD 3-Clause License (see `LICENSE`). It
uses, or contains, the following third-party software, each under its own
licence.

- **tabletop-kit** (the `kit/` submodule): BSD 3-Clause License, same
  author. <https://github.com/derfsss/tabletop-kit>
- **SDL 3** (Simple DirectMedia Layer): zlib License.
  <https://www.libsdl.org/> · <https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt>
  On Windows and Linux the program links SDL dynamically; on AmigaOS 4 it is
  linked statically.
- **DejaVu Sans** and **DejaVu Sans Bold** fonts: Bitstream Vera licence,
  with the DejaVu changes in the public domain. Glyphs from these fonts are
  rendered into the font atlases (`font*.qoi`, from tabletop-kit) and into
  the card faces (`card_*.qoi`, made by `tools/art/make_cards.py`) in
  `assets/`. See `kit/assets/FONT-LICENSE.txt` (copied into the built
  `assets` folder) and
  <https://dejavu-fonts.github.io/License.html>.

## Windows builds

A Windows build made with MSYS2 (UCRT64) is dynamically linked with these
runtime libraries, unmodified. Any package that ships them must include
these notices:

| File | Project | Licence |
|---|---|---|
| `libgcc_s_seh-1.dll`, `libstdc++-6.dll` | GCC runtime libraries | GPL-3.0 with the GCC Runtime Library Exception |
| `libwinpthread-1.dll` | mingw-w64 winpthreads | MIT and BSD-style licences |
| `libiconv-2.dll` | GNU libiconv | LGPL-2.1-or-later |

Their source code is available from their projects
(<https://gcc.gnu.org/>, <https://www.mingw-w64.org/>,
<https://www.gnu.org/software/libiconv/>) and from MSYS2
(<https://packages.msys2.org/>). Because `libiconv-2.dll` is a separate,
dynamically linked library, it may be replaced with a compatible build.
