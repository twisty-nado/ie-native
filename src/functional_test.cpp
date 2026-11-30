// Non-debugger integration tests against original IE windows on a private desktop.
#include <windows.h>
#include <tlhelp32.h>
#include <ole2.h>
#include <exdisp.h>
#include <servprov.h>
#include <mshtml.h>
#include <oleacc.h>
#include <dbghelp.h>
#include <string>
#include <vector>
#include <fstream>
#include <algorithm>
#include "snapshot.h"

static void Pump(DWORD milliseconds){
 DWORD start=GetTickCount();do{MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}Sleep(10);}while(GetTickCount()-start<milliseconds);
}
struct Page {
 HWND server=nullptr;std::wstring url,body,ready;IWebBrowser2* browser=nullptr;
 Page()=default;Page(const Page&)=delete;Page& operator=(const Page&)=delete;
 Page(Page&& p) noexcept:server(p.server),url(std::move(p.url)),body(std::move(p.body)),ready(std::move(p.ready)),browser(p.browser){p.browser=nullptr;}
 ~Page(){if(browser)browser->Release();}
};
static IHTMLDocument2* Document(HWND server){
 DWORD_PTR object=0;if(!SendMessageTimeoutW(server,RegisterWindowMessageW(L"WM_HTML_GETOBJECT"),0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,1000,&object))return nullptr;
 IHTMLDocument2* doc=nullptr;ObjectFromLresult((LRESULT)object,IID_IHTMLDocument2,0,(void**)&doc);return doc;
}
static std::wstring Take(BSTR value){std::wstring result=value?value:L"";SysFreeString(value);return result;}
struct Pages {
 DWORD pid;std::vector<Page> pages;
 static BOOL CALLBACK Child(HWND window,LPARAM parameter){
  auto self=(Pages*)parameter;wchar_t cls[64]{};GetClassNameW(window,cls,64);if(wcscmp(cls,L"Internet Explorer_Server"))return TRUE;
  // Nested iframe documents share the top-level Internet Explorer_Server.
  IHTMLDocument2* doc=Document(window);if(!doc)return TRUE;Page page;page.server=window;
  BSTR value=nullptr;if(SUCCEEDED(doc->get_URL(&value)))page.url=Take(value);value=nullptr;
  if(SUCCEEDED(doc->get_readyState(&value)))page.ready=Take(value);
  IHTMLElement* body=nullptr;if(SUCCEEDED(doc->get_body(&body))&&body){value=nullptr;if(SUCCEEDED(body->get_innerText(&value)))page.body=Take(value);body->Release();}
  IServiceProvider* services=nullptr;if(SUCCEEDED(doc->QueryInterface(IID_IServiceProvider,(void**)&services))){services->QueryService(IID_IWebBrowserApp,IID_IWebBrowser2,(void**)&page.browser);services->Release();}
  doc->Release();self->pages.push_back(std::move(page));return TRUE;
 }
 static BOOL CALLBACK Top(HWND window,LPARAM parameter){auto self=(Pages*)parameter;DWORD pid=0;GetWindowThreadProcessId(window,&pid);wchar_t cls[64]{};GetClassNameW(window,cls,64);if(pid==self->pid&&!wcscmp(cls,L"IEFrame"))EnumChildWindows(window,Child,parameter);return TRUE;}
};
static Pages ReadPages(HDESK desktop,DWORD pid){Pages pages{pid};EnumDesktopWindows(desktop,Pages::Top,(LPARAM)&pages);return pages;}
static bool WaitPage(HDESK desktop,DWORD pid,const std::wstring& token,std::wofstream& log,int* sequence=nullptr,DWORD timeout=12000){
 DWORD start=GetTickCount();do{
  auto pages=ReadPages(desktop,pid);for(auto& page:pages.pages)if(page.ready==L"complete"&&page.body.find(token)!=std::wstring::npos&&page.body.find(L"SCRIPT_MARKER_PASSED: 42")!=std::wstring::npos){
   auto pos=page.body.find(L"LOAD_SEQUENCE_");int current=pos==std::wstring::npos?0:_wtoi(page.body.c_str()+pos+14);
   if(sequence&&current<=*sequence)continue;if(sequence)*sequence=current;
   log<<L"PAGE token="<<token<<L" sequence="<<current<<L" url="<<page.url<<L"\n";log.flush();return true;
  }Pump(100);
 }while(GetTickCount()-start<timeout);
 auto pages=ReadPages(desktop,pid);for(auto& p:pages.pages)log<<L"WAIT_TIMEOUT url="<<p.url<<L" ready="<<p.ready<<L" body="<<p.body.substr(0,700)<<L"\n";
 return false;
}
static IWebBrowser2* FindBrowser(HDESK desktop,DWORD pid,const std::wstring& token){auto pages=ReadPages(desktop,pid);for(auto& p:pages.pages)if(p.browser&&p.body.find(token)!=std::wstring::npos){p.browser->AddRef();return p.browser;}return nullptr;}
static std::wofstream* operationLog=nullptr;
static bool visibleTest=false;
static bool manualSave=false;
static bool requiresForeground=false;
static bool ie9Downloads=false;
static std::vector<BYTE> expectedDownloadBytes;
static HRESULT Navigate(IWebBrowser2* browser,const std::wstring& url,LONG flags=0){VARIANT location{},options{},target{},post{},headers{};location.vt=VT_BSTR;location.bstrVal=SysAllocString(url.c_str());options.vt=VT_I4;options.lVal=flags;HRESULT hr=browser->Navigate2(&location,&options,&target,&post,&headers);VariantClear(&location);if(operationLog){*operationLog<<L"NAVIGATE flags="<<flags<<L" hr="<<std::hex<<hr<<std::dec<<L" url="<<url<<L"\n";operationLog->flush();}return hr;}
static HRESULT Click(HDESK desktop,DWORD pid,const std::wstring& token,const wchar_t* id,bool native=false,bool context=false){
 auto pages=ReadPages(desktop,pid);for(auto& p:pages.pages)if(p.body.find(token)!=std::wstring::npos){
  IHTMLDocument2* doc=Document(p.server);if(!doc)return E_FAIL;IHTMLDocument3* doc3=nullptr;HRESULT hr=doc->QueryInterface(IID_IHTMLDocument3,(void**)&doc3);doc->Release();if(FAILED(hr))return hr;
  IHTMLElement* element=nullptr;BSTR name=SysAllocString(id);hr=doc3->getElementById(name,&element);SysFreeString(name);doc3->Release();if(SUCCEEDED(hr)&&element){
   if(native){IHTMLElement2* element2=nullptr;hr=element->QueryInterface(IID_IHTMLElement2,(void**)&element2);if(SUCCEEDED(hr)){IHTMLRect* rect=nullptr;hr=element2->getBoundingClientRect(&rect);if(SUCCEEDED(hr)){LONG left=0,top=0,right=0,bottom=0;rect->get_left(&left);rect->get_top(&top);rect->get_right(&right);rect->get_bottom(&bottom);rect->Release();LPARAM point=MAKELPARAM((left+right)/2,(top+bottom)/2);PostMessageW(p.server,WM_MOUSEMOVE,0,point);PostMessageW(p.server,context?WM_RBUTTONDOWN:WM_LBUTTONDOWN,context?MK_RBUTTON:MK_LBUTTON,point);PostMessageW(p.server,context?WM_RBUTTONUP:WM_LBUTTONUP,0,point);}element2->Release();}}
   else hr=element->click();element->Release();
  }else hr=E_FAIL;if(operationLog){*operationLog<<L"CLICK id="<<id<<L" native="<<native<<L" hr="<<std::hex<<hr<<std::dec<<L"\n";operationLog->flush();}return hr;
 }return E_FAIL;
}
struct Dialogs {
 DWORD pid;std::vector<HWND> windows;
 static BOOL CALLBACK Top(HWND window,LPARAM parameter){auto self=(Dialogs*)parameter;DWORD pid=0;GetWindowThreadProcessId(window,&pid);wchar_t cls[64]{};GetClassNameW(window,cls,64);if(pid==self->pid&&!wcscmp(cls,L"#32770")&&IsWindowVisible(window))self->windows.push_back(window);return TRUE;}
};
static std::wstring Text(HWND window){wchar_t text[1024]{};DWORD_PTR result=0;SendMessageTimeoutW(window,WM_GETTEXT,1024,(LPARAM)text,SMTO_ABORTIFHUNG|SMTO_BLOCK,300,&result);return text;}
static std::wstring Plain(std::wstring text){text.erase(std::remove(text.begin(),text.end(),L'&'),text.end());return text;}
struct Controls {
 std::vector<HWND> all;static BOOL CALLBACK Child(HWND w,LPARAM p){((Controls*)p)->all.push_back(w);return TRUE;}
};
#include "ie9_download_ui.h"
struct PopupMenus {
 DWORD pid=0;std::vector<HWND> windows;static BOOL CALLBACK Top(HWND w,LPARAM p){auto self=(PopupMenus*)p;DWORD owner=0;GetWindowThreadProcessId(w,&owner);wchar_t cls[64]{};GetClassNameW(w,cls,64);if((!self->pid||owner==self->pid)&&!wcscmp(cls,L"#32768")&&IsWindowVisible(w))self->windows.push_back(w);return TRUE;}
};
static bool ActivatePrivateDialog(HWND dialog,HWND button){
 DWORD target=GetWindowThreadProcessId(dialog,nullptr),own=GetCurrentThreadId();
 if(!AttachThreadInput(own,target,TRUE))return false;
 SetActiveWindow(dialog);SetFocus(button);GUITHREADINFO info{sizeof(info)};
 if(visibleTest)SetForegroundWindow(dialog);
 bool active=GetGUIThreadInfo(target,&info)&&info.hwndActive==dialog;
 // Keep activation scoped to the test desktop; never alter IE's safety guard.
 return active;
}
static bool DownloadBytesMatch(const std::wstring& output,DWORD expectedSize){
 HANDLE file=CreateFileW(output.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 BYTE block[4096];DWORD total=0,read=0;bool match=true;
 while(ReadFile(file,block,sizeof(block),&read,nullptr)&&read){
  if(total>expectedSize||read>expectedSize-total){match=false;break;}
  for(DWORD i=0;i<read;i++)if(block[i]!=(expectedDownloadBytes.empty()?(BYTE)(((total+i)*31+17)%256):expectedDownloadBytes[total+i])){match=false;break;}
  total+=read;if(!match)break;
 }
 CloseHandle(file);return match&&total==expectedSize;
}
static bool Download(HDESK desktop,DWORD pid,const std::wstring& output,bool cancel,std::wofstream& log,DWORD expectedSize=65536,bool defaultSave=false){
 if(!expectedDownloadBytes.empty())expectedSize=(DWORD)expectedDownloadBytes.size();
 if(manualSave){
  log<<L"MANUAL_SAVE_WAIT="<<output<<L"\n";log.flush();DWORD start=GetTickCount();
  bool entered=false;
  while(GetTickCount()-start<600000){
   if(!entered){Dialogs dialogs{pid};EnumDesktopWindows(desktop,Dialogs::Top,(LPARAM)&dialogs);for(HWND dialog:dialogs.windows)if(Text(dialog)==L"Save As"){
    HWND filename=GetDlgItem(dialog,0x480);if(!filename)filename=GetDlgItem(dialog,0x47c);
    if(filename){DWORD_PTR ok=0;SendMessageTimeoutW(filename,WM_SETTEXT,0,(LPARAM)output.c_str(),SMTO_ABORTIFHUNG,1000,&ok);PostMessageW(dialog,WM_COMMAND,IDOK,0);log<<L"MANUAL_SAVE_PICKER_COMPLETED="<<output<<L"\n";log.flush();entered=true;}
   }}
   WIN32_FILE_ATTRIBUTE_DATA data{};if(GetFileAttributesExW(output.c_str(),GetFileExInfoStandard,&data)&&!data.nFileSizeHigh&&data.nFileSizeLow==expectedSize&&(!ie9Downloads||DownloadBytesMatch(output,expectedSize))){log<<L"DOWNLOAD_SAVED_SIZE="<<data.nFileSizeLow<<L"\n";return true;}Pump(100);
  }return false;
 }
 bool savePressed=false,pathEntered=false,cancelPressed=false,infoClicked=false,allowClicked=false,describedIE9=false,saveOptions=false;DWORD start=GetTickCount(),ie9BarSeen=0;
 while(GetTickCount()-start<(expectedSize>4194304?60000:20000)){
  HWND ie9Bar=ie9Downloads?IE9DownloadBar(desktop,pid):nullptr;
  if(ie9Bar){
   if(!ie9BarSeen)ie9BarSeen=GetTickCount();
   if(cancel&&!cancelPressed&&GetTickCount()-ie9BarSeen>=2200&&IE9DownloadAction(desktop,pid,L"Cancel",log,false))cancelPressed=true;
   else if(!cancel&&!saveOptions&&GetTickCount()-ie9BarSeen>=2200&&IE9DownloadAction(desktop,pid,defaultSave?L"Save":L"Save options",log,false)){saveOptions=true;if(defaultSave){savePressed=true;pathEntered=true;}}
   else if(!describedIE9)IE9DownloadAction(desktop,pid,nullptr,log,true);
   describedIE9=true;
  }
  if(!infoClicked){struct FindInfo {DWORD pid;HWND button=nullptr;
   static BOOL CALLBACK Child(HWND w,LPARAM p){auto self=(FindInfo*)p;wchar_t cls[64]{};GetClassNameW(w,cls,64);if(!wcscmp(cls,L"Button")&&Text(w).find(L"blocked this site from downloading")!=std::wstring::npos)self->button=w;return TRUE;}
   static BOOL CALLBACK Top(HWND w,LPARAM p){auto self=(FindInfo*)p;DWORD owner=0;GetWindowThreadProcessId(w,&owner);if(owner==self->pid)EnumChildWindows(w,Child,p);return TRUE;}
  }info{pid};EnumDesktopWindows(desktop,FindInfo::Top,(LPARAM)&info);if(info.button){log<<L"DOWNLOAD_INFOBAR=original block prompt\n";PostMessageW(info.button,BM_CLICK,0,0);infoClicked=true;}}
  if(!allowClicked){PopupMenus menus{pid};EnumDesktopWindows(desktop,PopupMenus::Top,(LPARAM)&menus);for(HWND menu:menus.windows){IAccessible* accessible=nullptr;if(SUCCEEDED(AccessibleObjectFromWindow(menu,OBJID_CLIENT,IID_IAccessible,(void**)&accessible))){LONG count=0;accessible->get_accChildCount(&count);for(LONG i=1;i<=count;i++){VARIANT child{};child.vt=VT_I4;child.lVal=i;BSTR name=nullptr;if(SUCCEEDED(accessible->get_accName(child,&name))){std::wstring text=Take(name);log<<L"DOWNLOAD_MENU="<<text<<L"\n";if(text.find(L"Download File")!=std::wstring::npos||text.find(L"Save Target As")!=std::wstring::npos||(saveOptions&&(Plain(text)==L"Save as"||Plain(text)==L"Save As"))){PostMessageW(menu,WM_KEYDOWN,VK_HOME,0);for(LONG step=1;step<i;step++)PostMessageW(menu,WM_KEYDOWN,VK_DOWN,0);PostMessageW(menu,WM_KEYDOWN,VK_RETURN,0);log<<L"DOWNLOAD_MENU_KEYBOARD child="<<i<<L"\n";allowClicked=true;}}}accessible->Release();}}}
  Dialogs dialogs{pid};EnumDesktopWindows(desktop,Dialogs::Top,(LPARAM)&dialogs);
  for(HWND dialog:dialogs.windows){
   Controls controls;EnumChildWindows(dialog,Controls::Child,(LPARAM)&controls);std::wstring title=Text(dialog);
   if(!cancel&&!pathEntered&&(title==L"Save As"||title==L"Save File")){
    HWND filename=GetDlgItem(dialog,0x480);if(!filename)filename=GetDlgItem(dialog,0x47c);if(!filename)for(HWND c:controls.all){wchar_t cls[64]{};GetClassNameW(c,cls,64);if(!wcscmp(cls,L"Edit")&&IsWindowVisible(c)){filename=c;break;}}
    if(filename){DWORD_PTR ok=0;SendMessageTimeoutW(filename,WM_SETTEXT,0,(LPARAM)output.c_str(),SMTO_ABORTIFHUNG,1000,&ok);log<<L"SAVE_PATH="<<output<<L" control="<<GetDlgCtrlID(filename)<<L"\n";PostMessageW(dialog,WM_COMMAND,IDOK,0);pathEntered=true;savePressed=true;continue;}
   }
   if(!savePressed&&!cancelPressed){for(HWND c:controls.all){wchar_t cls[64]{};GetClassNameW(c,cls,64);std::wstring text=Plain(Text(c));
    if(!wcscmp(cls,L"Button")&&IsWindowEnabled(c)&&((cancel&&text==L"Cancel")||(!cancel&&(text==L"Save"||text==L"Save...")))){
     DWORD dialogPid=0;DWORD dialogThread=GetWindowThreadProcessId(dialog,&dialogPid);
     bool active=ActivatePrivateDialog(dialog,c);log<<L"DOWNLOAD_DIALOG="<<title<<L" button="<<text<<L" id="<<GetDlgCtrlID(c)<<L" active="<<active<<L" hwnd="<<dialog<<L" pid="<<dialogPid<<L" thread="<<dialogThread<<L" proc="<<std::hex<<GetWindowLongW(dialog,DWLP_DLGPROC)<<std::dec<<L"\n";
     if(!cancel&&GetForegroundWindow()!=dialog){
      AttachThreadInput(GetCurrentThreadId(),dialogThread,FALSE);requiresForeground=true;
      log<<L"SAVE_REQUIRES_REAL_FOREGROUND_INTERACTION=1\n";return false;
     }
     // Honor IE's original CDialogActivateGuard delay; never patch the guard.
     Pump(2200);
     DWORD_PTR result=0;SetLastError(0);BOOL sent=SendMessageTimeoutW(dialog,WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(c),BN_CLICKED),(LPARAM)c,SMTO_ABORTIFHUNG,2000,&result);log<<L"DIALOG_COMMAND sent="<<sent<<L" result="<<result<<L" error="<<GetLastError()<<L"\n";
     AttachThreadInput(GetCurrentThreadId(),dialogThread,FALSE);
     Pump(250);log.flush();
     if(cancel)cancelPressed=true;else savePressed=true;break;
    }
   }}else if(savePressed&&!pathEntered&&title.find(L"Save")!=std::wstring::npos){
    HWND filename=GetDlgItem(dialog,0x480);if(!filename)filename=GetDlgItem(dialog,0x47c);
    if(!filename)for(HWND c:controls.all){wchar_t cls[64]{};GetClassNameW(c,cls,64);if(!wcscmp(cls,L"Edit")&&IsWindowVisible(c)){filename=c;break;}}
    if(filename){DWORD_PTR ok=0;SendMessageTimeoutW(filename,WM_SETTEXT,0,(LPARAM)output.c_str(),SMTO_ABORTIFHUNG,1000,&ok);log<<L"SAVE_PATH="<<output<<L" control="<<GetDlgCtrlID(filename)<<L"\n";PostMessageW(dialog,WM_COMMAND,IDOK,0);pathEntered=true;}
   }
  }
  if(cancelPressed){Pump(500);Dialogs remaining{pid};EnumDesktopWindows(desktop,Dialogs::Top,(LPARAM)&remaining);if(remaining.windows.empty()&&(!ie9Downloads||!IE9DownloadBar(desktop,pid))){log<<L"DOWNLOAD_CANCELLED=1\n";return true;}}
  if(pathEntered){WIN32_FILE_ATTRIBUTE_DATA data{};if(GetFileAttributesExW(output.c_str(),GetFileExInfoStandard,&data)&&!data.nFileSizeHigh&&data.nFileSizeLow==expectedSize&&(!ie9Downloads||DownloadBytesMatch(output,expectedSize))){log<<L"DOWNLOAD_SAVED_SIZE="<<data.nFileSizeLow<<L" IE9_BYTES_VERIFIED="<<ie9Downloads<<L"\n";return true;}}
  Pump(100);
 }
 Dialogs dialogs{pid};EnumDesktopWindows(desktop,Dialogs::Top,(LPARAM)&dialogs);for(HWND dialog:dialogs.windows){log<<L"DIALOG_TIMEOUT="<<Text(dialog)<<L"\n";Controls controls;EnumChildWindows(dialog,Controls::Child,(LPARAM)&controls);for(HWND c:controls.all){wchar_t cls[64]{};GetClassNameW(c,cls,64);log<<L" CONTROL "<<cls<<L" id="<<GetDlgCtrlID(c)<<L" text="<<Text(c)<<L"\n";}}
 return false;
}
int wmain(int argc,wchar_t** argv){
 if(argc<6)return 2;std::wstring exe=argv[1],report=argv[2],base=argv[3],scenario=argv[4],output=argv[5];int cycles=argc>6?_wtoi(argv[6]):30;
 ie9Downloads=exe.find(L"ie9-private")!=std::wstring::npos;
 for(int i=7;i<argc;i++)if(!wcscmp(argv[i],L"--visible"))visibleTest=true;
 for(int i=7;i<argc;i++)if(!wcscmp(argv[i],L"--manual-save"))manualSave=true;
 for(int i=7;i<argc;i++)if(wcsncmp(argv[i],L"--expected-fixture=",19)==0){
  std::ifstream input(argv[i]+19,std::ios::binary|std::ios::ate);if(!input)return 2;
  auto length=input.tellg();if(length<=0||length>64*1024*1024)return 2;input.seekg(0);expectedDownloadBytes.resize((size_t)length);
  if(!input.read((char*)expectedDownloadBytes.data(),length))return 2;
 }
 if(base.rfind(L"http://127.0.0.1:",0)!=0||cycles<1||cycles>500)return 2;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 std::wofstream log(report);operationLog=&log;std::wstring desktopName=L"IEFunctional_"+std::to_wstring(GetCurrentProcessId());HDESK desktop=visibleTest?GetThreadDesktop(GetCurrentThreadId()):CreateDesktopW(desktopName.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);if(!desktop)return 3;
 HANDLE job=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return 4;
 STARTUPINFOW si{sizeof(si)};si.lpDesktop=visibleTest?nullptr:desktopName.data();si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWNORMAL;PROCESS_INFORMATION pi{};std::wstring cwd=exe.substr(0,exe.find_last_of(L"\\/")),command=L"\""+exe+L"\" -nomerge \""+base+L"/page-a.html\"";
 if(exe.find(L"ie7-private")!=std::wstring::npos)command=L"\""+exe+L"\" -new \""+base+L"/page-a.html\"";
 if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,cwd.c_str(),&si,&pi))return 5;
 if(!AssignProcessToJobObject(job,pi.hProcess)){TerminateProcess(pi.hProcess,1);return 6;}ResumeThread(pi.hThread);
 bool passed=false;HDESK previous=GetThreadDesktop(GetCurrentThreadId());
 if(SetThreadDesktop(desktop)&&SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))){
  passed=WaitPage(desktop,pi.dwProcessId,L"PAGE_A",log);IWebBrowser2* browser=passed?FindBrowser(desktop,pi.dwProcessId,L"PAGE_A"):nullptr;passed=passed&&browser;
  if(passed&&scenario==L"navigation"){
   passed=SUCCEEDED(Click(desktop,pi.dwProcessId,L"PAGE_A",L"next"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_B",log);
   if(passed)passed=SUCCEEDED(browser->GoBack())&&WaitPage(desktop,pi.dwProcessId,L"PAGE_A",log);
   if(passed)passed=SUCCEEDED(browser->GoForward())&&WaitPage(desktop,pi.dwProcessId,L"PAGE_B",log);
   if(passed)passed=SUCCEEDED(Navigate(browser,base+L"/redirect"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_REDIRECT",log);
   if(passed)passed=SUCCEEDED(Navigate(browser,base+L"/missing"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_MISSING",log);
   if(passed)passed=SUCCEEDED(Click(desktop,pi.dwProcessId,L"PAGE_MISSING",L"submit"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_FORM",log);
  }else if(passed&&scenario==L"tabs"){
   passed=SUCCEEDED(Navigate(browser,base+L"/page-b.html",navOpenInNewTab))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_B",log);
   if(passed)passed=SUCCEEDED(Navigate(browser,base+L"/page-c.html",navOpenInBackgroundTab))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_C",log);
   auto pages=ReadPages(desktop,pi.dwProcessId);log<<L"TAB_DOCUMENTS="<<pages.pages.size()<<L"\n";passed=passed&&pages.pages.size()==3;
   if(passed)passed=SUCCEEDED(Navigate(browser,base+L"/page-d.html"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_D",log)&&WaitPage(desktop,pi.dwProcessId,L"PAGE_B",log)&&WaitPage(desktop,pi.dwProcessId,L"PAGE_C",log);
   if(passed){IWebBrowser2* second=FindBrowser(desktop,pi.dwProcessId,L"PAGE_B");HRESULT hr=second?second->Quit():E_NOINTERFACE;if(second)second->Release();Pump(500);auto remaining=ReadPages(desktop,pi.dwProcessId);log<<L"CLOSE_TAB hr="<<std::hex<<hr<<std::dec<<L" remaining="<<remaining.pages.size()<<L"\n";passed=SUCCEEDED(hr)&&remaining.pages.size()==2&&WaitPage(desktop,pi.dwProcessId,L"PAGE_D",log)&&WaitPage(desktop,pi.dwProcessId,L"PAGE_C",log);}
  }else if(passed&&scenario==L"refresh"){
   int sequence=0;passed=WaitPage(desktop,pi.dwProcessId,L"PAGE_A",log,&sequence);
   for(int i=0;passed&&i<cycles;i++){VARIANT level{};level.vt=VT_I4;level.lVal=i%2?3:0;HRESULT hr=browser->Refresh2(&level);passed=SUCCEEDED(hr)&&WaitPage(desktop,pi.dwProcessId,L"PAGE_A",log,&sequence);log<<L"REFRESH="<<i+1<<L" hr="<<std::hex<<hr<<std::dec<<L" passed="<<passed<<L"\n";}
  }else if(passed&&(scenario.rfind(L"download-save",0)==0||scenario==L"download-cancel")){
   bool cancel=scenario==L"download-cancel",large=scenario==L"download-save-large",saveDefault=scenario==L"download-save-default";
   const wchar_t* link=cancel?L"slow-download":large?L"large-download":saveDefault?L"default-download":scenario==L"download-save-zip"?L"zip-download":L"download";
   passed=(manualSave||SUCCEEDED(Click(desktop,pi.dwProcessId,L"PAGE_A",link,true,scenario==L"download-save-target")))&&Download(desktop,pi.dwProcessId,output,cancel,log,large?4194304:65536,saveDefault);
   if(passed&&scenario==L"download-save-repeat"){
    passed=SUCCEEDED(Navigate(browser,base+L"/page-b.html"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_B",log)&&SUCCEEDED(Navigate(browser,base+L"/page-a.html"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_A",log);
    if(passed)passed=SUCCEEDED(Click(desktop,pi.dwProcessId,L"PAGE_A",L"repeat-download",true))&&Download(desktop,pi.dwProcessId,output+L".second.bin",false,log);
   }
   if(passed){
    int sequence=0;passed=SUCCEEDED(Navigate(browser,base+L"/page-b.html"))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_B",log,&sequence);
    if(passed){VARIANT level{};level.vt=VT_I4;level.lVal=3;passed=SUCCEEDED(browser->Refresh2(&level))&&WaitPage(desktop,pi.dwProcessId,L"PAGE_B",log,&sequence);}
    log<<L"AFTER_DOWNLOAD_NAVIGATION_AND_REFRESH="<<passed<<L"\n";
   }
  }else if(scenario!=L"navigation"&&scenario!=L"tabs"&&scenario!=L"refresh")passed=false;
  if(browser)browser->Release();CoUninitialize();SetThreadDesktop(previous);
 }
 BOOL debugged=TRUE;CheckRemoteDebuggerPresent(pi.hProcess,&debugged);DWORD exit=0;GetExitCodeProcess(pi.hProcess,&exit);passed=passed&&!debugged&&exit==STILL_ACTIVE;
 if(!passed){HANDLE file=CreateFileW((report+L".hang.dmp").c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);if(file!=INVALID_HANDLE_VALUE){BOOL dumped=MiniDumpWriteDump(pi.hProcess,pi.dwProcessId,file,(MINIDUMP_TYPE)(MiniDumpWithThreadInfo|MiniDumpWithIndirectlyReferencedMemory),nullptr,nullptr,nullptr);log<<L"HANG_DUMP="<<dumped<<L" error="<<GetLastError()<<L"\n";CloseHandle(file);}}
 log<<L"DEBUGGER_ATTACHED="<<debugged<<L" PROCESS_EXIT="<<std::hex<<exit<<std::dec<<L" VERIFIED="<<passed<<L"\n";log.flush();
 DesktopSnapshot snapshot{desktop,report,pi.dwProcessId};snapshot.localMarker=exe.find(L"ie9-private")!=std::wstring::npos?L"LOCAL_PAGE_MARKER_9_8112":exe.find(L"ie7-private")!=std::wstring::npos?L"LOCAL_PAGE_MARKER_7_5730":L"LOCAL_PAGE_MARKER_8_6001";snapshot.Run();
 HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pi.dwProcessId);if(modules!=INVALID_HANDLE_VALUE){MODULEENTRY32W entry{sizeof(entry)};if(Module32FirstW(modules,&entry))do{log<<L"MODULE "<<entry.szExePath<<L"\n";}while(Module32NextW(modules,&entry));CloseHandle(modules);}
 std::ofstream result(report+L".result.json");result<<"{\"verification_passed\":"<<(passed?"true":"false")<<",\"debugger_attached\":"<<(debugged?"true":"false")<<",\"process_exit\":"<<exit<<",\"requires_foreground\":"<<(requiresForeground?"true":"false")<<"}\n";
 TerminateJobObject(job,0);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseHandle(job);if(!visibleTest)CloseDesktop(desktop);return passed?0:1;
}
