#pragma once
#include <dwmapi.h>
static thread_local bool applyingModernGlass=false;
static bool PaintNativeFieldBackground(HWND window,HDC dc){
 wchar_t type[64]{};GetClassNameW(window,type,_countof(type));RECT client{};GetClientRect(window,&client);
 if(!wcscmp(type,L"ComboBoxEx32")||!wcscmp(type,L"ComboBox")){
  FillRect(dc,&client,GetSysColorBrush(COLOR_WINDOW));return true;
 }
 HWND field=nullptr;
 if(!wcscmp(type,L"Address Band Root"))field=FindWindowExW(window,nullptr,L"ComboBoxEx32",nullptr);
 else if(!wcscmp(type,L"Search Control"))field=FindWindowExW(window,nullptr,L"Edit",nullptr);
 else if(!wcscmp(type,L"UniversalSearchBand")){HWND search=FindWindowExW(window,nullptr,L"Search Control",nullptr);if(search)field=FindWindowExW(search,nullptr,L"Edit",nullptr);}
 if(!field)return false;
 FillRect(dc,&client,(HBRUSH)GetStockObject(BLACK_BRUSH));RECT bounds{};GetWindowRect(field,&bounds);MapWindowPoints(nullptr,window,(POINT*)&bounds,2);FillRect(dc,&bounds,GetSysColorBrush(COLOR_WINDOW));return true;
}
static void QueueModernGlassLayout(HWND rebar){
 if(!applyingModernGlass&&IsWindow(rebar)&&!GetPropW(rebar,L"IENative.GlassLayoutPending")){
  SetPropW(rebar,L"IENative.GlassLayoutPending",(HANDLE)1);PostMessageW(rebar,NavigationMessage(),0,0);
 }
}
static LRESULT CALLBACK ModernGlassFieldProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR rebar){
 if(LegacyVersion()==7&&(message==WM_ERASEBKGND||(message==WM_PRINTCLIENT&&lp==PRF_CLIENT))&&PaintNativeFieldBackground(window,(HDC)wp))return 1;
 if(LegacyVersion()==7&&(message==WM_CTLCOLOREDIT||message==WM_CTLCOLORSTATIC)){
  wchar_t type[64]{};GetClassNameW((HWND)lp,type,_countof(type));
  if(!wcscmp(type,L"Edit")||!wcscmp(type,L"ComboBox")){
   SetBkColor((HDC)wp,GetSysColor(COLOR_WINDOW));SetTextColor((HDC)wp,GetSysColor(COLOR_WINDOWTEXT));return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
  }
 }
 LRESULT result=DefSubclassProc(window,message,wp,lp);
 bool changed=message==WM_SETFOCUS||message==WM_KILLFOCUS||message==WM_PARENTNOTIFY||message==WM_STYLECHANGED;
 if(message==WM_COMMAND){int code=HIWORD(wp);changed=code==CBN_SETFOCUS||code==CBN_KILLFOCUS||code==EN_SETFOCUS||code==EN_KILLFOCUS;}
 if(message==WM_NOTIFY&&lp){auto header=(NMHDR*)lp;changed=header->code==CBEN_BEGINEDIT||header->code==CBEN_ENDEDITA||header->code==CBEN_ENDEDITW||header->code==NM_SETFOCUS||header->code==NM_KILLFOCUS;}
 if(changed)QueueModernGlassLayout((HWND)rebar);
 if(message==WM_NCDESTROY)RemoveWindowSubclass(window,ModernGlassFieldProc,id);
 return result;
}

// Only background windows in the original navigation row are made transparent.
// The original toolbars, text fields, glyphs, tab strip and document keep their
// own painting. Vista follows the browser's native glass implementation.
static bool ModernBrowserGlass(){
 OSVERSIONINFOW host{sizeof(host)};GetVersionExW(&host);
 if(host.dwMajorVersion<6||(host.dwMajorVersion==6&&host.dwMinorVersion<2))return false;
 wchar_t disabled[8]{};if(GetEnvironmentVariableW(L"IE_NATIVE_DISABLE_MODERN_GLASS",disabled,_countof(disabled)))return false;
 BOOL composed=FALSE;return SUCCEEDED(DwmIsCompositionEnabled(&composed))&&composed;
}
static bool GlassBackgroundClass(HWND window){
 wchar_t type[64]{};GetClassNameW(window,type,_countof(type));
 return !wcscmp(type,L"ReBarWindow32")||!wcscmp(type,L"TravelBand");
}
static LRESULT CALLBACK GlassBackgroundProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
 if(ModernBrowserGlass()){
  if(message==WM_ERASEBKGND){RECT bounds{};GetClientRect(window,&bounds);FillRect((HDC)wp,&bounds,(HBRUSH)GetStockObject(BLACK_BRUSH));return 1;}
  if(message==WM_PAINT){LRESULT result=DefSubclassProc(window,message,wp,lp);HDC dc=GetDC(window);RECT bounds{};GetClientRect(window,&bounds);FillRect(dc,&bounds,(HBRUSH)GetStockObject(BLACK_BRUSH));ReleaseDC(window,dc);return result;}
 }
 LRESULT result=DefSubclassProc(window,message,wp,lp);
 if(message==WM_NCDESTROY)RemoveWindowSubclass(window,GlassBackgroundProc,id);
 return result;
}
static BOOL CALLBACK InstallOpaqueGlassSurface(HWND window,LPARAM parameter){
 wchar_t type[64]{},title[64]{},parentType[64]{};GetClassNameW(window,type,_countof(type));GetWindowTextW(window,title,_countof(title));GetClassNameW(GetParent(window),parentType,_countof(parentType));
 HWND rebar=GetParent(window);for(HWND parent=window;parent;parent=GetParent(parent)){wchar_t cls[64]{};GetClassNameW(parent,cls,_countof(cls));if(!wcscmp(cls,L"ReBarWindow32")){rebar=parent;break;}}
 SetWindowSubclass(window,ModernGlassFieldProc,79,(DWORD_PTR)rebar);
 bool textSurface=(!wcscmp(type,L"ComboBoxEx32")&&!wcscmp(parentType,L"Address Band Root"))||!wcscmp(type,L"AddressDisplay Control")||(!wcscmp(type,L"ToolbarWindow32")&&(!wcscmp(title,L"Address Combo Control")||!wcscmp(title,L"Search Combo Control")))||(!wcscmp(type,L"Edit")&&(!wcscmp(parentType,L"Search Control")||!wcscmp(parentType,L"Address Band Root")));
 if(!textSurface)return TRUE;
 LONG_PTR previous=GetWindowLongPtrW(window,GWL_EXSTYLE);
 COLORREF key=0;BYTE alpha=0;DWORD flags=0;
 bool alreadyOpaque=(previous&WS_EX_LAYERED)&&!(previous&WS_EX_TRANSPARENT)&&GetLayeredWindowAttributes(window,&key,&alpha,&flags)&&alpha==255&&flags==LWA_ALPHA;
 if(!alreadyOpaque)SetWindowLongPtrW(window,GWL_EXSTYLE,(previous|WS_EX_LAYERED)&~WS_EX_TRANSPARENT);
 if(alreadyOpaque||SetLayeredWindowAttributes(window,0,255,LWA_ALPHA)){
  if(parameter)(*(int*)parameter)++;
  RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_ALLCHILDREN|RDW_UPDATENOW);
 }else SetWindowLongPtrW(window,GWL_EXSTYLE,previous);
 return TRUE;
}
static BOOL CALLBACK InstallGlassBackground(HWND window,LPARAM){
 if(GlassBackgroundClass(window)){SetWindowLongPtrW(window,GWL_STYLE,GetWindowLongPtrW(window,GWL_STYLE)|WS_CLIPCHILDREN);SetWindowSubclass(window,GlassBackgroundProc,78,0);}
 wchar_t type[64]{};GetClassNameW(window,type,_countof(type));
 if(!wcscmp(type,L"ToolbarWindow32")){
  HWND parent=GetParent(window);GetClassNameW(parent,type,_countof(type));
  if(!wcscmp(type,L"TravelBand"))SetWindowLongPtrW(window,GWL_STYLE,GetWindowLongPtrW(window,GWL_STYLE)|TBSTYLE_TRANSPARENT);
 }
 return TRUE;
}
static LRESULT CALLBACK ModernGlassFrameProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR rebar){
 LRESULT result=DefSubclassProc(window,message,wp,lp);
 if(message==WM_THEMECHANGED||message==WM_DWMCOMPOSITIONCHANGED||message==WM_ACTIVATE||message==WM_NCACTIVATE)QueueModernGlassLayout((HWND)rebar);
 if(message==WM_NCDESTROY){RemovePropW(window,L"IENative.GlassTop");RemovePropW(window,L"IENative.GlassExtended");RemoveWindowSubclass(window,ModernGlassFrameProc,id);}
 return result;
}
static void ExtendModernBrowserGlass(HWND rebar){
 if(!ModernBrowserGlass()||applyingModernGlass)return;
 struct Applying {Applying(){applyingModernGlass=true;}~Applying(){applyingModernGlass=false;}} applying;
 HWND frame=GetAncestor(rebar,GA_ROOT);wchar_t type[64]{};GetClassNameW(frame,type,_countof(type));if(wcscmp(type,L"IEFrame"))return;
 SetWindowSubclass(frame,ModernGlassFrameProc,78,(DWORD_PTR)rebar);
 // Constant-alpha surfaces cover only native text fields. The separate native
 // refresh/stop/search button toolbars retain their transparent backgrounds.
 // This path is Windows 8+ only and requires the matching awareness manifest.
 int surfaces=0;EnumChildWindows(rebar,InstallOpaqueGlassSurface,(LPARAM)&surfaces);
 SetPropW(frame,L"IENative.GlassOpaqueSurfaces",(HANDLE)(INT_PTR)surfaces);
 if(surfaces<2)return;
 RECT bounds{};GetWindowRect(rebar,&bounds);MapWindowPoints(nullptr,frame,(POINT*)&bounds,2);
 if(bounds.bottom<=0||bounds.bottom>GetSystemMetrics(SM_CYSCREEN)/2)return;
 DWMNCRENDERINGPOLICY policy=DWMNCRP_ENABLED;DwmSetWindowAttribute(frame,DWMWA_NCRENDERING_POLICY,&policy,sizeof(policy));
 BOOL ncEnabled=FALSE;DwmGetWindowAttribute(frame,DWMWA_NCRENDERING_ENABLED,&ncEnabled,sizeof(ncEnabled));
 SetPropW(frame,L"IENative.GlassNCEnabled",(HANDLE)(INT_PTR)ncEnabled);
 MARGINS margins{0,0,bounds.bottom,0};HRESULT extended=DwmExtendFrameIntoClientArea(frame,&margins);
 // Do not enable blur-behind on the whole top-level surface. Even a bounded
 // blur region makes DWM interpret alpha in the other legacy GDI client areas,
 // exposing transparent menu/tab pixels and black repaint artifacts. Extending
 // only the top frame confines alpha composition to this navigation row.
 SetPropW(frame,L"IENative.GlassTop",(HANDLE)(INT_PTR)bounds.bottom);
 SetPropW(frame,L"IENative.GlassExtended",(HANDLE)(INT_PTR)SUCCEEDED(extended));
 InstallGlassBackground(rebar,0);EnumChildWindows(rebar,InstallGlassBackground,0);
 Log(L"Modern glass top=%ld extend=%08lx (frame only)\n",bounds.bottom,extended);
}
