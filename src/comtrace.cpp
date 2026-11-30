#include <windows.h>
#include <objbase.h>
#include <cstdio>

// Diagnostic pass-through: observe COM activation without registering components
// or replacing the implementation returned by Windows.
static void Trace(const wchar_t* api,REFCLSID clsid,REFIID iid,DWORD context,HRESULT hr) {
 wchar_t cls[64]{},interfaceId[64]{},line[320]{};
 StringFromGUID2(clsid,cls,64);StringFromGUID2(iid,interfaceId,64);
 swprintf_s(line,L"IE6COM %s CLSID=%s IID=%s context=0x%08lx result=0x%08lx\n",api,cls,interfaceId,context,(ULONG)hr);
 OutputDebugStringW(line);
}
extern "C" HRESULT WINAPI TraceCoCreateInstance(REFCLSID clsid,LPUNKNOWN outer,DWORD context,REFIID iid,LPVOID* object) {
 HRESULT hr=CoCreateInstance(clsid,outer,context,iid,object);
 Trace(L"CoCreateInstance",clsid,iid,context,hr);return hr;
}
extern "C" HRESULT WINAPI TraceCoGetClassObject(REFCLSID clsid,DWORD context,LPVOID reserved,REFIID iid,LPVOID* object) {
 HRESULT hr=CoGetClassObject(clsid,context,reserved,iid,object);
 Trace(L"CoGetClassObject",clsid,iid,context,hr);return hr;
}
