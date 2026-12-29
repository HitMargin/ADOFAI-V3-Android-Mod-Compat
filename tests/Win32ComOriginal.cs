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
    public static string[] Run()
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
        rows.Add("suspend-uninitialized|"+H(CoSuspendClassObjects()));
        rows.Add("resume-uninitialized|"+H(CoResumeClassObjects()));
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
            foreach(uint context in new uint[]{1,0,4,5})
            foreach(uint flags in new uint[]{0,1,2,4,5})
            {
                string name="register-"+context+"-"+flags;cookie=0;
                int hr=CoRegisterClassObject(ref clsid,factory,context,flags,out cookie);
                rows.Add(name+"|"+H(hr)+"|"+(cookie!=0));
                if(hr<0)continue;
                try
                {
                    Get(rows,name+"-get",ref clsid,1,FactoryId);
                    rows.Add(name+"-resume|"+H(CoResumeClassObjects()));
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
                    rows.Add("suspend|"+H(CoSuspendClassObjects()));
                    Get(rows,"get-suspended",ref clsid,1,FactoryId);
                    rows.Add("resume|"+H(CoResumeClassObjects()));
                    Get(rows,"get-resumed",ref clsid,1,FactoryId);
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
    public static void Main(){foreach(string row in Run())Console.WriteLine(row);}
}
