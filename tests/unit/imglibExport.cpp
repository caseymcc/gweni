/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  imglib's export macros are empty as gweni's sources see them, through
 *  <imglib/image.h>: IMGLIB_EXPORT and IMGLIB_NO_EXPORT stringize to "".
 *  imglib is only ever objects inside the static gweni archive, so there is
 *  no DLL boundary for them to mark. A generate_export_header() header made
 *  IMGLIB_EXPORT __declspec(dllimport) on MSVC (C2491 on image.h's template,
 *  C4273 and dllexported imglib functions elsewhere) and
 *  visibility("default") here, issue #935; the checked-in
 *  deps/imglib/include/imglib_export.h is installed as it is, so an installed
 *  package's consumer sees the same.
 */
#include <imglib/image.h>

#include <doctest/doctest.h>

#include <string>

#define GWENI_IMGLIB_STRINGIZE2(x) #x
#define GWENI_IMGLIB_STRINGIZE(x) GWENI_IMGLIB_STRINGIZE2(x)

TEST_CASE("imglib export macros are empty for gweni's sources")
{
    CHECK(std::string(GWENI_IMGLIB_STRINGIZE(IMGLIB_EXPORT)) == "");
    CHECK(std::string(GWENI_IMGLIB_STRINGIZE(IMGLIB_NO_EXPORT)) == "");
}
