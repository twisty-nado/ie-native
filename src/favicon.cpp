#include <windows.h>
#include <commctrl.h>
#include <winhttp.h>
#include <oleacc.h>
#include <mshtml.h>
#include <wincodec.h>
#include <process.h>
#include <string>
#include <vector>

namespace {
UINT ResultMessage(){static UINT message=RegisterWindowMessageW(L"IENative.Favicon.Downloaded");return message;}
volatile LONG generation=0;
struct State {HWND frame,combo=nullptr;UINT_PTR timer=0;LONG token=0;std::wstring page,source;HICON icon=nullptr;HIMAGELIST images=nullptr;int image=-1;bool polling=false;};
struct Work {HWND frame;LONG token;std::wstring source;};
static HICON Decode(const std::vector<BYTE>& bytes){
 wchar_t directory[MAX_PATH]{},file[MAX_PATH]{};if(!GetTempPathW(MAX_PATH,directory)||!GetTempFileNameW(directory,L"ief",0,file))return nullptr;
 HANDLE output=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,nullptr);DWORD written=0;
 if(output==INVALID_HANDLE_VALUE){DeleteFileW(file);return nullptr;}bool saved=WriteFile(output,bytes.data(),(DWORD)bytes.size(),&written,nullptr)&&written==bytes.size();CloseHandle(output);
 HICON icon=saved?(HICON)LoadImageW(nullptr,file,IMAGE_ICON,16,16,LR_LOADFROMFILE):nullptr;
 // Vista's WIC supplies PNG decoding when the page does not use an ICO file.
 if(saved&&!icon){
  IWICImagingFactory* factory=nullptr;IWICBitmapDecoder* decoder=nullptr;IWICBitmapFrameDecode* frame=nullptr;IWICBitmapScaler* scaler=nullptr;IWICFormatConverter* converter=nullptr;
  HRESULT hr=CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory));
  if(SUCCEEDED(hr))hr=factory->CreateDecoderFromFilename(file,nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder);
  if(SUCCEEDED(hr))hr=decoder->GetFrame(0,&frame);
  UINT width=0,height=0;if(SUCCEEDED(hr))hr=frame->GetSize(&width,&height);if(width>2048||height>2048)hr=E_FAIL;
  if(SUCCEEDED(hr))hr=factory->CreateBitmapScaler(&scaler);
  if(SUCCEEDED(hr))hr=scaler->Initialize(frame,16,16,WICBitmapInterpolationModeFant);
  if(SUCCEEDED(hr))hr=factory->CreateFormatConverter(&converter);
  if(SUCCEEDED(hr))hr=converter->Initialize(scaler,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom);
  if(SUCCEEDED(hr)){BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=16;info.bmiHeader.biHeight=-16;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;void* data=nullptr;HBITMAP color=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&data,nullptr,0);BYTE maskBits[32]{};HBITMAP mask=CreateBitmap(16,16,1,1,maskBits);
   if(color&&mask&&SUCCEEDED(converter->CopyPixels(nullptr,64,1024,(BYTE*)data))){ICONINFO ii{};ii.fIcon=TRUE;ii.hbmColor=color;ii.hbmMask=mask;icon=CreateIconIndirect(&ii);}if(color)DeleteObject(color);if(mask)DeleteObject(mask);
  }
  if(converter)converter->Release();if(scaler)scaler->Release();if(frame)frame->Release();if(decoder)decoder->Release();if(factory)factory->Release();
 }DeleteFileW(file);return icon;
}
static HICON Download(const std::wstring& url){
 URL_COMPONENTS parts{};parts.dwStructSize=sizeof(parts);parts.dwSchemeLength=parts.dwHostNameLength=parts.dwUrlPathLength=parts.dwExtraInfoLength=(DWORD)-1;
 if(!WinHttpCrackUrl(url.c_str(),0,0,&parts)||(parts.nScheme!=INTERNET_SCHEME_HTTP&&parts.nScheme!=INTERNET_SCHEME_HTTPS)||parts.dwUserNameLength||parts.dwPasswordLength)return nullptr;
 std::wstring host(parts.lpszHostName,parts.dwHostNameLength),path(parts.lpszUrlPath,parts.dwUrlPathLength);if(parts.dwExtraInfoLength)path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);if(path.empty())path=L"/";
 HINTERNET session=WinHttpOpen(L"IE Native favicon compatibility",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);if(!session)return nullptr;
 WinHttpSetTimeouts(session,2500,2500,2500,2500);HINTERNET connection=WinHttpConnect(session,host.c_str(),parts.nPort,0);HINTERNET request=connection?WinHttpOpenRequest(connection,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,parts.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):nullptr;
 std::vector<BYTE> bytes;bool okay=request&&WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)&&WinHttpReceiveResponse(request,nullptr);
 DWORD status=0,size=sizeof(status);if(okay)okay=WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)&&status==200;
 while(okay){BYTE block[8192];DWORD count=0;if(!WinHttpReadData(request,block,sizeof(block),&count)){okay=false;break;}if(!count)break;if(bytes.size()+count>512*1024){okay=false;break;}bytes.insert(bytes.end(),block,block+count);}
 if(request)WinHttpCloseHandle(request);if(connection)WinHttpCloseHandle(connection);WinHttpCloseHandle(session);return okay&&!bytes.empty()?Decode(bytes):nullptr;
}
static unsigned __stdcall Worker(void* value){
 auto work=(Work*)value;CoInitializeEx(nullptr,COINIT_MULTITHREADED);HICON icon=Download(work->source);CoUninitialize();
 DWORD pid=0;GetWindowThreadProcessId(work->frame,&pid);if(pid!=GetCurrentProcessId()||!PostMessageW(work->frame,ResultMessage(),work->token,(LPARAM)icon)){if(icon)DestroyIcon(icon);}delete work;return 0;
}
struct Controls {HWND server=nullptr,combo=nullptr,tab=nullptr;};
static BOOL CALLBACK Find(HWND window,LPARAM value){auto c=(Controls*)value;wchar_t name[64]{};GetClassNameW(window,name,64);if(!wcscmp(name,L"Internet Explorer_Server")&&!c->server)c->server=window;if(!wcscmp(name,L"ComboBoxEx32"))c->combo=window;if(!wcscmp(name,L"TabWindowClass"))c->tab=window;return TRUE;}
static void Apply(State* state){
 if(!state->icon)return;Controls controls;EnumChildWindows(state->frame,Find,(LPARAM)&controls);
 if(controls.combo){HIMAGELIST current=(HIMAGELIST)SendMessageW(controls.combo,CBEM_GETIMAGELIST,0,0);
  if(current!=state->images||controls.combo!=state->combo){if(state->images)ImageList_Destroy(state->images);state->images=current?ImageList_Duplicate(current):ImageList_Create(16,16,ILC_COLOR32|ILC_MASK,4,4);state->image=-1;state->combo=controls.combo;}
  if(state->images){if(state->image<0)state->image=ImageList_AddIcon(state->images,state->icon);else ImageList_ReplaceIcon(state->images,state->image,state->icon);SendMessageW(controls.combo,CBEM_SETIMAGELIST,0,(LPARAM)state->images);COMBOBOXEXITEMW item{};item.mask=CBEIF_IMAGE|CBEIF_SELECTEDIMAGE;item.iItem=-1;item.iImage=item.iSelectedImage=state->image;SendMessageW(controls.combo,CBEM_SETITEMW,0,(LPARAM)&item);InvalidateRect(controls.combo,nullptr,TRUE);}
 }
 if(controls.tab){SendMessageW(controls.tab,WM_SETICON,ICON_SMALL,(LPARAM)CopyIcon(state->icon));}
 else SendMessageW(state->frame,WM_SETICON,ICON_SMALL,(LPARAM)CopyIcon(state->icon));
}
static void Poll(State* state){
 if(state->polling)return;state->polling=true;Controls controls;EnumChildWindows(state->frame,Find,(LPARAM)&controls);DWORD_PTR result=0;
 IHTMLDocument2* doc=nullptr;
 if(controls.server&&SendMessageTimeoutW(controls.server,RegisterWindowMessageW(L"WM_HTML_GETOBJECT"),0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,200,&result))ObjectFromLresult((LRESULT)result,IID_IHTMLDocument2,0,(void**)&doc);
 if(doc){BSTR ready=nullptr,url=nullptr;doc->get_readyState(&ready);doc->get_URL(&url);
  if(ready&&!wcscmp(ready,L"complete")&&url&&(!_wcsnicmp(url,L"http://",7)||!_wcsnicmp(url,L"https://",8))){
   std::wstring page=url,source;IHTMLDocument3* three=nullptr;if(SUCCEEDED(doc->QueryInterface(IID_IHTMLDocument3,(void**)&three))){IHTMLElementCollection* links=nullptr;BSTR tag=SysAllocString(L"link");if(SUCCEEDED(three->getElementsByTagName(tag,&links))&&links){long count=0;links->get_length(&count);for(long i=0;i<count&&i<64;i++){VARIANT index{},unused{};index.vt=VT_I4;index.lVal=i;IDispatch* dispatch=nullptr;if(SUCCEEDED(links->item(index,unused,&dispatch))&&dispatch){IHTMLLinkElement* link=nullptr;if(SUCCEEDED(dispatch->QueryInterface(IID_IHTMLLinkElement,(void**)&link))){BSTR rel=nullptr,href=nullptr;link->get_rel(&rel);link->get_href(&href);std::wstring relation=rel?rel:L"";for(auto& ch:relation)ch=(wchar_t)towlower(ch);if(relation.find(L"icon")!=std::wstring::npos&&href)source=href;SysFreeString(rel);SysFreeString(href);link->Release();}dispatch->Release();if(!source.empty())break;}}links->Release();}SysFreeString(tag);three->Release();}
   if(source.empty()){auto slash=page.find(L'/',page.find(L"://")+3);source=page.substr(0,slash)+L"/favicon.ico";}
   if(page!=state->page||source!=state->source){state->page=page;state->source=source;state->token=InterlockedIncrement(&generation);auto work=new Work{state->frame,state->token,source};uintptr_t thread=_beginthreadex(nullptr,0,Worker,work,0,nullptr);if(thread)CloseHandle((HANDLE)thread);else delete work;}
   else if(state->icon&&controls.combo){COMBOBOXEXITEMW item{};item.mask=CBEIF_IMAGE;item.iItem=-1;SendMessageW(controls.combo,CBEM_GETITEMW,0,(LPARAM)&item);if((HIMAGELIST)SendMessageW(controls.combo,CBEM_GETIMAGELIST,0,0)!=state->images||item.iImage!=state->image)Apply(state);}
  }SysFreeString(ready);SysFreeString(url);doc->Release();
 }state->polling=false;
}
static LRESULT CALLBACK WindowProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR value){
 auto state=(State*)value;
 if(message==WM_TIMER&&wp==state->timer){Poll(state);return 0;}
 if(message==ResultMessage()){HICON icon=(HICON)lp;if((LONG)wp==state->token){if(state->icon)DestroyIcon(state->icon);state->icon=icon;Apply(state);}else if(icon)DestroyIcon(icon);return 0;}
 if(message==WM_NCDESTROY){KillTimer(window,state->timer);RemoveWindowSubclass(window,WindowProc,id);if(state->images)ImageList_Destroy(state->images);if(state->icon)DestroyIcon(state->icon);delete state;}
 return DefSubclassProc(window,message,wp,lp);
}
}
extern "C" __declspec(dllexport) void WINAPI InitFavicon(HWND frame){DWORD_PTR existing=0;if(GetWindowSubclass(frame,WindowProc,0x1ef,&existing))return;auto state=new State{frame};if(!SetWindowSubclass(frame,WindowProc,0x1ef,(DWORD_PTR)state)){delete state;return;}state->timer=SetTimer(frame,(UINT_PTR)state,700,nullptr);}
