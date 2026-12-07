#pragma once

#include "structure.h"
#include "strclass.h"

#include <string>
#include <string_view>

#ifdef _WIN32

#include <windows.h>

#else

#define ULONGLONG unsigned long long

typedef union _ULARGE_INTEGER {
  struct {
    DWORD LowPart;
    DWORD HighPart;
  } DUMMYSTRUCTNAME;
  struct {
    DWORD LowPart;
    DWORD HighPart;
  } u;
  ULONGLONG QuadPart;
} ULARGE_INTEGER;

typedef struct _FILETIME {
  DWORD dwLowDateTime;
  DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;

#endif // _WIN32

//hash
int makeFileHash(LPCSTR filepath, LPCSTR oBuf);
//convertTime 
time_t GetNowUnixtime(void);
time_t GetUnixtimeFromFiletime(FILETIME & filetime);
time_t GetFileUnixtime(CSTR str);
//files
CSTR GetRandomFileOnDir(CSTR path, char fOnlyName);
bool CheckStringHead(CSTR* bigS, CSTR* head);
bool GetStringBodyStr(CSTR* str, CSTR head, CSTR* oBuf);
bool GetStringBodyInt(CSTR* str, CSTR haed, int * oBuf);
bool GetDifficultyFromToken(CSTR str, CSTR *oLeft, CSTR *oRight, CSTR tokenL, CSTR tokenR, int *oBuf);
bool GetDifficulty(CSTR *str, CSTR head, CSTR *oLeft, CSTR *oRight, int *pDifficulty);

bool IsBmsFile(CSTR str);
bool IsMediaFile(CSTR str);
bool IsSndFile(CSTR str);
bool IsAviFile(CSTR str);
bool IsLR2Folder(CSTR str);

bool IsFileExist(CSTR path);
int IsFileChanged(unsigned int oldUnixtime, CSTR filepath, int * oNewtime);

//parseutil
int DealWhiteSpace(CSTR * str);
int SplitCSV(CSTR csvStr, CSVbuf * oBuf, const char * splitter);
int Base62ToInt(char ch1, char ch2);
int Base36ToInt(char ch1, char ch2);
int Base36or62ToInt(char ch1, char ch2, bool is62);
int HEXcharToInt(char ch1, char ch2);
int RoundUp(double val);
CSTR AssignCRC32(CSTR str);
CSTR AutomationFactory();
int CountDigit(int num);
int GetDigitNum(int num, int pos);

int FindAltImage(CSTR filename, CSTR dir, CSTR * oBuf);
int FindAltSound(CSTR filename, CSTR dir, CSTR * oBuf);
int FindAltBga(CSTR filename, CSTR dir, CSTR * oBuf);
CSTR GetRandomFile(CSTR path, char fOnlyName);
CSTR GetRandomFileNoError(CSTR path, CSTR dir);

char* MD5str(char *iStr);

std::string utf2ansi(std::string_view in, unsigned int codepage);
std::string ansi2utf(std::string_view str, unsigned int codepage);
std::u32string utf8_to_utf32(std::string_view str);

#ifdef _WIN32
std::wstring utf2ws(std::string_view str);
std::string ws2utf(std::wstring_view wstr);
#endif
