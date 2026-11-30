#ifndef _gweni_filesystem_h_
#define _gweni_filesystem_h_

#include <string>
#include <stdio.h>

#if GWENI_USE_FILESYSTEM == GWENI_STD_FILESYSTEM

#include <filesystem>
namespace fs=std::filesystem;

namespace std
{
namespace filesystem
{
#elif GWENI_USE_FILESYSTEM == GWENI_EXPERIMENTAL_FILESYSTEM

#include <experimental/filesystem>
namespace fs=std::experimental::filesystem;

namespace std
{
namespace experimental
{
namespace filesystem
{
#else //GWENI_BOOST

#include <boost/filesystem.hpp>

namespace fs = boost::filesystem;

namespace boost
{
namespace filesystem
{
#endif

inline bool isValid(std::string &fileName)
{
    if(fileName.empty())
        return false;

    if(!exists(fileName))
        return false;

    return true;
}

#if GWENI_USE_FILESYSTEM == GWENI_STD_FILESYSTEM
}}
#elif GWENI_USE_FILESYSTEM == GWENI_EXPERIMENTAL_FILESYSTEM
}}}
#else //GWENI_BOOST
}}
#endif

namespace gweni
{

//! The bytes of \p fileName, read in binary to its end (so a CRLF file comes
//! back with its CRs and a file with no size, a FIFO, whole), or "" if it
//! cannot be opened.
inline std::string loadFileToString(const std::string &fileName)
{
    FILE *file=fopen(fileName.c_str(), "rb");
    std::string stringBuffer;

    if(!file)
        return stringBuffer;

    char chunk[4096];
    size_t read;

    while((read=fread(chunk, 1, sizeof(chunk), file)) > 0)
        stringBuffer.append(chunk, read);
    fclose(file);

    return stringBuffer;
}

}//namespace gweni

#endif//_gweni_filesystem_h_