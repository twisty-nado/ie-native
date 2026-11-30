#include <windows.h>
#include <objbase.h>
#include <wchar.h>
static void TraceBrokerActivation(REFCLSID clsid,HRESULT result){
 wchar_t enabled[8]{};if(!GetEnvironmentVariableW(L"IE_NATIVE_TRACE",enabled,_countof(enabled)))return;
 wchar_t identity[40]{},line[160]{};StringFromGUID2(clsid,identity,_countof(identity));swprintf_s(line,L"Native IE7 broker class=%s result=%08lx\n",identity,result);OutputDebugStringW(line);
}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatIE7BrokerCoCreateInstance(REFCLSID clsid,IUnknown* outer,DWORD context,REFIID iid,void** object){
 HRESULT result=CoCreateInstance(clsid,outer,context,iid,object);TraceBrokerActivation(clsid,result);return result;
}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatIE7BrokerCoGetClassObject(REFCLSID clsid,DWORD context,COSERVERINFO* server,REFIID iid,void** object){
 HRESULT result=CoGetClassObject(clsid,context,server,iid,object);TraceBrokerActivation(clsid,result);return result;
}

// Original IEUser implements every broker method. Only its temporary COM
// class identity changes, so separate private browsers cannot share a broker
// whose owning browser may close. No registry registration is performed.
extern "C" __declspec(dllexport) HRESULT WINAPI CompatIE7BrokerRegisterClassObject(REFCLSID clsid,IUnknown* object,DWORD context,DWORD flags,LPDWORD cookie){
 const CLSID original={0x300165d9,0x44b1,0x4c7a,{0xad,0x58,0x4a,0x9e,0x72,0x00,0xe2,0xe8}};
 if(IsEqualCLSID(clsid,original)){
  wchar_t text[40]{};DWORD length=GetEnvironmentVariableW(L"IE_NATIVE_IE7_BROKER_CLASS",text,_countof(text));
  if(!length||length>=_countof(text))return E_INVALIDARG;
  CLSID privateClass{};
  if(FAILED(CLSIDFromString(text,&privateClass)))return E_INVALIDARG;
  return CoRegisterClassObject(privateClass,object,context,flags,cookie);
 }
 return CoRegisterClassObject(clsid,object,context,flags,cookie);
}
