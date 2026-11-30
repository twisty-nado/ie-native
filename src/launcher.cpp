#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <fstream>
#include "build_version.h"
#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

namespace {
HINSTANCE instance;
HWND mainWindow, backButton, heading, intro, primary, secondary, tertiary, ie9Button, ie7VistaButton, statusText, footerText, closeButton;
HWND updateButton;
HFONT normalFont, headingFont;
HICON browserIcon;
UINT dpi = 96;
bool glassEnabled=false;
int page = 0;
int browserVersion = 6;
std::wstring root;
int S(int n) { return MulDiv(n, dpi, 96); }
bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }
std::wstring File(const wchar_t* tail) { return root + L"\\" + tail; }
std::wstring BrowserFolder(bool vistaUI=false){
 if(browserVersion==7&&vistaUI)return File(L"runtime\\ie7-private-vista-ui");
 auto folder=File((L"runtime\\ie"+std::to_wstring(browserVersion)+L"-private").c_str());
 if(browserVersion==9&&!Exists(folder+L"\\iexplore.exe"))return File(L"runtime\\ie9-private-view");
 return folder;
}
std::wstring BrowserName(){return L"Internet Explorer "+std::to_wstring(browserVersion);}
void Open(const std::wstring& path) { ShellExecuteW(mainWindow, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
void Fonts() {
 if(normalFont) DeleteObject(normalFont);
 if(headingFont) DeleteObject(headingFont);
 NONCLIENTMETRICSW m{sizeof(m)}; SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(m), &m, 0);
 m.lfMessageFont.lfHeight = -S(13); normalFont = CreateFontIndirectW(&m.lfMessageFont);
 m.lfMessageFont.lfHeight = -S(17); headingFont = CreateFontIndirectW(&m.lfMessageFont);
 for(HWND h : {backButton, intro, primary, secondary, tertiary, ie9Button, ie7VistaButton, statusText, footerText, closeButton,updateButton}) SendMessageW(h, WM_SETFONT, (WPARAM)normalFont, TRUE);
 SendMessageW(heading, WM_SETFONT, (WPARAM)headingFont, TRUE);
}
void Layout() {
 RECT r; GetClientRect(mainWindow, &r); int w=r.right, h=r.bottom;
 auto place=[](HWND c,int x,int y,int width,int height){MoveWindow(c,x,y,width,height,TRUE);};
 place(backButton,S(3),S(3),S(26),S(26));
 place(heading,S(38),S(54),w-S(76),S(28));
 place(intro,S(56),S(94),w-S(94),S(36));
 place(primary,S(50),S(142),w-S(88),S(62));
 place(secondary,S(50),S(216),w-S(88),S(60));
 place(statusText,S(56),S(298),w-S(94),S(78));
 if(page==2){place(primary,S(50),S(134),w-S(88),S(60));place(secondary,S(50),S(204),w-S(88),S(60));place(tertiary,S(50),S(274),w-S(88),S(60));place(statusText,S(56),S(348),w-S(94),S(38));}
 if(page==0){place(primary,S(50),S(132),w-S(88),S(50));place(secondary,S(50),S(186),w-S(88),S(50));place(tertiary,S(50),S(240),w-S(88),S(50));place(ie9Button,S(50),S(294),w-S(88),S(50));place(statusText,S(56),S(360),w-S(94),S(28));}
 if(page==1&&browserVersion==7){place(primary,S(50),S(132),w-S(88),S(58));place(ie7VistaButton,S(50),S(198),w-S(88),S(58));place(secondary,S(50),S(264),w-S(88),S(58));place(statusText,S(56),S(338),w-S(94),S(42));}
 ShowWindow(footerText,SW_HIDE);
 place(closeButton,w-S(82),h-S(32),S(70),S(23));
 place(updateButton,S(12),h-S(32),S(132),S(23));
 BOOL composed=FALSE;glassEnabled=SUCCEEDED(DwmIsCompositionEnabled(&composed))&&composed;
 MARGINS margins{0,0,glassEnabled?S(32):0,0}; DwmExtendFrameIntoClientArea(mainWindow,&margins);
 InvalidateRect(mainWindow,nullptr,TRUE);
}
HWND Control(const wchar_t* cls,const wchar_t* text,DWORD style,int id);
struct HeaderPaintResult {bool transparent=false,captionVisible=false;};
HeaderPaintResult PaintHeader(HDC dc,const RECT& header,bool glass){
 HeaderPaintResult result;HDC bufferDC=nullptr;BP_PAINTPARAMS bp{sizeof(bp)};bp.dwFlags=BPPF_ERASE;
 HPAINTBUFFER buffer=BeginBufferedPaint(dc,&header,BPBF_TOPDOWNDIB,&bp,&bufferDC);
 if(!buffer)return result;
 if(glass)BufferedPaintClear(buffer,&header);
 else FillRect(bufferDC,&header,GetSysColorBrush(COLOR_WINDOW));
 if(browserIcon)DrawIconEx(bufferDC,S(36),S(8),browserIcon,S(16),S(16),0,nullptr,DI_NORMAL);
 SelectObject(bufferDC,normalFont);SetBkMode(bufferDC,TRANSPARENT);SetTextColor(bufferDC,GetSysColor(COLOR_WINDOWTEXT));
 RECT title{S(58),0,header.right-S(12),S(32)};
 HTHEME theme=OpenThemeData(mainWindow,L"WINDOW");
 DTTOPTS opts{sizeof(opts)};opts.dwFlags=DTT_COMPOSITED|DTT_TEXTCOLOR;opts.crText=GetSysColor(COLOR_WINDOWTEXT);
 if(glass){opts.dwFlags|=DTT_GLOWSIZE;opts.iGlowSize=S(10);}
 if(theme){DrawThemeTextEx(theme,bufferDC,WP_CAPTION,CS_ACTIVE,L"IE Native",-1,DT_SINGLELINE|DT_VCENTER,&title,&opts);CloseThemeData(theme);}
 else DrawTextW(bufferDC,L"IE Native",-1,&title,DT_SINGLELINE|DT_VCENTER);
 if(!glass)BufferedPaintSetAlpha(buffer,&header,255);
 RGBQUAD* pixels=nullptr;int stride=0;
 if(SUCCEEDED(GetBufferedPaintBits(buffer,&pixels,&stride))&&pixels){
  int width=header.right-header.left,height=header.bottom-header.top;
  result.transparent=pixels[2*stride+width-3].rgbReserved==0;
  for(int y=title.top;y<title.bottom&&y<height;y++)for(int x=title.left;x<title.right&&x<width;x++)if(pixels[y*stride+x].rgbReserved){result.captionVisible=true;break;}
 }
 EndBufferedPaint(buffer,TRUE);return result;
}
struct BackPaintResult {int invalidTransparentPixels=0;bool buffered=false;};
BackPaintResult PaintBackButton(HDC dc,HWND button,const RECT& rect,UINT state,bool glass,bool legacyFocus=false){
 BackPaintResult result;HDC paintDC=dc,bufferDC=nullptr;HPAINTBUFFER buffer=nullptr;
 if(glass){BP_PAINTPARAMS bp{sizeof(bp)};bp.dwFlags=BPPF_ERASE;buffer=BeginBufferedPaint(dc,&rect,BPBF_TOPDOWNDIB,&bp,&bufferDC);if(buffer){paintDC=bufferDC;BufferedPaintClear(buffer,&rect);result.buffered=true;}}
 if(!buffer)FillRect(paintDC,&rect,GetSysColorBrush(COLOR_WINDOW));
 bool focused=(state&ODS_FOCUS)&&!(state&ODS_NOFOCUSRECT);
 HTHEME theme=OpenThemeData(button,L"Navigation");
 bool themed=theme!=nullptr;
 int st=!IsWindowEnabled(button)?NAV_BB_DISABLED:(state&ODS_SELECTED)?NAV_BB_PRESSED:((state&ODS_HOTLIGHT)||(!legacyFocus&&glass&&focused))?NAV_BB_HOT:NAV_BB_NORMAL;
 if(theme){DrawThemeBackground(theme,paintDC,NAV_BACKBUTTON,st,&rect,nullptr);CloseThemeData(theme);}
 else{RECT text=rect;DrawTextW(paintDC,L"\x2190",1,&text,DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(buffer)BufferedPaintSetAlpha(buffer,&rect,255);}
 // XOR focus rectangles write RGB without maintaining the glass DIB's alpha.
 // On glass use Navigation's native hot highlight as the keyboard focus cue;
 // keep the ordinary focus rectangle for an opaque/non-composited header.
 if(focused&&(!glass||legacyFocus||!themed))DrawFocusRect(paintDC,&rect);
 if(buffer){
  RGBQUAD* bits=nullptr;int stride=0;
  if(SUCCEEDED(GetBufferedPaintBits(buffer,&bits,&stride))&&bits)for(int y=0;y<rect.bottom-rect.top;y++)for(int x=0;x<rect.right-rect.left;x++){
   auto pixel=bits[y*stride+x];if(!pixel.rgbReserved&&(pixel.rgbRed||pixel.rgbGreen||pixel.rgbBlue))result.invalidTransparentPixels++;
  }
  EndBufferedPaint(buffer,TRUE);
 }
 return result;
}
void Page(int next) {
 page=next;EnableWindow(backButton,page!=0);
 // Recreate command links when navigating: changing an existing v6 control's
 // note can retain stale text in its themed backing store on some hosts.
 for(HWND control:{primary,secondary,tertiary,ie9Button,ie7VistaButton})if(control)DestroyWindow(control);
 primary=Control(L"BUTTON",L"",BS_COMMANDLINK|WS_TABSTOP,101);
 secondary=Control(L"BUTTON",L"",BS_COMMANDLINK|WS_TABSTOP,102);
 tertiary=Control(L"BUTTON",L"",BS_COMMANDLINK|WS_TABSTOP,104);
 ie9Button=Control(L"BUTTON",L"Internet Explorer 9",BS_COMMANDLINK|WS_TABSTOP,105);
 ie7VistaButton=Control(L"BUTTON",L"Run IE7 with Vista interface",BS_COMMANDLINK|WS_TABSTOP,106);
 for(HWND control:{primary,secondary,tertiary,ie9Button,ie7VistaButton})SendMessageW(control,WM_SETFONT,(WPARAM)normalFont,TRUE);
 SetWindowPos(primary,backButton,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 SetWindowPos(ie7VistaButton,primary,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 SetWindowPos(secondary,ie7VistaButton,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 SetWindowPos(tertiary,secondary,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 SetWindowPos(ie9Button,tertiary,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 bool hasIE9=Exists(File(L"runtime\\ie9-private\\iexplore.exe"))||Exists(File(L"runtime\\ie9-private-view\\iexplore.exe"));
 SendMessageW(ie9Button,BCM_SETNOTE,0,(LPARAM)(hasIE9?L"Original interface and engine  ·  Experimental":L"Experimental runtime not prepared"));
 EnableWindow(ie9Button,hasIE9);ShowWindow(ie9Button,page==0?SW_SHOW:SW_HIDE);
 OSVERSIONINFOW host{sizeof(host)};GetVersionExW(&host);
 bool modern=host.dwMajorVersion>6||(host.dwMajorVersion==6&&host.dwMinorVersion>=2);
 bool hasVistaUI=Exists(File(L"runtime\\ie7-private-vista-ui\\iexplore.exe"));
 SendMessageW(ie7VistaButton,BCM_SETNOTE,0,(LPARAM)(!modern?L"Windows 8 or later test option":!hasVistaUI?L"Alternative runtime not included":L"Alternative native theme  ·  Protected Mode off"));
 EnableWindow(ie7VistaButton,modern&&hasVistaUI);ShowWindow(ie7VistaButton,page==1&&browserVersion==7?SW_SHOW:SW_HIDE);
 bool hasExe=Exists(BrowserFolder()+L"\\iexplore.exe");
 SetWindowTextW(heading,page==0?L"Which Internet Explorer would you like to open?":page==1?BrowserName().c_str():(BrowserName()+L" debug options").c_str());
 SetWindowTextW(intro,page==0?L"Choose a browser to get started.":page==1?L"Open the original Internet Explorer browser.":L"Verify the browser, trace startup or inspect saved reports.");
 SetWindowTextW(primary,page==0?L"Internet Explorer 6":page==1?(L"Run "+BrowserName()).c_str():L"Verify normal launch in the background");
 SendMessageW(primary,BCM_SETNOTE,0,(LPARAM)(page==0?L"Original interface  ·  Ready to launch":page==1?L"Open the browser normally. It stays open until you close it.":L"Check the original window and document without attaching a debugger."));
 if(page==1&&browserVersion==7)SendMessageW(primary,BCM_SETNOTE,0,(LPARAM)L"Standard interface  ·  Existing compatibility option");
 EnableWindow(primary,page==0||hasExe);
 SetWindowTextW(secondary,page==0?L"Internet Explorer 7":page==1?L"Debug options":L"Trace browser startup");
 SendMessageW(secondary,BCM_SETNOTE,0,(LPARAM)(page==0?L"Original tabbed interface  ·  Ready to launch":page==1?L"Background checks, startup tracing and saved reports.":L"Run a 12-second debugger trace on a private desktop."));
 if(page==1&&browserVersion==7)SendMessageW(secondary,BCM_SETNOTE,0,(LPARAM)L"Background checks and startup tracing for the standard option.");
 EnableWindow(secondary,TRUE);
 SetWindowTextW(tertiary,page==0?L"Internet Explorer 8":L"Open reports");SendMessageW(tertiary,BCM_SETNOTE,0,(LPARAM)(page==0?L"Original tabbed interface  ·  Ready to launch":L"View verification results, captures and compatibility findings."));ShowWindow(tertiary,page!=1?SW_SHOW:SW_HIDE);EnableWindow(tertiary,TRUE);
 SetWindowTextW(statusText,page==0?L"Each version opens in its original window.":page==1?(hasExe?L"The browser stays open until you close it.":L"The private runtime is missing. Prepare it before launching."):L"Results are saved in the reports folder.");
 SetWindowTextW(footerText,L"IE Native  /  Native browser launcher");
 Layout();
 RedrawWindow(mainWindow,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
 InvalidateRect(backButton,nullptr,TRUE);
}
HWND Control(const wchar_t* cls,const wchar_t* text,DWORD style,int id) {
 return CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,0,0,0,0,mainWindow,(HMENU)(INT_PTR)id,instance,nullptr);
}
std::wstring BrowserEnvironment(bool vistaUI){
 std::wstring result;LPWCH inherited=GetEnvironmentStringsW();if(!inherited)return result;
 for(const wchar_t* value=inherited;*value;value+=wcslen(value)+1){
  if(!_wcsnicmp(value,L"IE_NATIVE_IE7_VISTA=",20)||!_wcsnicmp(value,L"IE_NATIVE_IE7_VISTA_UI_ONLY=",28)||!_wcsnicmp(value,L"IE_NATIVE_IE7_BROKER_CLASS=",27))continue;
  if(vistaUI&&!_wcsnicmp(value,L"IE_NATIVE_FORCE_XP=",19))continue;
  result.append(value);result.push_back(0);
 }
 FreeEnvironmentStringsW(inherited);
 if(vistaUI){result.append(L"IE_NATIVE_IE7_VISTA=1");result.push_back(0);result.append(L"IE_NATIVE_IE7_VISTA_UI_ONLY=1");result.push_back(0);}
 result.push_back(0);return result;
}
void RunBrowser(bool vistaUI=false){
 std::wstring cwd=BrowserFolder(vistaUI),exe=cwd+L"\\iexplore.exe";
 std::wstring args=L"\""+exe+L"\" -new about:blank";
 if(browserVersion>=8)args=L"\""+exe+L"\" -nomerge about:blank";
 STARTUPINFOW si{sizeof(si)};si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWNORMAL;PROCESS_INFORMATION pi{};
 std::wstring environment=BrowserEnvironment(vistaUI);
 if(environment.empty()){MessageBoxW(mainWindow,L"The browser environment could not be prepared.",L"IE Native",MB_OK|MB_ICONERROR);return;}
 if(!CreateProcessW(exe.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_UNICODE_ENVIRONMENT,environment.data(),cwd.c_str(),&si,&pi)){
  wchar_t message[256];swprintf_s(message,L"Internet Explorer %d could not start (Windows error %lu).",browserVersion,GetLastError());MessageBoxW(mainWindow,message,L"IE Native",MB_OK|MB_ICONERROR);return;
 }CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
 SetWindowTextW(statusText,(BrowserName()+(vistaUI?L" (Vista interface)":L"")+L" was launched. Close its window when you are finished.").c_str());
}
void Probe(bool trace) {
 const wchar_t* tool=trace?L"IEProbe.exe":L"IENormalTest.exe";
 std::wstring exe=File((std::wstring(L"build\\Release\\")+tool).c_str());
 if(!Exists(exe)) exe=File(tool);
 std::wstring report=File((L"reports\\ie"+std::to_wstring(browserVersion)+(trace?L"-startup-launcher.txt":L"-normal-launcher.txt")).c_str());
 std::wstring args=L"\""+BrowserFolder()+L"\\iexplore.exe\" \""+report+L"\"";
 HINSTANCE result=ShellExecuteW(mainWindow,L"open",exe.c_str(),args.c_str(),root.c_str(),SW_HIDE);
 if((INT_PTR)result<=32) MessageBoxW(mainWindow,L"IEProbe.exe could not be started. Build the diagnostic tool first.",L"IE Native",MB_OK|MB_ICONERROR);
 else SetWindowTextW(statusText,trace?L"Startup trace launched. Results will be saved under reports.":L"Background verification launched. Results will be saved under reports.");
}
void Updates(bool background){
 auto exe=File(L"tools\\IEUpdater.exe");if(!Exists(exe)){if(!background)MessageBoxW(mainWindow,L"Keep the complete installed build together to check for updates.",L"IE Native",MB_OK|MB_ICONINFORMATION);return;}
 std::wstring command=L"\""+exe+L"\" "+(background?L"--background ":L"")+L"--parent-pid="+std::to_wstring(GetCurrentProcessId());
 STARTUPINFOW startup{sizeof(startup)};startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;PROCESS_INFORMATION process{};
 if(CreateProcessW(exe.c_str(),&command[0],nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&startup,&process)){CloseHandle(process.hThread);CloseHandle(process.hProcess);}
 else if(!background)MessageBoxW(mainWindow,L"The updater could not be started.",L"IE Native",MB_OK|MB_ICONERROR);
}
LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
 switch(msg) {
 case WM_CREATE: {
  mainWindow=hwnd; HDC dc=GetDC(hwnd); dpi=GetDeviceCaps(dc,LOGPIXELSX); ReleaseDC(hwnd,dc);
  backButton=Control(L"BUTTON",L"Back",BS_OWNERDRAW|WS_TABSTOP,100);
  heading=Control(L"STATIC",L"",SS_LEFT,0); intro=Control(L"STATIC",L"",SS_LEFT,0);
  primary=Control(L"BUTTON",L"",BS_COMMANDLINK|WS_TABSTOP,101);
  secondary=Control(L"BUTTON",L"",BS_COMMANDLINK|WS_TABSTOP,102);
  tertiary=Control(L"BUTTON",L"",BS_COMMANDLINK|WS_TABSTOP,104);
  statusText=Control(L"STATIC",L"",SS_LEFT,0); footerText=Control(L"STATIC",L"",SS_LEFT,0);
  closeButton=Control(L"BUTTON",L"Close",BS_PUSHBUTTON|WS_TABSTOP,IDCANCEL);
  updateButton=Control(L"BUTTON",L"Check for updates",BS_PUSHBUTTON|WS_TABSTOP,107);
  SHSTOCKICONINFO icon{sizeof(icon)};
  browserIcon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(201),IMAGE_ICON,S(16),S(16),0);
  if(!browserIcon&&SUCCEEDED(SHGetStockIconInfo(SIID_WORLD,SHGSI_ICON|SHGSI_SMALLICON,&icon))) browserIcon=icon.hIcon;
  // Keep the standard caption buttons, but suppress caption text and icon.
  SetWindowLongPtrW(hwnd,GWL_EXSTYLE,GetWindowLongPtrW(hwnd,GWL_EXSTYLE)|WS_EX_DLGMODALFRAME);
  SetWindowTextW(hwnd,L"");
  Fonts(); Page(0); Layout(); return 0;
 }
 case WM_COMMAND:
  switch(LOWORD(wp)) {
  case 100: if(page) Page(page-1); break;
  case 101: if(page==0){browserVersion=6;Page(1);}else if(page==1)RunBrowser();else Probe(false);break;
  case 102: if(page==0){browserVersion=7;Page(1);}else if(page==1)Page(2);else Probe(true);break;
  case 104: if(page==0){browserVersion=8;Page(1);}else Open(File(L"reports"));break;
  case 105: if(page==0&&IsWindowEnabled(ie9Button)){browserVersion=9;Page(1);}break;
  case 106: if(page==1&&browserVersion==7&&IsWindowEnabled(ie7VistaButton))RunBrowser(true);break;
  case 107: Updates(false);break;
  case IDCANCEL: DestroyWindow(hwnd); break;
  } return 0;
 case WM_SIZE: Layout(); return 0;
 case WM_CTLCOLORBTN: {
  HWND control=(HWND)lp;
  if(control==primary||control==secondary||control==tertiary||control==ie9Button||control==ie7VistaButton){
   int color=IsWindowEnabled(control)?COLOR_WINDOW:COLOR_BTNFACE;
   SetBkColor((HDC)wp,GetSysColor(color)); return (LRESULT)GetSysColorBrush(color);
  }
  break;
 }
 case WM_DPICHANGED: {
  dpi=HIWORD(wp); auto r=(RECT*)lp; SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE); Fonts(); Layout(); return 0;
 }
 case WM_THEMECHANGED: case WM_DWMCOMPOSITIONCHANGED: Layout(); return 0;
 case WM_CTLCOLORSTATIC: {
  HDC dc=(HDC)wp; SetBkMode(dc,TRANSPARENT);
  SetTextColor(dc,(HWND)lp==heading ? RGB(0,70,140) : ((HWND)lp==statusText||(HWND)lp==footerText ? RGB(90,90,90):GetSysColor(COLOR_WINDOWTEXT)));
  return (LRESULT)GetSysColorBrush((HWND)lp==footerText ? COLOR_BTNFACE : COLOR_WINDOW);
 }
 case WM_DRAWITEM: {
  auto d=(DRAWITEMSTRUCT*)lp;
  if(d->CtlID!=100) break;
  PaintBackButton(d->hDC,d->hwndItem,d->rcItem,d->itemState,glassEnabled);
  return TRUE;
 }
 case WM_ERASEBKGND: return 1;
 case WM_PRINTCLIENT: case WM_PAINT: {
  PAINTSTRUCT ps{};bool printing=msg==WM_PRINTCLIENT;HDC dc=printing?(HDC)wp:BeginPaint(hwnd,&ps);RECT r; GetClientRect(hwnd,&r);
  RECT body{0,S(32),r.right,r.bottom};FillRect(dc,&body,GetSysColorBrush(COLOR_WINDOW));
  RECT header{0,0,r.right,S(32)};PaintHeader(dc,header,glassEnabled);
  RECT foot{0,r.bottom-S(42),r.right,r.bottom}; FillRect(dc,&foot,GetSysColorBrush(COLOR_BTNFACE));
  HPEN pen=CreatePen(PS_SOLID,1,RGB(220,220,220)); HGDIOBJ old=SelectObject(dc,pen);
  MoveToEx(dc,0,foot.top,nullptr); LineTo(dc,r.right,foot.top); MoveToEx(dc,0,S(32),nullptr);LineTo(dc,r.right,S(32));SelectObject(dc,old);DeleteObject(pen);
  if(!printing)EndPaint(hwnd,&ps);return 0;
 }
 case WM_DESTROY: if(browserIcon)DestroyIcon(browserIcon);DeleteObject(normalFont);DeleteObject(headingFont);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(hwnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int show) {
 BufferedPaintInit();
 instance=h; wchar_t path[32768]; GetModuleFileNameW(nullptr,path,32768); root=path; root=root.substr(0,root.find_last_of(L"\\/"));
 // Build output is <project>/build/Release; portable output sits beside runtime/.
 if(!Exists(File(L"runtime"))) {
  std::wstring parent=root.substr(0,root.find_last_of(L"\\/")); parent=parent.substr(0,parent.find_last_of(L"\\/"));
  if(Exists(parent+L"\\runtime")) root=parent;
 }
 INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&cc);
 WNDCLASSW wc{};wc.lpfnWndProc=WndProc;wc.hInstance=h;wc.lpszClassName=L"IENativeWizard";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(201));RegisterClassW(&wc);
 HDC dc=GetDC(nullptr);dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(nullptr,dc);
 RECT bounds{0,0,S(580),S(440)}; DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU;AdjustWindowRectEx(&bounds,style,FALSE,WS_EX_DLGMODALFRAME);
 HWND window=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,L"",style,CW_USEDEFAULT,CW_USEDEFAULT,bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,h,nullptr);
 if(!window)return 1;
 if(std::wstring(GetCommandLineW()).find(L"--verify-ui")!=std::wstring::npos){
  std::wofstream report(File(L"reports\\launcher-check.txt"));
  auto flags=GetWindowLongPtrW(window,GWL_STYLE);wchar_t caption[128];GetWindowTextW(window,caption,128);
  bool fixed=!(flags&WS_THICKFRAME)&&!(flags&WS_MAXIMIZEBOX);
  bool noCaption=caption[0]==0&&!SendMessageW(window,WM_GETICON,ICON_SMALL,0)&&!SendMessageW(window,WM_GETICON,ICON_BIG,0);
  HDC checkDC=GetDC(primary);
  bool white=SendMessageW(window,WM_CTLCOLORBTN,(WPARAM)checkDC,(LPARAM)primary)==(LRESULT)GetSysColorBrush(COLOR_WINDOW);
  RECT buttonRect;GetClientRect(primary,&buttonRect);
  HDC memoryDC=CreateCompatibleDC(checkDC);HBITMAP bitmap=CreateCompatibleBitmap(checkDC,buttonRect.right,buttonRect.bottom);
  HGDIOBJ oldBitmap=SelectObject(memoryDC,bitmap);
  SendMessageW(primary,WM_PRINTCLIENT,(WPARAM)memoryDC,PRF_CLIENT|PRF_ERASEBKGND);
  COLORREF pixel=GetPixel(memoryDC,buttonRect.right-S(24),buttonRect.bottom/2);
  bool renderedWhite=pixel==GetSysColor(COLOR_WINDOW);
  RECT headerRect{0,0,S(580),S(32)};
  auto glassPaint=PaintHeader(memoryDC,headerRect,true);
  auto opaquePaint=PaintHeader(memoryDC,headerRect,false);
  bool headerAlpha=glassPaint.transparent&&glassPaint.captionVisible&&!opaquePaint.transparent&&opaquePaint.captionVisible;
  EnableWindow(backButton,TRUE);RECT backRect{0,0,S(26),S(26)};
  auto oldBack=PaintBackButton(memoryDC,backButton,backRect,ODS_FOCUS,true,true);
  auto focusedBack=PaintBackButton(memoryDC,backButton,backRect,ODS_FOCUS,true);
  auto normalBack=PaintBackButton(memoryDC,backButton,backRect,0,true);
  auto pressedBack=PaintBackButton(memoryDC,backButton,backRect,ODS_SELECTED|ODS_FOCUS,true);
  auto hiddenFocusBack=PaintBackButton(memoryDC,backButton,backRect,ODS_FOCUS|ODS_NOFOCUSRECT,true);
  EnableWindow(backButton,FALSE);auto disabledBack=PaintBackButton(memoryDC,backButton,backRect,ODS_FOCUS,true);
  EnableWindow(backButton,TRUE);PaintBackButton(memoryDC,backButton,backRect,ODS_FOCUS,false);
  bool backAlpha=focusedBack.buffered&&normalBack.buffered&&!focusedBack.invalidTransparentPixels&&!normalBack.invalidTransparentPixels&&!pressedBack.invalidTransparentPixels&&!hiddenFocusBack.invalidTransparentPixels&&!disabledBack.invalidTransparentPixels;
  SelectObject(memoryDC,oldBitmap);DeleteObject(bitmap);DeleteDC(memoryDC);
  ReleaseDC(primary,checkDC);
  report<<L"Fixed size / maximize disabled: "<<fixed<<L"\nCaption text and icons absent: "<<noCaption<<L"\nEnabled command-link background uses COLOR_WINDOW: "<<white<<L"\nRendered enabled background is white: "<<renderedWhite<<L" (pixel 0x"<<std::hex<<pixel<<L")\n";
  report<<L"Glass header background is transparent: "<<glassPaint.transparent<<L"\nGlass header caption has alpha: "<<glassPaint.captionVisible<<L"\nOpaque fallback header is opaque and readable: "<<(!opaquePaint.transparent&&opaquePaint.captionVisible)<<L"\n";
  report<<L"Legacy focused Back invalid transparent RGB pixels: "<<oldBack.invalidTransparentPixels<<L"\nFocused Back invalid transparent RGB pixels: "<<focusedBack.invalidTransparentPixels<<L"\nNormal Back invalid transparent RGB pixels: "<<normalBack.invalidTransparentPixels<<L"\n";
  report<<L"Pressed Back invalid transparent RGB pixels: "<<pressedBack.invalidTransparentPixels<<L"\nHidden-focus Back invalid transparent RGB pixels: "<<hiddenFocusBack.invalidTransparentPixels<<L"\nDisabled Back invalid transparent RGB pixels: "<<disabledBack.invalidTransparentPixels<<L"\n";
  DestroyWindow(window);BufferedPaintUnInit();return fixed&&noCaption&&white&&renderedWhite&&headerAlpha&&backAlpha?0:2;
 }
 ShowWindow(window,show);UpdateWindow(window);
 wchar_t noAuto[2]{};if(!GetEnvironmentVariableW(L"IE_NATIVE_UPDATER_NO_AUTO",noAuto,_countof(noAuto)))Updates(true);
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0) {if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}return (int)msg.wParam;
}
