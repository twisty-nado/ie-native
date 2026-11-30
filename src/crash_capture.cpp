#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>

// Observe the first access violation without swallowing it or changing IE's
// exception handling. Evidence is local and normal launches need no debugger.
static volatile LONG captured=0;
static LONG CALLBACK Capture(EXCEPTION_POINTERS* fault){
 if(fault->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION||InterlockedCompareExchange(&captured,1,0))return EXCEPTION_CONTINUE_SEARCH;
 wchar_t directory[32768]{},path[32768]{};GetModuleFileNameW(nullptr,directory,_countof(directory));
 wchar_t* end=wcsrchr(directory,L'\\');if(!end)return EXCEPTION_CONTINUE_SEARCH;*end=0;
 wcscat_s(directory,L"\\diagnostics");CreateDirectoryW(directory,nullptr);
 SYSTEMTIME time{};GetSystemTime(&time);
 swprintf_s(path,L"%s\\ie6-%04u%02u%02u-%02u%02u%02u-%lu.dmp",directory,time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,GetCurrentProcessId());
 HANDLE file=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file!=INVALID_HANDLE_VALUE){MINIDUMP_EXCEPTION_INFORMATION information{GetCurrentThreadId(),fault,FALSE};MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),file,MiniDumpNormal,&information,nullptr,nullptr);CloseHandle(file);}
 return EXCEPTION_CONTINUE_SEARCH;
}
extern "C" __declspec(dllexport) void WINAPI InitDiagnostics(){AddVectoredExceptionHandler(0,Capture);}
