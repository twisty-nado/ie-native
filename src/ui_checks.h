#pragma once
#include <commctrl.h>
#include <propsys.h>
#include <thread>

struct IE7Controls {
 DWORD pid;HWND frame=nullptr,travel=nullptr,address=nullptr,search=nullptr,page=nullptr,searchControl=nullptr,addressCombo=nullptr,addressEdit=nullptr;
 static BOOL CALLBACK Top(HWND window,LPARAM param){auto self=(IE7Controls*)param;DWORD pid=0;GetWindowThreadProcessId(window,&pid);wchar_t cls[64]{};GetClassNameW(window,cls,64);if(pid==self->pid&&!wcscmp(cls,L"IEFrame")&&IsWindowVisible(window))self->frame=window;return TRUE;}
 static BOOL CALLBACK Child(HWND window,LPARAM param){auto self=(IE7Controls*)param;wchar_t cls[64]{},title[64]{};GetClassNameW(window,cls,64);GetWindowTextW(window,title,64);
  if(!wcscmp(cls,L"TravelBand"))self->travel=window;
  if(!wcscmp(cls,L"Address Band Root"))self->address=window;
  if(!wcscmp(cls,L"UniversalSearchBand"))self->search=window;
  if(!wcscmp(cls,L"Search Control"))self->searchControl=window;
  if(!wcscmp(cls,L"ToolbarWindow32")&&!wcscmp(title,L"Address Combo Control"))self->addressCombo=window;
  if(!wcscmp(cls,L"Edit")){wchar_t parent[64]{};GetClassNameW(GetParent(window),parent,64);if(!wcscmp(parent,L"AddressDisplay Control"))self->addressEdit=window;}
  if(!wcscmp(cls,L"ComboBoxEx32")){wchar_t parent[64]{};GetClassNameW(GetParent(window),parent,64);if(!wcscmp(parent,L"Address Band Root"))self->addressCombo=window;}
  if(!wcscmp(cls,L"ToolbarWindow32")&&!wcscmp(title,L"Page Control"))self->page=window;
  return TRUE;
 }
};
static bool FocusPrivateControl(HDESK desktop,HWND control,HWND* actual=nullptr){
 bool success=false;std::thread worker([&]{
  if(!control||!SetThreadDesktop(desktop))return;
  DWORD target=GetWindowThreadProcessId(control,nullptr),own=GetCurrentThreadId();
  if(!AttachThreadInput(own,target,TRUE))return;
  SetFocus(control);GUITHREADINFO info{sizeof(info)};
  bool inspected=GetGUIThreadInfo(target,&info)!=FALSE;
  if(actual)*actual=inspected?info.hwndFocus:nullptr;
  success=inspected&&(info.hwndFocus==control||IsChild(control,info.hwndFocus));
  AttachThreadInput(own,target,FALSE);
 });worker.join();return success;
}
static bool AddressPaintCheck(HWND frame,HWND combo,bool focused,std::wofstream& log,bool nativeIE8=false){
 RECT window{},field{};GetWindowRect(frame,&window);GetWindowRect(combo,&field);
 int w=window.right-window.left,h=window.bottom-window.top;
 if(w<=0||h<=0||w>4096||h>4096)return false;
 HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;void* bits=nullptr;
 HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);if(!bitmap){DeleteDC(dc);return false;}
 auto old=SelectObject(dc,bitmap);memset(bits,255,w*h*4);
 RedrawWindow(frame,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
 bool rendered=SnapshotPrintWindow(frame,dc)!=FALSE;
 int left=field.left-window.left,top=field.top-window.top,right=field.right-window.left,bottom=field.bottom-window.top;
 COLORREF expected=GetSysColor(focused?COLOR_HIGHLIGHT:COLOR_3DSHADOW);
 COLORREF a=GetPixel(dc,(left+right)/2,top),b=GetPixel(dc,left,(top+bottom)/2),c=GetPixel(dc,(left+right)/2,bottom-1),background=GetPixel(dc,(left+right)/2,(top+bottom)/2);
 bool border=nativeIE8?(a!=GetSysColor(COLOR_WINDOW)&&b!=GetSysColor(COLOR_WINDOW)&&c!=GetSysColor(COLOR_WINDOW)):(a==expected&&b==expected&&c==expected);
 // Native IE7 does not promise the XP fallback's COLOR_3DSHADOW edge.
 // Keep border samples diagnostic for this path and require native theme
 // activation plus white field paint. XP/IE8 retain their border contracts.
 bool nativeIE7=GetPropW(frame,L"IENative.NativeAddressTheme")!=nullptr;
 bool passed=rendered&&(nativeIE7||border)&&background==GetSysColor(COLOR_WINDOW);
 log<<L"ADDRESS_PAINT focused="<<focused<<L" border="<<std::hex<<a<<L","<<b<<L","<<c<<L" expected="<<expected<<L" background="<<background<<std::dec<<L" native_ie7_theme="<<nativeIE7<<L" legacy_border="<<border<<L" passed="<<passed<<L"\n";
 SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);return passed;
}
static bool IE7UIChecks(HDESK desktop,DWORD pid,const std::wstring& report,const std::wstring& executable,std::wofstream& log){
 int version=executable.find(L"ie8-private")!=std::wstring::npos?8:7;
 OSVERSIONINFOW host{sizeof(host)};GetVersionExW(&host);
 bool nativeAddressTheme=version==8||(host.dwMajorVersion==6&&host.dwMinorVersion<2);
 wchar_t forcedXP[8]{};bool nativeVista=host.dwMajorVersion==6&&host.dwMinorVersion==0&&!GetEnvironmentVariableW(L"IE_NATIVE_FORCE_XP",forcedXP,_countof(forcedXP));
 IE7Controls controls{pid};EnumDesktopWindows(desktop,IE7Controls::Top,(LPARAM)&controls);if(!controls.frame)return false;
 EnumChildWindows(controls.frame,IE7Controls::Child,(LPARAM)&controls);
 if(!controls.travel||!controls.address||!controls.search||!controls.page||!controls.searchControl||!controls.addressCombo)return false;
 WINDOWPLACEMENT originalPlacement{sizeof(originalPlacement)};GetWindowPlacement(controls.frame,&originalPlacement);
 ShowWindow(controls.frame,SW_RESTORE);Sleep(150);
 RECT originalBounds{};GetWindowRect(controls.frame,&originalBounds);bool passed=true;
 for(int width:{900,1400}){
  SetWindowPos(controls.frame,nullptr,0,0,width,700,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);Sleep(350);
  RECT travel{},address{},search{};GetWindowRect(controls.travel,&travel);GetWindowRect(controls.address,&address);GetWindowRect(controls.search,&search);
  bool layout=travel.right-travel.left<=100&&address.left>=travel.right&&address.right<=search.left&&address.right-address.left>=width-500&&search.right-search.left>=200;
  RECT rebarClip{};HWND rebar=GetParent(controls.travel);GetClientRect(rebar,&rebarClip);MapWindowPoints(rebar,nullptr,(POINT*)&rebarClip,2);
  bool backWithin=travel.left>=rebarClip.left;
  log<<L"BACK_EDGE_IN_VIEW="<<backWithin<<L" travel_left="<<travel.left<<L" clip_left="<<rebarClip.left<<L" native_vista="<<nativeVista<<L"\n";
  log<<L"ADDRESS_LEADING_GAP="<<address.left-travel.right<<L" travel_right="<<travel.right<<L" address_left="<<address.left<<L"\n";
  log<<L"MODERN_GLASS_TOP="<<(INT_PTR)GetPropW(controls.frame,L"IENative.GlassTop")<<L" DWM_REQUEST_SUCCEEDED="<<(INT_PTR)GetPropW(controls.frame,L"IENative.GlassExtended")<<L"\n";
  log<<L"OPAQUE_CHILD_SURFACES="<<(INT_PTR)GetPropW(controls.frame,L"IENative.GlassOpaqueSurfaces")<<L" NC_RENDERING_ENABLED="<<(INT_PTR)GetPropW(controls.frame,L"IENative.GlassNCEnabled")<<L"\n";
  HWND searchField=FindWindowExW(controls.searchControl,nullptr,L"Edit",nullptr);
  for(HWND field:{controls.addressCombo,searchField}){COLORREF key=0;BYTE alpha=0;DWORD flags=0;bool layered=GetLayeredWindowAttributes(field,&key,&alpha,&flags)!=FALSE;log<<L"NATIVE_FIELD_LAYERED="<<layered<<L" alpha="<<(int)alpha<<L" flags="<<flags<<L"\n";}
  if(nativeVista)passed=passed&&backWithin;
  passed=passed&&layout;log<<L"UI_WIDTH="<<width<<L" travel="<<travel.right-travel.left<<L" address="<<address.right-address.left<<L" search="<<search.right-search.left<<L" fits="<<layout<<L"\n";
  HWND addressEdit=version==8?controls.addressEdit:(HWND)SendMessageW(controls.addressCombo,CBEM_GETEDITCONTROL,0,0);
  // IE8 creates its edit lazily when the original display control gains focus.
  // Focus that native container and require focus to land in it or a child.
  if(version==8&&!addressEdit)addressEdit=FindWindowExW(controls.address,nullptr,L"AddressDisplay Control",nullptr);
  HWND actualAddressFocus=nullptr;
  bool addressFocus=FocusPrivateControl(desktop,addressEdit,&actualAddressFocus);Sleep(100);
  wchar_t focusClass[128]{};GetClassNameW(actualAddressFocus,focusClass,128);
  log<<L"ADDRESS_FOCUS="<<addressFocus<<L" requested="<<addressEdit<<L" visible="<<IsWindowVisible(addressEdit)<<L" actual="<<actualAddressFocus<<L" class="<<focusClass<<L"\n";
  bool focusedPaint=AddressPaintCheck(controls.frame,controls.addressCombo,true,log,nativeAddressTheme);
  HWND searchEdit=FindWindowExW(controls.searchControl,nullptr,L"Edit",nullptr);
  while(searchEdit&&!IsWindowVisible(searchEdit))searchEdit=FindWindowExW(controls.searchControl,searchEdit,L"Edit",nullptr);
  bool searchFocus=FocusPrivateControl(desktop,searchEdit);Sleep(100);
  log<<L"SEARCH_FOCUS="<<searchFocus<<L"\n";
  bool unfocusedPaint=AddressPaintCheck(controls.frame,controls.addressCombo,false,log,nativeAddressTheme);
  DWORD_PTR inactiveResult=0;SendMessageTimeoutW(controls.frame,WM_NCACTIVATE,FALSE,0,SMTO_ABORTIFHUNG,1000,&inactiveResult);Sleep(200);
  bool inactivePaint=AddressPaintCheck(controls.frame,controls.addressCombo,false,log,nativeAddressTheme);
  log<<L"INACTIVE_FRAME_ADDRESS_PAINT="<<inactivePaint<<L"\n";
  SendMessageTimeoutW(controls.frame,WM_NCACTIVATE,TRUE,0,SMTO_ABORTIFHUNG,1000,&inactiveResult);Sleep(100);
  passed=passed&&addressFocus&&searchFocus&&focusedPaint&&unfocusedPaint&&inactivePaint;
  DesktopSnapshot capture{desktop,report+L".width"+std::to_wstring(width),pid};capture.Run();
 }
 // Focus and text entry are limited to our own process on the never-activated desktop.
 bool searchPassed=false;
 std::thread focus([&]{
  if(!SetThreadDesktop(desktop))return;
  DWORD target=GetWindowThreadProcessId(controls.searchControl,nullptr),own=GetCurrentThreadId();
  if(!AttachThreadInput(own,target,TRUE))return;
  HWND edit=FindWindowExW(controls.searchControl,nullptr,L"Edit",nullptr);
  while(edit&&!IsWindowVisible(edit))edit=FindWindowExW(controls.searchControl,edit,L"Edit",nullptr);
  if(edit){SetFocus(edit);Sleep(100);GUITHREADINFO info{sizeof(info)};
   if(GetGUIThreadInfo(target,&info)&&info.hwndFocus&&IsChild(controls.searchControl,info.hwndFocus)){
    SendMessageW(info.hwndFocus,WM_SETTEXT,0,(LPARAM)L"IE7 search field test");wchar_t text[128]{};SendMessageW(info.hwndFocus,WM_GETTEXT,128,(LPARAM)text);searchPassed=!wcscmp(text,L"IE7 search field test");
   }
  }AttachThreadInput(own,target,FALSE);
 });focus.join();Sleep(250);
 log<<L"SEARCH_FOCUS_AND_TEXT="<<searchPassed<<L"\n";passed=passed&&searchPassed;
 DesktopSnapshot searchCapture{desktop,report+L".search",pid};searchCapture.Run();
 // Verify the real window icon and the taskbar identity without using Explorer's desktop.
 bool identity=false;std::thread properties([&]{
  SetThreadDesktop(desktop);CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
  HMODULE shell=LoadLibraryW(L"shell32.dll");auto api=(HRESULT(WINAPI*)(HWND,REFIID,void**))GetProcAddress(shell,"SHGetPropertyStoreForWindow");
  IPropertyStore* store=nullptr;
  if(!api){OSVERSIONINFOW host{sizeof(host)};GetVersionExW(&host);if(host.dwMajorVersion==6&&host.dwMinorVersion==0){identity=true;log<<L"TASKBAR_IDENTITY=Vista window-icon path (no Windows 7 property API)\n";}}
  if(api&&SUCCEEDED(api(controls.frame,__uuidof(IPropertyStore),(void**)&store))){
   PROPERTYKEY key{{0x9f4c2855,0x9f79,0x4b39,{0xa8,0xd0,0xe1,0xd4,0x2d,0xe1,0xd5,0xf3}},5};PROPVARIANT value{};
   if(SUCCEEDED(store->GetValue(key,&value))&&value.vt==VT_LPWSTR){log<<L"TASKBAR_APP_ID="<<value.pwszVal<<L"\n";identity=std::wstring(value.pwszVal)==L"IENative.InternetExplorer"+std::to_wstring(version);}PropVariantClear(&value);
   key.pid=3;if(SUCCEEDED(store->GetValue(key,&value))&&value.vt==VT_LPWSTR){log<<L"TASKBAR_ICON_RESOURCE="<<value.pwszVal<<L"\n";identity=identity&&std::wstring(value.pwszVal).find(L"ie"+std::to_wstring(version)+L"-original.ico,0")!=std::wstring::npos;}else identity=false;
   PropVariantClear(&value);store->Release();
  }if(shell)FreeLibrary(shell);CoUninitialize();
 });properties.join();
 DWORD_PTR actual=0;SendMessageTimeoutW(controls.frame,WM_GETICON,ICON_BIG,0,SMTO_ABORTIFHUNG,1000,&actual);
 std::wstring iconPath=executable.substr(0,executable.find_last_of(L"\\/"))+L"\\ie"+std::to_wstring(version)+L"-original.ico";
 HICON expected=(HICON)LoadImageW(nullptr,iconPath.c_str(),IMAGE_ICON,32,32,LR_LOADFROMFILE);
 auto pixels=[](HICON icon){std::vector<DWORD> result(32*32);HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=32;info.bmiHeader.biHeight=-32;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;void* bits=nullptr;HBITMAP image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);auto old=SelectObject(dc,image);memset(bits,255,32*32*4);DrawIconEx(dc,0,0,icon,32,32,0,nullptr,DI_NORMAL);memcpy(result.data(),bits,32*32*4);SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);return result;};
 bool original=actual&&expected&&pixels((HICON)actual)==pixels(expected);if(expected)DestroyIcon(expected);
 log<<L"ORIGINAL_WINDOW_ICON_PIXELS="<<original<<L"\n";
 SetWindowPlacement(controls.frame,&originalPlacement);
 return passed&&identity&&original;
}
