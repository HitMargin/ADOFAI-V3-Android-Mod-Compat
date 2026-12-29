#include <windows.h>
#include <objbase.h>
#include <cstdio>
#include <initializer_list>

static const GUID classId={0x109a3c7d,0x68d1,0x43d1,{0xbd,0x0b,0xbc,0x4e,0x48,0xa3,0x90,0x28}};
static const GUID missingId={0xe485ac19,0xcf92,0x4ccb,{0x8e,0x6e,0x1f,0xc5,0x5f,0x16,0xed,0x2e}};
class Factory final : public IClassFactory {
public:
    LONG references=1,creates=0;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void **value) override {
        *value=nullptr;
        if(iid!=IID_IUnknown&&iid!=IID_IClassFactory)return E_NOINTERFACE;
        *value=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override{return static_cast<ULONG>(InterlockedIncrement(&references));}
    ULONG STDMETHODCALLTYPE Release() override{return static_cast<ULONG>(InterlockedDecrement(&references));}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer,REFIID iid,void **value) override {
        ++creates;*value=nullptr;
        return outer?CLASS_E_NOAGGREGATION:QueryInterface(iid,value);
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override{return S_OK;}
};
static void result(const char *name,HRESULT value){std::printf("%s|%08lX\n",name,static_cast<unsigned long>(value));}
static void get(const char *name,DWORD context,REFIID iid){
    void *value=nullptr;HRESULT hr=CoGetClassObject(classId,context,nullptr,iid,&value);
    std::printf("%s|%08lX|%s\n",name,static_cast<unsigned long>(hr),value?"True":"False");
    if(value)static_cast<IUnknown *>(value)->Release();
}
static void activate(const char *name,DWORD context,REFIID iid,IUnknown *outer){
    void *value=nullptr;HRESULT hr=CoCreateInstance(classId,outer,context,iid,&value);
    std::printf("%s|%08lX|%s\n",name,static_cast<unsigned long>(hr),value?"True":"False");
    if(value)static_cast<IUnknown *>(value)->Release();
}
static DWORD WINAPI resumeWorker(void* label) {
    result(static_cast<const char*>(label), CoResumeClassObjects());
    return 0;
}
static void suspension() {
    result("suspension-empty-suspend", CoSuspendClassObjects());
    result("suspension-empty-resume", CoResumeClassObjects());
    result("suspension-initialize", CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    result("suspension-no-classes", CoResumeClassObjects());
    result("suspension-no-classes-again", CoResumeClassObjects());
    Factory factory;
    DWORD single = 0;
    HRESULT registered = CoRegisterClassObject(classId, &factory, 1, 0, &single);
    LONG afterRegister = factory.references;
    void* value = nullptr;
    HRESULT acquired = CoGetClassObject(classId, 1, nullptr, IID_IClassFactory, &value);
    bool found = value != nullptr;
    if (value) static_cast<IUnknown*>(value)->Release();
    LONG afterGet = factory.references;
    HRESULT revoked = CoRevokeClassObject(single);
    std::printf("suspension-single-references|%08lX|%d|%ld|%08lX|%d|%ld|%08lX|%ld\n",
        static_cast<unsigned long>(registered), single != 0, afterRegister, static_cast<unsigned long>(acquired),
        found, afterGet, static_cast<unsigned long>(revoked), factory.references);
    for (DWORD context : {1u, 5u}) for (DWORD flags : {1u, 5u}) {
        char name[96], label[128];
        sprintf_s(name, "suspension-%lu-%lu", context, flags);
        DWORD cookie = 0;
        HRESULT hr = CoRegisterClassObject(classId, &factory, context, flags, &cookie);
        sprintf_s(label, "%s-register", name); result(label, hr);
        if (FAILED(hr)) continue;
        sprintf_s(label, "%s-before", name); get(label, 1, IID_IClassFactory);
        sprintf_s(label, "%s-suspend", name); result(label, CoSuspendClassObjects());
        sprintf_s(label, "%s-suspend-again", name); result(label, CoSuspendClassObjects());
        sprintf_s(label, "%s-during", name); get(label, 1, IID_IClassFactory);
        sprintf_s(label, "%s-resume", name); result(label, CoResumeClassObjects());
        sprintf_s(label, "%s-resume-again", name); result(label, CoResumeClassObjects());
        sprintf_s(label, "%s-after", name); get(label, 1, IID_IClassFactory);
        sprintf_s(label, "%s-revoke", name); result(label, CoRevokeClassObject(cookie));
    }
    const GUID alternate = {0x0bbcb46f,0x9776,0x4ddc,{0x91,0x44,0x37,0xe2,0x69,0x6d,0x51,0x99}};
    DWORD first = 0, second = 0;
    result("suspension-mixed-inproc", CoRegisterClassObject(classId, &factory, 1, 5, &first));
    result("suspension-mixed-local", CoRegisterClassObject(alternate, &factory, 4, 5, &second));
    get("suspension-mixed-before", 1, IID_IClassFactory);
    result("suspension-mixed-resume", CoResumeClassObjects());
    get("suspension-mixed-after", 1, IID_IClassFactory);
    result("suspension-mixed-revoke-inproc", CoRevokeClassObject(first));
    result("suspension-mixed-revoke-local", CoRevokeClassObject(second));
    for (DWORD mode : {0u, 2u}) {
        CoUninitialize();
        char label[128];
        sprintf_s(label, "suspension-owner-%lu-initialize", mode); result(label, CoInitializeEx(nullptr, mode));
        DWORD cookie = 0;
        sprintf_s(label, "suspension-owner-%lu-register", mode); result(label, CoRegisterClassObject(classId, &factory, 5, 5, &cookie));
        char workerLabel[96];
        sprintf_s(workerLabel, "suspension-worker-%lu-resume", mode);
        HANDLE worker = CreateThread(nullptr, 0, resumeWorker, workerLabel, 0, nullptr);
        if (!worker || WaitForSingleObject(worker, 10000) != WAIT_OBJECT_0) {
            std::printf("suspension-error|worker\n");
            if (worker) CloseHandle(worker);
            break;
        }
        CloseHandle(worker);
        sprintf_s(label, "suspension-owner-%lu-after", mode); get(label, 1, IID_IClassFactory);
        sprintf_s(label, "suspension-owner-%lu-revoke", mode); result(label, CoRevokeClassObject(cookie));
    }
    CoUninitialize();
    std::printf("suspension-balanced|%s\n", factory.references == 1 ? "True" : "False");
    result("suspension-teardown-initialize", CoInitializeEx(nullptr, 0));
    DWORD cookie = 0;
    result("suspension-teardown-register", CoRegisterClassObject(classId, &factory, 5, 5, &cookie));
    CoUninitialize();
    result("suspension-teardown-reinitialize", CoInitializeEx(nullptr, 0));
    result("suspension-teardown-resume", CoResumeClassObjects());
    get("suspension-teardown-get", 1, IID_IClassFactory);
    CoUninitialize();
    std::printf("suspension-teardown-balanced|%s\n", factory.references == 1 ? "True" : "False");
}
int main(){
    APTTYPE initial=static_cast<APTTYPE>(0x5a5a);APTTYPEQUALIFIER initialQualifier=static_cast<APTTYPEQUALIFIER>(0x5a5a);
    HRESULT initialResult=CoGetApartmentType(&initial,&initialQualifier);
    std::printf("apartment-uninitialized|%08lX|%d|%d\n",static_cast<unsigned long>(initialResult),initial,initialQualifier);

    for(DWORD mode:{0u,2u,4u,8u,14u,16u,0xffffffffu}){
        char name[96];HRESULT hr=CoInitializeEx(nullptr,mode);sprintf_s(name,"initialize-%lu",mode);result(name,hr);
        if(SUCCEEDED(hr)){
            APTTYPE apartment=APTTYPE_CURRENT;APTTYPEQUALIFIER qualifier=APTTYPEQUALIFIER_NONE;HRESULT state=CoGetApartmentType(&apartment,&qualifier);
            std::printf("apartment-%lu|%08lX|%d|%d\n",mode,static_cast<unsigned long>(state),apartment,qualifier);
            HRESULT twice=CoInitializeEx(nullptr,mode);sprintf_s(name,"initialize-twice-%lu",mode);result(name,twice);if(SUCCEEDED(twice))CoUninitialize();
            HRESULT changed=CoInitializeEx(nullptr,mode^2);sprintf_s(name,"initialize-change-%lu",mode);result(name,changed);if(SUCCEEDED(changed))CoUninitialize();
            CoUninitialize();
        }
    }
    get("get-uninitialized",1,IID_IClassFactory);activate("create-uninitialized",1,IID_IUnknown,nullptr);
    result("revoke-uninitialized",CoRevokeClassObject(0));result("suspend-uninitialized",CoSuspendClassObjects());result("resume-uninitialized",CoResumeClassObjects());
    HRESULT initialized=CoInitializeEx(nullptr,0);result("initialize-registration",initialized);if(FAILED(initialized))return 1;
    Factory factory;DWORD cookie=0;HRESULT hr=CoRegisterClassObject(classId,nullptr,1,1,&cookie);
    std::printf("register-null|%08lX|%s\n",static_cast<unsigned long>(hr),cookie?"True":"False");
    for(DWORD context:{1u,0u,4u,5u})for(DWORD flags:{0u,1u,2u,4u,5u}){
        char name[96],label[120];sprintf_s(name,"register-%lu-%lu",context,flags);cookie=0;
        hr=CoRegisterClassObject(classId,&factory,context,flags,&cookie);
        std::printf("%s|%08lX|%s\n",name,static_cast<unsigned long>(hr),cookie?"True":"False");if(FAILED(hr))continue;
        sprintf_s(label,"%s-get",name);get(label,1,IID_IClassFactory);
        sprintf_s(label,"%s-resume",name);result(label,CoResumeClassObjects());
        sprintf_s(label,"%s-after-resume",name);get(label,1,IID_IClassFactory);
        sprintf_s(label,"%s-create",name);activate(label,1,IID_IUnknown,nullptr);
        sprintf_s(label,"%s-revoke",name);result(label,CoRevokeClassObject(cookie));
    }
    hr=CoRegisterClassObject(classId,&factory,1,1,&cookie);result("register-lifecycle",hr);
    if(SUCCEEDED(hr)){
        get("get-missing-interface",1,missingId);get("get-context-mismatch",4,IID_IClassFactory);
        activate("create-aggregation",1,IID_IUnknown,reinterpret_cast<IUnknown *>(1));activate("create-missing-interface",1,missingId,nullptr);
        result("suspend",CoSuspendClassObjects());get("get-suspended",1,IID_IClassFactory);result("resume",CoResumeClassObjects());get("get-resumed",1,IID_IClassFactory);
        result("revoke",CoRevokeClassObject(cookie));result("revoke-twice",CoRevokeClassObject(cookie));
    }
    result("revoke-zero",CoRevokeClassObject(0));get("get-revoked",1,IID_IClassFactory);
    std::printf("factory-balanced|%s\nfactory-create-dispatched|%s\n",factory.references==1?"True":"False",factory.creates>0?"True":"False");
    CoUninitialize();suspension();return 0;
}
