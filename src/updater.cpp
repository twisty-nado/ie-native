// Standalone per-user updater. Browser interfaces/engines never host this code.
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include "build_version.h"
#include <nlohmann/json.hpp>
using Json=nlohmann::json;

static std::wstring Wide(const std::string& value){
 if(value.empty())return {};int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),(int)value.size(),nullptr,0);
 if(!size)throw std::runtime_error("Invalid UTF-8 in release data");std::wstring result(size,0);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),(int)value.size(),&result[0],size);return result;
}
static std::wstring Parent(const std::wstring& path){return path.substr(0,path.find_last_of(L"\\/"));}
static bool Exists(const std::wstring& path){return GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;}
static std::wstring Quote(const std::wstring& value){
 std::wstring result=L"\"";unsigned slashes=0;
 for(wchar_t ch:value){if(ch==L'\\'){slashes++;continue;}if(ch==L'\"')result.append(slashes*2+1,L'\\');else result.append(slashes,L'\\');slashes=0;result+=ch;}
 result.append(slashes*2,L'\\');return result+L"\"";
}
static std::string Read(const std::wstring& path,size_t maximum){
 std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file)throw std::runtime_error("Cannot read downloaded file");auto length=file.tellg();
 if(length<0||(unsigned long long)length>maximum)throw std::runtime_error("Downloaded file exceeds its size limit");
 std::string data((size_t)length,0);file.seekg(0);if(length&&!file.read(&data[0],length))throw std::runtime_error("Incomplete downloaded file");return data;
}
static bool HexHash(const std::string& value){return value.size()==64&&value.find_first_not_of("0123456789abcdef")==std::string::npos;}
static std::string Hash(const std::wstring& path){
 HCRYPTPROV provider=0;HCRYPTHASH hash=0;
 if(!CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT))throw std::runtime_error("SHA-256 provider unavailable");
 if(!CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)){CryptReleaseContext(provider,0);throw std::runtime_error("SHA-256 initialization failed");}
 HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 bool ok=file!=INVALID_HANDLE_VALUE;BYTE block[65536];DWORD count=0;
 while(ok){if(!ReadFile(file,block,sizeof(block),&count,nullptr)){ok=false;break;}if(!count)break;ok=CryptHashData(hash,block,count,0)!=FALSE;}
 BYTE digest[32]{};DWORD size=sizeof(digest);if(ok)ok=CryptGetHashParam(hash,HP_HASHVAL,digest,&size,0)!=FALSE;
 if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);CryptDestroyHash(hash);CryptReleaseContext(provider,0);
 if(!ok||size!=32)throw std::runtime_error("Cannot hash the installer");std::string result;const char* hex="0123456789abcdef";
 for(BYTE b:digest){result+=hex[b>>4];result+=hex[b&15];}return result;
}
struct Release {int revision=0;std::string tag,name,url,checksum,digest;unsigned long long size=0;};
static int Revision(const std::string& tag){
 if(tag.size()<2||tag.size()>10||tag[0]!='r'||tag[1]=='0')return 0;
 unsigned long value=0;for(size_t i=1;i<tag.size();i++){if(tag[i]<'0'||tag[i]>'9')return 0;value=value*10+tag[i]-'0';if(value>100000000)return 0;}return (int)value;
}
static Release Select(const Json& feed,int current,bool preview){
 if(!feed.is_array())throw std::runtime_error("GitHub returned an invalid release list");Release best;
 for(const auto& item:feed){
  if(!item.is_object()||item.value("draft",true)||(!preview&&item.value("prerelease",true)))continue;
  std::string tag=item.value("tag_name","");int revision=Revision(tag);if(revision<=current||revision<=best.revision)continue;
  Release candidate;candidate.revision=revision;candidate.tag=tag;candidate.name="IENative-Setup-"+tag+".exe";
  std::string expected="https://github.com/twisty-nado/ie-native/releases/download/"+tag+"/"+candidate.name;
  if(!item.contains("assets")||!item["assets"].is_array())continue;
  int installers=0,checksums=0;
  for(const auto& asset:item["assets"]){
   if(!asset.is_object()||asset.value("state","")!="uploaded")continue;
   if(asset.value("name","")==candidate.name&&asset.value("browser_download_url","")==expected){
    installers++;candidate.url=expected;candidate.size=asset.value("size",0ULL);
    if(asset.contains("digest")&&asset["digest"].is_string())candidate.digest=asset["digest"].get<std::string>();
   }
   if(asset.value("name","")==candidate.name+".sha256"&&asset.value("browser_download_url","")==expected+".sha256"){checksums++;candidate.checksum=expected+".sha256";}
  }
  if(installers==1&&checksums==1&&candidate.size>0&&candidate.size<=512ULL*1024*1024&&
     (candidate.digest.empty()||(candidate.digest.substr(0,7)=="sha256:"&&HexHash(candidate.digest.substr(7)))))best=candidate;
 }
 return best;
}
static int Message(const std::wstring& title,const std::wstring& text,bool question=false){
 TASKDIALOGCONFIG config{sizeof(config)};config.hInstance=GetModuleHandleW(nullptr);config.pszWindowTitle=L"IE Native updates";
 config.pszMainInstruction=title.c_str();config.pszContent=text.c_str();config.pszMainIcon=MAKEINTRESOURCEW(201);
 config.dwCommonButtons=question?(TDCBF_YES_BUTTON|TDCBF_NO_BUTTON):TDCBF_OK_BUTTON;config.nDefaultButton=question?IDNO:IDOK;
 config.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_SIZE_TO_CONTENT;int button=IDCANCEL;
 if(FAILED(TaskDialogIndirect(&config,&button,nullptr,nullptr)))button=MessageBoxW(nullptr,text.c_str(),title.c_str(),question?(MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2):MB_OK);
 return button;
}
struct Settings {bool automatic=true,preview=false;};
static INT_PTR CALLBACK Options(HWND dialog,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_INITDIALOG){auto settings=(Settings*)lp;SetWindowLongPtrW(dialog,DWLP_USER,lp);CheckDlgButton(dialog,502,settings->automatic?BST_CHECKED:BST_UNCHECKED);CheckDlgButton(dialog,503,settings->preview?BST_CHECKED:BST_UNCHECKED);SendMessageW(dialog,WM_SETICON,ICON_SMALL,(LPARAM)LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(201)));return TRUE;}
 if(msg==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL)){
  if(LOWORD(wp)==IDOK){auto settings=(Settings*)GetWindowLongPtrW(dialog,DWLP_USER);settings->automatic=IsDlgButtonChecked(dialog,502)==BST_CHECKED;settings->preview=IsDlgButtonChecked(dialog,503)==BST_CHECKED;}EndDialog(dialog,LOWORD(wp));return TRUE;
 }return FALSE;
}
static DWORD Run(const std::wstring& executable,const std::vector<std::wstring>& args,DWORD timeout,bool hidden,const std::wstring& errors=L""){
 std::wstring command=Quote(executable);for(const auto& arg:args)command+=L" "+Quote(arg);
 STARTUPINFOW startup{sizeof(startup)};startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=hidden?SW_HIDE:SW_SHOWNORMAL;
 SECURITY_ATTRIBUTES security{sizeof(security),nullptr,TRUE};HANDLE log=INVALID_HANDLE_VALUE,nul=INVALID_HANDLE_VALUE;
 if(!errors.empty()){
  log=CreateFileW(errors.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&security,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);nul=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&security,OPEN_EXISTING,0,nullptr);
  if(log==INVALID_HANDLE_VALUE||nul==INVALID_HANDLE_VALUE){if(log!=INVALID_HANDLE_VALUE)CloseHandle(log);if(nul!=INVALID_HANDLE_VALUE)CloseHandle(nul);throw std::runtime_error("Cannot create update network log");}
  startup.dwFlags|=STARTF_USESTDHANDLES;startup.hStdInput=nul;startup.hStdOutput=nul;startup.hStdError=log;
 }
 PROCESS_INFORMATION process{};BOOL started=CreateProcessW(executable.c_str(),&command[0],nullptr,nullptr,!errors.empty(),hidden?CREATE_NO_WINDOW:0,nullptr,Parent(executable).c_str(),&startup,&process);
 if(log!=INVALID_HANDLE_VALUE)CloseHandle(log);if(nul!=INVALID_HANDLE_VALUE)CloseHandle(nul);
 if(!started)throw std::runtime_error("Cannot start the update component");CloseHandle(process.hThread);
 DWORD wait=WaitForSingleObject(process.hProcess,timeout),code=0;
 if(wait!=WAIT_OBJECT_0){if(hidden)TerminateProcess(process.hProcess,ERROR_TIMEOUT);CloseHandle(process.hProcess);throw std::runtime_error("Update component timed out; the current version is unchanged");}
 GetExitCodeProcess(process.hProcess,&code);CloseHandle(process.hProcess);return code;
}
static void Download(const std::wstring& tools,const std::wstring& work,const std::string& url,const std::wstring& destination,unsigned long long limit){
 if(url.rfind("https://",0)!=0)throw std::runtime_error("Updates require HTTPS");
 auto curl=tools+L"\\update-transport\\curl.exe",ca=tools+L"\\update-transport\\cacert.pem";
 if(!Exists(curl)||!Exists(ca))throw std::runtime_error("The bundled update transport is missing; reinstall the complete build");
 DWORD status=Run(curl,{L"--disable",L"--silent",L"--show-error",L"--fail",L"--location",L"--proto",L"=https",L"--proto-redir",L"=https",L"--tlsv1.2",L"--cacert",ca,L"--connect-timeout",L"15",L"--max-time",L"180",L"--max-filesize",std::to_wstring(limit),L"--user-agent",L"IE-Native-Updater/r43",L"--header",L"Accept: application/vnd.github+json",L"--output",destination,Wide(url)},210000,true,work+L"\\network.log");
 if(status)throw std::runtime_error("Secure update download failed (curl "+std::to_string(status)+"). Check the connection and system date; see the update log.");
 WIN32_FILE_ATTRIBUTE_DATA attributes{};if(!GetFileAttributesExW(destination.c_str(),GetFileExInfoStandard,&attributes)||((unsigned long long)attributes.nFileSizeHigh<<32|attributes.nFileSizeLow)>limit)throw std::runtime_error("Downloaded file exceeds its limit");
}
static std::wstring FreshDirectory(const std::wstring& state){
 HCRYPTPROV provider=0;BYTE bytes[16]{};if(!CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT))throw std::runtime_error("Update cache initialization failed");
 bool ok=CryptGenRandom(provider,sizeof(bytes),bytes)!=FALSE;CryptReleaseContext(provider,0);if(!ok)throw std::runtime_error("Update cache random generator failed");
 std::wstring path=state+L"\\download-";const wchar_t* hex=L"0123456789abcdef";for(BYTE b:bytes){path+=hex[b>>4];path+=hex[b&15];}
 if(!CreateDirectoryW(path.c_str(),nullptr))throw std::runtime_error("Cannot create a fresh update directory");return path;
}
static bool Verified(const std::wstring& path,const std::string& checksum,const Release& release){
 std::istringstream text(checksum);std::string expected,name,extra;text>>expected>>name;
 if(!name.empty()&&name[0]=='*')name.erase(0,1);
 if((text>>extra)||!HexHash(expected)||name!=release.name)return false;
 return (release.digest.empty()||release.digest=="sha256:"+expected)&&Hash(path)==expected;
}
static void CloseLauncher(DWORD pid,const std::wstring& root){
 if(!pid)return;HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!process)return;
 wchar_t path[32768]{};DWORD size=_countof(path);bool match=QueryFullProcessImageNameW(process,0,path,&size)&&!_wcsicmp(path,(root+L"\\IENative.exe").c_str());CloseHandle(process);if(!match)return;
 struct Target{DWORD pid;static BOOL CALLBACK Window(HWND window,LPARAM parameter){DWORD owner=0;GetWindowThreadProcessId(window,&owner);wchar_t cls[64]{};GetClassNameW(window,cls,64);if(owner==((Target*)parameter)->pid&&!wcscmp(cls,L"IENativeWizard"))PostMessageW(window,WM_CLOSE,0,0);return TRUE;}} target{pid};EnumWindows(Target::Window,(LPARAM)&target);
}
static void SelfTest(){
 auto item=[](int revision,bool preview){std::string tag="r"+std::to_string(revision),name="IENative-Setup-"+tag+".exe",url="https://github.com/twisty-nado/ie-native/releases/download/"+tag+"/"+name;return Json{{"tag_name",tag},{"draft",false},{"prerelease",preview},{"assets",Json::array({Json{{"name",name},{"state","uploaded"},{"size",100},{"browser_download_url",url}},Json{{"name",name+".sha256"},{"state","uploaded"},{"size",90},{"browser_download_url",url+".sha256"}}})}};};
 Json feed=Json::array({item(44,false),item(45,true),item(40,false)});
 if(Select(feed,43,false).revision!=44||Select(feed,43,true).revision!=45||Select(feed,50,true).revision)throw std::runtime_error("Channel/downgrade test failed");
 auto bad=item(99,false);bad["assets"][0]["browser_download_url"]="https://example.com/installer.exe";feed.push_back(bad);if(Select(feed,43,false).revision!=44)throw std::runtime_error("Asset URL test failed");
 bad=item(98,false);bad["assets"].erase(1);feed.push_back(bad);if(Select(feed,43,false).revision!=44)throw std::runtime_error("Missing checksum test failed");
 bad=item(97,false);bad["draft"]=true;feed.push_back(bad);if(Select(feed,43,false).revision!=44)throw std::runtime_error("Draft test failed");
 if(Revision("r0")||Revision("r../99")||Revision("r99999999999")||!HexHash(std::string(64,'a'))||HexHash(std::string(64,'G')))throw std::runtime_error("Input validation test failed");
 wchar_t temporary[MAX_PATH]{};GetTempPathW(_countof(temporary),temporary);
 struct OwnedFile{wchar_t path[MAX_PATH]{};~OwnedFile(){if(path[0])DeleteFileW(path);}} file;
 if(!GetTempFileNameW(temporary,L"inu",0,file.path))throw std::runtime_error("Cannot create integrity test fixture");
 {std::ofstream data(file.path,std::ios::binary);data<<"abc";}
 Release fixture;fixture.name="fixture.exe";std::string sha="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
 if(!Verified(file.path,sha+"  fixture.exe\n",fixture)||Verified(file.path,std::string(64,'0')+"  fixture.exe\n",fixture)||Verified(file.path,sha+"  other.exe\n",fixture))throw std::runtime_error("Installer integrity test failed");
 fixture.digest="sha256:"+std::string(64,'0');if(Verified(file.path,sha+"  fixture.exe\n",fixture))throw std::runtime_error("API digest mismatch test failed");
 std::cout<<"{\"passed\":true,\"stable_and_preview_selection\":true,\"downgrades_rejected\":true,\"unsafe_assets_rejected\":true,\"missing_checksums_rejected\":true,\"integrity_mismatches_rejected\":true}\n";
}
int wmain(int argc,wchar_t** argv){
 bool background=false,checkOnly=false,downloadOnly=false,forcePreview=false;int current=IE_NATIVE_REVISION;DWORD parent=0;std::wstring state,fixture;
 for(int i=1;i<argc;i++){std::wstring arg=argv[i];if(arg==L"--background")background=true;else if(arg==L"--check-only")checkOnly=true;else if(arg==L"--download-only"){downloadOnly=true;checkOnly=true;}else if(arg==L"--preview")forcePreview=true;else if(arg.rfind(L"--current=",0)==0)current=_wtoi(arg.c_str()+10);else if(arg.rfind(L"--state-dir=",0)==0)state=arg.substr(12);else if(arg.rfind(L"--test-feed=",0)==0)fixture=arg.substr(12);else if(arg.rfind(L"--parent-pid=",0)==0)parent=wcstoul(arg.c_str()+13,nullptr,10);else if(arg==L"--self-test"){try{SelfTest();return 0;}catch(...){return 2;}}else return 2;}
 if((!checkOnly&&(current!=IE_NATIVE_REVISION||forcePreview||!fixture.empty()))||current<1)return 2;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);
 HANDLE mutex=nullptr;
 try{
  wchar_t executable[32768]{};GetModuleFileNameW(nullptr,executable,_countof(executable));std::wstring tools=Parent(executable),root=Parent(tools);
  if(state.empty()){PWSTR local=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local)))throw std::runtime_error("Local application data is unavailable");state=std::wstring(local)+L"\\IENative\\Updates";CoTaskMemFree(local);}
  if(SHCreateDirectoryExW(nullptr,state.c_str(),nullptr)!=ERROR_SUCCESS&&!Exists(state))throw std::runtime_error("Cannot create updater state directory");
  std::wstring ini=state+L"\\settings.ini";Settings settings;settings.automatic=GetPrivateProfileIntW(L"Updates",L"Automatic",1,ini.c_str())!=0;settings.preview=GetPrivateProfileIntW(L"Updates",L"Preview",0,ini.c_str())!=0;
  if(!checkOnly){mutex=CreateMutexW(nullptr,TRUE,L"Local\\IENativeUpdater");if(!mutex)throw std::runtime_error("Cannot initialize updater");if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(mutex);if(!background)Message(L"An update check is already running",L"Please wait for it to finish.");return 0;}}
  if(!background&&!checkOnly){if(DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(501),nullptr,Options,(LPARAM)&settings)!=IDOK){CloseHandle(mutex);return 0;}WritePrivateProfileStringW(L"Updates",L"Automatic",settings.automatic?L"1":L"0",ini.c_str());WritePrivateProfileStringW(L"Updates",L"Preview",settings.preview?L"1":L"0",ini.c_str());}
  FILETIME time{};GetSystemTimeAsFileTime(&time);unsigned long long now=((unsigned long long)time.dwHighDateTime<<32)|time.dwLowDateTime;wchar_t stored[64]{};GetPrivateProfileStringW(L"Updates",L"LastCheck",L"0",stored,_countof(stored),ini.c_str());unsigned long long last=_wcstoui64(stored,nullptr,10);
  if(background&&(!settings.automatic||(now>=last&&now-last<864000000000ULL))){if(mutex)CloseHandle(mutex);return 0;}
  if(!checkOnly)WritePrivateProfileStringW(L"Updates",L"LastCheck",std::to_wstring(now).c_str(),ini.c_str());
  std::wstring work=FreshDirectory(state),feedPath=work+L"\\releases.json";
  if(fixture.empty())Download(tools,work,"https://api.github.com/repos/twisty-nado/ie-native/releases?per_page=100",feedPath,2*1024*1024);else feedPath=fixture;
  Release release=Select(Json::parse(Read(feedPath,2*1024*1024)),current,checkOnly?forcePreview:settings.preview);
  if(checkOnly)std::cout<<Json{{"current",current},{"preview",forcePreview},{"available",release.revision!=0},{"tag",release.tag}}.dump()<<std::endl;
  if(!release.revision){if(!background&&!checkOnly)Message(L"You're up to date",std::wstring(IE_NATIVE_VERSION)+L" has no newer compatible installer on the selected channel.");if(mutex)CloseHandle(mutex);return 0;}
  if(checkOnly&&!downloadOnly){if(mutex)CloseHandle(mutex);return 0;}
  if(!checkOnly&&Message(L"IE Native "+Wide(release.tag)+L" is available",L"Download the new installer? Your current version and browser windows stay intact until you choose to install.",true)!=IDYES){if(mutex)CloseHandle(mutex);return 0;}
  std::wstring setup=work+L"\\"+Wide(release.name),checksum=setup+L".sha256";
  Download(tools,work,release.checksum,checksum,4096);Download(tools,work,release.url,setup,512ULL*1024*1024);
  WIN32_FILE_ATTRIBUTE_DATA size{};GetFileAttributesExW(setup.c_str(),GetFileExInfoStandard,&size);
  if((((unsigned long long)size.nFileSizeHigh<<32)|size.nFileSizeLow)!=release.size||!Verified(setup,Read(checksum,4096),release))throw std::runtime_error("Installer integrity check failed. Nothing was installed.");
  if(downloadOnly){std::wcout<<L"VERIFIED_INSTALLER="<<setup<<L"\n";if(mutex)CloseHandle(mutex);return 0;}
  if(Message(L"The update is ready",L"Install now? The launcher will close. The installer keeps the previous version in its own folder for rollback; open browser windows are not terminated.",true)!=IDYES){if(mutex)CloseHandle(mutex);return 0;}
  std::wstring installRoot;auto versions=Parent(root);if(Parent(versions)!=versions&&versions.substr(versions.find_last_of(L"\\/")+1)==L"versions"&&Exists(Parent(versions)+L"\\installation.ini"))installRoot=Parent(versions);
  std::vector<std::wstring> args{L"/SP-",L"/SILENT",L"/SUPPRESSMSGBOXES",L"/NORESTART"};if(!installRoot.empty())args.push_back(L"/DIR="+installRoot);
  CloseLauncher(parent,root);DWORD result=Run(setup,args,300000,false);if(result)throw std::runtime_error("The installer did not complete. Your previous version remains available.");
  if(installRoot.empty()){
   wchar_t registered[32768]{};DWORD size=sizeof(registered);
   if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{C5567AB2-89CD-48FA-8851-51EAE885A140}_is1",L"InstallLocation",RRF_RT_REG_SZ,nullptr,registered,&size)==ERROR_SUCCESS)installRoot=registered;
   if(installRoot.empty()){PWSTR local=nullptr;if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))){installRoot=std::wstring(local)+L"\\Programs\\IENative";CoTaskMemFree(local);}}
   while(!installRoot.empty()&&(installRoot.back()==L'\\'||installRoot.back()==L'/'))installRoot.pop_back();
  }
  auto next=installRoot+L"\\versions\\"+Wide(release.tag)+L"\\IENative.exe";
  if(Exists(next))ShellExecuteW(nullptr,L"open",next.c_str(),nullptr,Parent(next).c_str(),SW_SHOWNORMAL);
  if(mutex)CloseHandle(mutex);return 0;
 }catch(const std::exception& error){if(mutex)CloseHandle(mutex);if(!state.empty()){std::ofstream log(state+L"\\updater.log",std::ios::app);log<<error.what()<<"\n";}if(checkOnly)std::cout<<Json{{"error",error.what()}}.dump()<<std::endl;else if(!background)Message(L"Update check could not complete",Wide(error.what()));return 1;}
}
