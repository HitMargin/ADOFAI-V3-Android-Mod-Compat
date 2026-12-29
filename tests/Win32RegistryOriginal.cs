using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

// The Windows job calls the system APIs. Android rewrites a compiled copy.
public static class Win32RegistryOriginal
{
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegCreateKeyExW(IntPtr k,IntPtr n,uint r,IntPtr c,uint o,uint a,IntPtr s,IntPtr h,IntPtr d);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegOpenKeyExW(IntPtr k,IntPtr n,uint o,uint a,IntPtr h);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegCloseKey(IntPtr k);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegFlushKey(IntPtr k);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegSetValueExW(IntPtr k,IntPtr n,uint r,uint t,IntPtr d,uint s);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegSetValueExA(IntPtr k,IntPtr n,uint r,uint t,IntPtr d,uint s);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegQueryValueExW(IntPtr k,IntPtr n,IntPtr r,IntPtr t,IntPtr d,IntPtr s);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegQueryValueExA(IntPtr k,IntPtr n,IntPtr r,IntPtr t,IntPtr d,IntPtr s);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegGetValueA(IntPtr k,IntPtr sub,IntPtr n,uint f,IntPtr t,IntPtr d,IntPtr s);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegGetValueW(IntPtr k,IntPtr sub,IntPtr n,uint f,IntPtr t,IntPtr d,IntPtr s);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegEnumKeyExW(IntPtr k,uint i,IntPtr n,IntPtr l,IntPtr r,IntPtr c,IntPtr cl,IntPtr time);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegEnumValueW(IntPtr k,uint i,IntPtr n,IntPtr l,IntPtr r,IntPtr t,IntPtr d,IntPtr s);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegQueryInfoKeyW(IntPtr k,IntPtr c,IntPtr cl,IntPtr r,IntPtr sub,IntPtr maxSub,IntPtr maxCls,IntPtr vals,IntPtr maxName,IntPtr maxData,IntPtr sec,IntPtr time);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegDeleteValueW(IntPtr k,IntPtr n);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegDeleteKeyW(IntPtr k,IntPtr n);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegDeleteKeyExW(IntPtr k,IntPtr n,uint a,uint r);
    [DllImport("advapi32", ExactSpelling=true)] static extern int RegDeleteTreeW(IntPtr k,IntPtr n);
    [DllImport("kernel32", ExactSpelling=true)] static extern void SetLastError(uint e);
    [DllImport("kernel32", ExactSpelling=true)] static extern uint GetLastError();
    sealed class Arena : IDisposable
    {
        readonly List<IntPtr> all=new List<IntPtr>();
        public IntPtr B(byte[] b) { IntPtr p=Marshal.AllocHGlobal(Math.Max(b.Length,1)+16);all.Add(p);for(int i=0;i<Math.Max(b.Length,1)+16;i++)Marshal.WriteByte(p,i,0x5a);Marshal.Copy(b,0,p,b.Length);return p; }
        public IntPtr W(string s) => s==null?IntPtr.Zero:B(Encoding.Unicode.GetBytes(s+'\0'));
        public IntPtr A(string s) => s==null?IntPtr.Zero:B(Encoding.ASCII.GetBytes(s+'\0'));
        public IntPtr Slot() => B(new byte[16]);
        public void Dispose() { foreach(IntPtr p in all)Marshal.FreeHGlobal(p); }
    }
    static void Fill(IntPtr p,int n) { byte[] b=new byte[n];for(int i=0;i<n;i++)b[i]=0x5a;Marshal.Copy(b,0,p,n); }
    static string Hex(IntPtr p,int n) { byte[] b=new byte[n];Marshal.Copy(p,b,0,n);return BitConverter.ToString(b).Replace("-",""); }
    static string Query(Arena a,IntPtr k,string n,int capacity,bool wide,bool get=false,uint flags=0)
    {
        IntPtr t=a.Slot(),s=a.Slot(),d=a.B(new byte[64]),name=wide?a.W(n):a.A(n);
        Marshal.WriteInt32(t,77);Marshal.WriteInt32(s,capacity);Fill(d,64);SetLastError(4321);
        int code=get?(wide?RegGetValueW(k,IntPtr.Zero,name,flags,t,d,s):RegGetValueA(k,IntPtr.Zero,name,flags,t,d,s)):wide?RegQueryValueExW(k,name,IntPtr.Zero,t,d,s):RegQueryValueExA(k,name,IntPtr.Zero,t,d,s);
        return code+"|"+Marshal.ReadInt32(t)+"|"+Marshal.ReadInt32(s)+"|"+Hex(d,16)+"|"+GetLastError();
    }
    public static string[] Run()
    {
        var rows=new List<string>();IntPtr root=new IntPtr(unchecked((int)0x80000001)),key=IntPtr.Zero;
        string path="Software\\ADOFAI_Win32Reference_"+Guid.NewGuid().ToString("N");
        using(var a=new Arena())
        {
            IntPtr slot=a.Slot(),disp=a.Slot(),pathText=a.W(path);
            int code=RegCreateKeyExW(root,pathText,0,a.W("FixtureClass"),0,0xf003f,IntPtr.Zero,slot,disp);
            rows.Add("create|"+code+"|"+Marshal.ReadInt32(disp));if(code!=0)throw new InvalidOperationException("Registry fixture create failed "+code);
            key=Marshal.ReadIntPtr(slot);
            try
            {
                code=RegCreateKeyExW(root,a.W(path.ToUpperInvariant()),0,a.W("ignored"),0,0xf003f,IntPtr.Zero,slot,disp);
                rows.Add("existing|"+code+"|"+Marshal.ReadInt32(disp));if(code==0)RegCloseKey(Marshal.ReadIntPtr(slot));
                rows.Add("missing-value|"+Query(a,key,"missing",16,true));
                foreach(uint type in new uint[]{0,1,2,3,4,7,11,99})
                {
                    byte[] data=type==1||type==2||type==7?Encoding.Unicode.GetBytes("ab\0"):new byte[]{1,2,3,4,5,6};
                    rows.Add("set-"+type+"|"+RegSetValueExW(key,a.W("value"),0,type,a.B(data),(uint)data.Length));
                    foreach(int cap in new[]{0,1,5,6,7,16})rows.Add("query-"+type+"-"+cap+"|"+Query(a,key,"VALUE",cap,true));
                }
                rows.Add("delete-value|"+RegDeleteValueW(key,a.W("VaLuE")));rows.Add("delete-missing|"+RegDeleteValueW(key,a.W("value")));
                rows.Add("set-default|"+RegSetValueExW(key,IntPtr.Zero,0,1,a.B(Encoding.Unicode.GetBytes("ab")),4));
                foreach(int cap in new[]{0,3,4,5,6,8}) { rows.Add("unterminated-query-"+cap+"|"+Query(a,key,"",cap,true));rows.Add("unterminated-get-"+cap+"|"+Query(a,key,null,cap,true,true,2)); }
                foreach(uint stringType in new uint[]{1,2,7}) foreach(int length in new[]{0,1,2,3,4,5,6,7,8})
                {
                    IntPtr input=a.B(new byte[]{65,0,66,0,0,0,67,0,68,0});
                    rows.Add("lookahead-set-"+stringType+"-"+length+"|"+RegSetValueExW(key,a.W("lookahead"),0,stringType,input,(uint)length));
                    foreach(bool wide in new[]{false,true}) foreach(bool get in new[]{false,true})
                    {
                        IntPtr st=a.Slot(),sz=a.Slot();Marshal.WriteInt32(st,77);Marshal.WriteInt32(sz,0);SetLastError(4321);
                        IntPtr nm=wide?a.W("lookahead"):a.A("lookahead");
                        int query=get?(wide?RegGetValueW(key,IntPtr.Zero,nm,0xffff,st,IntPtr.Zero,sz):RegGetValueA(key,IntPtr.Zero,nm,0xffff,st,IntPtr.Zero,sz)):
                            wide?RegQueryValueExW(key,nm,IntPtr.Zero,st,IntPtr.Zero,sz):RegQueryValueExA(key,nm,IntPtr.Zero,st,IntPtr.Zero,sz);
                        rows.Add("lookahead-size-"+stringType+"-"+length+"-"+wide+"-"+get+"|"+query+"|"+Marshal.ReadInt32(st)+"|"+Marshal.ReadInt32(sz)+"|"+GetLastError());
                    }
                    foreach(int capacity in new[]{0,1,2,3,4,5,6,8,10,16})
                    {
                        rows.Add("lookahead-query-"+stringType+"-"+length+"-"+capacity+"|"+Query(a,key,"lookahead",capacity,true));
                        rows.Add("lookahead-ansi-"+stringType+"-"+length+"-"+capacity+"|"+Query(a,key,"lookahead",capacity,false));
                        rows.Add("lookahead-get-"+stringType+"-"+length+"-"+capacity+"|"+Query(a,key,"lookahead",capacity,true,true,0xffff));
                        rows.Add("lookahead-get-ansi-"+stringType+"-"+length+"-"+capacity+"|"+Query(a,key,"lookahead",capacity,false,true,0xffff));
                        if(stringType==2) rows.Add("lookahead-noexpand-"+length+"-"+capacity+"|"+Query(a,key,"lookahead",capacity,true,true,0x1000ffff));
                    }
                }
                RegDeleteValueW(key,a.W("lookahead"));
                rows.Add("set-ansi|"+RegSetValueExA(key,a.A("ansi"),0,1,a.A("abc"),4));
                rows.Add("ansi-wide-query|"+Query(a,key,"ansi",16,true));rows.Add("ansi-query|"+Query(a,key,"ansi",16,false));
                rows.Add("set-reserved|"+RegSetValueExW(key,a.W("reserved"),1,3,a.B(new byte[]{7}),1));
                rows.Add("filter-type|"+Query(a,key,"ansi",16,true,true,0x10));rows.Add("filter-zero|"+Query(a,key,"ansi",16,true,true,0x20000010));
                rows.Add("missing-zero|"+Query(a,key,"absent",16,true,true,0x2000ffff));
                rows.Add("set-unicode|"+RegSetValueExW(key,a.W("\u8bbe\u7f6e"),0,11,a.B(new byte[]{8,7,6,5,4,3,2,1}),8));
                rows.Add("query-unicode|"+Query(a,key,"\u8bbe\u7f6e",16,true));
                foreach(uint access in new uint[]{0,1,2,0x20019,0x20219,0x20119})
                {
                    int open=RegOpenKeyExW(key,a.W(""),0,access,slot);rows.Add("open-access-"+access+"|"+open);
                    if(open==0) { IntPtr h=Marshal.ReadIntPtr(slot);rows.Add("rights-query-"+access+"|"+Query(a,h,"ansi",16,true));rows.Add("rights-set-"+access+"|"+RegSetValueExW(h,a.W("rights"),0,4,a.B(new byte[4]),4));RegCloseKey(h); }
                }
                rows.Add("open-missing|"+RegOpenKeyExW(key,a.W("missing"),0,0x20019,slot));
                rows.Add("create-child|"+RegCreateKeyExW(key,a.W("Child"),0,a.W("ChildClass"),0,0xf003f,IntPtr.Zero,slot,disp));IntPtr child=Marshal.ReadIntPtr(slot);
                IntPtr n=a.B(new byte[128]),c=a.B(new byte[128]),l=a.Slot(),cl=a.Slot();
                foreach(int cap in new[]{0,4,5,6,64})
                {
                    Fill(n,128);Fill(c,128);Marshal.WriteInt32(l,cap);Marshal.WriteInt32(cl,64);
                    int result=RegEnumKeyExW(key,0,n,l,IntPtr.Zero,c,cl,IntPtr.Zero);
                    rows.Add("enum-key-"+cap+"|"+result+"|"+Marshal.ReadInt32(l)+"|"+Marshal.ReadInt32(cl)+"|"+Hex(n,16)+"|"+Hex(c,24));
                }
                Marshal.WriteInt32(l,64);rows.Add("enum-end|"+RegEnumKeyExW(key,1,n,l,IntPtr.Zero,IntPtr.Zero,IntPtr.Zero,IntPtr.Zero));
                IntPtr sub=a.Slot(),ms=a.Slot(),mc=a.Slot(),v=a.Slot(),mn=a.Slot(),md=a.Slot();Marshal.WriteInt32(cl,64);
                int info=RegQueryInfoKeyW(key,c,cl,IntPtr.Zero,sub,ms,mc,v,mn,md,IntPtr.Zero,IntPtr.Zero);
                rows.Add("info|"+info+"|"+Marshal.PtrToStringUni(c)+"|"+Marshal.ReadInt32(cl)+"|"+Marshal.ReadInt32(sub)+"|"+Marshal.ReadInt32(ms)+"|"+Marshal.ReadInt32(mc)+"|"+Marshal.ReadInt32(v)+"|"+Marshal.ReadInt32(mn)+"|"+Marshal.ReadInt32(md));
                rows.Add("delete-parent-nonempty|"+RegDeleteKeyW(root,pathText));rows.Add("delete-child|"+RegDeleteKeyW(key,a.W("child")));
                rows.Add("deleted-query|"+Query(a,child,null,16,true));rows.Add("deleted-close|"+RegCloseKey(child));rows.Add("flush|"+RegFlushKey(key));
                rows.Add("enum-value-setup|"+RegCreateKeyExW(key,a.W("Values"),0,IntPtr.Zero,0,0xf003f,IntPtr.Zero,slot,disp));child=Marshal.ReadIntPtr(slot);
                try
                {
                    RegSetValueExW(child,a.W("named"),0,3,a.B(new byte[]{1,2,3,4}),4);
                    foreach(int cap in new[]{0,4,5,6,64})
                    {
                        IntPtr t=a.Slot(),d=a.B(new byte[32]),s=a.Slot();Marshal.WriteInt32(s,32);Marshal.WriteInt32(l,cap);Fill(n,128);Fill(d,32);
                        int result=RegEnumValueW(child,0,n,l,IntPtr.Zero,t,d,s);
                        rows.Add("enum-value-"+cap+"|"+result+"|"+Marshal.ReadInt32(l)+"|"+Marshal.ReadInt32(t)+"|"+Marshal.ReadInt32(s)+"|"+Hex(n,16)+"|"+Hex(d,8));
                    }
                }
                finally{RegCloseKey(child);}
                rows.Add("delete-tree-contents|"+RegDeleteTreeW(key,IntPtr.Zero));rows.Add("after-tree-value|"+Query(a,key,"ansi",16,true));
                rows.Add("delete-key-reserved|"+RegDeleteKeyExW(root,pathText,0,1));rows.Add("close-null|"+RegCloseKey(IntPtr.Zero));rows.Add("close-invalid|"+RegCloseKey(new IntPtr(123)));rows.Add("close-root|"+RegCloseKey(root));
            }
            finally { if(key!=IntPtr.Zero)RegCloseKey(key);RegDeleteTreeW(root,pathText);RegDeleteKeyW(root,pathText); }
        }
        rows.AddRange(RunTyped()); rows.AddRange(RunMetadata()); rows.AddRange(RunExpansion()); rows.AddRange(RunEnvironment());
        rows.Add("scalar-abi-static|"+Win32OriginalCaller.ScalarAbiRoundTrip(false));
        rows.Add("scalar-abi-dynamic|"+Win32OriginalCaller.ScalarAbiRoundTrip(true));
        rows.AddRange(Win32OriginalCaller.DynamicBufferErrors());
        rows.Add("dynamic-buffer|"+Win32OriginalCaller.DynamicBufferRoundTrip(false));
        rows.Add("dynamic-registry|"+Win32OriginalCaller.DynamicRegistryRoundTrip("Software\\ADOFAI_DelegateReference_"+Guid.NewGuid().ToString("N")));
        string scalarPath=System.IO.Path.GetTempFileName();
        try{rows.Add("projected-scalar|"+Win32OriginalCaller.ProjectedScalarRoundTrip(scalarPath,false));}finally{System.IO.File.Delete(scalarPath);}
        rows.Add("dynamic-sockets|"+Win32OriginalCaller.DynamicSocketRoundTrip(false));
        rows.Add("dynamic-names|"+Win32OriginalCaller.DynamicNameRoundTrip(false));
        return rows.ToArray();
    }

 private static readonly IntPtr Hcu = new IntPtr(unchecked((int)0x80000001));
 [StructLayout(LayoutKind.Sequential)] private struct Timestamp { internal uint Low, High; }
 [DllImport("advapi32", EntryPoint="RegCreateKeyEx", CharSet=CharSet.Unicode)] private static extern uint TypedCreate(IntPtr key, string name, int reserved, string cls, uint options, uint access, IntPtr security, out IntPtr result, out uint disposition);
 [DllImport("advapi32", EntryPoint="RegOpenKeyEx", CharSet=CharSet.Unicode)] private static extern uint TypedOpen(IntPtr key, string name, int options, uint access, out IntPtr result);
 [DllImport("advapi32", EntryPoint="RegSetValueEx", CharSet=CharSet.Unicode)] private static extern uint TypedSet(IntPtr key, string name, int reserved, uint type, byte[] data, uint size);
 [DllImport("advapi32", EntryPoint="RegSetValueEx", CharSet=CharSet.Unicode)] private static extern uint TypedSetText(IntPtr key, string name, int reserved, uint type, string data, uint size);
 [DllImport("advapi32", EntryPoint="RegQueryValueEx", CharSet=CharSet.Unicode)] private static extern uint TypedQuery(IntPtr key, string name, IntPtr reserved, out uint type, byte[] data, ref uint size);
 [DllImport("advapi32", EntryPoint="RegGetValue", CharSet=CharSet.Unicode)] private static extern uint TypedGet(IntPtr key, string subkey, string name, uint flags, out uint type, ref uint data, ref uint size);
 [DllImport("advapi32", EntryPoint="RegEnumKeyEx", CharSet=CharSet.Unicode)] private static extern uint TypedEnumKey(IntPtr key, uint index, StringBuilder name, ref uint count, IntPtr reserved, StringBuilder cls, ref uint clsCount, out Timestamp time);
 [DllImport("advapi32", EntryPoint="RegEnumValue", CharSet=CharSet.Unicode)] private static extern uint TypedEnumValue(IntPtr key, uint index, StringBuilder name, ref uint count, IntPtr reserved, out uint type, byte[] data, ref uint size);
 private static string[] RunTyped()
 {
  var rows=new List<string>(); string path="Software\\ADOFAIRegistryTyped_"+Guid.NewGuid().ToString("N"); IntPtr key=IntPtr.Zero, child=IntPtr.Zero;
  uint disposition=0; rows.Add("typed-create|"+TypedCreate(Hcu,path,0,"typed-class",0,0xf003f,IntPtr.Zero,out key,out disposition)+"|"+disposition);
  try
  {
   rows.Add("typed-set|"+TypedSet(key,"bytes",0,3,new byte[]{1,2,3,4},4));
   byte[] buffer=new byte[16]; for(int i=0;i<buffer.Length;i++)buffer[i]=0x5a;
   uint size=4,type=0;uint status=TypedQuery(key,"bytes",IntPtr.Zero,out type,buffer,ref size);
   rows.Add("typed-query|"+status+"|"+type+"|"+size+"|"+BitConverter.ToString(buffer).Replace("-",""));
   size=4;uint data=0;status=TypedGet(key,null,"bytes",0x18,out type,ref data,ref size);
   rows.Add("typed-get|"+status+"|"+type+"|"+size+"|"+data);
   rows.Add("typed-text-set|"+TypedSetText(key,"text",0,1,"Unicode-中文",22));
   size=16;status=TypedQuery(key,"text",IntPtr.Zero,out type,buffer,ref size);
   rows.Add("typed-text-short|"+status+"|"+type+"|"+size+"|"+BitConverter.ToString(buffer).Replace("-",""));
   rows.Add("typed-child|"+TypedCreate(key,"Child",0,"ChildClass",0,0xf003f,IntPtr.Zero,out child,out disposition));
   var name=new StringBuilder(64);var cls=new StringBuilder(64);uint count=64,classCount=64;Timestamp time;
   status=TypedEnumKey(key,0,name,ref count,IntPtr.Zero,cls,ref classCount,out time);
   rows.Add("typed-enum-key|"+status+"|"+name+"|"+count+"|"+cls+"|"+classCount+"|"+(time.Low!=0||time.High!=0));
   count=64;size=16;status=TypedEnumValue(key,0,name,ref count,IntPtr.Zero,out type,buffer,ref size);
   rows.Add("typed-enum-value|"+status+"|"+name+"|"+count+"|"+type+"|"+size+"|"+BitConverter.ToString(buffer).Replace("-",""));
   IntPtr read;rows.Add("typed-open-read|"+TypedOpen(Hcu,path,0,1,out read));
   try { rows.Add("typed-readonly-set|"+TypedSet(read,"bytes",0,3,new byte[]{1},1)); }finally { RegCloseKey(read); }
  }
  finally { if(child!=IntPtr.Zero)RegCloseKey(child);if(key!=IntPtr.Zero){RegDeleteTreeW(key,IntPtr.Zero);RegCloseKey(key);}using(var a=new Arena())RegDeleteKeyExW(Hcu,a.W(path),0,0); }
  return rows.ToArray();
 }

 static string Metadata(Arena a,IntPtr key)
 {
  IntPtr sub=a.Slot(),ms=a.Slot(),mc=a.Slot(),v=a.Slot(),mn=a.Slot(),md=a.Slot();
  int code=RegQueryInfoKeyW(key,IntPtr.Zero,IntPtr.Zero,IntPtr.Zero,sub,ms,mc,v,mn,md,IntPtr.Zero,IntPtr.Zero);
  return code+"|"+Marshal.ReadInt32(sub)+"|"+Marshal.ReadInt32(ms)+"|"+Marshal.ReadInt32(mc)+"|"+Marshal.ReadInt32(v)+"|"+Marshal.ReadInt32(mn)+"|"+Marshal.ReadInt32(md);
 }
 static string[] RunMetadata()
 {
  var rows=new List<string>();using(var a=new Arena())
  {
   string path="Software\\ADOFAIRegistryMetadata_"+Guid.NewGuid().ToString("N");IntPtr slot=a.Slot(),disp=a.Slot();
   int code=RegCreateKeyExW(Hcu,a.W(path),0,IntPtr.Zero,0,0xf003f,IntPtr.Zero,slot,disp);if(code!=0)throw new Exception("metadata create");
   IntPtr key=Marshal.ReadIntPtr(slot);
   try
   {
    rows.Add("metadata-empty|"+Metadata(a,key));
    RegSetValueExW(key,a.W("long-value-name"),0,3,a.B(new byte[128]),128);rows.Add("metadata-large-value|"+Metadata(a,key));
    RegSetValueExW(key,a.W("long-value-name"),0,3,a.B(new byte[4]),4);rows.Add("metadata-shrink-value|"+Metadata(a,key));
    RegDeleteValueW(key,a.W("long-value-name"));rows.Add("metadata-delete-value|"+Metadata(a,key));
    RegCreateKeyExW(key,a.W("LongChildName"),0,a.W("LongClassName"),0,0xf003f,IntPtr.Zero,slot,disp);RegCloseKey(Marshal.ReadIntPtr(slot));
    rows.Add("metadata-large-child|"+Metadata(a,key));RegDeleteKeyW(key,a.W("LongChildName"));rows.Add("metadata-delete-child|"+Metadata(a,key));
    RegCloseKey(key);key=IntPtr.Zero;RegOpenKeyExW(Hcu,a.W(path),0,0xf003f,slot);key=Marshal.ReadIntPtr(slot);rows.Add("metadata-reopen|"+Metadata(a,key));
    RegSetValueExW(key,a.W("x"),0,3,a.B(new byte[1]),1);RegDeleteTreeW(key,IntPtr.Zero);rows.Add("metadata-clear-tree|"+Metadata(a,key));
   }
   finally{if(key!=IntPtr.Zero)RegCloseKey(key);RegDeleteTreeW(Hcu,a.W(path));RegDeleteKeyW(Hcu,a.W(path));}
  }return rows.ToArray();
 }

 [DllImport("kernel32", ExactSpelling=true)] static extern uint ExpandEnvironmentStringsW(IntPtr source,IntPtr output,uint capacity);
 [DllImport("kernel32", ExactSpelling=true)] static extern uint ExpandEnvironmentStringsA(IntPtr source,IntPtr output,uint capacity);
 static string[] RunExpansion()
 {
  var rows=new List<string>();const string variable="ADOFAI_REFERENCE_ENV",absent="ADOFAI_MISSING_REFERENCE_ENV";
  string previous=Environment.GetEnvironmentVariable(variable),previousMissing=Environment.GetEnvironmentVariable(absent);
  Environment.SetEnvironmentVariable(variable,"XY");Environment.SetEnvironmentVariable(absent,null);
  try
  {
   using(var a=new Arena()) foreach(bool wide in new[]{false,true}) foreach(string text in new[]{"","A","AB","%ADOFAI_REFERENCE_ENV%","left-%adofai_reference_env%-right","%ADOFAI_MISSING_REFERENCE_ENV%","%%","%ADOFAI_REFERENCE_ENV%%ADOFAI_REFERENCE_ENV%","A%ADOFAI_REFERENCE_ENV%B","ABCDE%ADOFAI_REFERENCE_ENV%Z","%ADOFAI_REFERENCE_ENV%-%ADOFAI_REFERENCE_ENV%-end"})
   foreach(uint capacity in new uint[]{0,1,2,3,4,5,6,7,8,9,10,12,13,14,15,16,32,64})
   {
    IntPtr output=a.B(new byte[256]);Fill(output,256);IntPtr input=wide?a.W(text):a.A(text);SetLastError(4321);
    uint result=wide?ExpandEnvironmentStringsW(input,output,capacity):ExpandEnvironmentStringsA(input,output,capacity);
    rows.Add("environment-expand-"+wide+"-"+text+"-"+capacity+"|"+result+"|"+Hex(output,16)+"|"+GetLastError());
   }
  }
  finally{Environment.SetEnvironmentVariable(variable,previous);Environment.SetEnvironmentVariable(absent,previousMissing);}
  return rows.ToArray();
 }
 [DllImport("kernel32", ExactSpelling=true)] static extern int SetEnvironmentVariableW(IntPtr name,IntPtr value);
 [DllImport("kernel32", ExactSpelling=true)] static extern int SetEnvironmentVariableA(IntPtr name,IntPtr value);
 [DllImport("kernel32", ExactSpelling=true)] static extern uint GetEnvironmentVariableW(IntPtr name,IntPtr output,uint capacity);
 [DllImport("kernel32", ExactSpelling=true)] static extern uint GetEnvironmentVariableA(IntPtr name,IntPtr output,uint capacity);
 [DllImport("kernel32", ExactSpelling=true)] static extern IntPtr GetEnvironmentStrings();
 [DllImport("kernel32", ExactSpelling=true)] static extern IntPtr GetEnvironmentStringsW();
 [DllImport("kernel32", ExactSpelling=true)] static extern int FreeEnvironmentStringsA(IntPtr block);
 [DllImport("kernel32", ExactSpelling=true)] static extern int FreeEnvironmentStringsW(IntPtr block);
 static string[] RunEnvironment()
 {
  var rows=new List<string>(); const string name="ADOFAI_REFERENCE_PROCESS_ENV";
  string previous=Environment.GetEnvironmentVariable(name);
  try
  {
   using(var a=new Arena())
   {
    foreach(bool wide in new[]{false,true}) foreach(string value in new[]{(string)null,"","ABC","X Y=Z"})
    {
     IntPtr n=wide?a.W(name):a.A(name),v=wide?a.W(value):a.A(value);
     SetLastError(4321);int code=wide?SetEnvironmentVariableW(n,v):SetEnvironmentVariableA(n,v);
     rows.Add("environment-set-"+wide+"-"+(value??"[null]")+"|"+code+"|"+GetLastError());
     foreach(string query in new[]{name,name.ToLowerInvariant(),"","ADOFAI_REFERENCE_PROCESS_ENV_ABSENT","BAD=NAME"})
     foreach(uint capacity in new uint[]{0,1,2,3,4,5,6,8,16})
     {
      IntPtr output=a.B(new byte[128]);Fill(output,128);SetLastError(4321);
      uint result=wide?GetEnvironmentVariableW(a.W(query),output,capacity):GetEnvironmentVariableA(a.A(query),output,capacity);
      rows.Add("environment-get-"+wide+"-"+(value??"[null]")+"-"+query+"-"+capacity+"|"+result+"|"+Hex(output,16)+"|"+GetLastError());
     }
     SetLastError(4321);IntPtr block=wide?GetEnvironmentStringsW():GetEnvironmentStrings();
     uint blockError=GetLastError();string entry="[absent]";
     if(block==IntPtr.Zero)throw new Exception("environment block allocation failed");
     for(int offset=0,scanned=0;scanned<1048576;scanned++)
     {
      string item=wide?Marshal.PtrToStringUni(IntPtr.Add(block,offset)):Marshal.PtrToStringAnsi(IntPtr.Add(block,offset));
      if(item.Length==0)break;
      if(item.StartsWith(name+"=",StringComparison.OrdinalIgnoreCase))entry=item;
      offset+=wide?(item.Length+1)*2:Encoding.Default.GetByteCount(item)+1;
     }
     rows.Add("environment-block-"+wide+"-"+(value??"[null]")+"|"+entry+"|"+blockError);
     SetLastError(4321);code=wide?FreeEnvironmentStringsW(block):FreeEnvironmentStringsA(block);
     rows.Add("environment-free-"+wide+"-"+(value??"[null]")+"|"+code+"|"+GetLastError());
    }
    foreach(bool wide in new[]{false,true}) foreach(string invalid in new[]{"","BAD=NAME","=Z:"})
    {
     SetLastError(4321);int code=wide?SetEnvironmentVariableW(a.W(invalid),a.W("X")):SetEnvironmentVariableA(a.A(invalid),a.A("X"));
     rows.Add("environment-set-invalid-"+wide+"-"+invalid+"|"+code+"|"+GetLastError());
     if(code!=0){if(wide)SetEnvironmentVariableW(a.W(invalid),IntPtr.Zero);else SetEnvironmentVariableA(a.A(invalid),IntPtr.Zero);}
    }
    foreach(uint capacity in new uint[]{0}) foreach(bool wide in new[]{false,true})
    {
     SetLastError(4321);uint result=wide?GetEnvironmentVariableW(a.W(name),IntPtr.Zero,capacity):GetEnvironmentVariableA(a.A(name),IntPtr.Zero,capacity);
     rows.Add("environment-null-output-"+wide+"-"+capacity+"|"+result+"|"+GetLastError());
    }
   }
  }
  finally{Environment.SetEnvironmentVariable(name,previous);}
  return rows.ToArray();
 }
}
