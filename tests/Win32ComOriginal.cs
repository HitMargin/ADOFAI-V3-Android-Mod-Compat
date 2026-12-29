using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;

public static class Win32ComOriginal
{
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoInitializeEx(IntPtr reserved,uint flags);
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern void CoUninitialize();
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoGetApartmentType(out int type,out int qualifier);
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoRegisterClassObject(ref Guid clsid,IntPtr value,uint context,uint flags,out uint cookie);
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoRevokeClassObject(uint cookie);
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoGetClassObject(ref Guid clsid,uint context,IntPtr reserved,ref Guid iid,out IntPtr value);
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoCreateInstance(ref Guid clsid,IntPtr outer,uint context,ref Guid iid,out IntPtr value);
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoSuspendClassObjects();
    [DllImport("ole32.dll", ExactSpelling=true)] private static extern int CoResumeClassObjects();
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)] private static extern IntPtr LoadLibraryW(string name);
    [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)] private static extern IntPtr GetProcAddress(IntPtr module,string name);
    [DllImport("kernel32.dll",ExactSpelling=true)] private static extern bool FreeLibrary(IntPtr module);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int Register(ref Guid clsid,IntPtr value,uint context,uint flags,out uint cookie);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int GetClass(ref Guid clsid,uint context,IntPtr reserved,ref Guid iid,out IntPtr value);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int CreateInstance(ref Guid clsid,IntPtr outer,uint context,ref Guid iid,out IntPtr value);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int Revoke(uint cookie);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int Query(IntPtr self,ref Guid iid,out IntPtr value);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate uint Reference(IntPtr self);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int Create(IntPtr self,IntPtr outer,ref Guid iid,out IntPtr value);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int Lock(IntPtr self,int value);
    private static readonly Guid Unknown=new Guid("00000000-0000-0000-C000-000000000046");
    private static readonly Guid FactoryId=new Guid("00000001-0000-0000-C000-000000000046");
    private static readonly Guid Missing=new Guid("E485AC19-CF92-4CCB-8E6E-1FC55F16ED2E");
    private static readonly Query QueryRoot=QueryObject;
    private static readonly Reference AddRoot=AddReference,ReleaseRoot=ReleaseReference;
    private static readonly Create CreateRoot=CreateObject;
    private static readonly Lock LockRoot=LockObject;
    private static int references,creates;
    private static IntPtr factory;
    private static int QueryObject(IntPtr self,ref Guid iid,out IntPtr value)
    {
        value=IntPtr.Zero;
        if(iid!=Unknown&&iid!=FactoryId)return unchecked((int)0x80004002);
        value=self;Interlocked.Increment(ref references);return 0;
    }
    private static uint AddReference(IntPtr self){return (uint)Interlocked.Increment(ref references);}
    private static uint ReleaseReference(IntPtr self){return (uint)Interlocked.Decrement(ref references);}
    private static int CreateObject(IntPtr self,IntPtr outer,ref Guid iid,out IntPtr value)
    {
        Interlocked.Increment(ref creates);value=IntPtr.Zero;
        return outer!=IntPtr.Zero?unchecked((int)0x80040110):QueryObject(self,ref iid,out value);
    }
    private static int LockObject(IntPtr self,int value){return 0;}
    private static int ReleaseObject(IntPtr value)
    {
        if(value==IntPtr.Zero)return 0;
        IntPtr method=Marshal.ReadIntPtr(Marshal.ReadIntPtr(value),2*IntPtr.Size);
        return (int)((Reference)Marshal.GetDelegateForFunctionPointer(method,typeof(Reference)))(value);
    }
    private static string H(int result){return unchecked((uint)result).ToString("X8");}
    private static void Get(List<string> rows,string label,ref Guid clsid,uint context,Guid iid)
    {
        IntPtr value;int hr=CoGetClassObject(ref clsid,context,IntPtr.Zero,ref iid,out value);
        rows.Add(label+"|"+H(hr)+"|"+(value!=IntPtr.Zero));ReleaseObject(value);
    }
    private static void Activate(List<string> rows,string label,ref Guid clsid,uint context,Guid iid,IntPtr outer)
    {
        IntPtr value;int hr=CoCreateInstance(ref clsid,outer,context,ref iid,out value);
        rows.Add(label+"|"+H(hr)+"|"+(value!=IntPtr.Zero));ReleaseObject(value);
    }
    public static string[] Run(){return RunCases(true);}
    public static string[] RunCore(){return RunCases(false);}
    private static string[] RunCases(bool extended)
    {
        var rows=new List<string>();Guid clsid=new Guid("109A3C7D-68D1-43D1-BD0B-BC4E48A39028");
        foreach(uint mode in new uint[]{0,2,4,8,14,16,uint.MaxValue})
        {
            int hr=CoInitializeEx(IntPtr.Zero,mode);rows.Add("initialize-"+mode+"|"+H(hr));
            if(hr>=0)
            {
                int apartment,qualifier;int state=CoGetApartmentType(out apartment,out qualifier);
                rows.Add("apartment-"+mode+"|"+H(state)+"|"+apartment+"|"+qualifier);
                int twice=CoInitializeEx(IntPtr.Zero,mode);rows.Add("initialize-twice-"+mode+"|"+H(twice));if(twice>=0)CoUninitialize();
                int changed=CoInitializeEx(IntPtr.Zero,mode^2);rows.Add("initialize-change-"+mode+"|"+H(changed));if(changed>=0)CoUninitialize();
                CoUninitialize();
            }
        }
        Get(rows,"get-uninitialized",ref clsid,1,FactoryId);
        Activate(rows,"create-uninitialized",ref clsid,1,Unknown,IntPtr.Zero);
        rows.Add("revoke-uninitialized|"+H(CoRevokeClassObject(0)));
        if(extended)
        {
            rows.Add("suspend-uninitialized|"+H(CoSuspendClassObjects()));
            rows.Add("resume-uninitialized|"+H(CoResumeClassObjects()));
        }
        int initialized=CoInitializeEx(IntPtr.Zero,0);rows.Add("initialize-registration|"+H(initialized));
        if(initialized<0)return rows.ToArray();
        IntPtr table=Marshal.AllocHGlobal(5*IntPtr.Size);factory=Marshal.AllocHGlobal(IntPtr.Size);references=1;creates=0;
        Delegate[] methods=new Delegate[]{QueryRoot,AddRoot,ReleaseRoot,CreateRoot,LockRoot};
        for(int i=0;i<methods.Length;i++)Marshal.WriteIntPtr(table,i*IntPtr.Size,Marshal.GetFunctionPointerForDelegate(methods[i]));
        Marshal.WriteIntPtr(factory,table);
        try
        {
            uint cookie;
            rows.Add("register-null|"+H(CoRegisterClassObject(ref clsid,IntPtr.Zero,1,1,out cookie))+"|"+(cookie!=0));
            foreach(uint context in (extended?new uint[]{1,0,4,5}:new uint[]{1}))
            foreach(uint flags in (extended?new uint[]{0,1,2,4,5}:new uint[]{0,1,2}))
            {
                string name="register-"+context+"-"+flags;cookie=0;
                int hr=CoRegisterClassObject(ref clsid,factory,context,flags,out cookie);
                rows.Add(name+"|"+H(hr)+"|"+(cookie!=0));
                if(hr<0)continue;
                try
                {
                    Get(rows,name+"-get",ref clsid,1,FactoryId);
                    if(extended)rows.Add(name+"-resume|"+H(CoResumeClassObjects()));
                    Get(rows,name+"-after-resume",ref clsid,1,FactoryId);
                    Activate(rows,name+"-create",ref clsid,1,Unknown,IntPtr.Zero);
                }
                finally{rows.Add(name+"-revoke|"+H(CoRevokeClassObject(cookie)));}
            }
            int registered=CoRegisterClassObject(ref clsid,factory,1,1,out cookie);rows.Add("register-lifecycle|"+H(registered));
            if(registered>=0)
            {
                try
                {
                    Get(rows,"get-missing-interface",ref clsid,1,Missing);
                    Get(rows,"get-context-mismatch",ref clsid,4,FactoryId);
                    Activate(rows,"create-aggregation",ref clsid,1,Unknown,new IntPtr(1));
                    Activate(rows,"create-missing-interface",ref clsid,1,Missing,IntPtr.Zero);
                    if(extended)
                    {
                        rows.Add("suspend|"+H(CoSuspendClassObjects()));
                        Get(rows,"get-suspended",ref clsid,1,FactoryId);
                        rows.Add("resume|"+H(CoResumeClassObjects()));
                        Get(rows,"get-resumed",ref clsid,1,FactoryId);
                    }
                }
                finally{rows.Add("revoke|"+H(CoRevokeClassObject(cookie)));}
                rows.Add("revoke-twice|"+H(CoRevokeClassObject(cookie)));
            }
            rows.Add("revoke-zero|"+H(CoRevokeClassObject(0)));
            Get(rows,"get-revoked",ref clsid,1,FactoryId);
            rows.Add("factory-balanced|"+(references==1));
            rows.Add("factory-create-dispatched|"+(creates>0));
        }
        finally
        {
            CoUninitialize();Marshal.FreeHGlobal(factory);Marshal.FreeHGlobal(table);factory=IntPtr.Zero;
        }
        return rows.ToArray();
    }
    private static IntPtr AllocateFactory(out IntPtr table)
    {
        table=Marshal.AllocHGlobal(5*IntPtr.Size);IntPtr value=Marshal.AllocHGlobal(IntPtr.Size);references=1;creates=0;
        Delegate[] methods=new Delegate[]{QueryRoot,AddRoot,ReleaseRoot,CreateRoot,LockRoot};
        for(int i=0;i<methods.Length;i++)Marshal.WriteIntPtr(table,i*IntPtr.Size,Marshal.GetFunctionPointerForDelegate(methods[i]));
        Marshal.WriteIntPtr(value,table);return value;
    }
    public static bool MarshalRoundTrip()
    {
        IntPtr table,value=AllocateFactory(out table);Guid iid=FactoryId;IntPtr queried=IntPtr.Zero;
        try
        {
            if(Marshal.AddRef(value)!=2)return false;
            if(Marshal.QueryInterface(value,ref iid,out queried)!=0||queried!=value)return false;
            if(Marshal.Release(queried)!=2)return false;queried=IntPtr.Zero;
            return Marshal.Release(value)==1;
        }
        finally{if(queried!=IntPtr.Zero)Marshal.Release(queried);Marshal.FreeHGlobal(value);Marshal.FreeHGlobal(table);}
    }
    public static bool DynamicRoundTrip()
    {
        IntPtr table,value=AllocateFactory(out table);IntPtr module=IntPtr.Zero;uint cookie=0;bool initialized=false;
        try
        {
            if(CoInitializeEx(IntPtr.Zero,0)<0)return false;initialized=true;
            module=LoadLibraryW("ole32.dll");if(module==IntPtr.Zero)return false;
            var register=(Register)Marshal.GetDelegateForFunctionPointer(GetProcAddress(module,"CoRegisterClassObject"),typeof(Register));
            var get=(GetClass)Marshal.GetDelegateForFunctionPointer(GetProcAddress(module,"CoGetClassObject"),typeof(GetClass));
            var create=(CreateInstance)Marshal.GetDelegateForFunctionPointer(GetProcAddress(module,"CoCreateInstance"),typeof(CreateInstance));
            var revoke=(Revoke)Marshal.GetDelegateForFunctionPointer(GetProcAddress(module,"CoRevokeClassObject"),typeof(Revoke));
            Guid clsid=Guid.NewGuid(),iid=FactoryId;IntPtr queried;
            if(register(ref clsid,value,1,1,out cookie)!=0||cookie==0)return false;
            if(get(ref clsid,1,IntPtr.Zero,ref iid,out queried)!=0||queried!=value)return false;ReleaseObject(queried);
            iid=Unknown;if(create(ref clsid,IntPtr.Zero,1,ref iid,out queried)!=0||queried!=value)return false;ReleaseObject(queried);
            if(revoke(cookie)!=0)return false;cookie=0;
            return references==1&&creates==1;
        }
        finally
        {
            if(cookie!=0)CoRevokeClassObject(cookie);if(module!=IntPtr.Zero)FreeLibrary(module);
            if(initialized)CoUninitialize();Marshal.FreeHGlobal(value);Marshal.FreeHGlobal(table);
        }
    }
    // The independent Windows oracle is Win32ComOriginal.cpp. A CLR main
    // thread may already belong to an apartment before managed user code runs.
    public static void Main(){foreach(string row in Run())Console.WriteLine(row);}
}
