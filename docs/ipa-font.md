# IPA font

<!-- spell:ignore bdfconv unifont -->

`main/font_ipa.c` is a 16-pixel GNU Unifont subset generated with U8g2 bdfconv.
It includes ASCII, Latin and IPA letters, spacing modifiers, combining marks,
phonetic extensions, Greek theta, and the Cyrillic characters currently present
in the dictionary IPA data. Those Cyrillic characters are preserved as supplied;
rendering them does not validate the transcription.

Source: [U8g2 Unifont BDF](https://github.com/olikraus/u8g2/blob/8d8be1800732fecaa37c0dd02774396ae18c4ec8/tools/font/bdf/unifont.bdf).
The source copyright notice is preserved in [ipa-font.LICENSE](ipa-font.LICENSE):
SIL Open Font License 1.1 and GPLv2+ with the GNU Font Embedding Exception.

Build `tools/font/bdfconv` from that U8g2 checkout, then generate with:

```sh
bdfconv -f 1 \
  -m '32-126,160-879,952,1108,1241,7424-7615,7680-7935,8304-8351,42752-42783,43824-43887' \
  -n digital_dict_font_ipa -o font_ipa.c tools/font/bdf/unifont.bdf
```

Add `#include "u8g2.h"` before the generated declaration. Adjacent generated
string literals may be joined onto fewer lines; keep the bitmap data inside
`clang-format off` / `clang-format on` comments.

To obtain the `bdfconv` CLI on macOS, clone U8g2 and build it:

```sh
git clone https://github.com/olikraus/u8g2.git
cd u8g2
git checkout 8d8be1800732fecaa37c0dd02774396ae18c4ec8
make -C tools/font/bdfconv CC=clang
export PATH="$PWD/tools/font/bdfconv:$PATH"
```

Run the font-generation command above from this U8g2 directory. If `make` or
`clang` is missing, install Apple's command-line tools with `xcode-select --install`.
