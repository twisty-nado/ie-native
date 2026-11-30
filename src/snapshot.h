#pragma once
#include <windows.h>
#include <fstream>
#include <vector>
#include <string>
#include <oleacc.h>
#include <mshtml.h>

static BOOL SnapshotPrintWindow(HWND window,HDC dc){
 OSVERSIONINFOW host{sizeof(host)};GetVersionExW(&host);
 UINT flags=host.dwMajorVersion<6||(host.dwMajorVersion==6&&host.dwMinorVersion<2)?0:2;
 wchar_t type[64]{};GetClassNameW(window,type,_countof(type));if(!wcscmp(type,L"IENativeWizard"))flags=0;
 return PrintWindow(window,dc,flags);
}

struct DesktopSnapshot {
 HDESK desktop;std::wstring report;DWORD pid;
 bool visibleFrame=false,documentComplete=false,localPagePassed=false;
 std::wstring localMarker=L"LOCAL_PAGE_MARKER_6_2600";
 struct ChildContext {DesktopSnapshot* snapshot;std::wofstream* output;};
 static void Document(HWND window,std::wofstream& out,DesktopSnapshot* snapshot){
  DWORD_PTR result=0;UINT message=RegisterWindowMessageW(L"WM_HTML_GETOBJECT");
  if(!SendMessageTimeoutW(window,message,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,1500,&result)){out<<L" DOCUMENT: message timeout\n";return;}
  IHTMLDocument2* doc=nullptr;HRESULT hr=ObjectFromLresult((LRESULT)result,IID_IHTMLDocument2,0,(void**)&doc);
  out<<L" DOCUMENT ObjectFromLresult=0x"<<std::hex<<hr<<std::dec<<L"\n";
  if(SUCCEEDED(hr)&&doc){
   BSTR text=nullptr;if(SUCCEEDED(doc->get_title(&text))){out<<L" DOCUMENT title="<<(text?text:L"")<<L"\n";SysFreeString(text);}
   if(SUCCEEDED(doc->get_readyState(&text))){out<<L" DOCUMENT readyState="<<(text?text:L"")<<L"\n";snapshot->documentComplete=text&&std::wstring(text)==L"complete";SysFreeString(text);}
   IHTMLElement* body=nullptr;if(SUCCEEDED(doc->get_body(&body))&&body){
    if(SUCCEEDED(body->get_innerText(&text))){
     out<<L" DOCUMENT body="<<(text?text:L"")<<L"\n";std::wstring bodyText=text?text:L"";
     snapshot->localPagePassed=bodyText.find(snapshot->localMarker)!=std::wstring::npos&&bodyText.find(L"SCRIPT_MARKER_PASSED: 42")!=std::wstring::npos;
     SysFreeString(text);
    }body->Release();
   }doc->Release();
  }
 }
 static BOOL CALLBACK Child(HWND window,LPARAM param){
  auto context=(ChildContext*)param;auto out=context->output;wchar_t cls[128]{},text[512]{};
  GetClassNameW(window,cls,128);GetWindowTextW(window,text,512);
  DWORD_PTR result=0;SendMessageTimeoutW(window,WM_GETTEXT,512,(LPARAM)text,SMTO_ABORTIFHUNG|SMTO_BLOCK,300,&result);
  RECT r{};GetWindowRect(window,&r);
  *out<<L" CHILD "<<cls<<L" title="<<text<<L" rect="<<r.left<<L","<<r.top<<L","<<r.right<<L","<<r.bottom<<L"\n";
  if(!wcscmp(cls,L"ToolbarWindow32")&&!wcscmp(text,L"Page Control")){
   DWORD_PTR count=0,size=0,padding=0;SendMessageTimeoutW(window,WM_USER+24,0,0,SMTO_ABORTIFHUNG,300,&count);SendMessageTimeoutW(window,WM_USER+58,0,0,SMTO_ABORTIFHUNG,300,&size);SendMessageTimeoutW(window,WM_USER+86,0,0,SMTO_ABORTIFHUNG,300,&padding);
   *out<<L" PAGE_CONTROL count="<<count<<L" buttonSize="<<LOWORD(size)<<L","<<HIWORD(size)<<L" padding="<<LOWORD(padding)<<L","<<HIWORD(padding)<<L"\n";
   DWORD pid=0;GetWindowThreadProcessId(window,&pid);HANDLE process=OpenProcess(PROCESS_VM_OPERATION|PROCESS_VM_READ|PROCESS_VM_WRITE,FALSE,pid);
   if(process){void* remote=VirtualAllocEx(process,nullptr,sizeof(RECT),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(remote){for(DWORD_PTR i=0;i<count&&i<16;i++){DWORD_PTR ok=0;RECT item{};SIZE_T read=0;SendMessageTimeoutW(window,WM_USER+29,i,(LPARAM)remote,SMTO_ABORTIFHUNG,300,&ok);if(ok&&ReadProcessMemory(process,remote,&item,sizeof(item),&read))*out<<L" PAGE_CONTROL item="<<i<<L" rect="<<item.left<<L","<<item.top<<L","<<item.right<<L","<<item.bottom<<L"\n";}VirtualFreeEx(process,remote,0,MEM_RELEASE);}CloseHandle(process);}
  }
  if(std::wstring(cls)==L"Internet Explorer_Server")Document(window,*out,context->snapshot);
  return TRUE;
 }
 static BOOL CALLBACK Window(HWND window,LPARAM param){
  auto self=(DesktopSnapshot*)param;DWORD owner=0;GetWindowThreadProcessId(window,&owner);if(owner!=self->pid)return TRUE;
  wchar_t cls[128]{},title[512]{};GetClassNameW(window,cls,128);GetWindowTextW(window,title,512);
  std::wofstream out(self->report+L".windows.txt",std::ios::app);
  RECT r{};GetWindowRect(window,&r);
  out<<L"TOP "<<cls<<L" title="<<title<<L" visible="<<IsWindowVisible(window)<<L" rect="<<r.left<<L","<<r.top<<L","<<r.right<<L","<<r.bottom<<L"\n";
  if(std::wstring(cls)!=L"IEFrame"&&std::wstring(cls)!=L"#32770"&&std::wstring(cls)!=L"IENativeWizard")return TRUE;
  if(std::wstring(cls)==L"IEFrame")self->visibleFrame=IsWindowVisible(window)!=FALSE;
  ChildContext context{self,&out};EnumChildWindows(window,Child,(LPARAM)&context);out.flush();
  int w=r.right-r.left,h=r.bottom-r.top;if(w<=0||h<=0||w>4096||h>4096)return TRUE;
  HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
  void* bits=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);if(!bitmap){DeleteDC(dc);return TRUE;}
  auto old=SelectObject(dc,bitmap);memset(bits,255,w*h*4);
  BOOL ok=SnapshotPrintWindow(window,dc);
  out<<L"PrintWindow completed="<<ok<<L"\n";
  if(ok){
   BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);file.bfSize=file.bfOffBits+w*h*4;
   std::ofstream image(self->report+(std::wstring(cls)==L"#32770"?L".dialog.bmp":L".bmp"),std::ios::binary);image.write((char*)&file,sizeof(file));image.write((char*)&info.bmiHeader,sizeof(info.bmiHeader));image.write((char*)bits,w*h*4);
  }
  SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);return TRUE;
 }
 void Run(){
  // Only the probe's private desktop is inspected. This thread never switches
  // the input desktop, activates a window or injects input.
  HDESK previous=GetThreadDesktop(GetCurrentThreadId());
  if(!SetThreadDesktop(desktop))return;
  CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
  EnumDesktopWindows(desktop,Window,(LPARAM)this);
  CoUninitialize();SetThreadDesktop(previous);
 }
};
