#include <windows.h>
#include <stdio.h>

// Owned synthetic faults verify that unknown instruction addresses are saved,
// duplicates are bounded, and the recorder never consumes an exception.
static bool Attempt(void* address){
 __try {((void(WINAPI*)())address)();}
 __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return true;}
 return false;
}
static DWORD WINAPI SmallStackException(void*){
 __try {RaiseException(0xe0420901,0,0,nullptr);}
 __except(GetExceptionCode()==0xe0420901?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return 0;}
 return 1;
}
int wmain(int argc,wchar_t** argv){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 HMODULE shim=LoadLibraryW(L"a9vapi32.dll");if(!shim)return 2;
 auto query=(LSTATUS(WINAPI*)(HKEY,LPCWSTR,LPDWORD,LPDWORD,LPBYTE,LPDWORD))GetProcAddress(shim,"RegQueryValueExW");if(!query)return 3;
 DWORD value=123,type=0,size=sizeof(value);if(query(HKEY_CURRENT_USER,L"TabProcGrowth",nullptr,&type,(LPBYTE)&value,&size)!=ERROR_SUCCESS||value!=0)return 4;
 FreeLibrary(shim);
 bool resident=GetModuleHandleW(L"a9vapi32.dll")!=nullptr;
 wprintf(L"HANDLER_MODULE_RESIDENT_AFTER_FREE_LIBRARY=%u\n",resident?1:0);
 if(!resident)return 6;
 if(argc>1&&!wcscmp(argv[1],L"--zip-registry-forwarding")){
  auto get=(LSTATUS(WINAPI*)(HKEY,LPCWSTR,LPCWSTR,DWORD,LPDWORD,PVOID,LPDWORD))GetProcAddress(shim,"RegGetValueW");if(!get)return 10;
  wchar_t original[128]{},wrapped[128]{};DWORD originalSize=sizeof(original),wrappedSize=sizeof(wrapped),originalType=0,wrappedType=0;
  LSTATUS first=RegGetValueW(HKEY_CLASSES_ROOT,L"CompressedFolder\\Clsid",nullptr,RRF_RT_REG_SZ,&originalType,original,&originalSize);
  LSTATUS second=get(HKEY_CLASSES_ROOT,L"CompressedFolder\\Clsid",nullptr,RRF_RT_REG_SZ,&wrappedType,wrapped,&wrappedSize);
  bool same=first==second&&originalSize==wrappedSize&&originalType==wrappedType&&!memcmp(original,wrapped,sizeof(original));
  wprintf(L"NON_URLMON_ZIP_CLASS_READ_PRESERVED=%u\n",same?1:0);return same?0:11;
 }
 if(argc>1&&!wcscmp(argv[1],L"--small-stack")){
  HANDLE thread=CreateThread(nullptr,65536,SmallStackException,nullptr,STACK_SIZE_PARAM_IS_A_RESERVATION,nullptr);if(!thread)return 7;
  if(WaitForSingleObject(thread,10000)!=WAIT_OBJECT_0)return 8;
  DWORD result=1;GetExitCodeThread(thread,&result);CloseHandle(thread);
  wprintf(L"SMALL_STACK_NON_AV_PROPAGATED=%u\n",result==0?1:0);return result?9:0;
 }
 void* pages[10]{};unsigned caught=0;
 for(unsigned i=0;i<sizeof(pages)/sizeof(pages[0]);i++){
  pages[i]=VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);if(!pages[i])return 5;
  wprintf(L"UNKNOWN_FAULT_TARGET=%p\n",pages[i]);fflush(stdout);
  for(int repeat=0;repeat<2;repeat++)if(Attempt(pages[i]))caught++;
 }
 for(void* page:pages)VirtualFree(page,0,MEM_RELEASE);
 wprintf(L"SEH_RECEIVED=%u EXPECTED=20\n",caught);return caught==20?0:1;
}
