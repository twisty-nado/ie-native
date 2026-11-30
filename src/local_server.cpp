// Optional portable loopback fixture server. No Python/runtime installation needed.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include <thread>
#include <fstream>
#include <iostream>
#include <algorithm>
static std::wstring directory;
static int fixtureVersion=8;
static std::mutex stateMutex;
static std::map<std::string,unsigned> sequences;
static bool Send(SOCKET socket,const char* data,size_t length){
 while(length){int count=send(socket,data,(int)(length>65536?65536:length),0);if(count<=0)return false;data+=count;length-=count;}return true;
}
static void Replace(std::string& text,const std::string& from,const std::string& to){size_t pos=0;while((pos=text.find(from,pos))!=std::string::npos){text.replace(pos,from.size(),to);pos+=to.size();}}
static void Serve(SOCKET socket){
 DWORD timeout=5000;setsockopt(socket,SOL_SOCKET,SO_RCVTIMEO,(char*)&timeout,sizeof(timeout));setsockopt(socket,SOL_SOCKET,SO_SNDTIMEO,(char*)&timeout,sizeof(timeout));
 std::string request;char block[2048];while(request.find("\r\n\r\n")==std::string::npos&&request.size()<16384){int count=recv(socket,block,sizeof(block),0);if(count<=0){closesocket(socket);return;}request.append(block,count);}
 auto space=request.find(' '),end=request.find(' ',space+1);if(space==std::string::npos||end==std::string::npos){closesocket(socket);return;}
 std::string method=request.substr(0,space),path=request.substr(space+1,end-space-1);auto query=path.find('?');if(query!=std::string::npos)path.resize(query);
 bool head=method=="HEAD",slow=path=="/download/slow.bin";std::string body,type="text/html; charset=utf-8",extra,status="200 OK";
 bool valid=(method=="GET"||head)&&path.size()<240&&path.find("..") == std::string::npos&&path.find_first_not_of("/ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_./")==std::string::npos;
 unsigned sequence=0;{std::lock_guard<std::mutex> guard(stateMutex);sequence=++sequences[path];std::cout<<method<<" "<<path<<" #"<<sequence<<std::endl;}
 if(!valid){status="400 Bad Request";body="Invalid local fixture request";}
 else if(path=="/redirect"){status="302 Found";extra="Location: /redirect-target.html\r\n";}
 else if(path=="/download/payload.bin"||path=="/download/large.bin"||path=="/download/default.bin"||slow){body.resize(slow?65536*32:path=="/download/large.bin"?65536*64:65536);for(size_t i=0;i<body.size();i++)body[i]=(char)((i*31+17)%256);type="application/octet-stream";extra="Content-Disposition: attachment; filename=\"local-fixture.bin\"\r\n";}
 else if(path=="/child.html")body="<html><body>Original engine child frame</body></html>";
 else{
  std::map<std::string,std::string> pages{{"/page-a.html","A"},{"/page-b.html","B"},{"/page-c.html","C"},{"/page-d.html","D"},{"/redirect-target.html","REDIRECT"},{"/form.html","FORM"},{"/missing","MISSING"}};
  auto page=pages.find(path);std::string version=std::to_string(fixtureVersion);std::string file=page==pages.end()?path:"/ie"+version+"-functional.html";if(file=="/")file="/native-page-ie"+version+".html";
  std::replace(file.begin(),file.end(),'/','\\');std::wstring full=directory+std::wstring(file.begin(),file.end());std::ifstream input(full,std::ios::binary);
  if(!input){status="404 Not Found";body="Local test fixture not found";}else{input.seekg(0,std::ios::end);auto size=input.tellg();input.seekg(0);if(size<0||size>4*1024*1024){status="413 Content Too Large";}else{body.resize((size_t)size);if(size)input.read(&body[0],size);}}
  if(page!=pages.end()){Replace(body,"@PAGE@",page->second);Replace(body,"@SEQUENCE@",std::to_string(sequence));if(path=="/missing")status="404 Not Found";}
  if(path.size()>=4&&path.substr(path.size()-4)==".gif")type="image/gif";
  if(path.size()>=4&&path.substr(path.size()-4)==".ico")type="image/x-icon";
  if(path.size()>=4&&path.substr(path.size()-4)==".zip")type="application/zip";
 }
 std::string headers="HTTP/1.1 "+status+"\r\nContent-Type: "+type+"\r\nContent-Length: "+std::to_string(body.size())+"\r\nCache-Control: no-store, no-cache, must-revalidate\r\nConnection: close\r\n"+extra+"\r\n";
 bool sent=Send(socket,headers.data(),headers.size());if(sent&&!head){if(slow){for(size_t offset=0;offset<body.size();offset+=4096){if(!Send(socket,body.data()+offset,std::min((size_t)4096,body.size()-offset)))break;Sleep(50);}}else Send(socket,body.data(),body.size());}
 shutdown(socket,SD_BOTH);closesocket(socket);
}
int wmain(int argc,wchar_t** argv){
 if(argc>3){fixtureVersion=_wtoi(argv[3]);if(fixtureVersion!=7&&fixtureVersion!=8&&fixtureVersion!=9)return 2;}
 wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,_countof(path));directory=path;directory=directory.substr(0,directory.find_last_of(L"\\/"))+L"\\tests";
 if(argc>1)directory=argv[1];int port=argc>2?_wtoi(argv[2]):18088;if(port<0||port>65535)return 2;
 WSADATA data{};if(WSAStartup(MAKEWORD(2,2),&data))return 3;SOCKET listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(listener==INVALID_SOCKET)return 4;
 sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);address.sin_port=htons((u_short)port);
 if(bind(listener,(sockaddr*)&address,sizeof(address))==SOCKET_ERROR||listen(listener,16)==SOCKET_ERROR){std::cerr<<"Loopback port unavailable: "<<WSAGetLastError()<<std::endl;closesocket(listener);WSACleanup();return 5;}
 int length=sizeof(address);getsockname(listener,(sockaddr*)&address,&length);
 SetConsoleTitleW(L"IE Native local pages - close this window when finished");
 std::cout<<"LOCAL_TEST_URL=http://127.0.0.1:"<<ntohs(address.sin_port)<<"/native-page-ie"<<fixtureVersion<<".html"<<std::endl;
 std::cout<<"Loopback only. Keep this window open while testing; close it to stop."<<std::endl;
 for(;;){SOCKET connection=accept(listener,nullptr,nullptr);if(connection==INVALID_SOCKET)break;std::thread(Serve,connection).detach();}
 closesocket(listener);WSACleanup();return 0;
}
