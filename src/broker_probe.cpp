#include <windows.h>
#include <objbase.h>
#include <stdio.h>
#include <string>

// Bounded diagnostic for an original app-local COM broker; no registration.
int wmain(int argc,wchar_t** argv){
 if(argc!=2&&argc!=3)return 2;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 HANDLE job=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return 3;
 std::wstring exe=argv[1],command=L"\""+exe+L"\" -Embedding",cwd=exe.substr(0,exe.find_last_of(L"\\/"));
 HANDLE activation=INVALID_HANDLE_VALUE;ULONG_PTR activationCookie=0;
 if(argc==3){
  std::wstring source=cwd+L"\\iexplore.exe";ACTCTXW context{sizeof(context)};context.dwFlags=ACTCTX_FLAG_RESOURCE_NAME_VALID;context.lpSource=source.c_str();context.lpResourceName=MAKEINTRESOURCEW(1);
  activation=CreateActCtxW(&context);if(activation==INVALID_HANDLE_VALUE||!ActivateActCtx(activation,&activationCookie))return 7;
 }
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,cwd.c_str(),&si,&pi))return 4;
 if(!AssignProcessToJobObject(job,pi.hProcess)){TerminateProcess(pi.hProcess,1);return 5;}
 ResumeThread(pi.hThread);CloseHandle(pi.hThread);
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 CLSID cls{};CLSIDFromString(argc==3?argv[2]:L"{300165D9-44B1-4C7A-AD58-4A9E7200E2E8}",&cls);
 HRESULT hr=E_FAIL;
 for(int i=0;i<12;i++){
  Sleep(250);DWORD code=0;GetExitCodeProcess(pi.hProcess,&code);wprintf(L"broker pid=%lu exit=%08lx\n",pi.dwProcessId,code);
  if(code!=STILL_ACTIVE)break;
  IUnknown* object=nullptr;hr=CoCreateInstance(cls,nullptr,CLSCTX_LOCAL_SERVER,IID_IUnknown,(void**)&object);
  wprintf(L"activation=%08lx object=%p\n",hr,object);fflush(stdout);
  if(object){
   IID iid{};CLSIDFromString(L"{1AC7516E-E6BB-4A69-B63F-E841904DC5A6}",&iid);IUnknown* broker=nullptr;
   hr=object->QueryInterface(iid,(void**)&broker);wprintf(L"IEUserBroker=%08lx object=%p\n",hr,broker);fflush(stdout);
   if(broker&&argc==3){
    DWORD brokerPid=0;auto table=*(void***)broker;
    hr=((HRESULT(WINAPI*)(IUnknown*,DWORD,DWORD,DWORD*))table[3])(broker,0,0,&brokerPid);wprintf(L"Initialize=%08lx pid=%lu expected=%lu\n",hr,brokerPid,pi.dwProcessId);
    CLSID documentClass{};CLSIDFromString(L"{9C7A1728-B694-427A-94A2-A1B2C60F0360}",&documentClass);IUnknown* document=nullptr;
    if(SUCCEEDED(hr))hr=((HRESULT(WINAPI*)(IUnknown*,REFCLSID,REFIID,void**))table[6])(broker,documentClass,IID_IUnknown,(void**)&document);
    wprintf(L"KnownObject=%08lx object=%p\n",hr,document);
    if(document){IID documentIID{};CLSIDFromString(L"{BDD751BF-D048-479D-93B7-872188C58B79}",&documentIID);IUnknown* iface=nullptr;hr=document->QueryInterface(documentIID,(void**)&iface);wprintf(L"IShdocvwBroker=%08lx object=%p\n",hr,iface);if(iface)iface->Release();document->Release();}
    if(SUCCEEDED(hr)&&brokerPid!=pi.dwProcessId)hr=E_FAIL;
   }
   if(broker)broker->Release();object->Release();break;
  }
 }
 CoUninitialize();if(activationCookie)DeactivateActCtx(0,activationCookie);if(activation!=INVALID_HANDLE_VALUE)ReleaseActCtx(activation);CloseHandle(pi.hProcess);CloseHandle(job);return SUCCEEDED(hr)?0:1;
}
