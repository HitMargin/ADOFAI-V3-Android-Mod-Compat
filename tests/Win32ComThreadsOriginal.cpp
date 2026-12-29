#include <windows.h>
#include <objbase.h>
#include <cstdio>
#include <thread>

static const GUID classId={0x109a3c7d,0x68d1,0x43d1,{0xbd,0x0b,0xbc,0x4e,0x48,0xa3,0x90,0x28}};
static const GUID missingId={0xe485ac19,0xcf92,0x4ccb,{0x8e,0x6e,0x1f,0xc5,0x5f,0x16,0xed,0x2e}};
static void result(const char *name,HRESULT value){std::printf("%s|%08lX\n",name,static_cast<unsigned long>(value));}
class Factory final : public IClassFactory {
public:
    LONG references=1;
    DWORD revokeCookie=0;
    HRESULT revoked=S_FALSE;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void **value) override {
        *value=nullptr;
        if(iid!=IID_IUnknown&&iid!=IID_IClassFactory)return E_NOINTERFACE;
        *value=this;AddRef();
        if(revokeCookie){DWORD cookie=revokeCookie;revokeCookie=0;revoked=CoRevokeClassObject(cookie);}
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return static_cast<ULONG>(InterlockedIncrement(&references));}
    ULONG STDMETHODCALLTYPE Release() override{return static_cast<ULONG>(InterlockedDecrement(&references));}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer,REFIID iid,void **value) override {
        *value=nullptr;return outer?CLASS_E_NOAGGREGATION:QueryInterface(iid,value);
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override{return S_OK;}
};
static void apartment(const char *name){
    APTTYPE type=APTTYPE_CURRENT;APTTYPEQUALIFIER qualifier=APTTYPEQUALIFIER_NONE;
    HRESULT hr=CoGetApartmentType(&type,&qualifier);
    std::printf("%s|%08lX|%d|%d\n",name,static_cast<unsigned long>(hr),type,qualifier);
}
static void get(const char *name,REFIID iid=IID_IClassFactory,void *reserved=nullptr){
    void *value=nullptr;HRESULT hr=CoGetClassObject(classId,1,reserved,iid,&value);
    std::printf("%s|%08lX|%s\n",name,static_cast<unsigned long>(hr),value?"True":"False");
    if(value)static_cast<IUnknown *>(value)->Release();
}
static void which(const char *name,Factory *first,Factory *second){
    void *value=nullptr;HRESULT hr=CoGetClassObject(classId,1,nullptr,IID_IClassFactory,&value);
    std::printf("%s|%08lX|%s\n",name,static_cast<unsigned long>(hr),value==first?"first":value==second?"second":value?"other":"null");
    if(value)static_cast<IUnknown *>(value)->Release();
}
int main(){
    std::thread([]{apartment("thread-uninitialized");}).join();
    result("thread-mta-main-initialize",CoInitializeEx(nullptr,0));
    Factory factory;DWORD cookie=0;
    result("thread-mta-register",CoRegisterClassObject(classId,&factory,1,1,&cookie));
    std::thread([cookie]{
        apartment("thread-implicit-mta");get("thread-implicit-get");
        result("thread-implicit-revoke",CoRevokeClassObject(cookie));
    }).join();
    get("thread-implicit-revoked");
    CoUninitialize();
    std::printf("thread-mta-balanced|%s\n",factory.references==1?"True":"False");
    result("thread-sta-main-initialize",CoInitializeEx(nullptr,2));
    result("thread-sta-register",CoRegisterClassObject(classId,&factory,1,1,&cookie));
    std::thread([cookie]{
        result("thread-sta-worker-initialize",CoInitializeEx(nullptr,2));apartment("thread-sta-worker");
        result("thread-sta-worker-revoke",CoRevokeClassObject(cookie));CoUninitialize();
    }).join();
    get("thread-sta-main-get");result("thread-sta-main-revoke",CoRevokeClassObject(cookie));CoUninitialize();
    std::printf("thread-sta-balanced|%s\n",factory.references==1?"True":"False");
    result("lifecycle-initialize",CoInitializeEx(nullptr,0));
    Factory second;DWORD other=0;
    result("lifecycle-register-first",CoRegisterClassObject(classId,&factory,1,1,&cookie));
    result("lifecycle-register-second",CoRegisterClassObject(classId,&second,1,1,&other));
    which("lifecycle-duplicate-first",&factory,&second);
    result("lifecycle-revoke-first",CoRevokeClassObject(cookie));which("lifecycle-duplicate-remaining",&factory,&second);
    result("lifecycle-revoke-second",CoRevokeClassObject(other));
    result("lifecycle-single-register",CoRegisterClassObject(classId,&factory,1,0,&cookie));
    get("lifecycle-single-failed-query",missingId);get("lifecycle-single-after-failed");
    result("lifecycle-single-revoke",CoRevokeClassObject(cookie));
    result("lifecycle-reentrant-register",CoRegisterClassObject(classId,&factory,1,1,&cookie));
    factory.revokeCookie=cookie;get("lifecycle-reentrant-get");result("lifecycle-reentrant-revoke",factory.revoked);
    get("lifecycle-reentrant-revoked");
    result("lifecycle-teardown-register",CoRegisterClassObject(classId,&factory,1,1,&cookie));
    get("lifecycle-reserved-nonnull",IID_IClassFactory,reinterpret_cast<void *>(1));
    CoUninitialize();std::printf("lifecycle-teardown-balanced|%s\n",factory.references==1&&second.references==1?"True":"False");
    result("lifecycle-reinitialize",CoInitializeEx(nullptr,0));get("lifecycle-teardown-revoked");CoUninitialize();
    return 0;
}
