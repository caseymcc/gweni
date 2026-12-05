#
#  Gweni
#  Copyright (c) 2010 Facepunch Studios
#  MIT License, see LICENSE
#
#  The lazy faces live outside resources/: web/page.cmake preloads that whole
#  directory. They are the CJK face and the symbol faces a terminal's output
#  needs (Claude Code's ⏺ ⎿ ⏵ ⏸ ⧉ ✅ and the like), which no face in
#  resources/ has: Noto Sans Symbols 2, Noto Sans Symbols, Noto Sans Math and
#  Noto Emoji (monochrome), all OFL 1.1, from one google/fonts revision. A
#  configure writes only to its own build tree. Native runtime copies and the
#  web's separate lazy package take this directory as input.
#
include(${CMAKE_CURRENT_LIST_DIR}/fetchPinnedFile.cmake)

set(GWENI_LAZY_RESOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/resources-lazy")
set(GWENI_CJK_FONT_NAME DroidSansFallbackFull)
set(GWENI_CJK_FONT_SHA256 2392015530438bafc48edfc4aee6d9de2387f627a6134d8ab3dfcc99d21c8240)
set(GWENI_CJK_FONT_URL
    "https://raw.githubusercontent.com/aosp-mirror/platform_frameworks_base/82454e029f05bf1795ac8704fb828ce9ed76767a/data/fonts/${GWENI_CJK_FONT_NAME}.ttf")
set(GWENI_CJK_FONT_FILE "" CACHE FILEPATH
    "Existing Droid Sans Fallback Full file for offline configuration (SHA-256 verified)")

file(MAKE_DIRECTORY "${GWENI_LAZY_RESOURCE_DIR}")
set(cjk_destination "${GWENI_LAZY_RESOURCE_DIR}/${GWENI_CJK_FONT_NAME}.ttf")
if(GWENI_CJK_FONT_FILE)
    if(NOT EXISTS "${GWENI_CJK_FONT_FILE}")
        message(FATAL_ERROR "GWENI_CJK_FONT_FILE does not exist: ${GWENI_CJK_FONT_FILE}")
    endif()
    # Existing files are verified before reuse, without a network request.
    gweni_fetch_pinned_file("${GWENI_CJK_FONT_FILE}" "${GWENI_CJK_FONT_URL}" "${GWENI_CJK_FONT_SHA256}")
    configure_file("${GWENI_CJK_FONT_FILE}" "${cjk_destination}" COPYONLY)
else()
    gweni_fetch_pinned_file("${cjk_destination}" "${GWENI_CJK_FONT_URL}" "${GWENI_CJK_FONT_SHA256}")
endif()
foreach(suffix LICENSE.txt ranges.json)
    configure_file(
        "${GWENI_SOURCE_DIR}/resources-lazy/${GWENI_CJK_FONT_NAME}-${suffix}"
        "${GWENI_LAZY_RESOURCE_DIR}/${GWENI_CJK_FONT_NAME}-${suffix}" COPYONLY)
endforeach()

# The symbol faces: <name> <path under google/fonts' ofl/> <SHA-256>, each
# with its license (the directory's OFL.txt) and range manifest checked in
# beside the CJK face's. A variable face is kept under a name of its own.
set(GWENI_SYMBOL_FONTS_REVISION 4662aa00aa3cbe69de11428b65ead922c2ab9683)
set(GWENI_SYMBOL_FONTS
    "NotoSansSymbols2-Regular|notosanssymbols2/NotoSansSymbols2-Regular.ttf|7d5fb73b7ca67a6798101741f5d280a3d016a56a197afcd4199dbb57b4b82a21"
    "NotoSansSymbols-Regular|notosanssymbols/NotoSansSymbols%5Bwght%5D.ttf|f7e7e04b4a24b6c78893d50cbfd2b2f6cae49617ab047bfef668d252adb128f7"
    "NotoSansMath-Regular|notosansmath/NotoSansMath-Regular.ttf|3f495fe933c06786e4d5f6d86b8ee70b6753a68ee3b9d87528726de0f6e2c47d"
    "NotoEmoji-Regular|notoemoji/NotoEmoji%5Bwght%5D.ttf|de6c18832938afc99caf132b39d6a30a19bac7f2e812e28db2535b4608d27551")
set(GWENI_LAZY_FONT_DIR "" CACHE PATH
    "A directory holding the symbol faces (<name>.ttf, SHA-256 verified) for offline configuration")

set(GWENI_LAZY_FONT_NAMES ${GWENI_CJK_FONT_NAME})
foreach(entry IN LISTS GWENI_SYMBOL_FONTS)
    string(REPLACE "|" ";" fields "${entry}")
    list(GET fields 0 name)
    list(GET fields 1 path)
    list(GET fields 2 sha256)
    set(destination "${GWENI_LAZY_RESOURCE_DIR}/${name}.ttf")
    set(url "https://github.com/google/fonts/raw/${GWENI_SYMBOL_FONTS_REVISION}/ofl/${path}")
    if(GWENI_LAZY_FONT_DIR AND EXISTS "${GWENI_LAZY_FONT_DIR}/${name}.ttf")
        gweni_fetch_pinned_file("${GWENI_LAZY_FONT_DIR}/${name}.ttf" "${url}" "${sha256}")
        configure_file("${GWENI_LAZY_FONT_DIR}/${name}.ttf" "${destination}" COPYONLY)
    else()
        gweni_fetch_pinned_file("${destination}" "${url}" "${sha256}")
    endif()
    foreach(suffix LICENSE.txt ranges.json)
        configure_file(
            "${GWENI_SOURCE_DIR}/resources-lazy/${name}-${suffix}"
            "${GWENI_LAZY_RESOURCE_DIR}/${name}-${suffix}" COPYONLY)
    endforeach()
    list(APPEND GWENI_LAZY_FONT_NAMES ${name})
endforeach()
