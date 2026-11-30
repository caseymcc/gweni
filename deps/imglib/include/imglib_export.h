#ifndef IMGLIB_EXPORT_H
#define IMGLIB_EXPORT_H

// imglib is only ever built as objects inside the static gweni archive (its
// OBJECT library in deps/, linked into gweni through $<BUILD_INTERFACE:...>),
// so there is no DLL or shared-object boundary for these to mark: they are
// empty for imglib's own sources, gweni's and an installed package's
// consumer alike, with nothing to define. This file replaces the one
// generate_export_header() made, which resolved IMGLIB_EXPORT to
// __declspec(dllimport) on MSVC (C2491 on image.h's template, C4273 and
// dllexported imglib functions elsewhere) and visibility("default") on GCC
// and clang (gweni issue #935). It is installed as it is, beside imglib/.
#define IMGLIB_EXPORT
#define IMGLIB_NO_EXPORT

#endif // IMGLIB_EXPORT_H
