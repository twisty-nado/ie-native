#include <windows.h>
#include <string>
#include <fstream>
#include <iomanip>
#include <vector>
#include <map>
#include "trace.h"
#include "snapshot.h"
#include <thread>
#include <tlhelp32.h>
#include <dbghelp.h>
#include <mshtml.h>
#include <oleacc.h>
#include "refresh_checks.h"

// Diagnostic input is restricted to this probe's owned loopback fixture child.
static void ClickFixtureDownload(HDESK desktop,DWORD pid,const std::wstring& id,const std::wstring& report){
 SetThreadDesktop(desktop);CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);std::wofstream log(report);
 struct Find {DWORD pid;std::wstring id;bool clicked=false;
  static BOOL CALLBACK Child(HWND w,LPARAM value){auto self=(Find*)value;wchar_t cls[64]{};GetClassNameW(w,cls,64);if(wcscmp(cls,L"Internet Explorer_Server"))return TRUE;
   DWORD_PTR result=0;if(!SendMessageTimeoutW(w,RegisterWindowMessageW(L"WM_HTML_GETOBJECT"),0,0,SMTO_ABORTIFHUNG,1000,&result))return TRUE;
   IHTMLDocument3* doc=nullptr;if(FAILED(ObjectFromLresult(result,IID_IHTMLDocument3,0,(void**)&doc)))return TRUE;
   BSTR name=SysAllocString(self->id.c_str());IHTMLElement* element=nullptr;doc->getElementById(name,&element);SysFreeString(name);doc->Release();
   if(element){IHTMLElement2* position=nullptr;if(SUCCEEDED(element->QueryInterface(IID_IHTMLElement2,(void**)&position))){IHTMLRect* rect=nullptr;if(SUCCEEDED(position->getBoundingClientRect(&rect))){LONG l=0,t=0,r=0,b=0;rect->get_left(&l);rect->get_top(&t);rect->get_right(&r);rect->get_bottom(&b);rect->Release();LPARAM point=MAKELPARAM((l+r)/2,(t+b)/2);PostMessageW(w,WM_MOUSEMOVE,0,point);PostMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,point);PostMessageW(w,WM_LBUTTONUP,0,point);self->clicked=true;}position->Release();}element->Release();}return TRUE;}
  static BOOL CALLBACK Top(HWND w,LPARAM value){auto self=(Find*)value;DWORD owner=0;GetWindowThreadProcessId(w,&owner);if(owner==self->pid&&!self->clicked)EnumChildWindows(w,Child,value);return TRUE;}
 } find{pid,id};Sleep(2000);DWORD start=GetTickCount();while(!find.clicked&&GetTickCount()-start<7000){EnumDesktopWindows(desktop,Find::Top,(LPARAM)&find);Sleep(100);}
 log<<L"OWNED_FIXTURE_NATIVE_CLICK="<<find.clicked<<L"\n";CoUninitialize();
}

std::wstring Path(HANDLE file) {
 if(!file||file==INVALID_HANDLE_VALUE)return L"<no file handle>";
 wchar_t p[32768]; DWORD n=GetFinalPathNameByHandleW(file,p,32768,FILE_NAME_NORMALIZED);
 return n&&n<32768?std::wstring(p,n):L"<path unavailable>";
}
std::wstring Version(const std::wstring& p) {
 DWORD unused=0,n=GetFileVersionInfoSizeW(p.c_str(),&unused);if(!n)return L"unknown";
 std::vector<BYTE> b(n);if(!GetFileVersionInfoW(p.c_str(),0,n,b.data()))return L"unknown";
 VS_FIXEDFILEINFO* v=nullptr;UINT size=0;
 if(!VerQueryValueW(b.data(),L"\\",(void**)&v,&size)||size<sizeof(*v))return L"unknown";
 return std::to_wstring(HIWORD(v->dwFileVersionMS))+L"."+std::to_wstring(LOWORD(v->dwFileVersionMS))+L"."+std::to_wstring(HIWORD(v->dwFileVersionLS))+L"."+std::to_wstring(LOWORD(v->dwFileVersionLS));
}
int wmain(int argc,wchar_t** argv) {
 if(argc<3){fwprintf(stderr,L"Usage: IEProbe <absolute iexplore.exe> <report.txt> [--compat] [--url=URL] [--assert-local-page]\n");return 2;}
 std::wstring exe=argv[1], report=argv[2];
 bool downloadTrace=false;for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--download-trace"))downloadTrace=true;
 std::wstring clickId;for(int i=3;i<argc;i++){std::wstring arg=argv[i];if(arg.rfind(L"--click-download=",0)==0)clickId=arg.substr(17);}
 std::wofstream log(report);if(!log)return 3;
 {std::wofstream clearWindows(report+L".windows.txt",std::ios::trunc);}
 {std::ofstream pendingResult(report+L".result.json");pendingResult<<"{\"verification_passed\":false,\"state\":\"running\"}\n";}
 MoveFileExW((report+L".bmp").c_str(),(report+L".previous.bmp").c_str(),MOVEFILE_REPLACE_EXISTING);
 MoveFileExW((report+L".dialog.bmp").c_str(),(report+L".previous-dialog.bmp").c_str(),MOVEFILE_REPLACE_EXISTING);
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 log<<L"IE Native startup trace\nExecutable: "<<exe<<L"\nVersion: "<<Version(exe)<<L"\n";
 // Only our child tree is debugged; the job kills it at the deadline or if this probe exits.
 HANDLE job=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
 limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))){log<<L"Cannot create bounded job: "<<GetLastError();return 4;}
 // A separate, never-activated desktop keeps all child windows off the user's desktop.
 std::wstring desktopName=L"IENativeProbe_"+std::to_wstring(GetCurrentProcessId());
 HDESK desktop=CreateDesktopW(desktopName.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
 if(!desktop){log<<L"Background desktop creation failed: "<<GetLastError();CloseHandle(job);return 7;}
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 si.lpDesktop=desktopName.data();si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWNORMAL;
 log<<L"Display: private, non-interactive desktop (never switched)\n";
 std::wstring url=L"about:blank";
 for(int i=3;i<argc;i++){std::wstring arg=argv[i];if(arg.rfind(L"--url=",0)==0)url=arg.substr(6);}
 if(!clickId.empty()&&url.rfind(L"http://127.0.0.1:",0)!=0)return 2;
 std::wstring cmd=L"\""+exe+L"\" -new \""+url+L"\"",cwd=exe.substr(0,exe.find_last_of(L"\\/"));
 if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,DEBUG_PROCESS|CREATE_SUSPENDED,nullptr,cwd.c_str(),&si,&pi)){
  log<<L"CreateProcess failed: "<<GetLastError()<<L"\n";CloseDesktop(desktop);CloseHandle(job);return 5;
 }
 if(!AssignProcessToJobObject(job,pi.hProcess)){log<<L"Job assignment failed: "<<GetLastError();TerminateProcess(pi.hProcess,1);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseHandle(job);return 6;}
 // Enable loader diagnostics only in this suspended x86 child, without IFEO registry edits.
 struct BasicInfo { void* reserved1; void* peb; void* reserved2[2]; ULONG_PTR pid; void* reserved3; } basic{};
 using QueryInfo=LONG(NTAPI*)(HANDLE,ULONG,void*,ULONG,ULONG*);
 auto query=(QueryInfo)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryInformationProcess");
 DWORD flags=0;SIZE_T transferred=0;
 if(!downloadTrace&&query&&query(pi.hProcess,0,&basic,sizeof(basic),nullptr)>=0&&basic.peb){
  BYTE* address=(BYTE*)basic.peb+0x68; // PEB32.NtGlobalFlag, research tool is built x86.
  if(ReadProcessMemory(pi.hProcess,address,&flags,sizeof(flags),&transferred)){
   flags|=2;BOOL enabled=WriteProcessMemory(pi.hProcess,address,&flags,sizeof(flags),&transferred);
   log<<L"Child loader snaps enabled: "<<enabled<<L"\n";
  }
 }
 TraceEngine trace(pi.hProcess,log);
 trace.downloadOnly=downloadTrace;
 bool assertLocal=false;
 int refreshCount=0;for(int i=3;i<argc;i++)if(wcsncmp(argv[i],L"--refresh-count=",16)==0){refreshCount=_wtoi(argv[i]+16);if(refreshCount<0||refreshCount>100)return 2;}
 for(int i=3;i<argc;i++){
  std::wstring arg=argv[i];
  if(arg==L"--no-host-bho"||arg==L"--compat"){trace.isolateBHO=true;trace.ReadBHO();log<<L"Compatibility adjustments: enabled for this child only\n";}
  if(arg==L"--assert-local-page")assertLocal=true;
 }
 int refreshDelay=350;bool refreshKey=false;for(int i=3;i<argc;i++){std::wstring arg=argv[i];if(arg.rfind(L"--refresh-delay=",0)==0)refreshDelay=_wtoi(argv[i]+16);if(arg==L"--refresh-key")refreshKey=true;}
 if(refreshDelay<10||refreshDelay>5000)return 2;
 DesktopSnapshot snapshot{desktop,report,pi.dwProcessId};std::thread capture;
 if(exe.find(L"ie7-private")!=std::wstring::npos)snapshot.localMarker=L"LOCAL_PAGE_MARKER_7_5730";
 if(exe.find(L"ie8-private")!=std::wstring::npos)snapshot.localMarker=L"LOCAL_PAGE_MARKER_8_6001";
 if(exe.find(L"ie9-private")!=std::wstring::npos)snapshot.localMarker=L"LOCAL_PAGE_MARKER_9_8112";
 ResumeThread(pi.hThread);ULONGLONG start=GetTickCount64();bool done=false;DWORD exitCode=STILL_ACTIVE;std::map<DWORD,HANDLE> processes;
 std::thread clicker;if(!clickId.empty())clicker=std::thread(ClickFixtureDownload,desktop,pi.dwProcessId,clickId,report+L".click.txt");
 while(!done&&GetTickCount64()-start<(downloadTrace?30000:12000)+refreshCount*400){
  if(!capture.joinable()&&GetTickCount64()-start>(refreshCount?2500:7000))capture=std::thread([&snapshot,refreshCount,refreshDelay,refreshKey,desktop,report,&pi]{if(refreshCount){std::wofstream refreshLog(report+L".refresh.txt");RefreshCheck(desktop,pi.dwProcessId,pi.hProcess,refreshCount,refreshLog,refreshDelay,refreshKey);}snapshot.Run();});
  DEBUG_EVENT e{};if(!WaitForDebugEvent(&e,100))continue;
  DWORD continuation=DBG_CONTINUE;
  switch(e.dwDebugEventCode){
  case CREATE_PROCESS_DEBUG_EVENT:
   processes[e.dwProcessId]=e.u.CreateProcessInfo.hProcess;
   if(e.dwProcessId!=pi.dwProcessId&&exe.find(L"vista-broker")!=std::wstring::npos){
    BasicInfo child{};DWORD childFlags=0;SIZE_T bytes=0;
    if(query&&query(e.u.CreateProcessInfo.hProcess,0,&child,sizeof(child),nullptr)>=0&&child.peb){
     BYTE* flagAddress=(BYTE*)child.peb+0x68;
     if(ReadProcessMemory(e.u.CreateProcessInfo.hProcess,flagAddress,&childFlags,4,&bytes)){
      childFlags|=2;WriteProcessMemory(e.u.CreateProcessInfo.hProcess,flagAddress,&childFlags,4,&bytes);
     }
    }
   }
   log<<L"PROCESS "<<e.dwProcessId<<L" "<<Path(e.u.CreateProcessInfo.hFile)<<L"\n";
   if(e.dwProcessId==pi.dwProcessId)trace.ModuleLoaded((DWORD)e.u.CreateProcessInfo.lpBaseOfImage,Path(e.u.CreateProcessInfo.hFile),true);
   if(e.u.CreateProcessInfo.hFile)CloseHandle(e.u.CreateProcessInfo.hFile);
   if(e.u.CreateProcessInfo.hThread)CloseHandle(e.u.CreateProcessInfo.hThread);break;
  case LOAD_DLL_DEBUG_EVENT:{
   auto p=Path(e.u.LoadDll.hFile);log<<L"DLL 0x"<<std::hex<<(uintptr_t)e.u.LoadDll.lpBaseOfDll<<std::dec<<L" "<<p<<L" ["<<Version(p)<<L"]\n";
   if(e.dwProcessId==pi.dwProcessId)trace.ModuleLoaded((DWORD)e.u.LoadDll.lpBaseOfDll,p);
   if(e.u.LoadDll.hFile)CloseHandle(e.u.LoadDll.hFile);break;
  }
  case CREATE_THREAD_DEBUG_EVENT: CloseHandle(e.u.CreateThread.hThread);break;
  case OUTPUT_DEBUG_STRING_EVENT:{
   auto it=processes.find(e.dwProcessId);
   if(it!=processes.end()&&e.u.DebugString.nDebugStringLength){
    SIZE_T n=0;size_t chars=e.u.DebugString.nDebugStringLength;
    if(e.u.DebugString.fUnicode){std::vector<wchar_t> s(chars+1);if(ReadProcessMemory(it->second,e.u.DebugString.lpDebugStringData,s.data(),chars*2,&n))log<<L"DEBUG "<<s.data()<<L"\n";}
    else{std::vector<char> s(chars+1);if(ReadProcessMemory(it->second,e.u.DebugString.lpDebugStringData,s.data(),chars,&n)){std::wstring ws(s.begin(),s.end());log<<L"DEBUG "<<ws.c_str()<<L"\n";}}
   }break;
  }
  case EXCEPTION_DEBUG_EVENT:{
   auto& ex=e.u.Exception;auto code=ex.ExceptionRecord.ExceptionCode;
   if(e.dwProcessId==pi.dwProcessId&&trace.Exception(e.dwThreadId,code,(DWORD)ex.ExceptionRecord.ExceptionAddress))break;
   log<<L"EXCEPTION 0x"<<std::hex<<code<<L" at 0x"<<(uintptr_t)ex.ExceptionRecord.ExceptionAddress<<std::dec<<L" firstChance="<<ex.dwFirstChance<<L"\n";
   if(!ex.dwFirstChance&&code!=EXCEPTION_BREAKPOINT&&code!=EXCEPTION_SINGLE_STEP){
    auto process=processes.find(e.dwProcessId);
    HANDLE thread=OpenThread(THREAD_GET_CONTEXT,FALSE,e.dwThreadId);
    CONTEXT context{};context.ContextFlags=CONTEXT_FULL;
    if(process!=processes.end()&&thread&&GetThreadContext(thread,&context)){
     EXCEPTION_POINTERS pointers{&ex.ExceptionRecord,&context};
     MINIDUMP_EXCEPTION_INFORMATION information{e.dwThreadId,&pointers,FALSE};
     std::wstring path=report+L"."+std::to_wstring(e.dwProcessId)+L".crash.dmp";
     HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
     if(file!=INVALID_HANDLE_VALUE){BOOL saved=MiniDumpWriteDump(process->second,e.dwProcessId,file,(MINIDUMP_TYPE)(MiniDumpWithThreadInfo|MiniDumpWithIndirectlyReferencedMemory),&information,nullptr,nullptr);log<<L"CRASH_DUMP="<<saved<<L" path="<<path<<L" error="<<GetLastError()<<L"\n";CloseHandle(file);}
    }
    if(thread)CloseHandle(thread);
   }
   continuation=(code==EXCEPTION_BREAKPOINT||code==0x4000001f)?DBG_CONTINUE:DBG_EXCEPTION_NOT_HANDLED;break;
  }
  case EXIT_PROCESS_DEBUG_EVENT:
   log<<L"EXIT "<<e.dwProcessId<<L" code=0x"<<std::hex<<e.u.ExitProcess.dwExitCode<<std::dec<<L"\n";
   if(e.dwProcessId==pi.dwProcessId){exitCode=e.u.ExitProcess.dwExitCode;done=true;}break;
  }
  log.flush();ContinueDebugEvent(e.dwProcessId,e.dwThreadId,continuation);
 }
 if(!done){
  HANDLE threads=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);THREADENTRY32 entry{sizeof(entry)};
  if(threads!=INVALID_HANDLE_VALUE){if(Thread32First(threads,&entry))do{if(entry.th32OwnerProcessID!=pi.dwProcessId)continue;HANDLE thread=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT,FALSE,entry.th32ThreadID);if(thread){if(SuspendThread(thread)!=(DWORD)-1){CONTEXT context{};context.ContextFlags=CONTEXT_FULL;if(GetThreadContext(thread,&context)){log<<L"DEADLINE THREAD "<<entry.th32ThreadID<<L"\n";trace.Stack(context);}ResumeThread(thread);}CloseHandle(thread);}}while(Thread32Next(threads,&entry));CloseHandle(threads);}
  log<<L"TIME LIMIT: child tree intentionally stopped after 12 seconds. Verification results follow.\n";
 }
 log<<L"Original process exit: 0x"<<std::hex<<exitCode<<L"\n";
 TerminateJobObject(job,0);CloseHandle(job);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
 if(capture.joinable())capture.join();
 if(clicker.joinable())clicker.join();
 CloseDesktop(desktop);
 bool verified=snapshot.visibleFrame&&snapshot.documentComplete&&(!assertLocal||snapshot.localPagePassed);
 log<<L"VISIBLE_FRAME_OBSERVED="<<snapshot.visibleFrame<<L"\nDOCUMENT_COMPLETE="<<snapshot.documentComplete<<L"\nLOCAL_PAGE_MARKERS_PASSED="<<snapshot.localPagePassed<<L"\nVERIFICATION_PASSED="<<verified<<L"\n";
 std::ofstream result(report+L".result.json");
 result<<"{\n  \"visible_frame\": "<<(snapshot.visibleFrame?"true":"false")<<",\n  \"document_complete\": "<<(snapshot.documentComplete?"true":"false")<<",\n  \"local_page_markers_passed\": "<<(snapshot.localPagePassed?"true":"false")<<",\n  \"verification_passed\": "<<(verified?"true":"false")<<"\n}\n";
 return verified?0:1;
}
