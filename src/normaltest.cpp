#include <windows.h>
#include <tlhelp32.h>
#include <string>
#include <fstream>
#include "snapshot.h"
#include "ui_checks.h"
#include "refresh_checks.h"

struct LauncherWindow {DWORD pid;HWND window=nullptr;};
static BOOL CALLBACK FindLauncher(HWND window,LPARAM param){auto p=(LauncherWindow*)param;DWORD pid=0;GetWindowThreadProcessId(window,&pid);wchar_t name[64]{};GetClassNameW(window,name,64);if(pid==p->pid&&!wcscmp(name,L"IENativeWizard"))p->window=window;return TRUE;}

int wmain(int argc,wchar_t** argv){
 if(argc<3)return 2;
 std::wstring exe=argv[1],report=argv[2],url=L"about:blank";bool assertLocal=false,checkUI=false,visible=false;int launcherVersion=0;DWORD waitMillis=6000;
 for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--visible"))visible=true;
 int refreshCount=0;for(int i=3;i<argc;i++)if(wcsncmp(argv[i],L"--refresh-count=",16)==0){refreshCount=_wtoi(argv[i]+16);if(refreshCount<0||refreshCount>100)return 2;}
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 for(int i=3;i<argc;i++)if(wcsncmp(argv[i],L"--wait-ms=",10)==0){int requested=_wtoi(argv[i]+10);if(requested>=1000&&requested<=30000)waitMillis=(DWORD)requested;}
 for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--ui-checks"))checkUI=true;
 for(int i=3;i<argc;i++){std::wstring arg=argv[i];if(arg.rfind(L"--url=",0)==0)url=arg.substr(6);else if(arg==L"--assert-local-page")assertLocal=true;else if(arg.rfind(L"--",0)!=0)url=arg;}
 for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--launcher=7"))launcherVersion=7;else if(!wcscmp(argv[i],L"--launcher=6"))launcherVersion=6;
 for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--launcher=8"))launcherVersion=8;
 for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--launcher=9"))launcherVersion=9;
 bool launcherVistaUI=false;for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--launcher=7-vista")){launcherVersion=7;launcherVistaUI=true;}
 std::wofstream log(report);{std::wofstream clear(report+L".windows.txt");}
 {std::ofstream pending(report+L".result.json");pending<<"{\"verification_passed\":false,\"state\":\"running\"}\n";}
 MoveFileExW((report+L".bmp").c_str(),(report+L".previous.bmp").c_str(),MOVEFILE_REPLACE_EXISTING);
 MoveFileExW((report+L".dialog.bmp").c_str(),(report+L".previous-dialog.bmp").c_str(),MOVEFILE_REPLACE_EXISTING);
 std::wstring desktopName=L"IENormalTest_"+std::to_wstring(GetCurrentProcessId());
 HDESK desktop=visible?GetThreadDesktop(GetCurrentThreadId()):CreateDesktopW(desktopName.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);if(!desktop)return 3;
 HANDLE job=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return 4;
 STARTUPINFOW si{sizeof(si)};si.lpDesktop=visible?nullptr:desktopName.data();si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWNORMAL;PROCESS_INFORMATION pi{};
 std::wstring command=L"\""+exe+L"\" -new \""+url+L"\"",cwd=exe.substr(0,exe.find_last_of(L"\\/"));
 if(exe.find(L"ie8-private")!=std::wstring::npos)command=L"\""+exe+L"\" -nomerge \""+url+L"\"";
 if(launcherVersion)command=L"\""+exe+L"\"";
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,cwd.c_str(),&si,&pi)){log<<L"CreateProcess error="<<GetLastError();return 5;}
 if(!AssignProcessToJobObject(job,pi.hProcess)){TerminateProcess(pi.hProcess,1);return 6;}
 ResumeThread(pi.hThread);
 HANDLE browser=pi.hProcess;DWORD browserPid=pi.dwProcessId;
 if(launcherVersion){
  LauncherWindow found{pi.dwProcessId};
  for(int i=0;i<30&&!found.window;i++){Sleep(100);EnumDesktopWindows(desktop,FindLauncher,(LPARAM)&found);}
  if(!found.window){log<<L"Launcher window not found\n";CloseHandle(job);return 7;}
  DesktopSnapshot home{desktop,report+L".launcher-home",pi.dwProcessId};home.Run();
  DWORD_PTR result=0;
  SendMessageTimeoutW(found.window,WM_COMMAND,launcherVersion==9?105:launcherVersion==8?104:launcherVersion==7?102:101,0,SMTO_ABORTIFHUNG,2000,&result);
  DesktopSnapshot detail{desktop,report+L".launcher-detail",pi.dwProcessId};detail.Run();
  SendMessageTimeoutW(found.window,WM_COMMAND,launcherVistaUI?106:101,0,SMTO_ABORTIFHUNG,2000,&result);
  Sleep(1000);
  struct {DWORD assigned,count;ULONG_PTR ids[128];} members{};
  browser=nullptr;
  if(QueryInformationJobObject(job,JobObjectBasicProcessIdList,&members,sizeof(members),nullptr))for(DWORD i=0;i<members.count;i++){
   DWORD pid=(DWORD)members.ids[i];if(pid==pi.dwProcessId)continue;
   HANDLE candidate=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid);wchar_t path[32768]{};DWORD count=_countof(path);
   if(candidate&&QueryFullProcessImageNameW(candidate,0,path,&count)){
    std::wstring expected=launcherVistaUI?L"\\runtime\\ie7-private-vista-ui\\iexplore.exe":L"\\runtime\\ie"+std::to_wstring(launcherVersion)+L"-private\\iexplore.exe";
    if(std::wstring(path).find(expected)!=std::wstring::npos){browser=candidate;browserPid=pid;log<<L"LAUNCHER_BROWSER="<<path<<L"\n";break;}
   }if(candidate)CloseHandle(candidate);
  }
  if(!browser){log<<L"Launcher did not create the expected private browser\n";CloseHandle(job);return 8;}
 }
 Sleep(waitMillis);
 int refreshDelay=350;bool refreshKey=false,refreshFocus=false;for(int i=3;i<argc;i++){std::wstring arg=argv[i];if(arg.rfind(L"--refresh-delay=",0)==0)refreshDelay=_wtoi(argv[i]+16);if(arg==L"--refresh-key")refreshKey=true;if(arg==L"--refresh-focus")refreshFocus=true;}
 if(refreshDelay<10||refreshDelay>5000)return 2;
 bool refreshPassed=!refreshCount||RefreshCheck(desktop,browserPid,browser,refreshCount,log,refreshDelay,refreshKey,refreshFocus);
 if(refreshCount)Sleep(1500);
 BOOL debugged=TRUE;CheckRemoteDebuggerPresent(browser,&debugged);log<<L"DEBUGGER_ATTACHED="<<debugged<<L"\n";
 DesktopSnapshot snapshot{desktop,report,browserPid};
 if(launcherVersion==7||exe.find(L"ie7-private")!=std::wstring::npos)snapshot.localMarker=L"LOCAL_PAGE_MARKER_7_5730";
 if(launcherVersion==8||exe.find(L"ie8-private")!=std::wstring::npos)snapshot.localMarker=L"LOCAL_PAGE_MARKER_8_6001";
 if(exe.find(L"ie9-private")!=std::wstring::npos)snapshot.localMarker=L"LOCAL_PAGE_MARKER_9_8112";
 snapshot.Run();
 wchar_t browserPath[32768]{};DWORD browserPathSize=_countof(browserPath);QueryFullProcessImageNameW(browser,0,browserPath,&browserPathSize);
 bool uiPassed=!checkUI||IE7UIChecks(desktop,browserPid,report,browserPath,log);
 HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,browserPid);
 if(modules!=INVALID_HANDLE_VALUE){MODULEENTRY32W entry{sizeof(entry)};if(Module32FirstW(modules,&entry))do{log<<L"MODULE "<<entry.szExePath<<L"\n";}while(Module32NextW(modules,&entry));CloseHandle(modules);}
 DWORD exitCode=0;GetExitCodeProcess(browser,&exitCode);
 bool allowLoading=false;for(int i=3;i<argc;i++)if(!wcscmp(argv[i],L"--allow-loading"))allowLoading=true;
 bool passed=!debugged&&exitCode==STILL_ACTIVE&&snapshot.visibleFrame&&(allowLoading||snapshot.documentComplete)&&(!assertLocal||snapshot.localPagePassed)&&uiPassed&&refreshPassed;
 if(refreshCount)log<<L"REFRESH_CHECKS_PASSED="<<refreshPassed<<L"\n";
 if(checkUI)log<<L"UI_CHECKS_PASSED="<<uiPassed<<L"\n";
 log<<L"PROCESS_ALIVE="<<(exitCode==STILL_ACTIVE)<<L"\nVISIBLE_FRAME="<<snapshot.visibleFrame<<L"\nDOCUMENT_COMPLETE="<<snapshot.documentComplete<<L"\nLOCAL_PAGE_PASSED="<<snapshot.localPagePassed<<L"\nVERIFIED="<<passed<<L"\n";
 std::ofstream result(report+L".result.json");result<<"{\n  \"debugger_attached\": "<<(debugged?"true":"false")<<",\n  \"visible_frame\": "<<(snapshot.visibleFrame?"true":"false")<<",\n  \"document_complete\": "<<(snapshot.documentComplete?"true":"false")<<",\n  \"local_page_markers_passed\": "<<(snapshot.localPagePassed?"true":"false")<<",\n  \"verification_passed\": "<<(passed?"true":"false")<<"\n}\n";
 TerminateJobObject(job,0);if(browser!=pi.hProcess)CloseHandle(browser);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseHandle(job);if(!visible)CloseDesktop(desktop);
 return passed?0:1;
}
