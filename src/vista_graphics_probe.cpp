// Read-only Vista graphics prerequisite probe. No browser/system configuration.
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <fstream>
#include <vector>

static void Version(const wchar_t* path,std::wofstream& log){
 DWORD unused=0,length=GetFileVersionInfoSizeW(path,&unused);if(!length||length>1024*1024)return;
 std::vector<BYTE> data(length);if(!GetFileVersionInfoW(path,0,length,data.data()))return;
 VS_FIXEDFILEINFO* info=nullptr;UINT size=0;if(VerQueryValueW(data.data(),L"\\",(void**)&info,&size)&&size>=sizeof(*info))
  log<<L" version="<<HIWORD(info->dwFileVersionMS)<<L"."<<LOWORD(info->dwFileVersionMS)<<L"."<<HIWORD(info->dwFileVersionLS)<<L"."<<LOWORD(info->dwFileVersionLS);
}
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;std::wofstream log(argv[1]);if(!log)return 3;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 using VersionFn=LONG(WINAPI*)(OSVERSIONINFOW*);
 auto version=(VersionFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");OSVERSIONINFOW os{sizeof(os)};
 if(version&&version(&os)>=0)log<<L"HOST="<<os.dwMajorVersion<<L"."<<os.dwMinorVersion<<L"."<<os.dwBuildNumber<<L" "<<os.szCSDVersion<<L"\n";
 log<<L"PROCESS_BITS=32\nRead-only component/factory checks; no setting is changed.\n";
 wchar_t system[32768]{};UINT count=GetSystemDirectoryW(system,_countof(system));if(!count||count>=_countof(system))return 4;
 HRESULT initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 for(auto name:{L"d2d1.dll",L"dwrite.dll",L"d3d10.dll",L"d3d10_1.dll",L"dxgi.dll",L"windowscodecs.dll"}){
  std::wstring path=std::wstring(system)+L"\\"+name;HMODULE module=LoadLibraryW(path.c_str());DWORD error=module?0:GetLastError();
  log<<L"COMPONENT "<<name<<L" loaded="<<(module!=nullptr)<<L" error="<<error;
  if(module){wchar_t loaded[32768]{};GetModuleFileNameW(module,loaded,_countof(loaded));log<<L" path="<<loaded;Version(loaded,log);}
  log<<L"\n";
  if(module&&!wcscmp(name,L"d2d1.dll")){
   using Create=HRESULT(WINAPI*)(D2D1_FACTORY_TYPE,REFIID,const D2D1_FACTORY_OPTIONS*,void**);
   auto create=(Create)GetProcAddress(module,"D2D1CreateFactory");ID2D1Factory* factory=nullptr;
   HRESULT result=create?create(D2D1_FACTORY_TYPE_SINGLE_THREADED,__uuidof(ID2D1Factory),nullptr,(void**)&factory):HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
   log<<L"D2D1_FACTORY_HRESULT=0x"<<std::hex<<(ULONG)result<<std::dec<<L"\n";if(factory)factory->Release();
  }
  if(module&&!wcscmp(name,L"dwrite.dll")){
   using Create=HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE,REFIID,IUnknown**);
   auto create=(Create)GetProcAddress(module,"DWriteCreateFactory");IUnknown* factory=nullptr;
   HRESULT result=create?create(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),&factory):HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
   log<<L"DWRITE_FACTORY_HRESULT=0x"<<std::hex<<(ULONG)result<<std::dec<<L"\n";if(factory)factory->Release();
  }
  if(module)FreeLibrary(module);
 }
 DWORD value=0,type=0,size=sizeof(value);LSTATUS result=RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Internet Explorer\\Main",L"UseSWRender",RRF_RT_REG_DWORD,&type,&value,&size);
 log<<L"HKCU_IE_MAIN_UseSWRender result="<<result<<L" value="<<value<<L"\n";
 if(SUCCEEDED(initialized))CoUninitialize();return 0;
}
