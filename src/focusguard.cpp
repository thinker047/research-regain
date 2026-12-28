#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <sddl.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <winhttp.h>

namespace {
constexpr const char* BEGIN = "# BEGIN FOCUSGUARD MANAGED BLOCK";
constexpr const char* END = "# END FOCUSGUARD MANAGED BLOCK";
constexpr const char* ADULT_BEGIN = "# BEGIN FOCUSGUARD ADULT BLOCKLIST";
constexpr const char* ADULT_END = "# END FOCUSGUARD ADULT BLOCKLIST";
constexpr const wchar_t* ADULT_FEED_HOST = L"raw.githubusercontent.com";
constexpr const wchar_t* ADULT_FEED_PATH = L"/hagezi/dns-blocklists/main/adblock/nsfw.txt";
constexpr size_t MAX_FEED_BYTES = 16 * 1024 * 1024;
constexpr size_t MIN_ADULT_DOMAINS = 100000;
constexpr size_t MAX_ADULT_DOMAINS = 500000;

std::wstring HostsPath() {
    wchar_t win[MAX_PATH]{};
    UINT n = GetWindowsDirectoryW(win, MAX_PATH);
    if (!n || n >= MAX_PATH) return L"";
    return std::wstring(win) + L"\\System32\\drivers\\etc\\hosts";
}
std::string Trim(std::string s) {
    const char* ws=" \t\r\n"; size_t a=s.find_first_not_of(ws);
    if(a==std::string::npos)return ""; return s.substr(a,s.find_last_not_of(ws)-a+1);
}
bool Normalize(const std::wstring& in,std::string& out) {
    if(in.empty()||in.size()>253)return false;
    std::string s; s.reserve(in.size());
    for(wchar_t wc:in){if(wc>127)return false;char c=static_cast<char>(wc);
        if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');s.push_back(c);}
    while(!s.empty()&&s.back()=='.')s.pop_back();
    if(s.empty()||s.find('.')==std::string::npos)return false;
    size_t a=0;
    while(a<s.size()){
        size_t b=s.find('.',a);if(b==std::string::npos)b=s.size();size_t n=b-a;
        if(!n||n>63||s[a]=='-'||s[b-1]=='-')return false;
        for(size_t i=a;i<b;i++){char c=s[i];if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'))return false;}
        a=b+1;
    }
    out=s;return true;
}
bool Parse(const std::string& s,std::set<std::string>& ds,std::string& pre,std::string& post,bool& found){
    size_t b=s.find(BEGIN),e=s.find(END);found=b!=std::string::npos;
    if(!found){pre=s;post.clear();return e==std::string::npos;}
    if(e==std::string::npos||e<b||s.find(BEGIN,b+strlen(BEGIN))!=std::string::npos||
       s.find(END,e+strlen(END))!=std::string::npos)return false;
    if((b>0&&s[b-1]!='\n')||(e+strlen(END)<s.size()&&s[e+strlen(END)]!='\r'&&s[e+strlen(END)]!='\n'))return false;
    size_t nl=s.rfind('\n',b),start=nl==std::string::npos?0:nl+1,finish=e+strlen(END);
    size_t next=s.find('\n',finish);if(next!=std::string::npos)finish=next+1;
    pre=s.substr(0,start);post=s.substr(finish);
    std::istringstream lines(s.substr(b+strlen(BEGIN),e-(b+strlen(BEGIN))));std::string line;
    while(std::getline(lines,line)){line=Trim(line);if(line.empty()||line[0]=='#')continue;
        std::istringstream p(line);std::string ip,d;p>>ip;
        if(ip=="0.0.0.0")while(p>>d){if(!d.empty()&&d[0]=='#')break;ds.insert(d);}}
    return true;
}
bool Admin(){
    BOOL yes=FALSE;PSID sid=nullptr;SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;
    if(AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,
        0,0,0,0,0,0,&sid)){CheckTokenMembership(nullptr,sid,&yes);FreeSid(sid);}
    return yes!=FALSE;
}
void FlushDns(){
    HMODULE m=LoadLibraryW(L"dnsapi.dll");if(!m)return;
    using Fn=BOOL(WINAPI*)();auto f=reinterpret_cast<Fn>(GetProcAddress(m,"DnsFlushResolverCache"));
    if(f)f();FreeLibrary(m);
}
bool IsValidDomainAscii(const std::string& s) {
    if(s.empty()||s.size()>253||s.find('.')==std::string::npos)return false;
    bool hasLetter=false;
    size_t a=0;
    while(a<s.size()){
        size_t b=s.find('.',a);if(b==std::string::npos)b=s.size();size_t n=b-a;
        if(!n||n>63||s[a]=='-'||s[b-1]=='-')return false;
        for(size_t i=a;i<b;i++){
            char c=s[i];
            if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'))return false;
            if(c>='a'&&c<='z')hasLetter=true;
        }
        a=b+1;
    }
    return hasLetter; // Reject dotted IPv4 literals and numeric-only pseudo-domains.
}
bool ParseAdultRule(const std::string& raw,std::string& domain) {
    std::string line=Trim(raw);
    if(line.size()<5||line.rfind("||",0)!=0||line.back()!='^')return false;
    std::string candidate=line.substr(2,line.size()-3);
    if(!IsValidDomainAscii(candidate))return false;
    domain=candidate;return true;
}
std::string WithoutCR(std::string s) {
    if(!s.empty()&&s.back()=='\r')s.pop_back();
    return s;
}
std::wstring TempSibling(const std::wstring& path,const wchar_t* purpose) {
    return path+L".focusguard."+purpose+L"."+std::to_wstring(GetCurrentProcessId())+
           L"."+std::to_wstring(GetTickCount64())+L".tmp";
}
bool CopyHostsWithoutSection(const std::wstring& hosts,std::ofstream& out,
                             const std::string& begin,const std::string& end,bool& existed) {
    std::ifstream in(std::filesystem::path(hosts),std::ios::binary);
    if(!in)return false;
    bool inside=false,seenBegin=false,seenEnd=false;
    std::string line;
    while(std::getline(in,line)){
        if(line.size()>65536)return false;
        const bool hadNewline=!in.eof();
        const std::string marker=WithoutCR(line);
        if(marker==begin){
            if(inside||seenBegin)return false;
            inside=true;seenBegin=true;continue;
        }
        if(marker==end){
            if(!inside||seenEnd)return false;
            inside=false;seenEnd=true;continue;
        }
        if(!inside){
            out.write(line.data(),static_cast<std::streamsize>(line.size()));
            if(hadNewline)out.put('\n');
            if(!out)return false;
        }
    }
    if(in.bad()||inside||seenBegin!=seenEnd)return false;
    existed=seenBegin;
    return true;
}
bool Load(std::set<std::string>& ds){
    std::ifstream in(std::filesystem::path(HostsPath()),std::ios::binary);
    if(!in)return false;
    bool inside=false,seenBegin=false,seenEnd=false;
    std::string line;
    while(std::getline(in,line)){
        if(line.size()>65536)return false;
        std::string marker=WithoutCR(line);
        if(marker==BEGIN){if(inside||seenBegin)return false;inside=true;seenBegin=true;continue;}
        if(marker==END){if(!inside||seenEnd)return false;inside=false;seenEnd=true;continue;}
        if(inside){
            std::istringstream p(line);std::string ip,d;p>>ip;
            if(ip=="0.0.0.0")while(p>>d){if(!d.empty()&&d[0]=='#')break;ds.insert(d);}
        }
    }
    return !in.bad()&&!inside&&(seenBegin==seenEnd);
}
bool BackupHosts(const std::wstring& hosts,std::wstring& backup);
bool Save(const std::set<std::string>& ds){
    const auto p=HostsPath();if(p.empty())return false;
    const auto temp=TempSibling(p,L"manual");
    std::ofstream out(std::filesystem::path(temp),std::ios::binary|std::ios::trunc);
    if(!out)return false;
    bool existed=false;
    if(!CopyHostsWithoutSection(p,out,BEGIN,END,existed)){out.close();DeleteFileW(temp.c_str());
        std::cerr<<"Malformed FocusGuard markers; refusing to edit.\n";return false;}
    out.seekp(0,std::ios::end);
    if(out.tellp()>0)out<<"\r\n";
    if(!ds.empty()){
        out<<BEGIN<<"\r\n";
        for(const auto& d:ds){out<<"0.0.0.0 "<<d<<"\r\n:: "<<d<<"\r\n";}
        out<<END<<"\r\n";
    }
    out.flush();bool ok=static_cast<bool>(out);out.close();
    if(!ok){DeleteFileW(temp.c_str());std::cerr<<"Could not prepare the new hosts file. No change was applied.\n";return false;}
    std::wstring backup;
    if(!BackupHosts(p,backup)){
        DeleteFileW(temp.c_str());
        std::cerr<<"Could not create a protected hosts-file backup. No change was applied.\n";
        return false;
    }
    if(!ReplaceFileW(p.c_str(),temp.c_str(),nullptr,REPLACEFILE_WRITE_THROUGH,nullptr,nullptr)){
        DeleteFileW(temp.c_str());
        std::wcerr<<L"Hosts-file update failed. Backup retained at: "<<backup<<L"\n";
        return false;
    }
    FlushDns();return true;
}
bool ApplyBackupDirectoryAcl(const std::wstring& path){
    PSECURITY_DESCRIPTOR descriptor=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(
        L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)",SDDL_REVISION_1,&descriptor,nullptr))return false;
    BOOL ok=SetFileSecurityW(path.c_str(),
        DACL_SECURITY_INFORMATION|PROTECTED_DACL_SECURITY_INFORMATION,descriptor);
    LocalFree(descriptor);return ok!=FALSE;
}
bool MakeBackupDirectory(std::wstring& backupDir){
    wchar_t root[MAX_PATH]{};DWORD n=GetEnvironmentVariableW(L"ProgramData",root,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    std::wstring app=std::wstring(root)+L"\\FocusGuard";
    if(!CreateDirectoryW(app.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    if(!ApplyBackupDirectoryAcl(app))return false;
    backupDir=app+L"\\Backups";
    if(!CreateDirectoryW(backupDir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    return ApplyBackupDirectoryAcl(backupDir);
}
bool BackupHosts(const std::wstring& hosts,std::wstring& backup){
    std::wstring dir;if(!MakeBackupDirectory(dir))return false;
    SYSTEMTIME t{};GetLocalTime(&t);
    std::wostringstream name;
    name<<L"hosts-"<<std::setfill(L'0')<<std::setw(4)<<t.wYear
        <<std::setw(2)<<t.wMonth<<std::setw(2)<<t.wDay<<L"-"
        <<std::setw(2)<<t.wHour<<std::setw(2)<<t.wMinute<<std::setw(2)<<t.wSecond
        <<L"-"<<std::setw(3)<<t.wMilliseconds
        <<L"-"<<GetCurrentProcessId()<<L".bak";
    backup=dir+L"\\"+name.str();
    return CopyFileW(hosts.c_str(),backup.c_str(),TRUE)!=FALSE;
}
void RemoveTemp(const std::wstring& p){if(!p.empty())DeleteFileW(p.c_str());}
bool DownloadAdultFeed(std::wstring& downloaded,bool privilegedUpdate){
    std::wstring tempDir;
    if(privilegedUpdate){
        if(!MakeBackupDirectory(tempDir))return false;
    }else{
        wchar_t path[MAX_PATH]{};DWORD n=GetTempPathW(MAX_PATH,path);
        if(!n||n>=MAX_PATH)return false;
        tempDir=path;
    }
    wchar_t tempFile[MAX_PATH]{};if(!GetTempFileNameW(tempDir.c_str(),L"fga",0,tempFile))return false;
    downloaded=tempFile;
    HINTERNET session=WinHttpOpen(L"FocusGuard/0.3",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session){RemoveTemp(downloaded);downloaded.clear();return false;}
    WinHttpSetTimeouts(session,10000,10000,20000,20000);
    HINTERNET connect=WinHttpConnect(session,ADULT_FEED_HOST,INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!connect){WinHttpCloseHandle(session);RemoveTemp(downloaded);downloaded.clear();return false;}
    HINTERNET request=WinHttpOpenRequest(connect,L"GET",ADULT_FEED_PATH,nullptr,
        WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!request){WinHttpCloseHandle(connect);WinHttpCloseHandle(session);RemoveTemp(downloaded);downloaded.clear();return false;}
#if defined(WINHTTP_OPTION_REDIRECT_POLICY) && defined(WINHTTP_OPTION_REDIRECT_POLICY_NEVER)
    DWORD redirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if(!WinHttpSetOption(request,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof(redirect))){
        WinHttpCloseHandle(request);WinHttpCloseHandle(connect);WinHttpCloseHandle(session);
        RemoveTemp(downloaded);downloaded.clear();return false;
    }
#endif
    WinHttpAddRequestHeaders(request,L"Cache-Control: no-cache\r\n",static_cast<DWORD>(-1),WINHTTP_ADDREQ_FLAG_ADD);
    bool ok=WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,
        WINHTTP_NO_REQUEST_DATA,0,0,0)&&WinHttpReceiveResponse(request,nullptr);
    DWORD status=0,sz=sizeof(status);
    if(ok)ok=WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,&status,&sz,WINHTTP_NO_HEADER_INDEX)&&status==200;
    HANDLE file=INVALID_HANDLE_VALUE;
    if(ok)file=CreateFileW(downloaded.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(ok&&file==INVALID_HANDLE_VALUE)ok=false;
    size_t total=0;
    while(ok){
        DWORD available=0;
        if(!WinHttpQueryDataAvailable(request,&available)){ok=false;break;}
        if(!available)break;
        DWORD toRead=std::min<DWORD>(available,64*1024);
        std::vector<char> buffer(toRead);
        DWORD got=0;
        if(!WinHttpReadData(request,buffer.data(),toRead,&got)){ok=false;break;}
        if(!got)break;
        total+=got;if(total>MAX_FEED_BYTES){ok=false;break;}
        DWORD pos=0;
        while(pos<got){DWORD wrote=0;if(!WriteFile(file,buffer.data()+pos,got-pos,&wrote,nullptr)||!wrote){ok=false;break;}pos+=wrote;}
    }
    if(file!=INVALID_HANDLE_VALUE){if(ok)ok=FlushFileBuffers(file)!=FALSE;CloseHandle(file);}
    WinHttpCloseHandle(request);WinHttpCloseHandle(connect);WinHttpCloseHandle(session);
    if(!ok||total==0){RemoveTemp(downloaded);downloaded.clear();return false;}
    return true;
}
struct AdultFeedInfo{std::string version;size_t domains=0;size_t bytes=0;};
bool ValidateAdultFeed(const std::wstring& path,AdultFeedInfo& info){
    std::ifstream in(std::filesystem::path(path),std::ios::binary);
    if(!in)return false;
    std::string line;
    if(!std::getline(in,line)||WithoutCR(line)!="[Adblock Plus]")return false;
    bool title=false,license=false,entryCount=false,version=false;
    size_t declared=0,unsupported=0;
    while(std::getline(in,line)){
        if(line.size()>1024)return false;
        std::string t=Trim(WithoutCR(line));
        if(t.rfind("! Title:",0)==0&&t.find("HaGeZi")!=std::string::npos&&t.find("NSFW")!=std::string::npos)title=true;
        if(t.rfind("! License:",0)==0&&t.find("hagezi/dns-blocklists")!=std::string::npos)license=true;
        if(t.rfind("! Version:",0)==0){info.version=Trim(t.substr(10));version=!info.version.empty();}
        if(t.rfind("! Number of entries:",0)==0){
            try{declared=static_cast<size_t>(std::stoull(Trim(t.substr(20))));entryCount=true;}
            catch(...){return false;}
        }
        if(t.empty()||t[0]=='!')continue;
        if(t=="[Adblock Plus]")continue;
        std::string domain;
        if(ParseAdultRule(t,domain))++info.domains;
        else ++unsupported;
        if(info.domains>MAX_ADULT_DOMAINS||unsupported>10)return false;
    }
    info.bytes=static_cast<size_t>(std::filesystem::file_size(std::filesystem::path(path)));
    return !in.bad()&&title&&license&&entryCount&&version&&declared==info.domains&&
           info.domains>=MIN_ADULT_DOMAINS&&info.domains<=MAX_ADULT_DOMAINS;
}
bool WriteAdultHosts(const std::wstring& feed,const AdultFeedInfo& info,bool removeBlock){
    const auto hosts=HostsPath();if(hosts.empty())return false;
    const auto temp=TempSibling(hosts,L"adult");
    std::ofstream out(std::filesystem::path(temp),std::ios::binary|std::ios::trunc);
    if(!out)return false;
    bool existed=false;
    if(!CopyHostsWithoutSection(hosts,out,ADULT_BEGIN,ADULT_END,existed)){
        out.close();RemoveTemp(temp);std::cerr<<"Adult blocklist markers are malformed; refusing to edit hosts file.\n";return false;}
    if(removeBlock&&!existed){out.close();RemoveTemp(temp);std::cout<<"No FocusGuard adult blocklist is installed.\n";return true;}
    if(!removeBlock){
        out.seekp(0,std::ios::end);
        if(out.tellp()>0)out<<"\r\n";
        out<<ADULT_BEGIN<<"\r\n";
        out<<"# Source: HaGeZi NSFW (https://github.com/hagezi/dns-blocklists)\r\n";
        out<<"# Feed version: "<<info.version<<"\r\n";
        out<<"# Domains: "<<info.domains<<"\r\n";
        std::ifstream in(std::filesystem::path(feed),std::ios::binary);
        if(!in){out.close();RemoveTemp(temp);return false;}
        std::vector<std::string> batch;batch.reserve(8);
        std::string line;size_t written=0;
        while(std::getline(in,line)){
            if(line.size()>1024){out.close();RemoveTemp(temp);return false;}
            std::string t=Trim(WithoutCR(line));if(t.empty()||t[0]=='!'||t=="[Adblock Plus]")continue;
            std::string domain;if(!ParseAdultRule(t,domain))continue;
            batch.push_back(domain);
            if(batch.size()==8){
                out<<"0.0.0.0";for(const auto& d:batch)out<<" "<<d;out<<"\r\n";
                out<<"::";for(const auto& d:batch)out<<" "<<d;out<<"\r\n";
                written+=batch.size();batch.clear();
            }
        }
        if(!batch.empty()){
            out<<"0.0.0.0";for(const auto& d:batch)out<<" "<<d;out<<"\r\n";
            out<<"::";for(const auto& d:batch)out<<" "<<d;out<<"\r\n";
            written+=batch.size();
        }
        if(in.bad()||written!=info.domains){out.close();RemoveTemp(temp);return false;}
        out<<ADULT_END<<"\r\n";
    }
    out.flush();bool ok=static_cast<bool>(out);out.close();
    if(!ok){RemoveTemp(temp);return false;}
    std::wstring backup;
    if(!BackupHosts(hosts,backup)){RemoveTemp(temp);std::wcerr<<L"Could not create hosts-file backup. No change was applied.\n";return false;}
    if(!ReplaceFileW(hosts.c_str(),temp.c_str(),nullptr,REPLACEFILE_WRITE_THROUGH,nullptr,nullptr)){
        RemoveTemp(temp);std::wcerr<<L"Could not atomically replace hosts file. Backup retained at: "<<backup<<L"\n";return false;}
    FlushDns();
    std::wcout<<(removeBlock?L"Adult blocklist removed. Backup: ":L"Adult blocklist installed. Backup: ")<<backup<<L"\n";
    if(!removeBlock)std::cout<<"Installed domains: "<<info.domains<<"; feed version: "<<info.version<<"; source bytes: "<<info.bytes<<"\n";
    return true;
}
int AdultStatus(){
    std::ifstream in(std::filesystem::path(HostsPath()),std::ios::binary);
    if(!in)return 2;
    bool inside=false,begin=false,end=false;size_t count=0;std::string version,line;
    while(std::getline(in,line)){
        std::string t=WithoutCR(line);
        if(t==ADULT_BEGIN){if(inside||begin)return 3;inside=true;begin=true;continue;}
        if(t==ADULT_END){if(!inside||end)return 3;inside=false;end=true;continue;}
        if(inside){
            if(t.rfind("# Feed version:",0)==0)version=Trim(t.substr(15));
            if(t.rfind("0.0.0.0",0)==0){std::istringstream p(t);std::string ip,d;p>>ip;while(p>>d){if(!d.empty()&&d[0]=='#')break;++count;}}
        }
    }
    if(in.bad()||inside||begin!=end)return 3;
    if(!begin){std::cout<<"Adult blocklist: not installed\n";return 0;}
    std::cout<<"Adult blocklist: installed\nDomains: "<<count<<"\nFeed version: "<<version<<"\n";
    return 0;
}
int AdultSelfTest(){
    std::string d;
    if(!ParseAdultRule("||example.com^",d)||d!="example.com")return 1;
    if(ParseAdultRule("||example.com^$third-party",d))return 2;
    if(ParseAdultRule("||*.example.com^",d))return 3;
    if(ParseAdultRule("||127.0.0.1^",d))return 4;
    if(ParseAdultRule("||123.456^",d))return 5;
    if(ParseAdultRule("||-bad.example^",d))return 6;

    wchar_t tempDir[MAX_PATH]{};DWORD n=GetTempPathW(MAX_PATH,tempDir);
    if(!n||n>=MAX_PATH)return 7;
    wchar_t input[MAX_PATH]{},output[MAX_PATH]{};
    if(!GetTempFileNameW(tempDir,L"fgi",0,input))return 8;
    if(!GetTempFileNameW(tempDir,L"fgo",0,output)){DeleteFileW(input);return 9;}
    bool ok=true;
    {
        std::ofstream fixture(std::filesystem::path(input),std::ios::binary|std::ios::trunc);
        fixture<<"127.0.0.1 localhost\r\n# keep this line\r\n"<<ADULT_BEGIN
               <<"\r\n0.0.0.0 adult.example test.example\r\n"<<ADULT_END
               <<"\r\n# keep this too\r\n";
        ok=static_cast<bool>(fixture);
    }
    bool existed=false;
    if(ok){
        std::ofstream cleaned(std::filesystem::path(output),std::ios::binary|std::ios::trunc);
        ok=cleaned&&CopyHostsWithoutSection(input,cleaned,ADULT_BEGIN,ADULT_END,existed);
    }
    if(ok&&existed){
        std::ifstream check(std::filesystem::path(output),std::ios::binary);
        std::string result((std::istreambuf_iterator<char>(check)),std::istreambuf_iterator<char>());
        ok=result.find("localhost")!=std::string::npos&&
           result.find("# keep this line")!=std::string::npos&&
           result.find("# keep this too")!=std::string::npos&&
           result.find("adult.example")==std::string::npos;
    }else ok=false;
    DeleteFileW(input);DeleteFileW(output);
    if(!ok)return 10;
    std::cout<<"Adult blocklist parser and hosts-section self-tests passed.\n";return 0;
}
int AdultCommand(int argc,wchar_t** argv){
    if(argc<3){std::wcerr<<L"Usage: FocusGuard.exe adult status|update|remove|validate|self-test\n";return 2;}
    std::wstring action=argv[2];
    if(action==L"status")return AdultStatus();
    if(action==L"self-test")return AdultSelfTest();
    if(action==L"validate"||action==L"update"){
        if(action==L"update"&&!Admin()){std::wcerr<<L"Administrator rights required. Reopen Terminal as administrator.\n";return 5;}
        std::wstring feed;if(!DownloadAdultFeed(feed,action==L"update")){std::cerr<<"Could not download the fixed HTTPS HaGeZi NSFW feed. Check internet connectivity; no hosts-file change was made.\n";return 6;}
        AdultFeedInfo info;bool valid=ValidateAdultFeed(feed,info);
        if(!valid){RemoveTemp(feed);std::cerr<<"Feed validation failed; no hosts-file change was made.\n";return 7;}
        if(action==L"validate"){
            std::cout<<"Feed validation passed. Source: HaGeZi NSFW\nVersion: "<<info.version<<"\nDomains: "<<info.domains<<"\nBytes: "<<info.bytes<<"\n";
            RemoveTemp(feed);return 0;
        }
        bool ok=WriteAdultHosts(feed,info,false);RemoveTemp(feed);return ok?0:8;
    }
    if(action==L"remove"){
        if(!Admin()){std::wcerr<<L"Administrator rights required. Reopen Terminal as administrator.\n";return 5;}
        AdultFeedInfo unused;return WriteAdultHosts(L"",unused,true)?0:8;
    }
    std::wcerr<<L"Unknown adult action.\n";return 2;
}
void Help(){
    std::wcout<<L"FocusGuard native MVP\n"
      <<L"  FocusGuard.exe status | list\n"
      <<L"  FocusGuard.exe add example.com [www.example.com ...]\n"
      <<L"  FocusGuard.exe remove example.com [other.example ...]\n"
      <<L"  FocusGuard.exe clear\n"
      <<L"  FocusGuard.exe adult status|validate|update|remove|self-test\n"
      <<L"  FocusGuard.exe self-test\n"
      <<L"Adult update downloads a curated NSFW domain feed and requires Administrator rights.\n"
      <<L"Changes require an elevated Terminal. Add subdomains explicitly.\n";
}
int Test(){
    std::string d;if(!Normalize(L"Example.COM",d)||d!="example.com")return 1;
    if(Normalize(L"*.example.com",d)||Normalize(L"bad name.com",d)||Normalize(L"-bad.example",d))return 2;
    std::set<std::string> ds;std::string pre,post;bool f=false;
    std::string sample="127.0.0.1 localhost\r\n# BEGIN FOCUSGUARD MANAGED BLOCK\r\n0.0.0.0 example.com\r\n:: example.com\r\n# END FOCUSGUARD MANAGED BLOCK\r\n";
    if(!Parse(sample,ds,pre,post,f)||!f||!ds.count("example.com")||pre.find("localhost")==std::string::npos||!post.empty())return 3;
    std::cout<<"Self-test passed.\n";return 0;
}
}
int wmain(int argc,wchar_t** argv){
    if(argc<2){Help();return 0;}std::wstring cmd=argv[1];
    if(cmd==L"help"||cmd==L"--help"||cmd==L"-h"){Help();return 0;}
    if(cmd==L"self-test")return Test();
    if(cmd==L"adult")return AdultCommand(argc,argv);
    if(cmd==L"memprobe"){std::cout<<"Idle memory probe running for 15 seconds.\n";Sleep(15000);return 0;}
    if(cmd==L"status"||cmd==L"list"){
        std::set<std::string> ds;if(!Load(ds)){std::cerr<<"Cannot read or parse hosts file.\n";return 2;}
        std::cout<<"Managed domains: "<<ds.size()<<"\n";for(auto& d:ds)std::cout<<"  "<<d<<"\n";return 0;
    }
    if(cmd!=L"add"&&cmd!=L"remove"&&cmd!=L"clear"){std::wcerr<<L"Unknown command. Try help.\n";return 2;}
    if(!Admin()){std::wcerr<<L"Administrator rights required. Reopen Windows Terminal using Run as administrator.\n";return 5;}
    std::set<std::string> ds;if(!Load(ds)){std::cerr<<"Cannot read or parse hosts file.\n";return 2;}
    if(cmd==L"clear")ds.clear();
    else{
        if(argc<3){Help();return 2;}
        for(int i=2;i<argc;i++){std::string d;if(!Normalize(argv[i],d)){
            std::wcerr<<L"Invalid hostname: "<<argv[i]<<L" (ASCII/punycode only; no wildcard or URL path).\n";return 2;}
            if(cmd==L"add")ds.insert(d);else ds.erase(d);}
    }
    if(!Save(ds))return 3;std::cout<<"Hosts file updated. Managed domains: "<<ds.size()<<"\n";return 0;
}
