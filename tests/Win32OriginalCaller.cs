using System;
using System.Runtime.InteropServices;

public static class Win32OriginalCaller
{
    [DllImport("KERNELBASE.dll", SetLastError = true)] private static extern void SetLastError(uint value);
    [DllImport("kernel32", SetLastError = true)] private static extern uint GetLastError();
    [DllImport("api-ms-win-core-profile-l1-1-0.dll")] private static extern bool QueryPerformanceFrequency(out long frequency);
    [DllImport("kernel32", EntryPoint = "LoadLibraryW", CharSet = CharSet.Unicode)] private static extern IntPtr LoadLibrary(string path);
    [DllImport("kernel32")] private static extern IntPtr GetProcAddress(IntPtr library, string symbol);
    [DllImport("kernel32")] private static extern bool FreeLibrary(IntPtr library);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate bool Frequency(out long value);
    public static bool StaticFrequency(out long frequency) => QueryPerformanceFrequency(out frequency);
    [StructLayout(LayoutKind.Sequential)] private struct FileIdentity { public ulong Device, Inode, High; }
    [DllImport("kernel32.dll", EntryPoint = "CreateFileW", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern Microsoft.Win32.SafeHandles.SafeFileHandle OpenFile(string path, uint access, uint share, IntPtr security, uint creation, uint flags, IntPtr template);
    [DllImport("kernel32.dll", EntryPoint = "GetFileInformationByHandleEx", SetLastError = true)]
    private static extern bool FileInfo(Microsoft.Win32.SafeHandles.SafeFileHandle file, int kind, out FileIdentity identity, uint size);
    public static ulong[] IdentityForPath(string path)
    {
        using (var file = OpenFile(path, 0, 7, IntPtr.Zero, 3, 0x02000000, IntPtr.Zero))
        {
            if (file.IsInvalid || !FileInfo(file, 18, out FileIdentity info, 24))
                throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
            return new[] { info.Device, info.Inode, info.High };
        }
    }

    public static uint ErrorRoundTrip(uint value) { SetLastError(value); return GetLastError(); }
    public static long DynamicFrequency(bool generic)
    {
        IntPtr library = LoadLibrary("kernel32.dll");
        if (library == IntPtr.Zero) throw new InvalidOperationException("LoadLibrary failed");
        try
        {
            IntPtr address = GetProcAddress(library, "QueryPerformanceFrequency");
            Frequency callback = generic ? Marshal.GetDelegateForFunctionPointer<Frequency>(address) :
                (Frequency)Marshal.GetDelegateForFunctionPointer(address, typeof(Frequency));
            if (!callback(out long frequency)) throw new InvalidOperationException("QPF failed");
            return frequency;
        }
        finally { if (!FreeLibrary(library)) throw new InvalidOperationException("FreeLibrary failed"); }
    }
    [DllImport("kernel32", EntryPoint = "CreateEventW", CharSet = CharSet.Unicode)]
    private static extern IntPtr CreateEventScalar(IntPtr security, int manual, int initial, string name);
    [DllImport("kernel32", EntryPoint = "WaitForSingleObject")] private static extern int WaitScalar(IntPtr handle, int timeout);
    [DllImport("kernel32", EntryPoint = "ResetEvent")] private static extern int ResetScalar(IntPtr handle);
    [DllImport("kernel32", EntryPoint = "CloseHandle")] private static extern int CloseScalar(IntPtr handle);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    private delegate IntPtr CreateEventInteger(IntPtr security, int manual, int initial, string name);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int WaitInteger(IntPtr handle, int timeout);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int HandleInteger(IntPtr handle);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate int FrequencyInteger(out long value);
    public static bool ScalarAbiRoundTrip(bool dynamic)
    {
        IntPtr library = LoadLibrary("kernel32.dll");
        if (library == IntPtr.Zero) return false;
        IntPtr handle = IntPtr.Zero;
        try
        {
            if (!dynamic)
            {
                handle = CreateEventScalar(IntPtr.Zero, -3, -2, null);
                return handle != IntPtr.Zero && WaitScalar(handle, 0) == 0 && WaitScalar(handle, 0) == 0 &&
                    ResetScalar(handle) == 1 && WaitScalar(handle, 0) == 258;
            }
            var create = Marshal.GetDelegateForFunctionPointer<CreateEventInteger>(GetProcAddress(library, "CreateEventW"));
            var wait = Marshal.GetDelegateForFunctionPointer<WaitInteger>(GetProcAddress(library, "WaitForSingleObject"));
            var reset = Marshal.GetDelegateForFunctionPointer<HandleInteger>(GetProcAddress(library, "ResetEvent"));
            var frequency = Marshal.GetDelegateForFunctionPointer<FrequencyInteger>(GetProcAddress(library, "QueryPerformanceFrequency"));
            handle = create(IntPtr.Zero, -3, -2, null);
            return handle != IntPtr.Zero && wait(handle, 0) == 0 && wait(handle, 0) == 0 &&
                reset(handle) == 1 && wait(handle, 0) == 258 && frequency(out long hz) == 1 && hz > 0;
        }
        finally
        {
            if (handle != IntPtr.Zero && CloseScalar(handle) != 1) throw new InvalidOperationException("Scalar handle release failed");
            if (!FreeLibrary(library)) throw new InvalidOperationException("Scalar library release failed");
        }
    }
    [DllImport("oleaut32.dll", CharSet = CharSet.Unicode)] private static extern IntPtr SysAllocStringLen(string text, uint length);
    [DllImport("oleaut32.dll")] private static extern uint SysStringLen(IntPtr text);
    [DllImport("oleaut32.dll")] private static extern void SysFreeString(IntPtr text);
    [DllImport("combase.dll")] private static extern IntPtr CoTaskMemAlloc(UIntPtr size);
    [DllImport("api-ms-win-core-com-l1-1-0.dll")] private static extern void CoTaskMemFree(IntPtr address);
    [DllImport("ole32.dll")] private static extern int CoCreateGuid(out Guid value);
    [DllImport("ole32.dll", CharSet = CharSet.Unicode)] private static extern int StringFromGUID2(ref Guid value, System.Text.StringBuilder output, int capacity);
    public static bool OleRoundTrip()
    {
        IntPtr text = SysAllocStringLen("A\0中", 3), task = CoTaskMemAlloc(new UIntPtr(16u));
        try
        {
            if (text == IntPtr.Zero || SysStringLen(text) != 3 || Marshal.PtrToStringUni(text, 3) != "A\0中" || task == IntPtr.Zero) return false;
            Marshal.WriteInt32(task, 0x12345678);
            var output = new System.Text.StringBuilder(39);
            return Marshal.ReadInt32(task) == 0x12345678 && CoCreateGuid(out Guid guid) == 0 &&
                StringFromGUID2(ref guid, output, 39) == 39 && Guid.Parse(output.ToString()) == guid;
        }
        finally { SysFreeString(text); CoTaskMemFree(task); }
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct VirtualInfo
    {
        public IntPtr Address, Allocation;
        public uint AllocationProtect;
        public ushort Partition;
        public UIntPtr Size;
        public uint State, Protect, Type;
    }
    [StructLayout(LayoutKind.Sequential)] public struct TinyBuffer { public ulong Value; }
    [DllImport("kernel32.dll", SetLastError = true)] private static extern IntPtr VirtualAlloc(IntPtr address, UIntPtr size, uint allocation, uint protect);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern bool VirtualFree(IntPtr address, UIntPtr size, uint operation);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern bool VirtualProtect(IntPtr address, UIntPtr size, uint protection, out uint previous);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern UIntPtr VirtualQuery(IntPtr address, out VirtualInfo info, UIntPtr length);
    [DllImport("kernel32.dll", SetLastError = true, EntryPoint = "VirtualQuery")] private static extern UIntPtr VirtualQueryTiny(IntPtr address, ref TinyBuffer info, UIntPtr length);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern UIntPtr VirtualQueryEx(IntPtr process, IntPtr address, out VirtualInfo info, UIntPtr length);
    [DllImport("kernel32.dll", SetLastError = true, EntryPoint = "GetFileInformationByHandleEx")] private static extern bool FileInformationTiny(IntPtr handle, int kind, ref TinyBuffer output, uint size);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern bool ReadProcessMemory(IntPtr process, IntPtr address, IntPtr buffer, UIntPtr size, out UIntPtr count);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern bool WriteProcessMemory(IntPtr process, IntPtr address, IntPtr buffer, UIntPtr size, out UIntPtr count);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern bool FlushInstructionCache(IntPtr process, IntPtr address, UIntPtr size);
    public static bool VirtualRoundTrip(UIntPtr page)
    {
        IntPtr address = VirtualAlloc(IntPtr.Zero, page, 0x3000, 4);
        if (address == IntPtr.Zero) return false;
        try
        {
            Marshal.WriteInt32(address, 125);
            if (VirtualQuery(address, out VirtualInfo info, new UIntPtr(4096u)).ToUInt64() != 48 || info.Size != page || info.Allocation != address || info.State != 0x1000 || info.Protect != 4) return false;
            if (VirtualQueryEx(new IntPtr(-1), address, out info, new UIntPtr(4096u)).ToUInt64() != 48 || info.Type != 0x20000) return false;
            var tiny = new TinyBuffer { Value = 0x1122334455667788 };
            if (VirtualQueryTiny(address, ref tiny, new UIntPtr(4096u)) != UIntPtr.Zero || tiny.Value != 0x1122334455667788 || Marshal.GetLastWin32Error() != 24) return false;
            if (FileInformationTiny(IntPtr.Zero, 18, ref tiny, 24) || tiny.Value != 0x1122334455667788 || Marshal.GetLastWin32Error() != 24) return false;
            IntPtr buffer = Marshal.AllocHGlobal(8);
            try
            {
                var self = new IntPtr(-1); var amount = new UIntPtr(4u);
                if (!ReadProcessMemory(self, address, buffer, amount, out UIntPtr count) || count != amount || Marshal.ReadInt32(buffer) != 125) return false;
                Marshal.WriteInt32(buffer, 126);
                if (!WriteProcessMemory(self, address, buffer, amount, out count) || count != amount || Marshal.ReadInt32(address) != 126) return false;
                if (ReadProcessMemory(self, new IntPtr(1), buffer, amount, out count) || count != UIntPtr.Zero || Marshal.GetLastWin32Error() != 299) return false;
                if (!FlushInstructionCache(self, address, page)) return false;
                return VirtualProtect(address, page, 2, out uint previous) && previous == 4 && Marshal.ReadInt32(address) == 126;
            }
            finally { Marshal.FreeHGlobal(buffer); }
        }
        finally { if (!VirtualFree(address, UIntPtr.Zero, 0x8000)) throw new InvalidOperationException("VirtualFree failed"); }
    }

    [StructLayout(LayoutKind.Sequential, Size = 408)] private struct SocketData { public ushort Version, HighVersion; }
    [StructLayout(LayoutKind.Sequential)] private struct ShortSocketData { public uint Value; }
    [DllImport("ws2_32.dll")] private static extern int WSAStartup(ushort version, out SocketData data);
    [DllImport("WSOCK32.dll", EntryPoint = "WSAStartup")] private static extern int WSAStartupShort(ushort version, ref ShortSocketData data);
    [DllImport("ws2_32.dll")] private static extern int WSACleanup();
    [DllImport("ws2_32.dll")] private static extern IntPtr socket(int family, int type, int protocol);
    [DllImport("ws2_32.dll")] private static extern int closesocket(IntPtr handle);
    [DllImport("ws2_32.dll")] private static extern ushort htons(ushort value);
    [DllImport("ws2_32.dll")] private static extern int WSAGetLastError();
    [StructLayout(LayoutKind.Sequential)] private struct SocketAddress { public ushort Family, Port; public uint Ip, Zero1, Zero2; }
    [DllImport("ws2_32.dll")] private static extern int bind(IntPtr socket, ref SocketAddress address, int length);
    [DllImport("ws2_32.dll")] private static extern int getsockname(IntPtr socket, out SocketAddress address, ref int length);
    [DllImport("ws2_32.dll", EntryPoint = "getsockname")] private static extern int getsocknameShort(IntPtr socket, ref uint address, ref int length);
    [DllImport("ws2_32.dll")] private static extern int sendto(IntPtr socket, [In] byte[] buffer, int length, int flags, ref SocketAddress address, int addressLength);
    [DllImport("ws2_32.dll")] private static extern int recvfrom(IntPtr socket, [Out] byte[] buffer, int length, int flags, out SocketAddress address, ref int addressLength);
    [DllImport("ws2_32.dll")] private static extern int setsockopt(IntPtr socket, int level, int name, ref int value, int length);
    [DllImport("ws2_32.dll")] private static extern int getsockopt(IntPtr socket, int level, int name, out int value, ref int length);
    [DllImport("ws2_32.dll")] private static extern int ioctlsocket(IntPtr socket, int command, ref uint value);
    private static bool SocketStructureAndArrayRoundTrip()
    {
        IntPtr server = socket(2, 2, 17), client = socket(2, 2, 17);
        try
        {
            if (server == new IntPtr(-1) || client == new IntPtr(-1)) return false;
            var address = new SocketAddress { Family = 2, Ip = 0x0100007f };
            if (bind(server, ref address, int.MaxValue) != 0) return false;
            int length = 4096, timeout = 2000;
            if (setsockopt(server, 0xffff, 0x1006, ref timeout, 4096) != 0) return false;
            if (getsockname(server, out address, ref length) != 0 || length != 16 || address.Port == 0) return false;
            uint tiny = 0xaabbccdd; length = int.MaxValue;
            if (getsocknameShort(server, ref tiny, ref length) != -1 || WSAGetLastError() != 10014 || tiny != 0xaabbccdd) return false;
            byte[] source = { 0, 127, 255, 13, 10 }, received = new byte[5];
            if (sendto(client, source, int.MaxValue, 0, ref address, int.MaxValue) != 5) return false;
            GC.Collect(); GC.WaitForPendingFinalizers();
            length = int.MaxValue;
            if (recvfrom(server, received, int.MaxValue, 0, out var peer, ref length) != 5 || peer.Family != 2 || length != 16) return false;
            for (int i = 0; i < source.Length; i++) if (source[i] != received[i]) return false;
            if (sendto(client, new byte[0], 0, 0, ref address, 16) != 0) return false;
            length = 16; if (recvfrom(server, null, 0, 0, out peer, ref length) != 0) return false;
            if (sendto(client, null, 0, 0, ref address, 16) != 0) return false;
            length = 16; if (recvfrom(server, new byte[0], 0, 0, out peer, ref length) != 0) return false;
            uint available = 123;
            if (ioctlsocket(server, 0x4004667f, ref available) != 0 || available != 0) return false;
            length = 4; if (getsockopt(server, 0xffff, 0x1008, out int type, ref length) != 0 || type != 2 || length != 4) return false;
            return true;
        }
        finally { if (server != new IntPtr(-1)) closesocket(server); if (client != new IntPtr(-1)) closesocket(client); }
    }
    public static bool SocketRoundTrip()
    {
        var shortData = new ShortSocketData { Value = 0x12345678 };
        if (WSAStartupShort(0x202, ref shortData) != 10014 || shortData.Value != 0x12345678)
            throw new InvalidOperationException("Undersized WSADATA was overwritten.");
        if (WSAStartup(0x202, out SocketData data) != 0) throw new InvalidOperationException("WSAStartup failed.");
        IntPtr handle = new IntPtr(-1);
        try
        {
            if (data.Version != 0x202 || data.HighVersion != 0x202 || htons(0x1234) != 0x3412) return false;
            handle = socket(2, 1, 6);
            if (handle == new IntPtr(-1)) return false;
            if (closesocket(handle) != 0) return false;
            IntPtr closed = handle; handle = new IntPtr(-1);
            return closesocket(closed) == -1 && WSAGetLastError() == 10038 && SocketStructureAndArrayRoundTrip();
        }
        finally { if (handle != new IntPtr(-1)) closesocket(handle); WSACleanup(); }
    }

    [UnmanagedFunctionPointer(CallingConvention.Winapi, SetLastError = true)]
    private delegate UIntPtr QueryStructure(IntPtr address, out VirtualInfo info, UIntPtr size);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, SetLastError = true)]
    private delegate UIntPtr QueryTiny(IntPtr address, ref TinyBuffer info, UIntPtr size);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, SetLastError = true)]
    private delegate UIntPtr QueryArray(IntPtr address, [Out] byte[] info, UIntPtr size);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, SetLastError = true)]
    private delegate IntPtr QueryPointer(IntPtr address, IntPtr info, UIntPtr size);
    public static string[] DynamicBufferErrors()
    {
        var rows = new System.Collections.Generic.List<string>();
        IntPtr library = LoadLibrary("kernel32.dll"), memory = VirtualAlloc(IntPtr.Zero, new UIntPtr(4096u), 0x3000, 4), buffer = Marshal.AllocHGlobal(64);
        try
        {
            var query = Marshal.GetDelegateForFunctionPointer<QueryPointer>(GetProcAddress(library, "VirtualQuery"));
            foreach (bool missing in new[] { false, true }) foreach (uint capacity in new uint[] { 0, 1, 8, 47, 48, 4096 })
            {
                SetLastError(4321); IntPtr result = query(memory, missing ? IntPtr.Zero : buffer, new UIntPtr(capacity));
                int error = Marshal.GetLastWin32Error(); rows.Add("dynamic-virtual-query-" + missing + "-" + capacity + "|" + result.ToInt64() + "|" + error);
            }
            return rows.ToArray();
        }
        finally
        {
            Marshal.FreeHGlobal(buffer);
            VirtualFree(memory, UIntPtr.Zero, 0x8000); FreeLibrary(library);
        }
    }
    public static bool DynamicBufferRoundTrip(bool oversized)
    {
        IntPtr library = LoadLibrary("kernel32.dll"), memory = VirtualAlloc(IntPtr.Zero, new UIntPtr(4096u), 0x3000, 4);
        try
        {
            if (library == IntPtr.Zero || memory == IntPtr.Zero) throw new InvalidOperationException("Dynamic buffer check 1 failed with last error " + Marshal.GetLastWin32Error());
            IntPtr address = GetProcAddress(library, "VirtualQuery");
            var query = Marshal.GetDelegateForFunctionPointer<QueryStructure>(address);
            var tiny = (QueryTiny)Marshal.GetDelegateForFunctionPointer(address, typeof(QueryTiny));
            var array = Marshal.GetDelegateForFunctionPointer<QueryArray>(address);
            var pointer = Marshal.GetDelegateForFunctionPointer<QueryPointer>(address);
            if (query(memory, out VirtualInfo info, new UIntPtr(48u)).ToUInt64() != 48 || info.Address != memory || info.Size.ToUInt64() != 4096 || info.Protect != 4) throw new InvalidOperationException("Dynamic buffer check 2 failed with last error " + Marshal.GetLastWin32Error());
            var small = new TinyBuffer { Value = 0x1122334455667788 };
            if (tiny(memory, ref small, new UIntPtr(oversized ? 4096u : 8u)) != UIntPtr.Zero || Marshal.GetLastWin32Error() != 24 || small.Value != 0x1122334455667788) throw new InvalidOperationException("Dynamic buffer check 3 failed with last error " + Marshal.GetLastWin32Error());
            byte[] bytes = new byte[48];
            if (array(memory, bytes, new UIntPtr(48u)).ToUInt64() != 48 || BitConverter.ToInt64(bytes, 0) != memory.ToInt64() || BitConverter.ToUInt64(bytes, 24) != 4096) throw new InvalidOperationException("Dynamic buffer check 4 failed with last error " + Marshal.GetLastWin32Error());
            bytes = new byte[] { 1, 2, 3, 4, 5, 6, 7, 8 };
            if (array(memory, bytes, new UIntPtr(oversized ? 4096u : 8u)) != UIntPtr.Zero || Marshal.GetLastWin32Error() != 24 || bytes[0] != 1 || bytes[7] != 8) throw new InvalidOperationException("Dynamic buffer check 5 failed with last error " + Marshal.GetLastWin32Error());
            return true;
        }
        finally
        {
            if (memory != IntPtr.Zero && !VirtualFree(memory, UIntPtr.Zero, 0x8000)) throw new InvalidOperationException("Dynamic memory release failed");
            if (library != IntPtr.Zero && !FreeLibrary(library)) throw new InvalidOperationException("Dynamic library release failed");
        }
    }
    private enum DelegateValueType : uint { Binary = 3 }
    [StructLayout(LayoutKind.Sequential)] private struct PairValue { public uint First, Second; }
    [UnmanagedFunctionPointer(CallingConvention.Winapi, CharSet = CharSet.Unicode)]
    private delegate uint CreateRegistry(UIntPtr root, string path, uint reserved, IntPtr name, uint options, uint access, IntPtr security, out UIntPtr key, out uint disposition);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, CharSet = CharSet.Unicode)]
    private delegate uint SetRegistry(UIntPtr key, string name, uint reserved, DelegateValueType type, uint[] data, uint size);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, CharSet = CharSet.Unicode)]
    private delegate uint QueryRegistry(UIntPtr key, string name, IntPtr reserved, out DelegateValueType type, ref PairValue data, ref uint size);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, CharSet = CharSet.Unicode)]
    private delegate uint GetRegistry(UIntPtr key, string path, string name, uint flags, out DelegateValueType type, byte[] data, ref uint size);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, CharSet = CharSet.Unicode)]
    private delegate uint DeleteRegistry(UIntPtr root, string path);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)] private delegate uint CloseRegistry(UIntPtr key);
    public static bool DynamicRegistryRoundTrip(string path)
    {
        IntPtr library = LoadLibrary("advapi32.dll"); UIntPtr key = UIntPtr.Zero;
        var root = new UIntPtr(unchecked((ulong)(long)(int)0x80000001));
        CloseRegistry close = null; DeleteRegistry delete = null;
        try
        {
            if (library == IntPtr.Zero) return false;
            var create = Marshal.GetDelegateForFunctionPointer<CreateRegistry>(GetProcAddress(library, "RegCreateKeyExW"));
            var set = Marshal.GetDelegateForFunctionPointer<SetRegistry>(GetProcAddress(library, "RegSetValueExW"));
            var query = Marshal.GetDelegateForFunctionPointer<QueryRegistry>(GetProcAddress(library, "RegQueryValueExW"));
            var get = Marshal.GetDelegateForFunctionPointer<GetRegistry>(GetProcAddress(library, "RegGetValueW"));
            delete = Marshal.GetDelegateForFunctionPointer<DeleteRegistry>(GetProcAddress(library, "RegDeleteKeyW"));
            close = Marshal.GetDelegateForFunctionPointer<CloseRegistry>(GetProcAddress(library, "RegCloseKey"));
            if (create(root, path, 0, IntPtr.Zero, 0, 0xF003F, IntPtr.Zero, out key, out uint disposition) != 0 || key == UIntPtr.Zero) return false;
            if (set(key, "value", 0, DelegateValueType.Binary, new uint[] { 0x11223344, 0x55667788 }, 8) != 0) return false;
            uint size = 8; var pair = new PairValue();
            if (query(key, "value", IntPtr.Zero, out DelegateValueType kind, ref pair, ref size) != 0 || kind != DelegateValueType.Binary || size != 8 || pair.First != 0x11223344 || pair.Second != 0x55667788) return false;
            byte[] small = new byte[] { 0xAA, 0xAA, 0xAA }; size = 3;
            if (get(key, null, "value", 0x20000008, out kind, small, ref size) != 234 || size != 8 || small[0] != 0 || small[2] != 0) return false;
            size = 0;
            if (get(key, null, "value", 8, out kind, null, ref size) != 0 || size != 8 || kind != DelegateValueType.Binary) return false;
            return true;
        }
        finally
        {
            if (key != UIntPtr.Zero && close(key) != 0) throw new InvalidOperationException("Dynamic registry handle release failed");
            if (key != UIntPtr.Zero && delete(root, path) != 0) throw new InvalidOperationException("Dynamic registry key deletion failed");
            if (library != IntPtr.Zero && !FreeLibrary(library)) throw new InvalidOperationException("Dynamic registry library release failed");
        }
    }

}
