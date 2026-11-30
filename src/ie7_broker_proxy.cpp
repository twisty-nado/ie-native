#include <windows.h>
#include <objbase.h>
#include <string>

// Give a privately staged native proxy factory a distinct activation identity.
// The original Microsoft proxy/stub implementation handles every RPC call.
extern "C" __declspec(dllexport) HRESULT WINAPI CompatIE7ProxyClassObject(REFCLSID,REFIID iid,void** object){
 if(!object)return E_POINTER;*object=nullptr;
 HMODULE own=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&CompatIE7ProxyClassObject,&own);
 wchar_t path[32768]{};GetModuleFileNameW(own,path,_countof(path));wchar_t* end=wcsrchr(path,L'\\');if(!end)return E_FAIL;
 wcscpy_s(end,_countof(path)-(end-path),L"\\b7proxy.dll");
 static HMODULE native=LoadLibraryW(path);if(!native)return HRESULT_FROM_WIN32(GetLastError());
 auto factory=(HRESULT(WINAPI*)(REFCLSID,REFIID,void**))GetProcAddress(native,"DllGetClassObject");if(!factory)return E_NOINTERFACE;
 const CLSID nativeClass={0xc90250f3,0x4d7d,0x4991,{0x9b,0x69,0xa5,0xc5,0xbc,0x1c,0x2a,0xe6}};
 return factory(nativeClass,iid,object);
}
