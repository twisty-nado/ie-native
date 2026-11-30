#include <windows.h>
#include <cstring>
#include <dbghelp.h>
#include <cstdio>
#include <cstdlib>
#include <intrin.h>

static INIT_ONCE diagnosticOnce=INIT_ONCE_STATIC_INIT;
static volatile LONG captureBusy=0;
struct ObservedFault {void* instruction;ULONG_PTR operation,target;};
static ObservedFault observed[8]{};
static unsigned captured=0;
static LONG CALLBACK CaptureIE9Fault(EXCEPTION_POINTERS* fault){
 if(fault->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION)return EXCEPTION_CONTINUE_SEARCH;
 // A stale callback can fault outside every loaded module. Keep those faults
 // too; never suppress the exception or classify a first-chance dump as fatal.
 if(InterlockedCompareExchange(&captureBusy,1,0))return EXCEPTION_CONTINUE_SEARCH;
 struct Release {~Release(){InterlockedExchange(&captureBusy,0);}} release;
 if(captured>=_countof(observed))return EXCEPTION_CONTINUE_SEARCH;
 ObservedFault key{fault->ExceptionRecord->ExceptionAddress,0,0};
 if(fault->ExceptionRecord->NumberParameters>=2){key.operation=fault->ExceptionRecord->ExceptionInformation[0];key.target=fault->ExceptionRecord->ExceptionInformation[1];}
 for(unsigned i=0;i<captured;i++)if(observed[i].instruction==key.instruction&&observed[i].operation==key.operation&&observed[i].target==key.target)return EXCEPTION_CONTINUE_SEARCH;
 // Vectored handlers also see guard-page/stack-growth exceptions. A large
 // automatic frame probes the stack before the exception filter can run,
 // potentially faulting recursively on a small IE worker stack. These buffers
 // are accessed only after captureBusy is acquired; no allocation is needed.
 static wchar_t directory[32768]{},path[32768]{};
 directory[0]=0;path[0]=0;
 DWORD length=GetModuleFileNameW(nullptr,directory,_countof(directory));
 if(!length||length>=_countof(directory))return EXCEPTION_CONTINUE_SEARCH;
 wchar_t* end=wcsrchr(directory,L'\\');if(!end)return EXCEPTION_CONTINUE_SEARCH;*end=0;
 wcscat_s(directory,L"\\diagnostics");CreateDirectoryW(directory,nullptr);
 SYSTEMTIME time{};GetSystemTime(&time);
 swprintf_s(path,L"%s\\ie9-av-%04u%02u%02u-%02u%02u%02u-%lu-%u.dmp",directory,time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,GetCurrentProcessId(),captured+1);
 HANDLE file=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file!=INVALID_HANDLE_VALUE){
  MINIDUMP_EXCEPTION_INFORMATION information{GetCurrentThreadId(),fault,FALSE};
  BOOL saved=MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),file,(MINIDUMP_TYPE)(MiniDumpWithThreadInfo|MiniDumpWithIndirectlyReferencedMemory|MiniDumpWithUnloadedModules),&information,nullptr,nullptr);
  if(!saved){SetFilePointer(file,0,nullptr,FILE_BEGIN);SetEndOfFile(file);saved=MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),file,MiniDumpNormal,&information,nullptr,nullptr);}
  CloseHandle(file);if(saved)observed[captured++]=key;
 }
 return EXCEPTION_CONTINUE_SEARCH;
}
static BOOL CALLBACK InstallIE9Diagnostics(PINIT_ONCE,void*,void**){
 // Vectored callbacks remain registered after a DLL unload. Keep this tiny
 // process-local helper resident so Windows can never call an unmapped handler.
 HMODULE self=nullptr;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&CaptureIE9Fault,&self))return FALSE;
 return AddVectoredExceptionHandler(0,CaptureIE9Fault)!=nullptr;
}

// An app-local read override keeps the isolated experiment's native tabs in
// its own process. No registry value is written and all other reads forward.
static LSTATUS TabProcessValue(LPDWORD type,LPBYTE data,LPDWORD size){
 InitOnceExecuteOnce(&diagnosticOnce,InstallIE9Diagnostics,nullptr,nullptr);
 if(!size)return ERROR_INVALID_PARAMETER;
 DWORD available=*size;*size=sizeof(DWORD);if(type)*type=REG_DWORD;
 if(data){if(available<sizeof(DWORD))return ERROR_MORE_DATA;DWORD zero=0;memcpy(data,&zero,sizeof(zero));}return ERROR_SUCCESS;
}
extern "C" __declspec(dllexport) LSTATUS WINAPI IE9RegQueryValueExW(HKEY key,LPCWSTR name,LPDWORD reserved,LPDWORD type,LPBYTE data,LPDWORD size){
 if(name&&!_wcsicmp(name,L"TabProcGrowth"))return TabProcessValue(type,data,size);
 return RegQueryValueExW(key,name,reserved,type,data,size);
}
extern "C" __declspec(dllexport) LSTATUS WINAPI IE9RegQueryValueExA(HKEY key,LPCSTR name,LPDWORD reserved,LPDWORD type,LPBYTE data,LPDWORD size){
 if(name&&!_stricmp(name,"TabProcGrowth"))return TabProcessValue(type,data,size);
 return RegQueryValueExA(key,name,reserved,type,data,size);
}
extern "C" __declspec(dllexport) LSTATUS WINAPI IE9RegGetValueW(HKEY key,LPCWSTR subkey,LPCWSTR name,DWORD flags,LPDWORD type,PVOID data,LPDWORD size){
 if(name&&!_wcsicmp(name,L"TabProcGrowth"))return TabProcessValue(type,(LPBYTE)data,size);
 // Modern Explorer registers ZIPs as shell folders. That class is not an
 // inline document viewer for the private Vista IE9 host. Let original URLMON
 // fall through to IE9's download UI rather than adopting that shell CLSID.
 // Scope this read to our IE9 process; leave Vista/7 and all registry data alone.
 if(key==HKEY_CLASSES_ROOT&&subkey&&!_wcsicmp(subkey,L"CompressedFolder\\Clsid")&&(!name||!*name)){
  using Version=LONG(WINAPI*)(OSVERSIONINFOW*);
  auto version=(Version)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");
  OSVERSIONINFOW host{sizeof(host)};
  HMODULE caller=nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)_ReturnAddress(),&caller);
  if(caller&&caller==GetModuleHandleW(L"u9lmon.dll")&&version&&version(&host)>=0&&host.dwMajorVersion>=10){
   if((flags&RRF_ZEROONFAILURE)&&data&&size)ZeroMemory(data,*size);
   return ERROR_FILE_NOT_FOUND;
  }
 }
 return RegGetValueW(key,subkey,name,flags,type,data,size);
}
extern "C" __declspec(dllexport) LSTATUS WINAPI IE9RegGetValueA(HKEY key,LPCSTR subkey,LPCSTR name,DWORD flags,LPDWORD type,PVOID data,LPDWORD size){
 if(name&&!_stricmp(name,"TabProcGrowth"))return TabProcessValue(type,(LPBYTE)data,size);
 return RegGetValueA(key,subkey,name,flags,type,data,size);
}
