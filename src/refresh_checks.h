#pragma once
#include <commctrl.h>
#include <docobj.h>
#include <exdisp.h>
#include <servprov.h>

struct RefreshWindows {
 DWORD pid;HWND frame=nullptr,server=nullptr,toolbar=nullptr;int command=0;HANDLE process=nullptr;
 static BOOL CALLBACK Child(HWND window,LPARAM param){auto self=(RefreshWindows*)param;wchar_t cls[64]{};GetClassNameW(window,cls,64);if(!wcscmp(cls,L"Internet Explorer_Server"))self->server=window;
  if(self->process&&!wcscmp(cls,L"ToolbarWindow32")){
   DWORD_PTR buttons=0;SendMessageTimeoutW(window,TB_BUTTONCOUNT,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,300,&buttons);int count=(int)buttons;
   if(count>=5&&count<=40){void* remote=VirtualAllocEx(self->process,nullptr,1024,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(remote){for(int i=0;i<count;i++){TBBUTTON button{};SIZE_T bytes=0;DWORD_PTR ok=0;SendMessageTimeoutW(window,TB_GETBUTTON,i,(LPARAM)remote,SMTO_ABORTIFHUNG,500,&ok);
     if(ok&&ReadProcessMemory(self->process,remote,&button,sizeof(button),&bytes)&&button.iBitmap==3&&!(button.fsStyle&BTNS_SEP)){self->toolbar=window;self->command=button.idCommand;}
    }VirtualFreeEx(self->process,remote,0,MEM_RELEASE);}
   }
  }return TRUE;}
 static BOOL CALLBACK Top(HWND window,LPARAM param){auto self=(RefreshWindows*)param;DWORD pid=0;GetWindowThreadProcessId(window,&pid);wchar_t cls[64]{};GetClassNameW(window,cls,64);if(pid==self->pid&&!wcscmp(cls,L"IEFrame")){self->frame=window;EnumChildWindows(window,Child,param);}return TRUE;}
};
static bool RefreshCheck(HDESK desktop,DWORD pid,HANDLE process,int count,std::wofstream& log,int delay=350,bool key=false,bool focusDocument=false){
 bool passed=true;
 std::thread worker([&]{
  if(!SetThreadDesktop(desktop)){passed=false;return;}CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
  for(int i=0;i<count;i++){
   RefreshWindows windows{pid};windows.process=process;EnumDesktopWindows(desktop,RefreshWindows::Top,(LPARAM)&windows);
   if(focusDocument&&windows.server){DWORD target=GetWindowThreadProcessId(windows.server,nullptr),own=GetCurrentThreadId();if(AttachThreadInput(own,target,TRUE)){SetFocus(windows.server);AttachThreadInput(own,target,FALSE);}}
   DWORD_PTR result=0;HRESULT hr=E_FAIL;
   if(key&&windows.server){log<<L"REFRESH_KEY=F5\n";hr=PostMessageW(windows.server,WM_KEYDOWN,VK_F5,0x003f0001)?S_OK:E_FAIL;PostMessageW(windows.server,WM_KEYUP,VK_F5,0xc03f0001);}
   else if(windows.toolbar&&windows.command){log<<L"REFRESH_TOOLBAR_COMMAND="<<windows.command<<L"\n";hr=PostMessageW(GetParent(windows.toolbar),WM_COMMAND,MAKEWPARAM(windows.command,0),(LPARAM)windows.toolbar)?S_OK:E_FAIL;}
   else if(windows.server&&SendMessageTimeoutW(windows.server,RegisterWindowMessageW(L"WM_HTML_GETOBJECT"),0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,1500,&result)){
    IHTMLDocument2* doc=nullptr;hr=ObjectFromLresult((LRESULT)result,IID_IHTMLDocument2,0,(void**)&doc);
    if(SUCCEEDED(hr)&&doc){IServiceProvider* services=nullptr;hr=doc->QueryInterface(IID_IServiceProvider,(void**)&services);
     if(SUCCEEDED(hr)){IWebBrowser2* browser=nullptr;hr=services->QueryService(IID_IWebBrowserApp,IID_IWebBrowser2,(void**)&browser);
      if(SUCCEEDED(hr)){VARIANT input{};input.vt=VT_I4;input.lVal=(i%2)?OLECMDIDF_REFRESH_COMPLETELY:OLECMDIDF_REFRESH_NORMAL;hr=browser->Refresh2(&input);browser->Release();}services->Release();}doc->Release();
    }
   }
   Sleep(delay);DWORD exit=0;GetExitCodeProcess(process,&exit);
   log<<L"REFRESH "<<i+1<<L" hr=0x"<<std::hex<<hr<<L" process_exit=0x"<<exit<<std::dec<<L"\n";log.flush();
   if(FAILED(hr)||exit!=STILL_ACTIVE){passed=false;break;}
  }CoUninitialize();
 });worker.join();return passed;
}
