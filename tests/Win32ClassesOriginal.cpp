#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
static const wchar_t *base=L"AdoFai.Hkcr.Reference.{54035E9F-8E33-4F85-9AC0-143592B8716C}";
static const wchar_t *guid=L"{54035E9F-8E33-4F85-9AC0-143592B8716C}";
static std::wstring software(const std::wstring &path){return L"Software\\Classes\\"+path;}
static bool put(HKEY root,const std::wstring &path,const wchar_t *name,const wchar_t *value){HKEY key=nullptr;LSTATUS hr=RegCreateKeyExW(root,path.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,nullptr);if(hr!=0){std::printf("setup-error|%08lX\n",static_cast<unsigned long>(hr));return false;}hr=RegSetValueExW(key,name,0,REG_SZ,reinterpret_cast<const BYTE *>(value),static_cast<DWORD>((wcslen(value)+1)*2));RegCloseKey(key);return hr==0;}
static void query(const char *label,HKEY root,const std::wstring &path,const wchar_t *name){HKEY key=nullptr;wchar_t value[256]{};DWORD size=sizeof value;LSTATUS hr=RegOpenKeyExW(root,path.c_str(),0,KEY_READ,&key);if(hr==0){hr=RegQueryValueExW(key,name,nullptr,nullptr,reinterpret_cast<BYTE *>(value),&size);RegCloseKey(key);}std::printf("%s|%08lX|",label,static_cast<unsigned long>(hr));if(hr==0)for(wchar_t c:std::wstring(value))std::printf("%04x",static_cast<unsigned int>(c));std::printf("\n");}
static void children(const char *label,const std::wstring &path){HKEY key=nullptr;std::vector<std::wstring> names;LSTATUS hr=RegOpenKeyExW(HKEY_CLASSES_ROOT,path.c_str(),0,KEY_READ,&key);if(hr==0){for(DWORD i=0;;i++){wchar_t name[256]{};DWORD size=256;LSTATUS next=RegEnumKeyExW(key,i,name,&size,nullptr,nullptr,nullptr,nullptr);if(next==ERROR_NO_MORE_ITEMS)break;if(next!=0){hr=next;break;}names.emplace_back(name);}RegCloseKey(key);}std::sort(names.begin(),names.end());std::printf("%s|%08lX|",label,static_cast<unsigned long>(hr));for(const auto &name:names){for(wchar_t c:name)std::printf("%04x",static_cast<unsigned int>(c));std::printf(",");}std::printf("\n");}
static void details(const char *label,HKEY key){
    DWORD childrenCount=0,childMax=0,valueCount=0,nameMax=0,dataMax=0;
    LSTATUS status=RegQueryInfoKeyW(key,nullptr,nullptr,nullptr,&childrenCount,&childMax,nullptr,&valueCount,&nameMax,&dataMax,nullptr,nullptr);
    std::printf("%s|%08lX|%lu|%lu|%lu|%lu|%lu\n",label,static_cast<unsigned long>(status),childrenCount,childMax,valueCount,nameMax,dataMax);
    std::printf("%s-enum|",label);
    for(DWORD index=0;;index++){
        wchar_t field[128]{},text[128]{};
        DWORD length=128,bytes=sizeof text;
        status=RegEnumValueW(key,index,field,&length,nullptr,nullptr,reinterpret_cast<BYTE *>(text),&bytes);
        if(status!=0){std::printf("%08lX\n",static_cast<unsigned long>(status));break;}
        std::printf("%ls=%ls,",field,text);
    }
}
static void direct(const char *label,HKEY key){
    wchar_t value[128]{};
    DWORD size=sizeof value;
    LSTATUS status=RegQueryValueExW(key,nullptr,nullptr,nullptr,reinterpret_cast<BYTE *>(value),&size);
    std::printf("%s|%08lX|%ls\n",label,static_cast<unsigned long>(status),value);
}
int main(){
    std::wstring path=base,clsid=std::wstring(L"CLSID\\")+guid;
    std::vector<std::wstring> keys={path,path+L".New",clsid};
    for(HKEY root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE})for(const auto &key:keys)RegDeleteTreeW(root,software(key).c_str());
    for(const auto &key:{path,clsid}){
        if(!put(HKEY_LOCAL_MACHINE,software(key),nullptr,L"Machine")||!put(HKEY_LOCAL_MACHINE,software(key),L"Low",L"Machine Low")||!put(HKEY_LOCAL_MACHINE,software(key)+L"\\LowOnly",nullptr,L"Low Child")||!put(HKEY_LOCAL_MACHINE,software(key)+L"\\Both",nullptr,L"Machine Child"))return 1;
        if(!put(HKEY_CURRENT_USER,software(key),nullptr,L"User")||!put(HKEY_CURRENT_USER,software(key),L"High",L"User High")||!put(HKEY_CURRENT_USER,software(key)+L"\\HighOnly",nullptr,L"High Child")||!put(HKEY_CURRENT_USER,software(key)+L"\\Both",nullptr,L"User Child"))return 2;
    }
    query("classes-default",HKEY_CLASSES_ROOT,path,nullptr);query("classes-low-value",HKEY_CLASSES_ROOT,path,L"Low");query("classes-high-value",HKEY_CLASSES_ROOT,path,L"High");
    query("classes-low-child",HKEY_CLASSES_ROOT,path+L"\\LowOnly",nullptr);query("classes-high-child",HKEY_CLASSES_ROOT,path+L"\\HighOnly",nullptr);query("classes-both-child",HKEY_CLASSES_ROOT,path+L"\\Both",nullptr);children("classes-children",path);
    query("clsid-default",HKEY_CLASSES_ROOT,clsid,nullptr);query("clsid-low-value",HKEY_CLASSES_ROOT,clsid,L"Low");query("clsid-high-value",HKEY_CLASSES_ROOT,clsid,L"High");query("clsid-low-child",HKEY_CLASSES_ROOT,clsid+L"\\LowOnly",nullptr);children("clsid-children",clsid);
    HKEY held=nullptr;LSTATUS opened=RegOpenKeyExW(HKEY_CLASSES_ROOT,path.c_str(),0,KEY_ALL_ACCESS,&held);std::printf("classes-open-held|%08lX\n",static_cast<unsigned long>(opened));
    if(opened!=0)return 5;
    details("classes-info",held);
    if(!put(held,L"Relative",nullptr,L"Relative Child"))return 6;
    query("classes-relative-user",HKEY_CURRENT_USER,software(path)+L"\\Relative",nullptr);
    query("classes-relative-machine",HKEY_LOCAL_MACHINE,software(path)+L"\\Relative",nullptr);
    if(!put(HKEY_LOCAL_MACHINE,software(path),L"MachineOnly",L"only"))return 7;
    std::printf("classes-delete-fallback|%08lX\n",static_cast<unsigned long>(RegDeleteValueW(held,L"MachineOnly")));
    query("classes-delete-fallback-machine",HKEY_LOCAL_MACHINE,software(path),L"MachineOnly");
    if(!put(HKEY_CLASSES_ROOT,path,L"Low",L"Written Low")||!put(HKEY_CLASSES_ROOT,path,L"New",L"Written New")||!put(HKEY_CLASSES_ROOT,path+L"\\Created",nullptr,L"Written Child")||!put(HKEY_CLASSES_ROOT,path+L".New",nullptr,L"Written Root"))return 3;
    query("classes-write-low-user",HKEY_CURRENT_USER,software(path),L"Low");query("classes-write-low-machine",HKEY_LOCAL_MACHINE,software(path),L"Low");query("classes-write-new-user",HKEY_CURRENT_USER,software(path),L"New");query("classes-write-new-machine",HKEY_LOCAL_MACHINE,software(path),L"New");
    query("classes-create-child-user",HKEY_CURRENT_USER,software(path)+L"\\Created",nullptr);query("classes-create-child-machine",HKEY_LOCAL_MACHINE,software(path)+L"\\Created",nullptr);query("classes-create-root-user",HKEY_CURRENT_USER,software(path+L".New"),nullptr);query("classes-create-root-machine",HKEY_LOCAL_MACHINE,software(path+L".New"),nullptr);
    HKEY machineHeld=nullptr;RegOpenKeyExW(HKEY_CLASSES_ROOT,(path+L".New").c_str(),0,KEY_ALL_ACCESS,&machineHeld);
    if(!put(HKEY_CURRENT_USER,software(path+L".New"),nullptr,L"User Created Later"))return 4;
    direct("classes-direct-after-user-create",machineHeld);
    query("classes-held-after-user-create",machineHeld,L"",nullptr);query("classes-fresh-after-user-create",HKEY_CLASSES_ROOT,path+L".New",nullptr);if(machineHeld)RegCloseKey(machineHeld);
    HKEY deleteHandle=nullptr;LSTATUS deleted=RegOpenKeyExW(HKEY_CLASSES_ROOT,path.c_str(),0,KEY_ALL_ACCESS,&deleteHandle);
    if(deleted==0){deleted=RegDeleteValueW(deleteHandle,L"Low");RegCloseKey(deleteHandle);}std::printf("classes-delete-low|%08lX\n",static_cast<unsigned long>(deleted));
    query("classes-after-delete-low",HKEY_CLASSES_ROOT,path,L"Low");query("classes-after-delete-low-user",HKEY_CURRENT_USER,software(path),L"Low");query("classes-after-delete-low-machine",HKEY_LOCAL_MACHINE,software(path),L"Low");
    deleted=RegDeleteTreeW(HKEY_CLASSES_ROOT,(path+L"\\LowOnly").c_str());std::printf("classes-delete-low-child|%08lX\n",static_cast<unsigned long>(deleted));query("classes-deleted-child-machine",HKEY_LOCAL_MACHINE,software(path)+L"\\LowOnly",nullptr);
    RegDeleteTreeW(HKEY_CURRENT_USER,software(path).c_str());query("classes-after-user-delete",HKEY_CLASSES_ROOT,path,nullptr);
    direct("classes-direct-after-delete",held);
    query("classes-held-after-delete",held,L"",nullptr);
    if(!put(HKEY_CURRENT_USER,software(path),nullptr,L"User Restored"))return 8;
    direct("classes-direct-after-recreate",held);
    if(held)RegCloseKey(held);
    if(!put(HKEY_CURRENT_USER,software(path)+L"\\Both",nullptr,L"High Restored"))return 9;
    std::printf("classes-delete-both|%08lX\n",static_cast<unsigned long>(RegDeleteTreeW(HKEY_CLASSES_ROOT,(path+L"\\Both").c_str())));
    query("classes-delete-both-machine",HKEY_LOCAL_MACHINE,software(path)+L"\\Both",nullptr);
    query("classes-delete-both-user",HKEY_CURRENT_USER,software(path)+L"\\Both",nullptr);
    for(HKEY root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE})for(const auto &key:keys)RegDeleteTreeW(root,software(key).c_str());return 0;
}
