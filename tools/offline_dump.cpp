// Development-host-only DbgEng front end. Never loaded into a browser.
#include <windows.h>
#include <dbgeng.h>
#include <cstdio>
class DumpOutput : public IDebugOutputCallbacks {
public:
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** value) override {
  if(id==__uuidof(IUnknown)||id==__uuidof(IDebugOutputCallbacks)){*value=this;return S_OK;}
  *value=nullptr;return E_NOINTERFACE;
 }
 ULONG STDMETHODCALLTYPE AddRef() override{return 1;}
 ULONG STDMETHODCALLTYPE Release() override{return 1;}
 HRESULT STDMETHODCALLTYPE Output(ULONG,PCSTR text) override{std::fputs(text,stdout);return S_OK;}
};
int main(int argc,char** argv){
 if(argc!=5){std::fprintf(stderr,"offline_dump dump image-path symbol-path commands\n");return 2;}
 IDebugClient* client=nullptr;IDebugControl* control=nullptr;IDebugSymbols* symbols=nullptr;
 HRESULT hr=DebugCreate(__uuidof(IDebugClient),(void**)&client);if(FAILED(hr))return 3;
 DumpOutput output;client->SetOutputCallbacks(&output);
 client->QueryInterface(__uuidof(IDebugControl),(void**)&control);
 client->QueryInterface(__uuidof(IDebugSymbols),(void**)&symbols);
 symbols->SetImagePath(argv[2]);symbols->SetSymbolPath(argv[3]);
 hr=client->OpenDumpFile(argv[1]);if(SUCCEEDED(hr))hr=control->WaitForEvent(0,INFINITE);
 if(SUCCEEDED(hr))hr=control->Execute(DEBUG_OUTCTL_THIS_CLIENT,argv[4],DEBUG_EXECUTE_DEFAULT);
 std::fprintf(stderr,"DbgEng result: 0x%08lx\n",hr);
 client->EndSession(DEBUG_END_PASSIVE);symbols->Release();control->Release();client->Release();
 return FAILED(hr)?1:0;
}
