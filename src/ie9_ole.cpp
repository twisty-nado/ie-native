#include <windows.h>
#include <objbase.h>

// Diagnostic COM-isolation experiment, not selected in the release runtime.
// Broad OLE redirection caused binding failures; a frame-only variant does not
// cover URLMON's helper activation. Registration and host policy are untouched.
static INIT_ONCE once=INIT_ONCE_STATIC_INIT;
static CLSID helpers[128]{};
static unsigned helperCount=0;
static BOOL CALLBACK ReadHostHelpers(PINIT_ONCE,void*,void**){
 HKEY roots[]={HKEY_LOCAL_MACHINE,HKEY_CURRENT_USER};for(HKEY root:roots){
  HKEY key=nullptr;
  if(RegOpenKeyExW(root,L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects",0,KEY_READ|KEY_WOW64_32KEY,&key)!=ERROR_SUCCESS)continue;
  for(DWORD index=0;helperCount<128;index++){
   wchar_t name[128]{};DWORD length=128;
   if(RegEnumKeyExW(key,index,name,&length,nullptr,nullptr,nullptr,nullptr)!=ERROR_SUCCESS)break;
   if(SUCCEEDED(CLSIDFromString(name,&helpers[helperCount])))helperCount++;
  }
  RegCloseKey(key);
 }
 return TRUE;
}
extern "C" __declspec(dllexport) HRESULT WINAPI IE9CoCreateInstance(REFCLSID clsid,IUnknown* outer,DWORD context,REFIID iid,void** object){
 InitOnceExecuteOnce(&once,ReadHostHelpers,nullptr,nullptr);
 for(unsigned index=0;index<helperCount;index++)if(IsEqualGUID(clsid,helpers[index])){if(object)*object=nullptr;return REGDB_E_CLASSNOTREG;}
 return CoCreateInstance(clsid,outer,context,iid,object);
}
