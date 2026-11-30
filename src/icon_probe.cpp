#include <windows.h>
#include <shlobj.h>
#include <intshcut.h>
#include <string>
#include <fstream>

int wmain(int argc,wchar_t** argv){
 if(argc<3)return 2;std::wstring exe=argv[1],report=argv[2],url;
 for(int i=3;i<argc;i++)if(wcsncmp(argv[i],L"--url=",6)==0)url=argv[i]+6;
 std::wofstream log(report);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 std::wstring folder=exe.substr(0,exe.find_last_of(L"\\/"));SetDllDirectoryW(folder.c_str());
 std::wstring name=L"IEIconProbe_"+std::to_wstring(GetCurrentProcessId());HDESK desktop=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);if(!desktop||!SetThreadDesktop(desktop))return 3;
 ACTCTXW context{sizeof(context)};context.dwFlags=ACTCTX_FLAG_RESOURCE_NAME_VALID;context.lpSource=exe.c_str();context.lpResourceName=MAKEINTRESOURCEW(1);HANDLE activation=CreateActCtxW(&context);ULONG_PTR cookie=0;if(activation==INVALID_HANDLE_VALUE||!ActivateActCtx(activation,&cookie))return 4;
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 bool six=folder.find(L"ie6-")!=std::wstring::npos;std::wstring server=folder+(six?L"\\shdocvw.dll":L"\\ieframe.dll");HMODULE module=LoadLibraryW(server.c_str());
 auto get=module?(HRESULT(WINAPI*)(REFCLSID,REFIID,void**))GetProcAddress(module,"DllGetClassObject"):nullptr;if(!get){log<<L"Load factory error="<<GetLastError();return 5;}
 IClassFactory* factory=nullptr;HRESULT hr=get(CLSID_InternetShortcut,IID_IClassFactory,(void**)&factory);log<<L"factory="<<std::hex<<hr<<L"\n";
 IUniformResourceLocatorW* shortcut=nullptr;if(SUCCEEDED(hr)){hr=factory->CreateInstance(nullptr,IID_IUniformResourceLocatorW,(void**)&shortcut);factory->Release();}log<<L"shortcut="<<hr<<L"\n";
 IExtractIconW* extract=nullptr;if(SUCCEEDED(hr)){hr=shortcut->SetURL(url.c_str(),0);log<<L"SetURL="<<hr<<L"\n";hr=shortcut->QueryInterface(IID_IExtractIconW,(void**)&extract);shortcut->Release();}log<<L"extract="<<hr<<L"\n";
 if(SUCCEEDED(hr)){
  for(int i=0;i<12;i++){wchar_t path[32768]{};int index=0;UINT flags=0;hr=extract->GetIconLocation(GIL_ASYNC,path,_countof(path),&index,&flags);log<<L"GetIconLocation="<<hr<<L" path="<<path<<L" index="<<index<<L" flags="<<flags<<L"\n";log.flush();
   ULONGLONG until=GetTickCount64()+350;while(GetTickCount64()<until){MSG message;while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}Sleep(20);}
  }extract->Release();
 }
 CoUninitialize();DeactivateActCtx(0,cookie);ReleaseActCtx(activation);return FAILED(hr)?1:0;
}
