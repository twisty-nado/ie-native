#include <windows.h>
#include <objbase.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <stdio.h>
#include <shlobj.h>
#include <uxtheme.h>
#include <propsys.h>
#include <string>

static INIT_ONCE diagnosticsOnce=INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK StartDiagnostics(PINIT_ONCE,void*,void**){
 // Only the IE6 payload uses i6lwapi without either later-version shim.
 if(!GetModuleHandleW(L"i6lwapi.dll")||GetModuleHandleW(L"k7rnel32.dll")||GetModuleHandleW(L"k8rnel32.dll"))return TRUE;
 wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,_countof(path));wchar_t* end=wcsrchr(path,L'\\');if(!end)return TRUE;
 wcscpy_s(end,_countof(path)-(end-path),L"\\ie6diagnostics.dll");HMODULE library=LoadLibraryW(path);
 if(library){auto initialize=(void(WINAPI*)())GetProcAddress(library,"_InitDiagnostics@0");if(initialize)initialize();}
 return TRUE;
}
extern "C" __declspec(dllexport) HWND WINAPI CompatCreateWindowExW(DWORD ex,LPCWSTR cls,LPCWSTR title,DWORD style,int x,int y,int width,int height,HWND parent,HMENU menu,HINSTANCE instance,void* parameter){
 InitOnceExecuteOnce(&diagnosticsOnce,StartDiagnostics,nullptr,nullptr);
 return CreateWindowExW(ex,cls,title,style,x,y,width,height,parent,menu,instance,parameter);
}
extern "C" __declspec(dllexport) HWND WINAPI CompatCreateWindowExA(DWORD ex,LPCSTR cls,LPCSTR title,DWORD style,int x,int y,int width,int height,HWND parent,HMENU menu,HINSTANCE instance,void* parameter){
 InitOnceExecuteOnce(&diagnosticsOnce,StartDiagnostics,nullptr,nullptr);
 return CreateWindowExA(ex,cls,title,style,x,y,width,height,parent,menu,instance,parameter);
}

// Vista has the native browser broker and glass integration. Later hosts lost
// that broker, so keep the existing XP route there. The opt-in fallback is for
// comparing a Vista installation whose broker is missing or incompatible.
static bool UseNativeVistaVersion(){
 wchar_t forced[8]{};if(GetEnvironmentVariableW(L"IE_NATIVE_FORCE_XP",forced,_countof(forced)))return false;
 OSVERSIONINFOW host{sizeof(host)};return GetVersionExW(&host)&&host.dwMajorVersion==6&&host.dwMinorVersion==0;
}
// Experimental, process-local IE7 switch. Real Vista and all other versions
// retain their existing paths, including the explicit XP fallback.
static bool SpoofIE7Vista(){
 wchar_t enabled[8]{},fallback[8]{};OSVERSIONINFOW host{sizeof(host)};
 return GetModuleHandleW(L"k7rnel32.dll")&&!GetModuleHandleW(L"k8rnel32.dll")&&
  GetEnvironmentVariableW(L"IE_NATIVE_IE7_VISTA",enabled,_countof(enabled))&&!wcscmp(enabled,L"1")&&
  !GetEnvironmentVariableW(L"IE_NATIVE_FORCE_XP",fallback,_countof(fallback))&&
  GetVersionExW(&host)&&(host.dwMajorVersion>6||(host.dwMajorVersion==6&&host.dwMinorVersion>=2));
}
extern "C" __declspec(dllexport) BOOL WINAPI CompatGetVersionExW(LPOSVERSIONINFOW info){
 if(!info||(info->dwOSVersionInfoSize!=sizeof(OSVERSIONINFOW)&&info->dwOSVersionInfoSize!=sizeof(OSVERSIONINFOEXW))){SetLastError(ERROR_INSUFFICIENT_BUFFER);return FALSE;}
 if(UseNativeVistaVersion())return GetVersionExW(info);
 if(SpoofIE7Vista()){
  info->dwMajorVersion=6;info->dwMinorVersion=0;info->dwBuildNumber=6002;info->dwPlatformId=VER_PLATFORM_WIN32_NT;wcscpy_s(info->szCSDVersion,L"Service Pack 2");
  if(info->dwOSVersionInfoSize==sizeof(OSVERSIONINFOEXW)){auto ex=(OSVERSIONINFOEXW*)info;ex->wServicePackMajor=2;ex->wServicePackMinor=0;ex->wSuiteMask=VER_SUITE_PERSONAL;ex->wProductType=VER_NT_WORKSTATION;ex->wReserved=0;}return TRUE;
 }
 info->dwMajorVersion=5;info->dwMinorVersion=1;info->dwBuildNumber=2600;info->dwPlatformId=VER_PLATFORM_WIN32_NT;wcscpy_s(info->szCSDVersion,L"Service Pack 3");
 if(info->dwOSVersionInfoSize==sizeof(OSVERSIONINFOEXW)){auto ex=(OSVERSIONINFOEXW*)info;ex->wServicePackMajor=3;ex->wServicePackMinor=0;ex->wSuiteMask=VER_SUITE_PERSONAL;ex->wProductType=VER_NT_WORKSTATION;ex->wReserved=0;}return TRUE;
}
extern "C" __declspec(dllexport) BOOL WINAPI CompatGetVersionExA(LPOSVERSIONINFOA info){
 if(!info||(info->dwOSVersionInfoSize!=sizeof(OSVERSIONINFOA)&&info->dwOSVersionInfoSize!=sizeof(OSVERSIONINFOEXA))){SetLastError(ERROR_INSUFFICIENT_BUFFER);return FALSE;}
 if(UseNativeVistaVersion())return GetVersionExA(info);
 if(SpoofIE7Vista()){
  info->dwMajorVersion=6;info->dwMinorVersion=0;info->dwBuildNumber=6002;info->dwPlatformId=VER_PLATFORM_WIN32_NT;strcpy_s(info->szCSDVersion,"Service Pack 2");
  if(info->dwOSVersionInfoSize==sizeof(OSVERSIONINFOEXA)){auto ex=(OSVERSIONINFOEXA*)info;ex->wServicePackMajor=2;ex->wServicePackMinor=0;ex->wSuiteMask=VER_SUITE_PERSONAL;ex->wProductType=VER_NT_WORKSTATION;ex->wReserved=0;}return TRUE;
 }
 info->dwMajorVersion=5;info->dwMinorVersion=1;info->dwBuildNumber=2600;info->dwPlatformId=VER_PLATFORM_WIN32_NT;strcpy_s(info->szCSDVersion,"Service Pack 3");
 if(info->dwOSVersionInfoSize==sizeof(OSVERSIONINFOEXA)){auto ex=(OSVERSIONINFOEXA*)info;ex->wServicePackMajor=3;ex->wServicePackMinor=0;ex->wSuiteMask=VER_SUITE_PERSONAL;ex->wProductType=VER_NT_WORKSTATION;ex->wReserved=0;}return TRUE;
}
extern "C" __declspec(dllexport) DWORD WINAPI CompatGetVersion(){return UseNativeVistaVersion()?GetVersion():SpoofIE7Vista()?(6002UL<<16)|0x0006:(2600UL<<16)|0x0105;}
extern "C" __declspec(dllexport) BOOL WINAPI CompatIE7ProtectedModeEnabled(){
 wchar_t uiOnly[8]{};
 if(SpoofIE7Vista()&&GetEnvironmentVariableW(L"IE_NATIVE_IE7_VISTA_UI_ONLY",uiOnly,_countof(uiOnly))&&!wcscmp(uiOnly,L"1"))return FALSE;
 static HMODULE original=LoadLibraryW(L"i7rtutil.dll");
 auto function=original?(BOOL(WINAPI*)())GetProcAddress(original,MAKEINTRESOURCEA(42)):nullptr;
 return function?function():FALSE;
}
// Keep IE8 tabs in the original browser process. This changes only reads
// through its private ADVAPI forwarder; no registry setting is written.
static LSTATUS TabProcessValue(LPDWORD type,LPBYTE data,LPDWORD size){
 if(!size)return ERROR_INVALID_PARAMETER;
 DWORD available=*size;*size=sizeof(DWORD);if(type)*type=REG_DWORD;
 if(data){if(available<sizeof(DWORD))return ERROR_MORE_DATA;DWORD zero=0;memcpy(data,&zero,sizeof(zero));}return ERROR_SUCCESS;
}
extern "C" __declspec(dllexport) LSTATUS WINAPI CompatRegQueryValueExW(HKEY key,LPCWSTR name,LPDWORD reserved,LPDWORD type,LPBYTE data,LPDWORD size){
 if(name&&!_wcsicmp(name,L"TabProcGrowth"))return TabProcessValue(type,data,size);
 return RegQueryValueExW(key,name,reserved,type,data,size);
}
extern "C" __declspec(dllexport) LSTATUS WINAPI CompatRegQueryValueExA(HKEY key,LPCSTR name,LPDWORD reserved,LPDWORD type,LPBYTE data,LPDWORD size){
 if(name&&!_stricmp(name,"TabProcGrowth"))return TabProcessValue(type,data,size);
 return RegQueryValueExA(key,name,reserved,type,data,size);
}
extern "C" __declspec(dllexport) LSTATUS WINAPI CompatRegGetValueW(HKEY key,LPCWSTR subkey,LPCWSTR name,DWORD flags,LPDWORD type,PVOID data,LPDWORD size){
 if(name&&!_wcsicmp(name,L"TabProcGrowth"))return TabProcessValue(type,(LPBYTE)data,size);
 return RegGetValueW(key,subkey,name,flags,type,data,size);
}
extern "C" __declspec(dllexport) LSTATUS WINAPI CompatRegGetValueA(HKEY key,LPCSTR subkey,LPCSTR name,DWORD flags,LPDWORD type,PVOID data,LPDWORD size){
 if(name&&!_stricmp(name,"TabProcGrowth"))return TabProcessValue(type,(LPBYTE)data,size);
 return RegGetValueA(key,subkey,name,flags,type,data,size);
}

static void Log(const wchar_t* format, ...) {
 wchar_t enabled[8];if(!GetEnvironmentVariableW(L"IE_NATIVE_TRACE",enabled,8))return;
 wchar_t line[1024];va_list args;va_start(args,format);_vsnwprintf_s(line,1024,_TRUNCATE,format,args);va_end(args);
 OutputDebugStringW(line);
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);wchar_t* end=wcsrchr(path,L'\\');if(!end)return;wcscpy_s(end,32768-(end-path),L"\\native-compat.log");
 HANDLE file=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(file!=INVALID_HANDLE_VALUE){char utf8[4096];int n=WideCharToMultiByte(CP_UTF8,0,line,-1,utf8,4096,nullptr,nullptr);DWORD written;if(n>1)WriteFile(file,utf8,n-1,&written,nullptr);CloseHandle(file);}
}
static const CLSID internetFolder={0x871c5380,0x42a0,0x1069,{0xa2,0xea,0x08,0x00,0x2b,0x30,0x30,0x9d}};
static const CLSID docViewClass={0xc2ea74e0,0x0ed2,0x11cf,{0xa9,0xbb,0x00,0xaa,0x00,0x4a,0xe8,0x37}};
class PrivateDocView:public IPersistFolder {
 LONG refs=1;IShellFolder* folder;IShellView* view=nullptr;
public:
 explicit PrivateDocView(IShellFolder* value):folder(value){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override{
  if(!out)return E_POINTER;*out=nullptr;
  if(iid==IID_IUnknown||iid==IID_IPersist||iid==IID_IPersistFolder){*out=(IPersistFolder*)this;AddRef();return S_OK;}
  if(iid==IID_IShellView){if(!view){HRESULT hr=folder->CreateViewObject(nullptr,IID_IShellView,(void**)&view);Log(L"IE8 native document view: %08lx\n",hr);if(FAILED(hr))return hr;}return view->QueryInterface(iid,out);}
  return folder->QueryInterface(iid,out);
 }
 ULONG STDMETHODCALLTYPE AddRef() override{return InterlockedIncrement(&refs);}
 ULONG STDMETHODCALLTYPE Release() override{LONG count=InterlockedDecrement(&refs);if(!count){if(view)view->Release();folder->Release();delete this;}return count;}
 HRESULT STDMETHODCALLTYPE GetClassID(CLSID* id) override{if(!id)return E_POINTER;*id=docViewClass;return S_OK;}
 HRESULT STDMETHODCALLTYPE Initialize(PCIDLIST_ABSOLUTE pidl) override{IPersistFolder* persist=nullptr;HRESULT hr=folder->QueryInterface(IID_IPersistFolder,(void**)&persist);if(SUCCEEDED(hr)){hr=persist->Initialize(pidl);persist->Release();}return hr;}
};
class PrivateDocFactory:public IClassFactory {
 LONG refs=1;IClassFactory* original;
public:
 explicit PrivateDocFactory(IClassFactory* value):original(value){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override{if(!out)return E_POINTER;*out=nullptr;if(iid!=IID_IUnknown&&iid!=IID_IClassFactory)return E_NOINTERFACE;*out=this;AddRef();return S_OK;}
 ULONG STDMETHODCALLTYPE AddRef() override{return InterlockedIncrement(&refs);}
 ULONG STDMETHODCALLTYPE Release() override{LONG count=InterlockedDecrement(&refs);if(!count){original->Release();delete this;}return count;}
 HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID iid,void** out) override{
  if(!out)return E_POINTER;*out=nullptr;if(outer)return CLASS_E_NOAGGREGATION;IShellFolder* folder=nullptr;
  HRESULT hr=original->CreateInstance(nullptr,IID_IShellFolder,(void**)&folder);if(FAILED(hr))return hr;
  auto object=new PrivateDocView(folder);hr=object->QueryInterface(iid,out);object->Release();return hr;
 }
 HRESULT STDMETHODCALLTYPE LockServer(BOOL) override{return S_OK;}
};
extern "C" __declspec(dllexport) HRESULT WINAPI CompatDocViewGetClassObject(REFCLSID clsid,REFIID iid,void** object){
 const CLSID instance={0xc2ea74e0,0x0ed2,0x11cf,{0xa9,0xbb,0x00,0xaa,0x00,0x4a,0xe8,0x37}};
 const CLSID folder={0xe7e4bc40,0xe76a,0x11ce,{0xa9,0xbb,0x00,0xaa,0x00,0x4a,0xe8,0x37}};
 if(!object)return E_POINTER;*object=nullptr;if(clsid!=instance)return CLASS_E_CLASSNOTAVAILABLE;
 wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,_countof(path));wchar_t* end=wcsrchr(path,L'\\');if(!end)return E_FAIL;wcscpy_s(end,_countof(path)-(end-path),L"\\ieframe.dll");
 HMODULE frame=GetModuleHandleW(path);if(!frame)return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
 auto get=(HRESULT(WINAPI*)(REFCLSID,REFIID,void**))GetProcAddress(frame,"DllGetClassObject");if(!get)return E_NOINTERFACE;
 IClassFactory* native=nullptr;HRESULT hr=get(folder,IID_IClassFactory,(void**)&native);if(FAILED(hr))return hr;
 auto factory=new PrivateDocFactory(native);hr=factory->QueryInterface(iid,object);factory->Release();Log(L"IE8 Doc Object View private factory: %08lx\n",hr);return hr;
}
static int LegacyVersion(){return GetModuleHandleW(L"k8rnel32.dll")?8:GetModuleHandleW(L"k7rnel32.dll")?7:0;}
static bool IsIE7(){return LegacyVersion()!=0;}
static std::wstring OriginalIconPath(){wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,_countof(path));std::wstring result=path;return result.substr(0,result.find_last_of(L"\\/"))+L"\\ie"+std::to_wstring(LegacyVersion())+L"-original.ico";}
static HICON OriginalIcon(bool smallIcon){
 static HICON icons[2]{};unsigned index=smallIcon?0:1;
 if(!icons[index]){auto path=OriginalIconPath();icons[index]=(HICON)LoadImageW(nullptr,path.c_str(),IMAGE_ICON,GetSystemMetrics(smallIcon?SM_CXSMICON:SM_CXICON),GetSystemMetrics(smallIcon?SM_CYSMICON:SM_CYICON),LR_LOADFROMFILE);}
 return icons[index];
}
static void SetTaskbarIdentity(HWND window,bool clear=false){
 auto api=(HRESULT(WINAPI*)(HWND,REFIID,void**))GetProcAddress(GetModuleHandleW(L"shell32.dll"),"SHGetPropertyStoreForWindow");
 if(!api)return; // Vista uses WM_SETICON; this taskbar API starts with Windows 7.
 IPropertyStore* store=nullptr;if(FAILED(api(window,__uuidof(IPropertyStore),(void**)&store)))return;
 const GUID format={0x9f4c2855,0x9f79,0x4b39,{0xa8,0xd0,0xe1,0xd4,0x2d,0xe1,0xd5,0xf3}};
 if(clear){PROPVARIANT empty{};for(DWORD id:{2UL,3UL,4UL,5UL}){PROPERTYKEY key{format,id};store->SetValue(key,empty);}store->Release();return;}
 wchar_t executable[32768]{};GetModuleFileNameW(nullptr,executable,_countof(executable));
 std::wstring command=L"\""+std::wstring(executable)+L"\" -new about:blank",icon=OriginalIconPath()+L",0";
 auto set=[&](DWORD id,LPCWSTR text){PROPERTYKEY key{format,id};PROPVARIANT value{};value.vt=VT_LPWSTR;value.pwszVal=const_cast<LPWSTR>(text);return store->SetValue(key,value);};
 std::wstring name=L"Internet Explorer "+std::to_wstring(LegacyVersion()),app=L"IENative.InternetExplorer"+std::to_wstring(LegacyVersion());
 set(2,command.c_str());set(3,icon.c_str());set(4,name.c_str());HRESULT hr=set(5,app.c_str());store->Release();Log(L"IE taskbar identity: %08lx\n",hr);
}
static UINT IconMessage(){static UINT message=RegisterWindowMessageW(L"IENative.IE7.OriginalWindowIcon");return message;}
static LRESULT CALLBACK BrowserIconProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
 if(message==WM_SETICON){HICON icon=OriginalIcon(wp!=ICON_BIG);if(icon)lp=(LPARAM)icon;}
 if(message==IconMessage()){
  HICON smallIcon=OriginalIcon(true),bigIcon=OriginalIcon(false);
  if(smallIcon&&bigIcon){SendMessageW(window,WM_SETICON,ICON_SMALL,(LPARAM)smallIcon);SendMessageW(window,WM_SETICON,ICON_BIG,(LPARAM)bigIcon);SetTaskbarIdentity(window);}return 0;
 }
 if(message==WM_NCDESTROY){SetTaskbarIdentity(window,true);RemoveWindowSubclass(window,BrowserIconProc,id);}
 return DefSubclassProc(window,message,wp,lp);
}
static void BrowserIcon(HWND child){
 HWND frame=GetAncestor(child,GA_ROOT);wchar_t cls[64]{};GetClassNameW(frame,cls,64);
 if(!wcscmp(cls,L"IEFrame")){DWORD_PTR data=0;if(!GetWindowSubclass(frame,BrowserIconProc,7,&data)){SetWindowSubclass(frame,BrowserIconProc,7,0);PostMessageW(frame,IconMessage(),0,0);}}
}
static UINT FitMessage(){static UINT message=RegisterWindowMessageW(L"IENative.IE7.FitAddressControls");return message;}
static void AddressBorder(HWND window,HDC supplied=nullptr,HWND origin=nullptr){
 RECT r{};GetClientRect(window,&r);if(origin&&origin!=window)MapWindowPoints(window,origin,(POINT*)&r,2);
 HDC dc=supplied?supplied:GetWindowDC(window);if(!dc)return;
 HWND focus=GetFocus();bool active=focus==window||IsChild(window,focus);
 FrameRect(dc,&r,GetSysColorBrush(active?COLOR_HIGHLIGHT:COLOR_3DSHADOW));if(!supplied)ReleaseDC(window,dc);
}
static LRESULT CALLBACK AddressEditProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR container){
 if(message==WM_ERASEBKGND){RECT r{};GetClientRect(window,&r);FillRect((HDC)wp,&r,GetSysColorBrush(COLOR_WINDOW));return 1;}
 if(message==WM_CTLCOLOREDIT||message==WM_CTLCOLORSTATIC){SetBkColor((HDC)wp,GetSysColor(COLOR_WINDOW));SetTextColor((HDC)wp,GetSysColor(COLOR_WINDOWTEXT));return (LRESULT)GetSysColorBrush(COLOR_WINDOW);}
 LRESULT result=DefSubclassProc(window,message,wp,lp);
 if(message==WM_SETFOCUS||message==WM_KILLFOCUS)RedrawWindow((HWND)container,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
 if(message==WM_PAINT||message==WM_SETFOCUS||message==WM_KILLFOCUS)AddressBorder((HWND)container);
 if(message==WM_PRINTCLIENT||message==WM_PRINT)AddressBorder((HWND)container,(HDC)wp,window);
 if(message==WM_NCDESTROY)RemoveWindowSubclass(window,AddressEditProc,id);
 return result;
}
static UINT NavigationMessage(){static UINT message=RegisterWindowMessageW(L"IENative.IE7.NavigationLayout");return message;}
#include "modern_glass.h"
extern "C" __declspec(dllexport) BOOL WINAPI CompatIsCompositionActive(){
 if(SpoofIE7Vista())return IsCompositionActive();
 // The original payload uses its XP path on modern hosts. Its GDI controls
 // must also use their opaque XP paint path; our frame extension is separate.
 // Vista continues to use the real native composition response.
 OSVERSIONINFOW host{sizeof(host)};wchar_t disabled[8]{};
 if(GetVersionExW(&host)&&(host.dwMajorVersion>6||(host.dwMajorVersion==6&&host.dwMinorVersion>=2))&&!GetEnvironmentVariableW(L"IE_NATIVE_DISABLE_MODERN_GLASS",disabled,_countof(disabled)))return FALSE;
 return IsCompositionActive();
}
static int VistaTravelInset(HWND rebar,HWND travel){
 if(!UseNativeVistaVersion()||!travel)return 0;
 // Record the original inset before the travel subclass clamps its position.
 // Store one plus the inset so zero is distinguishable from an unset property.
 HANDLE saved=GetPropW(travel,L"IENative.TravelInset");
 if(saved)return (int)(INT_PTR)saved-1;
 RECT bounds{};GetWindowRect(travel,&bounds);MapWindowPoints(nullptr,rebar,(POINT*)&bounds,2);
 int inset=bounds.left<0?-bounds.left:0;
 SetPropW(travel,L"IENative.TravelInset",(HANDLE)(INT_PTR)(inset+1));return inset;
}
static LRESULT CALLBACK VistaTravelProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
 LRESULT result=DefSubclassProc(window,message,wp,lp);
 if(message==WM_WINDOWPOSCHANGING){
  auto position=(WINDOWPOS*)lp;
  // The XP travel band requests a small negative leading inset. Under Vista's
  // native glass path that clips the original Back-button edge at the rebar.
  if(!(position->flags&SWP_NOMOVE)&&position->x<0)position->x=0;
 }
 if(message==WM_NCDESTROY){RemovePropW(window,L"IENative.TravelInset");RemoveWindowSubclass(window,VistaTravelProc,id);}
 return result;
}
static void FitVistaTravel(HWND rebar,HWND travel){
 if(!UseNativeVistaVersion()||!travel)return;
 SetWindowSubclass(travel,VistaTravelProc,7,0);
 RECT bounds{};GetWindowRect(travel,&bounds);MapWindowPoints(nullptr,rebar,(POINT*)&bounds,2);
 if(bounds.left<0)SetWindowPos(travel,nullptr,0,bounds.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
 HWND toolbar=FindWindowExW(travel,nullptr,L"ToolbarWindow32",nullptr);
 RECT first{};
 if(toolbar&&SendMessageW(toolbar,TB_GETITEMRECT,0,(LPARAM)&first)&&first.left<0)SendMessageW(toolbar,TB_SETINDENT,0,0);
}
static BOOL CALLBACK InspectNavigationBands(HWND window,LPARAM){
 wchar_t type[128]{};GetClassNameW(window,type,128);if(wcscmp(type,L"ReBarWindow32"))return TRUE;
 int count=(int)SendMessageW(window,RB_GETBANDCOUNT,0,0),travel=-1,address=-1;HWND travelWindow=nullptr;
 for(int i=0;i<count;i++){REBARBANDINFOW band{sizeof(band)};band.fMask=RBBIM_CHILD|RBBIM_SIZE|RBBIM_CHILDSIZE|RBBIM_ID|RBBIM_IDEALSIZE|RBBIM_STYLE;
  if(SendMessageW(window,RB_GETBANDINFOW,i,(LPARAM)&band)){wchar_t cls[128]{};GetClassNameW(band.hwndChild,cls,128);
   if(!wcscmp(cls,L"TravelBand")){travel=i;travelWindow=band.hwndChild;}
   if(!wcscmp(cls,L"Address Band Root"))address=i;
  }
 }
 if(travel>=0&&address>=0){
  REBARBANDINFOW band{sizeof(band)};band.fMask=RBBIM_STYLE|RBBIM_CHILDSIZE|RBBIM_IDEALSIZE;SendMessageW(window,RB_GETBANDINFOW,travel,(LPARAM)&band);
  // Moving the original child out of its negative inset also needs space in
  // the rebar; otherwise it consumes the address band's leading border/gap.
  int leadingInset=VistaTravelInset(window,travelWindow);
  band.fMask=RBBIM_STYLE|RBBIM_SIZE;band.fStyle|=RBBS_FIXEDSIZE;band.cx=band.cxMinChild+leadingInset;SendMessageW(window,RB_SETBANDINFOW,travel,(LPARAM)&band);
  SendMessageW(window,RB_MAXIMIZEBAND,address,FALSE);
  FitVistaTravel(window,travelWindow);
  ExtendModernBrowserGlass(window);
 }return TRUE;
}
static LRESULT CALLBACK NavigationProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
 static thread_local bool fitting=false;
 if(message==NavigationMessage()){
  RemovePropW(window,L"IENative.GlassLayoutPending");
  if(!fitting){fitting=true;InspectNavigationBands(window,0);EnumChildWindows(window,InspectNavigationBands,0);fitting=false;}return 0;
 }
 LRESULT result=DefSubclassProc(window,message,wp,lp);
 if(!fitting&&message==WM_SIZE)PostMessageW(window,NavigationMessage(),0,0);
 if(message==WM_NCDESTROY)RemoveWindowSubclass(window,NavigationProc,id);
 return result;
}
static BOOL CALLBACK FitPageControls(HWND window,LPARAM){
 wchar_t cls[64]{},title[64]{};GetClassNameW(window,cls,64);GetWindowTextW(window,title,64);
 if(!wcscmp(cls,L"ToolbarWindow32")&&!wcscmp(title,L"Page Control")){
  HWND parent=GetParent(window);
  HWND combo=FindWindowExW(parent,nullptr,L"ComboBoxEx32",nullptr);
  // IE7 can recreate the edit after the toolbar has already been fitted.
  // Install painting independently of whether another resize is necessary.
  if(combo){
   SetWindowSubclass(combo,AddressEditProc,7,(DWORD_PTR)combo);
   HWND inner=FindWindowExW(combo,nullptr,L"ComboBox",nullptr);
   if(inner){SetWindowSubclass(inner,AddressEditProc,7,(DWORD_PTR)combo);HWND edit=FindWindowExW(inner,nullptr,L"Edit",nullptr);if(edit)SetWindowSubclass(edit,AddressEditProc,7,(DWORD_PTR)combo);}
  }
  RECT r{};GetClientRect(window,&r);int required=0;
  int count=(int)SendMessageW(window,TB_BUTTONCOUNT,0,0);
  for(int i=0;i<count;i++){RECT item{};if(SendMessageW(window,TB_GETITEMRECT,i,(LPARAM)&item)&&item.right>required)required=item.right;}
  if(required>r.right){
   RECT bar{};GetWindowRect(window,&bar);MapWindowPoints(nullptr,parent,(POINT*)&bar,2);
   int left=bar.right-required;
   RECT edit{};
   if(combo){GetWindowRect(combo,&edit);MapWindowPoints(nullptr,parent,(POINT*)&edit,2);}
   if(combo&&left>edit.left+20){
    SetWindowPos(combo,nullptr,0,0,left-edit.left,edit.bottom-edit.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    SetWindowPos(window,nullptr,left,bar.top,required,bar.bottom-bar.top,SWP_NOZORDER|SWP_NOACTIVATE);
   }
  }
 }return TRUE;
}
static LRESULT CALLBACK AddressBandProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
 if(message==FitMessage()){EnumChildWindows(window,FitPageControls,0);return 0;}
 LRESULT result=DefSubclassProc(window,message,wp,lp);
 static thread_local bool fitting=false;
 if(!fitting&&(message==WM_SIZE||message==WM_WINDOWPOSCHANGED||message==WM_PARENTNOTIFY)){
  fitting=true;EnumChildWindows(window,FitPageControls,0);fitting=false;
 }
 if(message==WM_NCDESTROY)RemoveWindowSubclass(window,AddressBandProc,id);
 return result;
}
extern "C" __declspec(dllexport) HTHEME WINAPI CompatOpenThemeData(HWND window,LPCWSTR classes){
 Log(L"IE7 theme class: %s\n",classes?classes:L"<null>");
 // Windows 8+ reused AddressBand parts for different graphics. IE7's own
 // unthemed path supplies the correct refresh/stop bitmaps from IEFRAME.
 OSVERSIONINFOW version{sizeof(version)};GetVersionExW(&version);
 if(classes&&!_wcsicmp(classes,L"AddressBand")){
  BrowserIcon(window);
  // Rebar stretching also occurs on Vista; it is independent of theme sprites.
  HWND rebar=GetParent(window);SetWindowSubclass(rebar,NavigationProc,7,0);PostMessageW(rebar,NavigationMessage(),0,0);
 }
 // Vista UI spoofing needs the native themed controls as well as the Vista
 // version response. Keep the XP fallback only for the other modern paths.
 if(!SpoofIE7Vista()&&classes&&!_wcsicmp(classes,L"SearchBox")&&(version.dwMajorVersion>6||(version.dwMajorVersion==6&&version.dwMinorVersion>=2)))return nullptr;
 if(!SpoofIE7Vista()&&classes&&!_wcsicmp(classes,L"AddressBand")&&(version.dwMajorVersion>6||(version.dwMajorVersion==6&&version.dwMinorVersion>=2))){
  // The modern toolbar adds padding to the fallback buttons. Keep both icons
  // within IE7's original two-button allocation after its own layout runs.
  SetWindowSubclass(window,AddressBandProc,7,0);PostMessageW(window,FitMessage(),0,0);return nullptr;
 }
 HTHEME theme=OpenThemeData(window,classes);
 if(SpoofIE7Vista()&&classes&&!_wcsicmp(classes,L"AddressBand"))
  SetPropW(GetAncestor(window,GA_ROOT),L"IENative.NativeAddressTheme",(HANDLE)(INT_PTR)(theme!=nullptr));
 return theme;
}
class LegacyDesktop:public IShellFolder {
 LONG refs=1;IShellFolder* desktop;
public:
 explicit LegacyDesktop(IShellFolder* original):desktop(original){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {if(!out)return E_POINTER;if(id==IID_IUnknown||id==IID_IShellFolder){*out=this;AddRef();return S_OK;}return desktop->QueryInterface(id,out);}
 ULONG STDMETHODCALLTYPE AddRef() override{return InterlockedIncrement(&refs);}
 ULONG STDMETHODCALLTYPE Release() override{LONG n=InterlockedDecrement(&refs);if(!n){desktop->Release();delete this;}return n;}
 HRESULT STDMETHODCALLTYPE ParseDisplayName(HWND w,IBindCtx* ctx,LPWSTR name,ULONG* eaten,PIDLIST_RELATIVE* out,ULONG* attrs) override{
  if(name&&PathIsURLW(name)){
   IShellFolder* internet=nullptr;HRESULT hr=CoCreateInstance(internetFolder,nullptr,CLSCTX_INPROC_SERVER,IID_IShellFolder,(void**)&internet);
   if(SUCCEEDED(hr)){
    PIDLIST_RELATIVE child=nullptr;hr=internet->ParseDisplayName(w,ctx,name,eaten,&child,attrs);internet->Release();
    if(SUCCEEDED(hr)&&child){
     Log(L"IE7 URL parse %s child cb=%u type=%02x %02x\n",name,child->mkid.cb,child->mkid.abID[0],child->mkid.abID[1]);
     *out=child;return S_OK;
    }
    Log(L"IE7 URL parse failed: %08lx\n",hr);return hr;
   }
   return hr;
  }
  return desktop->ParseDisplayName(w,ctx,name,eaten,out,attrs);
 }
 HRESULT STDMETHODCALLTYPE EnumObjects(HWND w,SHCONTF flags,IEnumIDList** out) override{return desktop->EnumObjects(w,flags,out);}
 HRESULT STDMETHODCALLTYPE BindToObject(PCUIDLIST_RELATIVE p,IBindCtx* ctx,REFIID id,void** out) override{return desktop->BindToObject(p,ctx,id,out);}
 HRESULT STDMETHODCALLTYPE BindToStorage(PCUIDLIST_RELATIVE p,IBindCtx* ctx,REFIID id,void** out) override{return desktop->BindToStorage(p,ctx,id,out);}
 HRESULT STDMETHODCALLTYPE CompareIDs(LPARAM flags,PCUIDLIST_RELATIVE a,PCUIDLIST_RELATIVE b) override{return desktop->CompareIDs(flags,a,b);}
 HRESULT STDMETHODCALLTYPE CreateViewObject(HWND w,REFIID id,void** out) override{return desktop->CreateViewObject(w,id,out);}
 HRESULT STDMETHODCALLTYPE GetAttributesOf(UINT n,PCUITEMID_CHILD_ARRAY p,SFGAOF* a) override{return desktop->GetAttributesOf(n,p,a);}
 HRESULT STDMETHODCALLTYPE GetUIObjectOf(HWND w,UINT n,PCUITEMID_CHILD_ARRAY p,REFIID id,UINT* r,void** out) override{return desktop->GetUIObjectOf(w,n,p,id,r,out);}
 HRESULT STDMETHODCALLTYPE GetDisplayNameOf(PCUITEMID_CHILD p,SHGDNF flags,STRRET* out) override{return desktop->GetDisplayNameOf(p,flags,out);}
 HRESULT STDMETHODCALLTYPE SetNameOf(HWND w,PCUITEMID_CHILD p,LPCWSTR name,SHGDNF flags,PITEMID_CHILD* out) override{return desktop->SetNameOf(w,p,name,flags,out);}
};
extern "C" __declspec(dllexport) HRESULT WINAPI CompatSHGetDesktopFolder(IShellFolder** folder){
 HRESULT hr=SHGetDesktopFolder(folder);
 if(SUCCEEDED(hr)&&IsIE7())*folder=new LegacyDesktop(*folder);
 return hr;
}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatSHBindToParent(PCIDLIST_ABSOLUTE pidl,REFIID iid,void** out,PCUITEMID_CHILD* last){
 if(pidl&&pidl->mkid.cb>=3&&pidl->mkid.abID[0]==0x61&&IsIE7()&&ILIsEmpty(ILNext(pidl))){
  if(last)*last=ILFindLastID(pidl);
  HRESULT hr=CoCreateInstance(internetFolder,nullptr,CLSCTX_INPROC_SERVER,iid,out);
  Log(L"IE7 legacy URL parent: %08lx\n",hr);return hr;
 }
 return SHBindToParent(pidl,iid,out,last);
}
static BOOL CALLBACK ReadBHO(PINIT_ONCE,void*,void**) ;
static INIT_ONCE initBHO=INIT_ONCE_STATIC_INIT;
static GUID bho[128];static unsigned bhoCount=0;
static BOOL CALLBACK ReadBHO(PINIT_ONCE,void*,void**) {
 for(int r=0;r<2;r++){
  HKEY key=nullptr;if(RegOpenKeyExW(r?HKEY_CURRENT_USER:HKEY_LOCAL_MACHINE,L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects",0,KEY_READ|KEY_WOW64_32KEY,&key)!=ERROR_SUCCESS)continue;
  for(DWORD i=0;bhoCount<128;i++){wchar_t text[128];DWORD size=128;if(RegEnumKeyExW(key,i,text,&size,nullptr,nullptr,nullptr,nullptr)!=ERROR_SUCCESS)break;
   GUID id;if(SUCCEEDED(CLSIDFromString(text,&id)))bho[bhoCount++]=id;
  }RegCloseKey(key);
 }return TRUE;
}
#include "ie7_vista_broker.h"
extern "C" __declspec(dllexport) HRESULT WINAPI CompatCoCreateInstance(REFCLSID clsid,IUnknown* outer,DWORD context,REFIID iid,void** object) {
 const CLSID broker={0x300165d9,0x44b1,0x4c7a,{0xad,0x58,0x4a,0x9e,0x72,0x00,0xe2,0xe8}};
 if(SpoofIE7Vista()&&IsEqualCLSID(clsid,broker)&&(context&CLSCTX_LOCAL_SERVER))return CreatePrivateIE7Broker(outer,context,iid,object);
 InitOnceExecuteOnce(&initBHO,ReadBHO,nullptr,nullptr);
 for(unsigned i=0;i<bhoCount;i++)if(IsEqualGUID(clsid,bho[i])){if(object)*object=nullptr;Log(L"Excluded host BHO\n");return REGDB_E_CLASSNOTREG;}
 return CoCreateInstance(clsid,outer,context,iid,object);
}
extern "C" __declspec(dllexport) INT_PTR WINAPI CompatDialogBoxParamW(HINSTANCE instance,LPCWSTR resource,HWND parent,DLGPROC procedure,LPARAM parameter) {
 wchar_t path[MAX_PATH]{};GetModuleFileNameW(instance,path,MAX_PATH);const wchar_t* file=wcsrchr(path,L'\\');file=file?file+1:path;
 if(IS_INTRESOURCE(resource)&&(ULONG_PTR)resource==0x1160&&_wcsicmp(file,L"shdoclc.dll")==0){Log(L"Default browser prompt: No\n");return IDNO;}
 if(IS_INTRESOURCE(resource)&&(ULONG_PTR)resource==0x1160&&IsIE7()){
  HRSRC found=FindResourceW(instance,resource,RT_DIALOG);
  DWORD bytes=found?SizeofResource(instance,found):0;
  const wchar_t* data=found?(const wchar_t*)LockResource(LoadResource(instance,found)):nullptr;
  const wchar_t text[]=L"Internet Explorer is not currently your default browser";
  for(DWORD i=0;data&&i+_countof(text)-1<=bytes/2;i++)if(!memcmp(data+i,text,(_countof(text)-1)*sizeof(wchar_t))){Log(L"IE7 default browser prompt: No\n");return IDNO;}
 }
 return DialogBoxParamW(instance,resource,parent,procedure,parameter);
}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatFlushClipboard(){return OleFlushClipboard();}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatAssocQueryStringW(ASSOCF flags,ASSOCSTR type,LPCWSTR association,LPCWSTR extra,LPWSTR output,DWORD* count){return AssocQueryStringW(flags,type,association,extra,output,count);}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatAssocQueryStringA(ASSOCF flags,ASSOCSTR type,LPCSTR association,LPCSTR extra,LPSTR output,DWORD* count){return AssocQueryStringA(flags,type,association,extra,output,count);}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatAssocQueryStringByKeyW(ASSOCF flags,ASSOCSTR type,HKEY key,LPCWSTR extra,LPWSTR output,DWORD* count){
 DWORD length=(DWORD)(ULONG_PTR)count;if(length>0&&length<65536){Log(L"Association scalar length adapted: %lu\n",length);count=&length;}
 return AssocQueryStringByKeyW(flags,type,key,extra,output,count);
}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatAssocQueryStringByKeyA(ASSOCF flags,ASSOCSTR type,HKEY key,LPCSTR extra,LPSTR output,DWORD* count){return AssocQueryStringByKeyA(flags,type,key,extra,output,count);}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatAssocQueryKeyW(ASSOCF flags,ASSOCKEY type,LPCWSTR association,LPCWSTR extra,HKEY* output){return AssocQueryKeyW(flags,type,association,extra,output);}
extern "C" __declspec(dllexport) HRESULT WINAPI CompatAssocQueryKeyA(ASSOCF flags,ASSOCKEY type,LPCSTR association,LPCSTR extra,HKEY* output){return AssocQueryKeyA(flags,type,association,extra,output);}

static void ImageLog(HINSTANCE instance,LPCWSTR resource,UINT type,HANDLE result){
 wchar_t path[MAX_PATH]{};GetModuleFileNameW(instance,path,MAX_PATH);
 if(IS_INTRESOURCE(resource))Log(L"IMAGE module=%s id=%u type=%u result=%p error=%lu\n",path,(unsigned)(ULONG_PTR)resource,type,result,GetLastError());
}
static HINSTANCE BitmapModule(HINSTANCE original,LPCWSTR name){
 if(!original||!IS_INTRESOURCE(name))return original;
 unsigned id=(unsigned)(ULONG_PTR)name;if(id!=204&&id!=205&&id!=240)return original;
 wchar_t path[32768]{};GetModuleFileNameW(original,path,32768);const wchar_t* file=wcsrchr(path,L'\\');file=file?file+1:path;
 if(_wcsicmp(file,L"i6shell.dll")&&_wcsicmp(file,L"shell32.dll"))return original;
 GetModuleFileNameW(nullptr,path,32768);wchar_t* end=wcsrchr(path,L'\\');if(!end)return original;
 wcscpy_s(end,32768-(end-path),L"\\shellgfx.dll");
 static HMODULE resources=nullptr;
 if(!resources)resources=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_AS_DATAFILE);
 return resources?resources:original;
}
extern "C" __declspec(dllexport) HANDLE WINAPI CompatLoadImageW(HINSTANCE instance,LPCWSTR name,UINT type,int x,int y,UINT flags){if(type==IMAGE_BITMAP)instance=BitmapModule(instance,name);HANDLE result=LoadImageW(instance,name,type,x,y,flags);ImageLog(instance,name,type,result);return result;}
extern "C" __declspec(dllexport) HANDLE WINAPI CompatLoadImageA(HINSTANCE instance,LPCSTR name,UINT type,int x,int y,UINT flags){if(type==IMAGE_BITMAP&&IS_INTRESOURCE(name))instance=BitmapModule(instance,(LPCWSTR)name);HANDLE result=LoadImageA(instance,name,type,x,y,flags);if(IS_INTRESOURCE(name))ImageLog(instance,(LPCWSTR)name,type,result);return result;}
extern "C" __declspec(dllexport) HBITMAP WINAPI CompatLoadBitmapW(HINSTANCE instance,LPCWSTR name){instance=BitmapModule(instance,name);HBITMAP result=LoadBitmapW(instance,name);ImageLog(instance,name,IMAGE_BITMAP,result);return result;}
extern "C" __declspec(dllexport) HBITMAP WINAPI CompatLoadBitmapA(HINSTANCE instance,LPCSTR name){if(IS_INTRESOURCE(name))instance=BitmapModule(instance,(LPCWSTR)name);HBITMAP result=LoadBitmapA(instance,name);if(IS_INTRESOURCE(name))ImageLog(instance,(LPCWSTR)name,IMAGE_BITMAP,result);return result;}
