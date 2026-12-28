param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'This fixture requires the Windows system implementation.' }
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class Win32Reference {
    [StructLayout(LayoutKind.Sequential)] public struct AddressInfo {
        public int Flags, Family, Type, Protocol;
        public UIntPtr AddressLength;
        public IntPtr CanonicalName, Address, Next;
    }
    [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern IntPtr LoadLibraryW(string path);
    [DllImport("kernel32", CharSet = CharSet.Ansi)] static extern IntPtr GetProcAddress(IntPtr module, string symbol);
    [DllImport("kernel32")] static extern bool FreeLibrary(IntPtr module);
    [DllImport("ws2_32.dll")] static extern int WSAStartup(ushort version, IntPtr data);
    [DllImport("ws2_32.dll")] static extern int WSACleanup();
    [DllImport("ws2_32.dll")] static extern void WSASetLastError(int error);
    [DllImport("ws2_32.dll")] static extern int WSAGetLastError();
    [DllImport("ws2_32.dll", CharSet = CharSet.Ansi, ExactSpelling = true)] static extern int getaddrinfo(string node, string service, IntPtr hints, out IntPtr output);
    [DllImport("ws2_32.dll", ExactSpelling = true)] static extern void freeaddrinfo(IntPtr output);
    [DllImport("ws2_32.dll", CharSet = CharSet.Ansi, ExactSpelling = true)] static extern uint inet_addr(string address);
    [DllImport("ws2_32.dll", CharSet = CharSet.Ansi, ExactSpelling = true)] static extern int inet_pton(int family, string address, IntPtr output);
    [DllImport("ws2_32.dll", ExactSpelling = true)] static extern IntPtr inet_ntop(int family, IntPtr address, IntPtr output, UIntPtr size);
    [DllImport("ws2_32.dll", ExactSpelling = true)] static extern int getnameinfo(IntPtr address, int length, IntPtr node, uint nodeSize, IntPtr service, uint serviceSize, int flags);
    [DllImport("ws2_32.dll", ExactSpelling = true)] static extern int gethostname(IntPtr name, int capacity);
    [DllImport("ws2_32.dll", ExactSpelling = true)] static extern int GetHostNameW(IntPtr name, int capacity);
    static Dictionary<string,object> Row(string api) { return new Dictionary<string,object> { {"api", api} }; }
    static void Zero(IntPtr p, int n) { Marshal.Copy(new byte[n], 0, p, n); }
    static Dictionary<string,object> Resolve(string node, string service, int flags, int family, int type, int protocol) {
        var row = Row("getaddrinfo"); row["node"] = node; row["service"] = service;
        row["flags"] = flags; row["family"] = family; row["type"] = type; row["protocol"] = protocol;
        var hints = new AddressInfo { Flags=flags, Family=family, Type=type, Protocol=protocol };
        IntPtr input = Marshal.AllocHGlobal(Marshal.SizeOf<AddressInfo>()), result = IntPtr.Zero;
        try {
            Marshal.StructureToPtr(hints, input, false); WSASetLastError(1234);
            int status = getaddrinfo(node, service, input, out result); int error = WSAGetLastError();
            row["result"] = status; row["lastError"] = error;
            var entries = new List<object>();
            for (IntPtr at = result; at != IntPtr.Zero; ) {
                var item = Marshal.PtrToStructure<AddressInfo>(at);
                var bytes = new byte[checked((int)item.AddressLength.ToUInt64())]; Marshal.Copy(item.Address, bytes, 0, bytes.Length);
                entries.Add(new { flags=item.Flags, family=item.Family, type=item.Type, protocol=item.Protocol,
                    length=item.AddressLength.ToUInt64(), address=Convert.ToHexString(bytes), canonical=item.CanonicalName==IntPtr.Zero?null:Marshal.PtrToStringAnsi(item.CanonicalName) });
                at=item.Next; if (entries.Count>1024) throw new InvalidOperationException("Unexpected address list length.");
            }
            row["entries"] = entries; return row;
        } finally { if (result != IntPtr.Zero) freeaddrinfo(result); Marshal.FreeHGlobal(input); }
    }
    public static object Run() {
        var output = new List<object>(); IntPtr data = Marshal.AllocHGlobal(512);
        int startup = WSAStartup(0x202, data); Marshal.FreeHGlobal(data);
        if (startup != 0) throw new InvalidOperationException("WSAStartup failed " + startup);
        try {
            IntPtr ws2 = LoadLibraryW("ws2_32.dll");
            try { foreach (string name in new[] { "getaddrinfo", "GetAddrInfoA", "GetAddrInfoW", "freeaddrinfo", "FreeAddrInfoA", "FreeAddrInfoW", "getnameinfo", "GetNameInfoA", "GetNameInfoW", "inet_addr", "inet_ntoa", "inet_pton", "InetPtonA", "InetPtonW", "inet_ntop", "InetNtopA", "InetNtopW", "gethostname", "GetHostNameA", "GetHostNameW" }) output.Add(new { api = "export", symbol = name, available = GetProcAddress(ws2, name) != IntPtr.Zero }); }
            finally { FreeLibrary(ws2); }
            foreach (int type in new[] {0, 1, 2, 3, 4, 5, 99}) {
                output.Add(Resolve("127.0.0.1", "80", 4, 2, type, 0));
                output.Add(Resolve("127.0.0.1", "http", 4, 2, type, 0));
                output.Add(Resolve("127.0.0.1", "ntp", 4, 2, type, 0));
            }
            foreach (string service in new[] {"HTTP", "domain", "+80", " 80", "80 ", "-65536", "4294967296"}) output.Add(Resolve("127.0.0.1", service, 0, 2, 0, 0));
            foreach (string node in new[] {"127.1", "010.010.1.1", "0x7f.0.0.1", "[::1]:81"}) output.Add(Resolve(node, null, 2, 0, 1, 0));
            output.Add(Resolve("127.0.0.1", "", 2, 2, 1, 0));
            foreach (int protocol in new[] {0, 6, 17, 1, 999})
                foreach (int type in new[] {0, 1, 2, 3, 5, 99})
                    foreach (bool empty in new[] {false, true}) {
                IntPtr chain=IntPtr.Zero;
                if (!empty && getaddrinfo("127.0.0.1", null, IntPtr.Zero, out chain)!=0) throw new InvalidOperationException("Free probe allocation failed.");
                WSASetLastError(1234); freeaddrinfo(chain);
                output.Add(new {api="freeaddrinfo",empty,lastError=WSAGetLastError()});
            }
            IntPtr hostBuffer=Marshal.AllocHGlobal(512);
            try {
                foreach (bool wide in new[] {false,true}) foreach (int capacity in new[] {0,1,2,256}) {
                    Zero(hostBuffer,512); WSASetLastError(1234);
                    int result=wide?GetHostNameW(hostBuffer,capacity):gethostname(hostBuffer,capacity); int lastError=WSAGetLastError();
                    output.Add(new {api="hostname",wide,capacity,result,lastError,nonempty=result==0 && Marshal.ReadInt16(hostBuffer)!=0});
                }
            } finally {Marshal.FreeHGlobal(hostBuffer);}
            foreach (int flags in new[] {0x802,0x902,0xc00,0xd00,0x806,0x20000800}) output.Add(Resolve("127.0.0.1", "80",flags,23,1,6));
            foreach (string text in new[] {"-4294967296","-4294967295","+4294967296","wsd","sink","null"}) output.Add(Resolve("127.0.0.1", text,0,2,0,0));
            foreach (string service in new string[] {null, "80", "http", "ntp"})
                        output.Add(Resolve("127.0.0.1", service, 4, 2, type, protocol));
            foreach (string node in new[] {"127.0.0.1", "127.1", "127.0.0.1:81", "::1", "[::1]", "[::1]:81", "::1%1", "::ffff:127.0.0.1"})
                foreach (int flags in new[] {0, 2, 4})
                    output.Add(Resolve(node, null, flags, 0, 0, 0));
            foreach (string service in new[] {"0x50", "08", "80\t", "\t80", "-2", "-65537", "4294967295", "4294967297", "18446744073709551616", "echo", "http", "HTTP", "http-alt"})
                output.Add(Resolve("127.0.0.1", service, 0, 2, 0, 0));
            foreach (bool empty in new[] {false, true}) {
                IntPtr chain=IntPtr.Zero;
                if (!empty && getaddrinfo("127.0.0.1", null, IntPtr.Zero, out chain)!=0) throw new InvalidOperationException("Free probe allocation failed.");
                WSASetLastError(1234); freeaddrinfo(chain);
                output.Add(new {api="freeaddrinfo",empty,lastError=WSAGetLastError()});
            }
            IntPtr hostBuffer=Marshal.AllocHGlobal(512);
            try {
                foreach (bool wide in new[] {false,true}) foreach (int capacity in new[] {0,1,2,256}) {
                    Zero(hostBuffer,512); WSASetLastError(1234);
                    int result=wide?GetHostNameW(hostBuffer,capacity):gethostname(hostBuffer,capacity); int lastError=WSAGetLastError();
                    output.Add(new {api="hostname",wide,capacity,result,lastError,nonempty=result==0 && Marshal.ReadInt16(hostBuffer)!=0});
                }
            } finally {Marshal.FreeHGlobal(hostBuffer);}
            foreach (int flags in new[] {0x802,0x902,0xc00,0xd00,0x806,0x20000800}) output.Add(Resolve("127.0.0.1", "80",flags,23,1,6));
            foreach (string text in new[] {"-4294967296","-4294967295","+4294967296","wsd","sink","null"}) output.Add(Resolve("127.0.0.1", text,0,2,0,0));
            foreach (string service in new string[] {null, "", "0", "01", "80", "65535", "65536", "-1", "http", "xyz-invalid-service"})
                output.Add(Resolve("127.0.0.1", service, 12, 2, 1, 6));
            output.Add(Resolve("127.0.0.1", "80", 0, 0, 0, 0));
            output.Add(Resolve("127.0.0.1", "80", 2, 2, 1, 6));
            output.Add(Resolve(null, "80", 1, 0, 0, 0));
            output.Add(Resolve(null, "80", 0, 0, 0, 0));
            output.Add(Resolve(null, null, 0, 0, 0, 0));
            output.Add(Resolve("::1", "80", 12, 23, 1, 6));
            output.Add(Resolve("127.0.0.1", "80", 0x80c, 23, 1, 6));
            output.Add(Resolve("127.0.0.1", "80", 0x20000000, 2, 1, 6));
            output.Add(Resolve("127.0.0.1", "http", 4, 2, 0, 0));
            foreach (string text in new[] {"127", "127.0.0.1:81", "[::1]", "[::1]:81", "::1%1", "fe80::1%1"}) output.Add(Resolve(text, "80", 2, 0, 1, 0));
            foreach (int flags in new[] {0, 2, 4, 8, 0x800, 0x804, 0x808, 0x80c, 0x900, 0x400, 0x10, 0x20000000}) {
                output.Add(Resolve("127.0.0.1", "80", flags, 23, 1, 6));
                output.Add(Resolve("::1", null, flags, 23, 1, 6));
            }
            output.Add(Resolve("127.0.0.1", null, 2, 2, 1, 0));
            output.Add(Resolve("127.0.0.1", "80", 0, 2, 1, 0));
            output.Add(Resolve("127.0.0.1", "80", 0, 2, 0, 6));
            output.Add(Resolve("127.0.0.1", "80", 0, 2, 3, 0));
            output.Add(Resolve("localhost", "80", 2, 0, 0, 0));
            output.Add(Resolve("localhost", "http", 2, 0, 0, 0));
            output.Add(Resolve(null, "80", 2, 0, 0, 0));
            output.Add(Resolve("127.0.0.1", "ntp", 0, 2, 0, 0));
            foreach (string text in new[] {"", "0", "127", "127.1", "127.0.0.1", "010.010.1.1", "0x7f.1", "127.0.0.1 ", " 127.0.0.1", "255.255.255.255", "1.2.3.256", "4294967295", "4294967296"}) {
                WSASetLastError(1234); uint value=inet_addr(text); int error=WSAGetLastError();
                output.Add(new {api="inet_addr", text, result=value, lastError=error});
            }
            IntPtr address=Marshal.AllocHGlobal(28), buffer=Marshal.AllocHGlobal(128);
            try {
                foreach (string text in new[] {"", "127.0.0.1", "01.2.3.4", "1.2.3.4 ", "1.2.3.4abc", "1.2.3.4.5", "1.2.3", "1.2.3.256", "127.1", "0x7f.0.0.1"}) {
                    Zero(address,28); WSASetLastError(1234); int status=inet_pton(2,text,address); int error=WSAGetLastError();
                    var bytes=new byte[4]; Marshal.Copy(address,bytes,0,4);
                    output.Add(new {api="inet_pton",family=2,text,result=status,lastError=error,address=Convert.ToHexString(bytes)});
                }
                Marshal.Copy(new byte[] {127,0,0,1},0,address,4);
                foreach (uint size in new uint[] {0,1,8,9,10,16}) {
                    Zero(buffer,128); WSASetLastError(1234); IntPtr result=inet_ntop(2,address,buffer,new UIntPtr(size)); int error=WSAGetLastError();
                    output.Add(new {api="inet_ntop",family=2,size,result=result==IntPtr.Zero?0:1,lastError=error,text=Marshal.PtrToStringAnsi(buffer)});
                }
                var sockaddr=new byte[16]; sockaddr[0]=2; sockaddr[2]=0; sockaddr[3]=80; sockaddr[4]=127; sockaddr[7]=1; Marshal.Copy(sockaddr,0,address,16);
                foreach (uint size in new uint[] {0,1,8,10,32}) {
                    Zero(buffer,128); WSASetLastError(1234);
                    int status=getnameinfo(address,16,size==0?IntPtr.Zero:buffer,size,IntPtr.Add(buffer,64),32,10); int error=WSAGetLastError();
                    output.Add(new {api="getnameinfo",size,result=status,lastError=error,host=Marshal.PtrToStringAnsi(buffer),service=Marshal.PtrToStringAnsi(IntPtr.Add(buffer,64))});
                }
            } finally { Marshal.FreeHGlobal(address); Marshal.FreeHGlobal(buffer); }
            return new {schema=1,architecture=RuntimeInformation.ProcessArchitecture.ToString(),operatingSystem=RuntimeInformation.OSDescription,addressInfoSize=Marshal.SizeOf<AddressInfo>(),cases=output};
        } finally { WSACleanup(); }
    }
}
'@
[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($Output))) | Out-Null
[Win32Reference]::Run() | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath $Output -Encoding utf8
Write-Host "Saved Windows API reference results to $Output"

$services = @(Get-Content -LiteralPath (Join-Path $env:SystemRoot 'System32/drivers/etc/services') | ForEach-Object {
    $line = ($_ -split '#', 2)[0].Trim()
    if ($line -match '^(\S+)\s+(\d+)/(tcp|udp)(?:\s+(.*))?$') {
        [ordered]@{ name = $Matches[1]; port = [int]$Matches[2]; protocol = $Matches[3]; aliases = @($(if ($Matches.ContainsKey(4) -and $Matches[4]) { $Matches[4] -split '\s+' })) }
    }
})
[IO.File]::WriteAllText((Join-Path (Split-Path -Parent $Output) 'win32-services.json'), (ConvertTo-Json -InputObject $services -Depth 6), [Text.UTF8Encoding]::new($false))
