// Isolated diagnostic build only. Never selected by the normal launcher.
#include "ie9_compat.cpp"
static void RegistryTrace(const wchar_t* api,HKEY key,const wchar_t* subkey,const wchar_t* name,LSTATUS result,HKEY opened=nullptr){
 DWORD error=GetLastError();wchar_t path[1024]{},line[2048]{};
 DWORD length=GetModuleFileNameW(nullptr,path,_countof(path));wchar_t* end=length&&length<_countof(path)?wcsrchr(path,L'\\'):nullptr;
 if(end){wcscpy_s(end,_countof(path)-(end-path),L"\\ie9-registry-trace.txt");
  _snwprintf_s(line,_countof(line),_TRUNCATE,L"%s key=%p sub=%s name=%s result=%ld opened=%p\r\n",api,key,subkey?subkey:L"",name?name:L"",result,opened);
  HANDLE file=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
  if(file!=INVALID_HANDLE_VALUE){DWORD written=0;WriteFile(file,line,(DWORD)(wcslen(line)*sizeof(wchar_t)),&written,nullptr);CloseHandle(file);}
 }SetLastError(error);
}
extern "C" __declspec(dllexport) LSTATUS WINAPI IE9TraceRegOpenKeyExW(HKEY key,LPCWSTR sub,DWORD options,REGSAM access,PHKEY opened){
 LSTATUS result=RegOpenKeyExW(key,sub,options,access,opened);RegistryTrace(L"OPEN",key,sub,nullptr,result,result==ERROR_SUCCESS?*opened:nullptr);return result;
}
extern "C" __declspec(dllexport) LSTATUS WINAPI IE9TraceRegQueryValueExW(HKEY key,LPCWSTR name,LPDWORD reserved,LPDWORD type,LPBYTE data,LPDWORD size){
 LSTATUS result=IE9RegQueryValueExW(key,name,reserved,type,data,size);RegistryTrace(L"QUERY",key,nullptr,name,result);return result;
}
extern "C" __declspec(dllexport) LSTATUS WINAPI IE9TraceRegGetValueW(HKEY key,LPCWSTR sub,LPCWSTR name,DWORD flags,LPDWORD type,PVOID data,LPDWORD size){
 LSTATUS result=IE9RegGetValueW(key,sub,name,flags,type,data,size);RegistryTrace(L"GET",key,sub,name,result);return result;
}
