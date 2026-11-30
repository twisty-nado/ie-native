#pragma once

static HWND IE9DownloadBar(HDESK desktop,DWORD pid){
 struct Find {DWORD pid;HWND bar=nullptr;
  static BOOL CALLBACK Child(HWND window,LPARAM value){auto self=(Find*)value;wchar_t cls[64]{};GetClassNameW(window,cls,64);if(!wcscmp(cls,L"Frame Notification Bar")&&IsWindowVisible(window))self->bar=window;return TRUE;}
  static BOOL CALLBACK Top(HWND window,LPARAM value){auto self=(Find*)value;DWORD owner=0;GetWindowThreadProcessId(window,&owner);if(owner==self->pid)EnumChildWindows(window,Child,value);return TRUE;}
 } find{pid};EnumDesktopWindows(desktop,Find::Top,(LPARAM)&find);return find.bar;
}
static bool IE9AccessibleAction(IAccessible* object,VARIANT child,const wchar_t* wanted,std::wofstream& log,bool describe,int depth=0,bool inSave=false){
 if(depth>12)return false;
 BSTR value=nullptr;std::wstring name;
 if(SUCCEEDED(object->get_accName(child,&value)))name=Plain(Take(value));
 VARIANT role{},state{};object->get_accRole(child,&role);object->get_accState(child,&state);
 LONG flags=state.vt==VT_I4?state.lVal:0;
 LONG roleValue=role.vt==VT_I4?role.lVal:0;VariantClear(&role);VariantClear(&state);
 if(describe)log<<L"IE9_DOWNLOAD_ACCESSIBLE depth="<<depth<<L" name="<<name<<L" role="<<roleValue<<L" state="<<flags<<L"\n";
 bool saveScope=inSave||(name==L"Save"&&roleValue==ROLE_SYSTEM_SPLITBUTTON);
 bool match=wanted&&(name==wanted||name.rfind(std::wstring(wanted)+L" (",0)==0);
 if(wanted&&!wcscmp(wanted,L"Save options"))match=saveScope&&roleValue==ROLE_SYSTEM_BUTTONDROPDOWN;
 if(match&&!(flags&(STATE_SYSTEM_UNAVAILABLE|STATE_SYSTEM_INVISIBLE))){
  HRESULT result=object->accDoDefaultAction(child);log<<L"IE9_DOWNLOAD_ACTION="<<wanted<<L" hr="<<std::hex<<result<<std::dec<<L"\n";return result==S_OK;
 }
 if(child.vt==VT_I4&&child.lVal!=CHILDID_SELF)return false;
 LONG count=0;if(FAILED(object->get_accChildCount(&count))||count<=0||count>256)return false;
 std::vector<VARIANT> children(count);LONG obtained=0;
 if(FAILED(AccessibleChildren(object,0,count,children.data(),&obtained)))return false;
 bool done=false;
 for(LONG i=0;i<obtained;i++){
  if(!done&&children[i].vt==VT_DISPATCH){
   IAccessible* next=nullptr;
   if(SUCCEEDED(children[i].pdispVal->QueryInterface(IID_IAccessible,(void**)&next))){VARIANT self{};self.vt=VT_I4;self.lVal=CHILDID_SELF;done=IE9AccessibleAction(next,self,wanted,log,describe,depth+1,saveScope);next->Release();}
  }else if(!done&&children[i].vt==VT_I4)done=IE9AccessibleAction(object,children[i],wanted,log,describe,depth+1,saveScope);
  VariantClear(&children[i]);
 }
 return done;
}
static bool IE9DownloadAction(HDESK desktop,DWORD pid,const wchar_t* action,std::wofstream& log,bool describe){
 HWND bar=IE9DownloadBar(desktop,pid);if(!bar)return false;
 Controls children;EnumChildWindows(bar,Controls::Child,(LPARAM)&children);
 for(HWND child:children.all){
  wchar_t cls[64]{};GetClassNameW(child,cls,64);if(wcscmp(cls,L"DirectUIHWND"))continue;
  IAccessible* accessible=nullptr;
  if(SUCCEEDED(AccessibleObjectFromWindow(child,OBJID_CLIENT,IID_IAccessible,(void**)&accessible))){
   VARIANT self{};self.vt=VT_I4;self.lVal=CHILDID_SELF;
   bool done=IE9AccessibleAction(accessible,self,action,log,describe);accessible->Release();if(done)return true;
  }
 }
 return false;
}
