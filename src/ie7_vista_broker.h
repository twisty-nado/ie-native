#pragma once

static CLSID privateIE7BrokerClass{};
static HANDLE privateIE7BrokerJob=nullptr,privateIE7BrokerProcess=nullptr;
static INIT_ONCE privateIE7BrokerOnce=INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK StartPrivateIE7Broker(PINIT_ONCE,void*,void**){
 if(FAILED(CoCreateGuid(&privateIE7BrokerClass)))return TRUE;
 wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,_countof(path));wchar_t* end=wcsrchr(path,L'\\');if(!end)return TRUE;
 *end=0;std::wstring folder=path,exe=folder+L"\\ieuser.exe";wchar_t identity[40]{};StringFromGUID2(privateIE7BrokerClass,identity,_countof(identity));
 std::wstring command=L"\""+exe+L"\" -Embedding",environment;
 LPWCH inherited=GetEnvironmentStringsW();if(!inherited)return TRUE;
 for(const wchar_t* entry=inherited;*entry;entry+=wcslen(entry)+1){
  if(_wcsnicmp(entry,L"IE_NATIVE_IE7_BROKER_CLASS=",27)){environment.append(entry);environment.push_back(0);}
 }
 FreeEnvironmentStringsW(inherited);environment.append(L"IE_NATIVE_IE7_BROKER_CLASS=");environment.append(identity);environment.push_back(0);environment.push_back(0);
 HANDLE job=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))){if(job)CloseHandle(job);return TRUE;}
 STARTUPINFOW si{sizeof(si)};si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED|CREATE_NO_WINDOW|CREATE_UNICODE_ENVIRONMENT,environment.data(),folder.c_str(),&si,&pi)){Log(L"IE7 Vista broker create error=%lu\n",GetLastError());CloseHandle(job);return TRUE;}
 if(!AssignProcessToJobObject(job,pi.hProcess)){Log(L"IE7 Vista broker job error=%lu\n",GetLastError());TerminateProcess(pi.hProcess,1);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseHandle(job);return TRUE;}
 privateIE7BrokerJob=job;privateIE7BrokerProcess=pi.hProcess;ResumeThread(pi.hThread);CloseHandle(pi.hThread);
 Log(L"IE7 Vista private native broker pid=%lu class=%s\n",pi.dwProcessId,identity);
 return TRUE;
}
static HRESULT CreatePrivateIE7Broker(IUnknown* outer,DWORD context,REFIID iid,void** object){
 if(!object)return E_POINTER;*object=nullptr;
 // The native broker also loads the original frame to serve known objects.
 // Its frame must reuse that broker instead of recursively starting another.
 wchar_t inheritedIdentity[40]{};DWORD inheritedLength=GetEnvironmentVariableW(L"IE_NATIVE_IE7_BROKER_CLASS",inheritedIdentity,_countof(inheritedIdentity));
 if(inheritedLength&&inheritedLength<_countof(inheritedIdentity)){
  CLSID inheritedClass{};HRESULT parsed=CLSIDFromString(inheritedIdentity,&inheritedClass);
  if(FAILED(parsed))return parsed;
  return CoCreateInstance(inheritedClass,outer,context,iid,object);
 }
 InitOnceExecuteOnce(&privateIE7BrokerOnce,StartPrivateIE7Broker,nullptr,nullptr);
 if(!privateIE7BrokerProcess)return REGDB_E_CLASSNOTREG;
 HRESULT result=REGDB_E_CLASSNOTREG;
 for(int attempt=0;attempt<30;attempt++){
  DWORD code=0;if(!GetExitCodeProcess(privateIE7BrokerProcess,&code)||code!=STILL_ACTIVE){Log(L"IE7 Vista broker exited=%08lx\n",code);break;}
  result=CoCreateInstance(privateIE7BrokerClass,outer,context,iid,object);
  if(result!=REGDB_E_CLASSNOTREG)break;
  Sleep(100);
 }
 Log(L"IE7 Vista private broker activation=%08lx\n",result);return result;
}
