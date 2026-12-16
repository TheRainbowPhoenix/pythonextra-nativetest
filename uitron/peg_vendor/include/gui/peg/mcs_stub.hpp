#pragma once
#include <gui/peg/peg.hpp>

namespace MCS {
constexpr unsigned MaxFolders = 4;
constexpr unsigned MaxFiles = 12;
constexpr unsigned MaxText = 1024;

struct File {
    unsigned folder;
    unsigned type;
    TCHAR name[9];
    TCHAR parameter[65];
    TCHAR text[MaxText + 1];
};

unsigned FolderCount();
const TCHAR *FolderName(unsigned index);
unsigned FileCount(unsigned folder);
File *Find(unsigned folder, unsigned index);
File *Create(unsigned folder, const TCHAR *name, unsigned type);
bool AddFolder(const TCHAR *name);
void Copy(TCHAR *dest, const TCHAR *source, unsigned capacity);
} // namespace MCS
