#include <windows.h>
#include <objbase.h>
#include <cstdio>
#include <initializer_list>

static const GUID classId={0x109a3c7d,0x68d1,0x43d1,{0xbd,0x0b,0xbc,0x4e,0x48,0xa3,0x90,0x28}};
static const GUID missingId={0xe485ac19,0xcf92,0x4ccb,{0x8e,0x6e,0x1f,0xc5,0x5f,0x16,0xed,0x2e}};
class Factory final:public IClassFactory {
public:
    LONG references=1,creates=0;GUID last=GUID_NULL;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void **value)override{
        *value=nullptr;if(iid!=IID_IUnknown&&iid!=IID_IClassFactory)return E_NOINTERFACE;
        *value=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return static_cast<ULONG>(InterlockedIncrement(&references));}
    ULONG STDMETHODCALLTYPE Release()override{return static_cast<ULONG>(InterlockedDecrement(&references));}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer,REFIID iid,void **value)override{
        ++creates;last=iid;*value=nullptr;return outer?CLASS_E_NOAGGREGATION:QueryInterface(iid,value);
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL)override{return S_OK;}
};
static void run(const char *name,Factory &factory,std::initializer_list<const GUID *> ids,bool missing=false,bool aggregate=false,bool server=false){
    MULTI_QI queries[5]={};ULONG count=0;for(const GUID *iid:ids){queries[count].pIID=iid;queries[count].hr=static_cast<HRESULT>(0x5a5a5a5a);++count;}
    COSERVERINFO info={};LONG before=factory.creates;
    HRESULT hr=CoCreateInstanceEx(missing?missingId:classId,aggregate?&factory:nullptr,1,server?&info:nullptr,count,queries);
    std::printf("%s|%08lX|%ld|%s",name,static_cast<unsigned long>(hr),factory.creates-before,factory.creates==before?"none":factory.last==IID_IUnknown?"unknown":factory.last==IID_IClassFactory?"factory":"missing");
    for(ULONG i=0;i<count;++i){std::printf("|%08lX,%s",static_cast<unsigned long>(queries[i].hr),queries[i].pItf?"True":"False");if(queries[i].pItf)queries[i].pItf->Release();}
    std::printf("\n");
}
int main(){
    std::setvbuf(stdout,nullptr,_IONBF,0);Factory factory;
    run("multi-uninitialized",factory,{&IID_IUnknown});run("multi-empty-uninitialized",factory,{});
    HRESULT initialized=CoInitializeEx(nullptr,0);std::printf("multi-initialize|%08lX\n",static_cast<unsigned long>(initialized));if(FAILED(initialized))return 1;
    DWORD cookie=0;HRESULT registered=CoRegisterClassObject(classId,&factory,1,1,&cookie);std::printf("multi-register|%08lX\n",static_cast<unsigned long>(registered));if(FAILED(registered))return 2;
    run("multi-empty",factory,{});run("multi-unknown",factory,{&IID_IUnknown});run("multi-factory",factory,{&IID_IClassFactory});
    run("multi-missing",factory,{&missingId});run("multi-good-bad",factory,{&IID_IUnknown,&missingId});run("multi-bad-good",factory,{&missingId,&IID_IClassFactory});
    run("multi-all-good",factory,{&IID_IUnknown,&IID_IClassFactory});run("multi-all-bad",factory,{&missingId,&missingId});
    run("multi-mixed",factory,{&missingId,&IID_IUnknown,&IID_IClassFactory,&missingId});run("multi-duplicates",factory,{&IID_IUnknown,&IID_IUnknown});
    run("multi-class-missing",factory,{&IID_IUnknown,&IID_IClassFactory},true);run("multi-outer-one",factory,{&IID_IUnknown},false,true);
    run("multi-outer-two",factory,{&IID_IUnknown,&IID_IClassFactory},false,true);run("multi-empty-server-info",factory,{&IID_IUnknown},false,false,true);
    std::printf("multi-revoke|%08lX\n",static_cast<unsigned long>(CoRevokeClassObject(cookie)));
    std::printf("multi-balanced|%s\n",factory.references==1?"True":"False");CoUninitialize();return 0;
}
