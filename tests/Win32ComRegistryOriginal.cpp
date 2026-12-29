#include <windows.h>
#include <objbase.h>
#include <ole2.h>
#include <cstdio>
#include <string>
#include <vector>

static const wchar_t *progid=L"AdoFai.WinApi.Reference.1",*versionless=L"AdoFai.WinApi.Reference",*bad=L"AdoFai.WinApi.Reference.Invalid",*fresh=L"AdoFai.WinApi.Reference.New";
static const GUID clsid={0xa13ce83d,0xe262,0x4106,{0xae,0x69,0x92,0xd3,0x53,0xad,0xe1,0x25}};
static const GUID other={0x20949d54,0xf447,0x4d63,{0x8e,0xe7,0xa5,0xa3,0x81,0xdc,0x73,0xcc}};
static const GUID missing={0x380cfa68,0x1427,0x487f,{0x9f,0x19,0x68,0xd1,0xbb,0x63,0xd5,0x86}};
static std::wstring id(REFGUID value){wchar_t text[39];StringFromGUID2(value,text,39);return text;}
static void text(const wchar_t *value){if(!value){std::printf("null");return;}while(*value){std::printf("%04x",static_cast<unsigned>(*value));++value;}}
static bool set(const std::wstring &path,const wchar_t *value){HKEY key=nullptr;LONG r=RegCreateKeyExW(HKEY_CLASSES_ROOT,path.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,nullptr);if(r!=0)return false;r=RegSetValueExW(key,nullptr,0,REG_SZ,reinterpret_cast<const BYTE *>(value),static_cast<DWORD>((wcslen(value)+1)*2));RegCloseKey(key);return r==0;}
static void guid(const char *label,HRESULT result,REFGUID value){std::printf("%s|%08lX|",label,static_cast<unsigned long>(result));text(id(value).c_str());std::printf("\n");}
static void lookup(const char *label,LPCOLESTR name,int mode){GUID value=other;HRESULT result=mode==0?CLSIDFromProgIDEx(name,&value):mode==1?CLSIDFromProgID(name,&value):CLSIDFromString(name,&value);guid(label,result,value);}
static void prog(const char *label,REFCLSID value){LPOLESTR result=nullptr;HRESULT hr=ProgIDFromCLSID(value,&result);std::printf("%s|%08lX|",label,static_cast<unsigned long>(hr));text(result);std::printf("\n");CoTaskMemFree(result);}
static void user(const char *label,REFCLSID value,DWORD kind){LPOLESTR result=nullptr;HRESULT hr=OleRegGetUserType(value,kind,&result);std::printf("%s|%08lX|",label,static_cast<unsigned long>(hr));text(result);std::printf("\n");CoTaskMemFree(result);}
static void misc(const char *label,REFCLSID value,DWORD aspect){DWORD result=0x5a5a5a5a;HRESULT hr=OleRegGetMiscStatus(value,aspect,&result);std::printf("%s|%08lX|%08lX\n",label,static_cast<unsigned long>(hr),static_cast<unsigned long>(result));}
static void treat(const char *label,REFCLSID oldValue){CLSID value=other;HRESULT hr=CoGetTreatAsClass(oldValue,&value);guid(label,hr,value);}
static void change(const char *label,REFCLSID from,REFCLSID to){HRESULT hr=CoTreatAsClass(from,to);std::printf("%s|%08lX\n",label,static_cast<unsigned long>(hr));}
struct Factory final:IClassFactory{
    ULONG refs=1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void **value)override{*value=nullptr;if(iid!=IID_IUnknown&&iid!=IID_IClassFactory)return E_NOINTERFACE;*value=static_cast<IClassFactory *>(this);AddRef();return S_OK;}
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{return --refs;}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *,REFIID,void **value)override{*value=nullptr;return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE LockServer(BOOL)override{return S_OK;}
};
static void activate(const char *label,REFCLSID idValue,Factory &first,Factory &second){IClassFactory *result=nullptr;HRESULT hr=CoGetClassObject(idValue,CLSCTX_INPROC_SERVER,nullptr,IID_IClassFactory,reinterpret_cast<void **>(&result));std::printf("%s|%08lX|%s\n",label,static_cast<unsigned long>(hr),result==&first?"first":result==&second?"second":result?"other":"null");if(result)result->Release();}
int main(){
    std::setvbuf(stdout,nullptr,_IONBF,0);std::wstring path=L"CLSID\\"+id(clsid),otherPath=L"CLSID\\"+id(other),missingPath=L"CLSID\\"+id(missing);
    for(const auto &key:{std::wstring(progid),std::wstring(versionless),std::wstring(bad),std::wstring(fresh),path,otherPath,missingPath})RegDeleteTreeW(HKEY_CLASSES_ROOT,key.c_str());
    if(!set(path,L"Fixture User Type")||!set(path+L"\\ProgID",progid)||!set(std::wstring(progid)+L"\\CLSID",id(clsid).c_str())||!set(std::wstring(versionless)+L"\\CurVer",progid)||!set(std::wstring(bad)+L"\\CLSID",L"invalid"))return 1;
    lookup("ex-known",progid,0);lookup("legacy-known",progid,1);lookup("string-known",progid,2);
    lookup("ex-case",L"adofai.winapi.reference.1",0);lookup("ex-versionless",versionless,0);lookup("ex-invalid",bad,0);
    lookup("ex-missing",fresh,0);lookup("ex-empty",L"",0);lookup("ex-null",nullptr,0);
    lookup("ex-guid",id(clsid).c_str(),0);lookup("legacy-guid",id(clsid).c_str(),1);
    lookup("string-missing",fresh,2);lookup("ex-after-string-missing",fresh,0);
    prog("progid-known",clsid);prog("progid-missing",missing);
    for(DWORD kind:{0u,1u,2u,3u,4u}){std::string label="user-base-"+std::to_string(kind);user(label.c_str(),clsid,kind);}
    user("user-missing",missing,1);
    if(!set(path+L"\\AuxUserType\\2",L"Fixture Short")||!set(path+L"\\AuxUserType\\3",L"Fixture App")||!set(path+L"\\MiscStatus",L"129")||!set(path+L"\\MiscStatus\\1",L"256")||!set(path+L"\\MiscStatus\\4",L"0x10"))return 2;
    user("user-short",clsid,2);user("user-app",clsid,3);
    for(DWORD aspect:{0u,1u,2u,4u,8u,0xffffffffu}){std::string label="misc-"+std::to_string(aspect);misc(label.c_str(),clsid,aspect);}
    misc("misc-missing",missing,1);treat("treat-none",clsid);treat("treat-missing",missing);
    change("treat-set",clsid,other);treat("treat-get",clsid);change("treat-clear",clsid,GUID_NULL);treat("treat-cleared",clsid);
    change("treat-self",clsid,clsid);treat("treat-self-get",clsid);
    if(!set(path+L"\\AutoTreatAs",id(other).c_str()))return 3;
    change("treat-auto",clsid,clsid);treat("treat-auto-get",clsid);change("treat-unknown",missing,other);treat("treat-unknown-get",missing);
    prog("progid-no-subkey",clsid);prog("progid-no-class",other);
    if(!set(otherPath+L"\\AuxUserType\\2",L"Fixture Only Short"))return 4;
    user("user-no-default",other,1);user("user-only-short",other,2);misc("misc-no-default",other,1);prog("progid-no-value",other);
    if(!set(otherPath+L"\\ProgID",L"")||!set(otherPath+L"\\MiscStatus",L"-1"))return 5;
    prog("progid-empty",other);misc("misc-signed",other,1);
    if(!set(otherPath+L"\\MiscStatus",L" +129tail"))return 6;
    misc("misc-whitespace",other,1);
    if(!set(otherPath+L"\\MiscStatus",L"4294967296"))return 7;
    misc("misc-overflow",other,1);
    if(!set(otherPath+L"\\MiscStatus",L"2147483648"))return 8;
    misc("misc-highbit",other,1);
    if(!set(otherPath+L"\\TreatAs",L"invalid"))return 9;
    treat("treat-invalid",other);change("treat-clear-invalid",other,GUID_NULL);change("treat-clear-twice",other,GUID_NULL);
    if(!set(otherPath+L"\\AutoTreatAs",L"invalid"))return 10;
    change("treat-invalid-auto",other,other);treat("treat-invalid-auto-get",other);
    if(!set(std::wstring(versionless)+L"\\CLSID",id(other).c_str()))return 11;
    lookup("ex-curver-precedence",versionless,0);lookup("legacy-curver-precedence",versionless,1);lookup("string-curver-precedence",versionless,2);
    if(!set(std::wstring(versionless)+L"\\CurVer",L"AdoFai.WinApi.Reference.NoSuchVersion"))return 12;
    lookup("ex-curver-missing",versionless,0);lookup("legacy-curver-missing",versionless,1);
    if(!set(otherPath+L"\\ProgID",L"AdoFai.\u4e2d\u6587")||!set(otherPath,L"\u4e2d\u6587 Fixture"))return 13;
    prog("progid-unicode",other);user("user-unicode",other,1);
    lookup("legacy-null",nullptr,1);lookup("legacy-empty",L"",1);
    if(!set(path+L"\\AuxUserType\\0",L"Fixture Zero")||!set(path+L"\\AuxUserType\\1",L"Fixture One")||!set(path+L"\\AuxUserType\\4",L"Fixture Four"))return 14;
    user("user-aux-zero",clsid,0);user("user-aux-one",clsid,1);user("user-aux-four",clsid,4);
    if(!set(otherPath+L"\\MiscStatus",L"-2147483649"))return 15;
    misc("misc-negative-overflow",other,1);
    if(!set(std::wstring(versionless)+L"\\CLSID",L"invalid")||!set(std::wstring(versionless)+L"\\CurVer",progid))return 16;
    lookup("ex-invalid-with-curver",versionless,0);
    if(!set(otherPath+L"\\TreatAs",L""))return 17;
    treat("treat-empty",other);
    RegDeleteTreeW(HKEY_CLASSES_ROOT,(path+L"\\TreatAs").c_str());RegDeleteTreeW(HKEY_CLASSES_ROOT,(otherPath+L"\\TreatAs").c_str());
    HRESULT initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(initialized))return 18;
    Factory first,second;DWORD oldCookie=0,newCookie=0;
    HRESULT registered=CoRegisterClassObject(other,&second,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&newCookie);std::printf("activation-register-new|%08lX\n",static_cast<unsigned long>(registered));
    if(!set(path+L"\\TreatAs",id(other).c_str()))return 19;
    activate("activation-alias",clsid,first,second);activate("activation-target",other,first,second);
    registered=CoRegisterClassObject(clsid,&first,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&oldCookie);std::printf("activation-register-old|%08lX\n",static_cast<unsigned long>(registered));
    activate("activation-direct-precedence",clsid,first,second);activate("activation-target-after-old",other,first,second);
    if(oldCookie){CoRevokeClassObject(oldCookie);oldCookie=0;}activate("activation-alias-after-revoke",clsid,first,second);
    DWORD missingCookie=0;registered=CoRegisterClassObject(missing,&first,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&missingCookie);std::printf("activation-register-chain|%08lX\n",static_cast<unsigned long>(registered));
    if(!set(otherPath+L"\\TreatAs",id(missing).c_str()))return 21;
    activate("activation-chain-direct",missing,first,second);activate("activation-chain-alias",clsid,first,second);activate("activation-chain-target",other,first,second);
    DWORD chainCookie=0;registered=CoRegisterClassObject(other,&second,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&chainCookie);std::printf("activation-reregister-chain|%08lX\n",static_cast<unsigned long>(registered));
    activate("activation-chain-reregister-alias",clsid,first,second);activate("activation-chain-reregister-target",other,first,second);activate("activation-chain-reregister-direct",missing,first,second);if(chainCookie)CoRevokeClassObject(chainCookie);
    if(missingCookie)CoRevokeClassObject(missingCookie);RegDeleteTreeW(HKEY_CLASSES_ROOT,(otherPath+L"\\TreatAs").c_str());
    RegDeleteTreeW(HKEY_CLASSES_ROOT,(path+L"\\TreatAs").c_str());activate("activation-cleared",clsid,first,second);activate("activation-target-cleared",other,first,second);
    if(newCookie)CoRevokeClassObject(newCookie);
    if(!set(otherPath+L"\\TreatAs",L"invalid"))return 20;
    DWORD badCookie=0;registered=CoRegisterClassObject(other,&second,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&badCookie);std::printf("activation-invalid-register|%08lX|%s\n",static_cast<unsigned long>(registered),badCookie?"True":"False");if(badCookie)CoRevokeClassObject(badCookie);
    activate("activation-invalid-lookup",other,first,second);
    RegDeleteTreeW(HKEY_CLASSES_ROOT,(otherPath+L"\\TreatAs").c_str());
    if(!set(path+L"\\TreatAs",id(other).c_str())||!set(otherPath+L"\\TreatAs",id(missing).c_str()))return 22;
    registered=CoRegisterClassObject(missing,&first,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&missingCookie);
    std::printf("chain-clean-register|%08lX\n",static_cast<unsigned long>(registered));
    activate("chain-clean-one",other,first,second);activate("chain-clean-two",clsid,first,second);
    registered=CoRegisterClassObject(clsid,&second,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&oldCookie);
    std::printf("chain-alias-register|%08lX\n",static_cast<unsigned long>(registered));
    activate("chain-alias-one",other,first,second);activate("chain-alias-two",clsid,first,second);activate("chain-alias-terminal",missing,first,second);
    if(!set(missingPath,L"Registered Target"))return 24;
    activate("chain-existing-one",other,first,second);
    activate("chain-existing-two",clsid,first,second);
    activate("chain-existing-terminal",missing,first,second);
    treat("treat-existing-two",clsid);
    DWORD terminalCookie=0;
    registered=CoRegisterClassObject(other,&second,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&terminalCookie);
    std::printf("chain-existing-register|%08lX\n",static_cast<unsigned long>(registered));
    activate("chain-existing-registered-one",other,first,second);
    activate("chain-existing-registered-two",clsid,first,second);
    activate("chain-existing-registered-terminal",missing,first,second);
    if(terminalCookie)CoRevokeClassObject(terminalCookie);
    RegDeleteTreeW(HKEY_CLASSES_ROOT,missingPath.c_str());
    activate("chain-removed-one",other,first,second);
    activate("chain-removed-two",clsid,first,second);
    if(!set(missingPath,L"Registered Target")||!set(missingPath+L"\\TreatAs",L"invalid"))return 25;
    activate("chain-broken-one",other,first,second);
    activate("chain-broken-two",clsid,first,second);
    RegDeleteTreeW(HKEY_CLASSES_ROOT,missingPath.c_str());
    if(oldCookie)CoRevokeClassObject(oldCookie);
    if(missingCookie)CoRevokeClassObject(missingCookie);
    if(!set(otherPath+L"\\TreatAs",id(clsid).c_str()))return 23;
    activate("chain-cycle",clsid,first,second);
    registered=CoRegisterClassObject(clsid,&second,CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&oldCookie);
    std::printf("chain-cycle-register|%08lX\n",static_cast<unsigned long>(registered));
    if(oldCookie)CoRevokeClassObject(oldCookie);
    RegDeleteTreeW(HKEY_CLASSES_ROOT,(otherPath+L"\\TreatAs").c_str());
    RegDeleteTreeW(HKEY_CLASSES_ROOT,(path+L"\\TreatAs").c_str());
    CoUninitialize();std::printf("activation-balanced|%s\n",first.refs==1&&second.refs==1?"True":"False");
    GUID generated=GUID_NULL,again=GUID_NULL;HRESULT hr=CLSIDFromProgID(fresh,&generated),repeat=CLSIDFromProgIDEx(fresh,&again);
    std::printf("legacy-create|%08lX|%s|%08lX|%s\n",static_cast<unsigned long>(hr),generated==GUID_NULL?"False":"True",static_cast<unsigned long>(repeat),generated==again?"True":"False");
    if(generated!=GUID_NULL){prog("legacy-created-progid",generated);RegDeleteTreeW(HKEY_CLASSES_ROOT,(L"CLSID\\"+id(generated)).c_str());}
    for(const auto &key:{std::wstring(progid),std::wstring(versionless),std::wstring(bad),std::wstring(fresh),path,otherPath,missingPath})RegDeleteTreeW(HKEY_CLASSES_ROOT,key.c_str());return 0;
}
