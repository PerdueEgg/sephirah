#ifndef LINUX_WINDOWS_H
#define LINUX_WINDOWS_H
/* The few things of Windows that port/ asks for, made of Linux's own and SDL's (windows.c). Only what is used is here, and only as it is used. */
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef unsigned int DWORD, UINT;
typedef uint64_t DWORD64;
typedef int BOOL, LONG;
typedef unsigned short WORD;
typedef void *HANDLE;
#define APIENTRY
#define WINAPI
#define CALLBACK
#define MAX_PATH 1024
#define INVALID_HANDLE_VALUE ((HANDLE)-1)

/* memory */
enum { MEM_COMMIT = 0x1000, MEM_RESERVE = 0x2000, PAGE_READWRITE = 4, PAGE_EXECUTE_READWRITE = 0x40, FILE_MAP_ALL_ACCESS = 0xf001f, FILE_MAP_EXECUTE = 0x20 };
void start_again(char **words);          /* not of Windows: when a place in memory is taken */
int started_again(void);                  /* how often that was */
void *VirtualAlloc(void *at, size_t size, DWORD type, DWORD protect);
HANDLE CreateFileMappingA(HANDLE file, void *security, DWORD protect, DWORD high, DWORD low, const char *name);
void *MapViewOfFileEx(HANDLE memory, DWORD access, DWORD high, DWORD low, size_t size, void *at);
BOOL IsBadReadPtr(const void *p, size_t size);
typedef pthread_mutex_t CRITICAL_SECTION;
#define InitializeCriticalSection(c) pthread_mutex_init(c, 0)
#define EnterCriticalSection(c) pthread_mutex_lock(c)
#define LeaveCriticalSection(c) pthread_mutex_unlock(c)

/* sephirah.ini */
DWORD GetPrivateProfileStringA(const char *section, const char *key, const char *otherwise, char *to, DWORD size, const char *file);
UINT GetPrivateProfileIntA(const char *section, const char *key, int otherwise, const char *file);
BOOL WritePrivateProfileStringA(const char *section, const char *key, const char *value, const char *file);

/* files */
enum { INVALID_FILE_ATTRIBUTES = 0xffffffff, FILE_ATTRIBUTE_DIRECTORY = 0x10, MOVEFILE_REPLACE_EXISTING = 1, MOVEFILE_WRITE_THROUGH = 8, ERROR_FILE_NOT_FOUND = 2, ERROR_PATH_NOT_FOUND = 3 };
typedef struct { DWORD dwFileAttributes, nFileSizeHigh, nFileSizeLow; char cFileName[256]; } WIN32_FIND_DATAA;
HANDLE FindFirstFileA(const char *pattern, WIN32_FIND_DATAA *found);         /* only "folder/" followed by a star */
BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *found);
BOOL FindClose(HANDLE h);
DWORD GetFileAttributesA(const char *path);
BOOL MoveFileExA(const char *from, const char *to, DWORD flags);
BOOL DeleteFileA(const char *path);
BOOL CreateDirectoryA(const char *path, void *security);
DWORD GetLastError(void);

typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
void GetLocalTime(SYSTEMTIME *t);

/* the program */
typedef struct { DWORD cb; } STARTUPINFOA;
typedef struct { HANDLE process; } PROCESS_INFORMATION;
DWORD GetModuleFileNameA(HANDLE module, char *to, DWORD size);
HANDLE GetModuleHandleA(const char *name);
BOOL CreateProcessA(const char *name, char *line, void *a, void *b, BOOL c, DWORD d, void *e, const char *folder, STARTUPINFOA *how, PROCESS_INFORMATION *what);     /* takes this one's place */
void ExitProcess(UINT result) __attribute__((noreturn));

/* windows */
enum { MB_OK = 0, MB_ICONWARNING = 0x30, MB_ICONINFORMATION = 0x40, OFN_HIDEREADONLY = 4, OFN_NOCHANGEDIR = 8, OFN_FILEMUSTEXIST = 0x1000 };
int MessageBoxA(HANDLE window, const char *text, const char *title, UINT type);
typedef struct { DWORD lStructSize; const char *lpstrFilter, *lpstrTitle; char *lpstrFile; DWORD nMaxFile, Flags; } OPENFILENAMEA;
BOOL GetOpenFileNameA(OPENFILENAMEA *o);

/* what goes wrong in the program */
enum { EXCEPTION_CONTINUE_EXECUTION = -1, EXCEPTION_CONTINUE_SEARCH = 0, CONTEXT_DEBUG_REGISTERS = 0x10 };
#define STATUS_ACCESS_VIOLATION 0xc0000005u
#define STATUS_ILLEGAL_INSTRUCTION 0xc000001du
#define STATUS_INTEGER_DIVIDE_BY_ZERO 0xc0000094u
#define STATUS_INTEGER_OVERFLOW 0xc0000095u
#define STATUS_SINGLE_STEP 0x80000004u
typedef struct {
    DWORD ContextFlags, EFlags;
    DWORD64 Dr0, Dr6, Dr7, Rax, Rcx, Rdx, Rbx, Rsp, Rbp, Rsi, Rdi, R8, R9, R10, R11, R12, R13, R14, R15, Rip;
} CONTEXT;
typedef struct { DWORD ExceptionCode, NumberParameters; void *ExceptionAddress; size_t ExceptionInformation[2]; } EXCEPTION_RECORD;
typedef struct { EXCEPTION_RECORD *ExceptionRecord; CONTEXT *ContextRecord; } EXCEPTION_POINTERS;
void *AddVectoredExceptionHandler(DWORD first, LONG (*handler)(EXCEPTION_POINTERS *e));
#define GetCurrentThread() ((HANDLE)0)
#define GetThreadContext(thread, c) ((void)(c))
#define SetThreadContext(thread, c) host_log("--watch works on Windows only")
#endif
