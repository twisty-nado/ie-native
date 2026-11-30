#pragma once
#include <windows.h>
#include <map>
#include <vector>
#include <string>
#include <set>
#include <fstream>
#include <objbase.h>

struct TraceEngine {
 struct Module { DWORD base,size;std::wstring path; };
 struct Point { BYTE byte;std::wstring name;bool entry=true; };
 struct Call { DWORD address,stack;std::wstring name; };
 HANDLE process;std::wofstream& log;std::vector<Module> modules;
 std::map<DWORD,Point> points;
 std::map<DWORD,DWORD> stepping;
 std::map<DWORD,std::vector<Call>> calls;
 bool isolateBHO=false;
 bool downloadOnly=false;
 std::set<std::wstring> hostBHO;
 void ReadBHO(){
  for(HKEY root:{HKEY_LOCAL_MACHINE,HKEY_CURRENT_USER}){
   HKEY key=nullptr;
   if(RegOpenKeyExW(root,L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects",0,KEY_READ|KEY_WOW64_32KEY,&key)!=ERROR_SUCCESS)continue;
   for(DWORD i=0;;i++){wchar_t name[128];DWORD size=128;if(RegEnumKeyExW(key,i,name,&size,nullptr,nullptr,nullptr,nullptr)!=ERROR_SUCCESS)break;
    std::wstring s=name;for(auto& c:s)c=(wchar_t)towupper(c);hostBHO.insert(s);
   }RegCloseKey(key);
  }
 }
 TraceEngine(HANDLE p,std::wofstream& l):process(p),log(l){}
 template<class T> bool Read(DWORD address,T& value){SIZE_T n=0;return ReadProcessMemory(process,(void*)address,&value,sizeof(value),&n)&&n==sizeof(value);}
 bool Write(DWORD address,BYTE byte){SIZE_T n=0;BOOL ok=WriteProcessMemory(process,(void*)address,&byte,1,&n);FlushInstructionCache(process,(void*)address,1);return ok&&n==1;}
 std::wstring Location(DWORD address){
  for(auto& m:modules)if(address>=m.base&&address<m.base+m.size){
   wchar_t offset[32];swprintf_s(offset,L"+0x%lx",address-m.base);
   return m.path.substr(m.path.find_last_of(L"\\/")+1)+offset;
  }
  wchar_t raw[32];swprintf_s(raw,L"0x%lx",address);return raw;
 }
 DWORD Export(DWORD base,const char* name,WORD ordinal=0){
  IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS32 nt{};IMAGE_EXPORT_DIRECTORY exp{};
  if(!Read(base,dos)||!Read(base+dos.e_lfanew,nt))return 0;
  auto dir=nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
  if(!dir.VirtualAddress||!Read(base+dir.VirtualAddress,exp))return 0;
  DWORD index=0xffffffff;
  if(ordinal){if(ordinal>=exp.Base&&ordinal<exp.Base+exp.NumberOfFunctions)index=ordinal-exp.Base;}
  else for(DWORD i=0;i<exp.NumberOfNames;i++){
   DWORD rva=0;Read(base+exp.AddressOfNames+i*4,rva);char text[160]{};SIZE_T n=0;
   ReadProcessMemory(process,(void*)(base+rva),text,sizeof(text)-1,&n);
   if(strcmp(text,name)==0){WORD idx=0;Read(base+exp.AddressOfNameOrdinals+i*2,idx);index=idx;break;}
  }
  if(index==0xffffffff)return 0;
  DWORD target=0;Read(base+exp.AddressOfFunctions+index*4,target);
  if(target>=dir.VirtualAddress&&target<dir.VirtualAddress+dir.Size)return 0; // forwarded export
  return target?base+target:0;
 }
 DWORD SystemExport(const wchar_t* library,const char* name){
  HMODULE local=LoadLibraryW(library);if(!local)return 0;
  auto function=GetProcAddress(local,name);HMODULE owner=nullptr;DWORD remote=0;
  if(function&&GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)function,&owner)){
   wchar_t path[32768]{};GetModuleFileNameW(owner,path,32768);std::wstring file=path;file=file.substr(file.find_last_of(L"\\/")+1);
   for(auto& m:modules)if(_wcsicmp(m.path.substr(m.path.find_last_of(L"\\/")+1).c_str(),file.c_str())==0)remote=m.base+((DWORD)function-(DWORD)owner);
  }FreeLibrary(local);return remote;
 }
 void Arm(DWORD address,const std::wstring& name,bool entry=true){
  if(!address||points.count(address))return;
  BYTE byte=0;if(!Read(address,byte)||!Write(address,0xcc))return;
  points[address]={byte,name,entry};
  if(entry)log<<L"HOOK "<<name<<L" at "<<Location(address)<<L"\n";
 }
 void ModuleLoaded(DWORD base,const std::wstring& path,bool image=false){
  IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS32 nt{};
  if(!Read(base,dos)||!Read(base+dos.e_lfanew,nt))return;
  modules.push_back({base,nt.OptionalHeader.SizeOfImage,path});
  std::wstring file=path.substr(path.find_last_of(L"\\/")+1);
  for(auto& c:file)c=(wchar_t)towlower(c);
  if(downloadOnly){
   if(file==L"u9lmon.dll")for(auto name:{"FindMimeFromData","GetClassFileOrMime"})Arm(Export(base,name),std::wstring(name,name+strlen(name)));
   for(auto name:{"AssocQueryStringW","AssocQueryKeyW","AssocQueryKeyA","AssocQueryStringByKeyW"})Arm(SystemExport(L"shlwapi.dll",name),std::wstring(name,name+strlen(name)));
   if(file==L"combase.dll"||file==L"ole32.dll")for(auto name:{"CoCreateInstance","CoGetClassObject"})Arm(Export(base,name),std::wstring(name,name+strlen(name)));
   if(file==L"i9rtutil.dll")Arm(Export(base,"FastMimeLookupKnownType"),L"FastMimeLookupKnownType");
   return;
  }
  if(file==L"ntdll.dll"){
   Arm(Export(base,"RtlExitUserProcess"),L"RtlExitUserProcess");
   Arm(Export(base,"NtTerminateProcess"),L"NtTerminateProcess");
   for(auto name:{"LdrGetProcedureAddress","LdrGetProcedureAddressEx","LdrGetProcedureAddressForCaller"})Arm(Export(base,name),std::wstring(name,name+strlen(name)));
  }
  if(file==L"kernelbase.dll")Arm(Export(base,"GetProcAddress"),L"GetProcAddress");
  if(file==L"combase.dll"||file==L"ole32.dll"){
   for(auto name:{"CoCreateInstance","CoGetClassObject","CoCreateInstanceEx","CoMarshalInterThreadInterfaceInStream","CoMarshalInterface","CoGetInterfaceAndReleaseStream","CoGetPSClsid","CoRegisterPSClsid"}){
    Arm(Export(base,name),std::wstring(name,name+strlen(name)));
   }
  }
  if(file==L"shdocvw.dll"||file==L"ieframe.dll")Arm(Export(base,nullptr,101),L"IEWinMain");
  if(file==L"ieframe.dll"||file==L"mshtml.dll"||file==L"ieproxy.dll")Arm(Export(base,"DllGetClassObject"),L"Local DllGetClassObject");
  if(file==L"ieframe.dll"&&path.find(L"ie8-private")!=std::wstring::npos){
   for(DWORD rva:{0xd076cUL,0xe4143UL,0xe4304UL,0xcfa65UL,0xe441cUL,0xe3d9aUL,0xc0726UL,0xc0937UL,0xdf760UL,0xe2badUL,0x1afe0UL,0xb0baUL,0xbe9daUL,0xc125dUL,0x1ffc8UL})Arm(base+rva,L"IE8 init "+std::to_wstring(rva));
  }
  if(file==L"ieframe.dll"&&path.find(L"ie7-private")!=std::wstring::npos){
   for(DWORD rva:{0x9c7beUL,0x9cb9bUL,0x9cb79UL,0x45ad6UL,0x9cc49UL,0x9ccfeUL,0x4580fUL,0x4150bUL,0x456c5UL,0xa36a2UL,0x8a809UL,0xa3680UL,0xa2853UL})Arm(base+rva,L"IE7 favicon "+std::to_wstring(rva));
   Arm(base+0xc1c32,L"IE7 document Exec");
     if(path.find(L"vista-broker")!=std::wstring::npos){
      Arm(base+0x2ddcd,L"IE7 CoCreateUserBroker");
      Arm(base+0x3156e,L"IE7 CShdocvwBroker Initialize");
      Arm(base+0x3140d,L"IE7 document broker QueryInterface");
     }
  }
  if(file==L"shell32.dll"){
   for(WORD ordinal:{(WORD)28,(WORD)23,(WORD)17,(WORD)14,(WORD)90,(WORD)67,(WORD)147,(WORD)196,(WORD)180,(WORD)182})Arm(SystemExport(L"shell32.dll",(const char*)(ULONG_PTR)ordinal),L"Shell ordinal "+std::to_wstring(ordinal));
   for(auto name:{"SHParseDisplayName","SHCreateItemFromParsingName","SHGetDesktopFolder","SHBindToParent"})Arm(SystemExport(L"shell32.dll",name),std::wstring(name,name+strlen(name)));
  }
  if(file==L"i6lwapi.dll")for(auto name:{"AssocQueryStringW","AssocQueryStringA","AssocQueryStringByKeyW","AssocQueryStringByKeyA","AssocQueryKeyW","AssocQueryKeyA"})Arm(Export(base,name),L"Compat "+std::wstring(name,name+strlen(name)));
  if(file==L"user32.dll")for(auto name:{"CreateWindowExW","CreateWindowExA","MessageBoxW","MessageBoxA","DialogBoxParamW","DialogBoxParamA","DialogBoxIndirectParamW"})
   Arm(Export(base,name),std::wstring(name,name+strlen(name)));
  if(image)Arm(base+nt.OptionalHeader.AddressOfEntryPoint,L"EXE entrypoint");
 }
 void Stack(const CONTEXT& c){
  log<<L"REG eip="<<Location(c.Eip)<<L" eax=0x"<<std::hex<<c.Eax<<L" ebx=0x"<<c.Ebx<<L" ecx=0x"<<c.Ecx<<L" edx=0x"<<c.Edx<<L" esp=0x"<<c.Esp<<L" ebp=0x"<<c.Ebp<<std::dec<<L"\n";
  for(DWORD i=0;i<48;i++){
   DWORD v=0;if(!Read(c.Esp+i*4,v))break;
   auto loc=Location(v);if(loc.find(L"+")!=std::wstring::npos)log<<L" STACK +"<<i*4<<L" "<<loc<<L"\n";
  }
 }
 std::wstring Guid(DWORD address){GUID g{};wchar_t s[64]{};if(!Read(address,g))return L"<unreadable>";StringFromGUID2(g,s,64);return s;}
 std::wstring Text(DWORD address,bool wide){
  if(!address)return L"<null>";
  if(address<65536)return L"<atom "+std::to_wstring(address)+L">";
  SIZE_T n=0;if(wide){wchar_t s[512]{};ReadProcessMemory(process,(void*)address,s,sizeof(s)-2,&n);return s;}
  char s[512]{};ReadProcessMemory(process,(void*)address,s,sizeof(s)-1,&n);return std::wstring(s,s+strlen(s));
 }
 bool Exception(DWORD tid,DWORD code,DWORD address){
  HANDLE thread=OpenThread(THREAD_GET_CONTEXT|THREAD_SET_CONTEXT,FALSE,tid);if(!thread)return false;
  CONTEXT c{};c.ContextFlags=CONTEXT_FULL;if(!GetThreadContext(thread,&c)){CloseHandle(thread);return false;}
  if(code==EXCEPTION_SINGLE_STEP&&stepping.count(tid)){
   DWORD bp=stepping[tid];if(points.count(bp))Write(bp,0xcc);
   stepping.erase(tid);c.EFlags&=~0x100u;SetThreadContext(thread,&c);CloseHandle(thread);return true;
  }
  if(code!=EXCEPTION_BREAKPOINT||!points.count(address)){
   if(code!=EXCEPTION_BREAKPOINT)Stack(c);CloseHandle(thread);return false;
  }
  auto point=points[address];DWORD stack[16]{};SIZE_T n=0;ReadProcessMemory(process,(void*)c.Esp,stack,sizeof(stack),&n);
  if(point.entry){
   if(isolateBHO&&point.name.rfind(L"Compat ",0)==0){
    std::wstring wideName=point.name.substr(7);std::string name;for(wchar_t ch:wideName)name.push_back((char)ch);
    DWORD replacement=SystemExport(L"shlwapi.dll",name.c_str());
    if(replacement){
     if(wideName==L"AssocQueryStringByKeyW"&&stack[6]>0&&stack[6]<65536){
      DWORD slot=(DWORD)VirtualAllocEx(process,nullptr,4,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);SIZE_T written=0;
      if(slot){WriteProcessMemory(process,(void*)slot,&stack[6],4,&written);WriteProcessMemory(process,(void*)(c.Esp+24),&slot,4,&written);log<<L"COMPAT association buffer length "<<stack[6]<<L" adapted to pointer\n";}
     }
     log<<L"COMPAT "<<wideName<<L" -> modern shell association API\n";c.Eip=replacement;SetThreadContext(thread,&c);CloseHandle(thread);return true;
    }
   }
   if(point.name==L"GetProcAddress"||point.name.find(L"LdrGetProcedureAddress")==0){
    bool ldr=point.name!=L"GetProcAddress";
    // A removed shell helper has an equivalent supported OLE operation.
    // Only alter this exact legacy ordinal request in the isolated child.
    if(isolateBHO&&(ldr?stack[2]==0&&stack[3]==121:stack[2]==121)&&Location(stack[1])==L"shell32.dll+0x0"){
     DWORD replacement=0;
     for(auto& m:modules)if(m.path.find(L"ole32.dll")!=std::wstring::npos)replacement=Export(m.base,"OleFlushClipboard");
     if(replacement){
      log<<L"COMPAT shell32 ordinal 121 -> OleFlushClipboard at "<<Location(replacement)<<L"\n";
      c.Eip=stack[0];
      if(ldr){SIZE_T written=0;WriteProcessMemory(process,(void*)stack[4],&replacement,4,&written);c.Eax=0;c.Esp+=point.name==L"LdrGetProcedureAddressForCaller"?28:point.name==L"LdrGetProcedureAddressEx"?24:20;}
      else{c.Esp+=12;c.Eax=replacement;}
      SetThreadContext(thread,&c);CloseHandle(thread);return true;
     }
    }
    // Thousands of unrelated dynamic lookups need no return tracing.
    Write(address,point.byte);c.Eip=address;c.EFlags|=0x100;stepping[tid]=address;
    SetThreadContext(thread,&c);CloseHandle(thread);return true;
   }
   log<<L"CALL "<<point.name<<L" from "<<Location(stack[0])<<L" tid="<<tid<<L"\n";
   if(point.name==L"Local DllGetClassObject")log<<L" FACTORY clsid="<<Guid(stack[1])<<L" iid="<<Guid(stack[2])<<L"\n";
   if(point.name==L"GetClassFileOrMime")log<<L" MIME text="<<Text(stack[5],true)<<L" file="<<Text(stack[2],true)<<L"\n";
   if(point.name==L"FindMimeFromData")log<<L" MIME proposed="<<Text(stack[5],true)<<L" url="<<Text(stack[2],true)<<L"\n";
   if(point.name.rfind(L"AssocQuery",0)==0)log<<L" ASSOC flags="<<std::hex<<stack[1]<<L" query="<<stack[2]<<std::dec<<L" association="<<Text(stack[3],point.name.back()==L'W')<<L" extra="<<Text(stack[4],point.name.back()==L'W')<<L"\n";
   if(point.name==L"IE7 document broker QueryInterface")log<<L" REQUEST iid="<<Guid(stack[2])<<L"\n";
   if(point.name==L"IE7 document Exec"){WORD type=0;DWORD value=0;Read(stack[5],type);Read(stack[5]+8,value);log<<L" COMMAND group="<<Guid(stack[2])<<L" id="<<stack[3]<<L" type="<<type;if(type==8)log<<L" text="<<Text(value,true);log<<L"\n";}
   if(point.name==L"CoCreateInstance"||point.name==L"CoCreateInstanceEx"||point.name==L"CoGetClassObject"){
    auto clsid=Guid(stack[1]);log<<L" COM clsid="<<clsid<<L" iid="<<Guid(stack[4])<<L" ctx=0x"<<std::hex<<stack[3]<<std::dec<<L"\n";
    if(isolateBHO&&point.name==L"CoCreateInstance"&&hostBHO.count(clsid)){
     log<<L"ISOLATION: skipping host Browser Helper Object "<<clsid<<L" in this child only\n";
     c.Eip=stack[0];c.Esp+=24;c.Eax=0x80040154;SetThreadContext(thread,&c);CloseHandle(thread);return true;
    }
   }
   if(point.name==L"CoMarshalInterThreadInterfaceInStream"||point.name==L"CoGetPSClsid"||point.name==L"CoRegisterPSClsid")log<<L" MARSHAL iid="<<Guid(stack[1])<<L"\n";
   if(point.name==L"CoMarshalInterface")log<<L" MARSHAL iid="<<Guid(stack[2])<<L" context="<<stack[4]<<L"\n";
   if(point.name==L"RtlExitUserProcess"||point.name==L"NtTerminateProcess"){
    log<<L" EXIT REQUEST argument=0x"<<std::hex<<stack[1]<<L" second=0x"<<stack[2]<<std::dec<<L"\n";Stack(c);
   }
   if(point.name.find(L"CreateWindow")==0)log<<L" WINDOW class="<<Text(stack[2],point.name.back()==L'W')<<L" title="<<Text(stack[3],point.name.back()==L'W')<<L"\n";
   if(point.name==L"Desktop ParseDisplayName")log<<L" PARSE text="<<Text(stack[4],true)<<L" bindctx=0x"<<std::hex<<stack[3]<<std::dec<<L"\n";
   if(point.name.find(L"MessageBox")==0)log<<L" MESSAGE "<<Text(stack[2],point.name.back()==L'W')<<L"\n";
   if(point.name.find(L"DialogBox")==0){
    auto module=Location(stack[1]);log<<L" DIALOG resource=0x"<<std::hex<<stack[2]<<L" module="<<module<<std::dec<<L"\n";
    if(isolateBHO&&point.name==L"DialogBoxParamW"&&stack[2]==0x1160&&module==L"shdoclc.dll+0x0"){
     log<<L"ISOLATION: default-browser prompt returns IDNO in child; no defaults changed\n";
     c.Eip=stack[0];c.Esp+=24;c.Eax=IDNO;SetThreadContext(thread,&c);CloseHandle(thread);return true;
    }
   }
   if(stack[0]){Arm(stack[0],L"return",false);calls[tid].push_back({stack[0],c.Esp,point.name});}
  }else{
   auto& pending=calls[tid];
   for(auto it=pending.rbegin();it!=pending.rend();++it)if(it->address==address){
    log<<L"RETURN "<<it->name<<L" eax=0x"<<std::hex<<c.Eax<<std::dec<<L" at "<<Location(address)<<L"\n";
    if(downloadOnly&&it->name==L"CoCreateInstance"&&(c.Eax&0x80000000))Stack(c);
    if(it->name==L"SHGetDesktopFolder"&&c.Eax==0){DWORD output=0,obj=0,vt=0,fn=0;Read(it->stack+4,output);Read(output,obj);Read(obj,vt);Read(vt+12,fn);Arm(fn,L"Desktop ParseDisplayName");}
    pending.erase(std::next(it).base());break;
   }
  }
  Write(address,point.byte);c.Eip=address;c.EFlags|=0x100;stepping[tid]=address;
  SetThreadContext(thread,&c);CloseHandle(thread);return true;
 }
};
