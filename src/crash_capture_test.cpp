#include <windows.h>
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;
 HMODULE capture=LoadLibraryW(argv[1]);if(!capture)return 3;
 auto initialize=(void(WINAPI*)())GetProcAddress(capture,"_InitDiagnostics@0");if(!initialize)return 4;
 initialize();ULONG_PTR arguments[2]={0,0};
 __try{RaiseException(EXCEPTION_ACCESS_VIOLATION,0,2,arguments);}
 __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
 return 5;
}
