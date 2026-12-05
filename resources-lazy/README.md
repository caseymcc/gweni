Droid Sans Fallback Full is downloaded at configure time by
`cmake/LazyFont.cmake` into `<build-tree>/resources-lazy/`, outside the
`resources/` directory preloaded by the web pages. The font is unmodified;
its binary is not checked in. Configuration also copies its license and
range manifest beside it. Library-only builds do not fetch example resources.

Source: AOSP `platform/frameworks/base`, revision
`82454e029f05bf1795ac8704fb828ce9ed76767a`, file
`data/fonts/DroidSansFallbackFull.ttf` (4,033,576 bytes).
The download uses the AOSP GitHub mirror. SHA-256:
`2392015530438bafc48edfc4aee6d9de2387f627a6134d8ab3dfcc99d21c8240`.
`DroidSansFallbackFull-LICENSE.txt` is the same revision's `data/fonts/NOTICE`,
including the upstream attribution and Apache 2.0 license.

An existing font with that hash is reused without a network request. For
offline configuration, pass
`-DGWENI_CJK_FONT_FILE=/absolute/path/to/DroidSansFallbackFull.ttf` to
`generate.sh`; that file is verified against the same hash before copying.
A corrupt cached download fails configuration with the path and both hashes.

Regenerate the declared coverage with Python's standard library:

```sh
tools/gen_font_ranges.py build_linux_x64_debug/resources-lazy/DroidSansFallbackFull.ttf \
    --out resources-lazy/DroidSansFallbackFull-ranges.json
```

Add `--check` to check the manifest without rewriting it. The generator reads
the font's Unicode cmap, excludes glyph 0 and non-scalar codepoints, merges
contiguous coverage, and emits CSS `unicode-range` syntax. It needs neither
fonttools nor a system font. `tests/fontRanges.py` independently checks its
coverage against FreeType, checks the manifest's exact bytes, and requires
the default and mono chains in `resources/DefaultSkin.json` to declare that
same `unicodeRange`.

Native examples, the bench and unit tests mirror the build-tree directory
beside their executable. The default and mono glyph fallback chains declare
the face's ranges and file there. A first miss within those ranges reads its
bytes once per renderer; captures read all chain bytes before laying out text.
Ordinary `--resources` overrides leave this separate directory beside the
executable.

On the web the directory is the lazy package: copied beside each page, never
in its preloaded `.data`. A page fetches the face (`resources-lazy/<file>`,
relative to the page) only once a text run that misses a codepoint of its
ranges is shown, and only once per session. Until the face arrives those
glyphs draw as missing glyphs; its arrival lays the text out again. A failed
fetch is one stderr line and is not retried. A capture (`--headless`) and
`gweni_unittests.html` fetch it in `pre.js` before `main`.

## The symbol faces

`cmake/LazyFont.cmake` downloads four more faces the same way, from
google/fonts revision `4662aa00aa3cbe69de11428b65ead922c2ab9683`, each
unmodified and under the SIL Open Font License 1.1 (its directory's
`OFL.txt`, checked in as `<face>-LICENSE.txt` with a line naming the source):

| face | file in google/fonts | SHA-256 |
|---|---|---|
| `NotoSansSymbols2-Regular.ttf` | `ofl/notosanssymbols2/NotoSansSymbols2-Regular.ttf` | `7d5fb73b7ca67a6798101741f5d280a3d016a56a197afcd4199dbb57b4b82a21` |
| `NotoSansSymbols-Regular.ttf` | `ofl/notosanssymbols/NotoSansSymbols[wght].ttf` | `f7e7e04b4a24b6c78893d50cbfd2b2f6cae49617ab047bfef668d252adb128f7` |
| `NotoSansMath-Regular.ttf` | `ofl/notosansmath/NotoSansMath-Regular.ttf` | `3f495fe933c06786e4d5f6d86b8ee70b6753a68ee3b9d87528726de0f6e2c47d` |
| `NotoEmoji-Regular.ttf` | `ofl/notoemoji/NotoEmoji[wght].ttf` | `de6c18832938afc99caf132b39d6a30a19bac7f2e812e28db2535b4608d27551` |

They follow the CJK face in the default and mono chains and hold the symbols
a terminal's output shows that no face in `resources/` has (Claude Code's ⏺ ⎿
⏵ ⏸ ⧉ ✅). For an offline configure, put the four files under those names in a
directory and pass `-DGWENI_LAZY_FONT_DIR=<dir>`; each is checked against its
hash. Their manifests are regenerated as the CJK face's is:

```sh
tools/gen_font_ranges.py build_linux_x64_debug/resources-lazy/NotoEmoji-Regular.ttf \
    --out resources-lazy/NotoEmoji-Regular-ranges.json
```
