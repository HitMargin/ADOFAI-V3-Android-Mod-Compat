#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <vector>

// Capture only ABI and API behavior. Host names, addresses, interface names,
// indices, GUIDs and link-layer identifiers are local to this process.
static void layouts()
{
    using Adapter = IP_ADAPTER_ADDRESSES;
    using Address = IP_ADAPTER_UNICAST_ADDRESS;
    std::printf("adapter|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n",
        sizeof(Adapter), offsetof(Adapter, Next), offsetof(Adapter, AdapterName), offsetof(Adapter, FirstUnicastAddress),
        offsetof(Adapter, FirstDnsServerAddress), offsetof(Adapter, DnsSuffix), offsetof(Adapter, Description),
        offsetof(Adapter, FriendlyName), offsetof(Adapter, PhysicalAddress), offsetof(Adapter, Flags), offsetof(Adapter, Mtu),
        offsetof(Adapter, IfType), offsetof(Adapter, OperStatus), offsetof(Adapter, Ipv6IfIndex), offsetof(Adapter, ZoneIndices),
        offsetof(Adapter, FirstPrefix), offsetof(Adapter, TransmitLinkSpeed), offsetof(Adapter, FirstGatewayAddress),
        offsetof(Adapter, Luid), offsetof(Adapter, ConnectionType), offsetof(Adapter, FirstDnsSuffix));
    std::printf("lists|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n", sizeof(Address),
        offsetof(Address, Address), offsetof(Address, PrefixOrigin), offsetof(Address, DadState),
        offsetof(Address, OnLinkPrefixLength), sizeof(IP_ADAPTER_DNS_SERVER_ADDRESS), sizeof(IP_ADAPTER_PREFIX),
        sizeof(IP_ADAPTER_GATEWAY_ADDRESS), sizeof(SOCKET_ADDRESS), sizeof(sockaddr_in), sizeof(sockaddr_in6));
    std::printf("fixed|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n", sizeof(FIXED_INFO),
        offsetof(FIXED_INFO, DomainName), offsetof(FIXED_INFO, CurrentDnsServer), offsetof(FIXED_INFO, DnsServerList),
        offsetof(FIXED_INFO, NodeType), offsetof(FIXED_INFO, ScopeId), offsetof(FIXED_INFO, EnableRouting),
        offsetof(FIXED_INFO, EnableDns), sizeof(IP_ADDR_STRING), offsetof(IP_ADDR_STRING, IpAddress), offsetof(IP_ADDR_STRING, IpMask));
    using Info = IP_ADAPTER_INFO;
    std::printf("legacy|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n", sizeof(Info),
        offsetof(Info, AdapterName), offsetof(Info, Description), offsetof(Info, AddressLength), offsetof(Info, Address),
        offsetof(Info, Index), offsetof(Info, Type), offsetof(Info, DhcpEnabled), offsetof(Info, CurrentIpAddress),
        offsetof(Info, IpAddressList), offsetof(Info, GatewayList), offsetof(Info, DhcpServer), offsetof(Info, LeaseObtained));
    std::printf("ipv4-table|%zu|%zu|%zu|%zu|%zu\n", sizeof(MIB_IPADDRTABLE), offsetof(MIB_IPADDRTABLE, table),
        sizeof(MIB_IPADDRROW), offsetof(MIB_IPADDRROW, dwMask), offsetof(MIB_IPADDRROW, wType));
}

template<class Query> static void query(const char* name, Query call)
{
    ULONG size = 0;
    auto first = call(nullptr, &size);
    std::printf("%s-query|%lu|%d\n", name, first, size > 0);
    if (first != ERROR_BUFFER_OVERFLOW && first != ERROR_INSUFFICIENT_BUFFER) return;
    std::vector<unsigned char> data(size + 4096, 0xa5);
    ULONG tiny = 1;
    auto small = call(data.data(), &tiny);
    std::printf("%s-small|%lu|%d|%d\n", name, small, tiny > 1, data[0] == 0xa5);
    ULONG large = static_cast<ULONG>(data.size());
    auto result = call(data.data(), &large);
    std::printf("%s-fill|%lu|%d|%d|%d\n", name, result, large == size, large == data.size(), large > 0);
}

static void adapters(ULONG family, ULONG flags)
{
    ULONG size = 0;
    auto first = GetAdaptersAddresses(family, flags, nullptr, nullptr, &size);
    std::printf("gaa-%lu-%lu|%lu|%d\n", family, flags, first, size > 0);
    if (first != ERROR_BUFFER_OVERFLOW) return;
    std::vector<unsigned char> data(size + 16384);
    auto head = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(data.data());
    size = static_cast<ULONG>(data.size());
    auto result = GetAdaptersAddresses(family, flags, nullptr, head, &size);
    if (result != NO_ERROR) { std::printf("fill-error|%lu\n", result); return; }
    bool valid = true;
    for (auto p = head; p; p = p->Next) {
        valid &= p->Length == sizeof(*p) && p->AdapterName && *p->AdapterName && p->Description;
        if (flags & GAA_FLAG_SKIP_UNICAST) valid &= !p->FirstUnicastAddress;
        if (flags & GAA_FLAG_SKIP_ANYCAST) valid &= !p->FirstAnycastAddress;
        if (flags & GAA_FLAG_SKIP_MULTICAST) valid &= !p->FirstMulticastAddress;
        if (flags & GAA_FLAG_SKIP_DNS_SERVER) valid &= !p->FirstDnsServerAddress;
        if (!(flags & GAA_FLAG_INCLUDE_PREFIX)) valid &= !p->FirstPrefix;
        if (!(flags & GAA_FLAG_INCLUDE_GATEWAYS)) valid &= !p->FirstGatewayAddress;
        for (auto node = p->FirstUnicastAddress; node; node = node->Next) {
            auto address = node->Address;
            valid &= node->Length == sizeof(*node) && address.lpSockaddr &&
                (family == AF_UNSPEC || address.lpSockaddr->sa_family == family);
        }
    }
    std::printf("gaa-%lu-%lu-shape|%d|%d\n", family, flags, valid, head->FriendlyName != nullptr);
}

static void masks()
{
    for (ULONG prefix = 0; prefix <= 34; ++prefix) {
        ULONG mask = 0xa5a5a5a5;
        DWORD status = ConvertLengthToIpv4Mask(prefix, &mask);
        UCHAR length = 99;
        DWORD inverse = ConvertIpv4MaskToLength(mask, &length);
        std::printf("prefix-%lu|%lu|%lu|%lu|%u\n", prefix, status, mask, inverse, static_cast<unsigned>(length));
    }
    for (ULONG mask : {1UL, 127UL, 129UL, 0x00ff00ffUL, 0xfffffff0UL, 0x80000000UL, 0x02000000UL}) {
        UCHAR length = 99;
        DWORD status = ConvertIpv4MaskToLength(mask, &length);
        std::printf("mask-%lu|%lu|%u\n", mask, status, static_cast<unsigned>(length));
    }
}

static void names(const NET_LUID& loop)
{
    char text[IF_MAX_STRING_SIZE + 1]{};
    WCHAR wide[IF_MAX_STRING_SIZE + 1]{};
    NET_LUID copy{};
    auto status = ConvertInterfaceLuidToNameW(&loop, wide, _countof(wide));
    auto parsed = ConvertInterfaceNameToLuidW(wide, &copy);
    std::printf("wide-name|%lu|%lu|%d\n", status, parsed, copy.Value == loop.Value);
    status = ConvertInterfaceLuidToAlias(&loop, wide, 1);
    std::printf("short-alias|%lu\n", status);
    status = ConvertInterfaceLuidToAlias(&loop, wide, _countof(wide));
    copy.Value = 0;
    parsed = ConvertInterfaceAliasToLuid(wide, &copy);
    std::printf("roundtrip-alias|%lu|%lu|%d\n", status, parsed, copy.Value == loop.Value);
    GUID guid{};
    status = ConvertInterfaceLuidToGuid(&loop, &guid);
    copy.Value = 0;
    parsed = ConvertInterfaceGuidToLuid(&guid, &copy);
    std::printf("roundtrip-guid|%lu|%lu|%d\n", status, parsed, copy.Value == loop.Value);
    copy.Value = 99;
    status = ConvertInterfaceNameToLuidA("nosuch_win32_adapter", &copy);
    std::printf("unknown-name|%lu|%llu\n", status, copy.Value);
    copy.Value = 99;
    status = ConvertInterfaceAliasToLuid(L"nosuch_win32_adapter", &copy);
    std::printf("unknown-alias|%lu|%llu\n", status, copy.Value);
    guid = {};
    copy.Value = 99;
    status = ConvertInterfaceGuidToLuid(&guid, &copy);
    std::printf("unknown-guid|%lu|%llu\n", status, copy.Value);
    char* name = if_indextoname(1, text);
    bool roundTrip = name && if_nametoindex(text) == 1;
    std::printf("posix-name|%d|%d|%d|%d\n", name == text, roundTrip,
        if_indextoname(0, text) == nullptr, if_nametoindex("nosuch_win32_adapter") == 0);
    NET_LUID empty{};
    text[0] = 'a';
    status = ConvertInterfaceLuidToNameA(&empty, text, sizeof(text));
    std::printf("empty-name|%lu|%d\n", status, text[0] == 0);
    wide[0] = L'a';
    status = ConvertInterfaceLuidToAlias(&empty, wide, _countof(wide));
    std::printf("empty-alias|%lu|%d\n", status, wide[0] == 0);
}

static void tables()
{
    using Old = MIB_IFROW;
    using Row = MIB_IF_ROW2;
    using Ip = MIB_UNICASTIPADDRESS_ROW;
    std::printf("if-table|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n",
        offsetof(MIB_IFTABLE, table), sizeof(Old), offsetof(Old, dwIndex), offsetof(Old, dwType),
        offsetof(Old, dwMtu), offsetof(Old, dwSpeed), offsetof(Old, dwPhysAddrLen), offsetof(Old, bPhysAddr),
        offsetof(Old, dwAdminStatus), offsetof(Old, dwOperStatus), offsetof(Old, dwInOctets),
        offsetof(Old, dwDescrLen), offsetof(Old, bDescr));
    std::printf("if-table2|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n",
        offsetof(MIB_IF_TABLE2, Table), sizeof(Row), offsetof(Row, InterfaceIndex), offsetof(Row, InterfaceGuid),
        offsetof(Row, Alias), offsetof(Row, Description), offsetof(Row, PhysicalAddressLength),
        offsetof(Row, PhysicalAddress), offsetof(Row, PermanentPhysicalAddress), offsetof(Row, Mtu),
        offsetof(Row, Type), offsetof(Row, MediaType), offsetof(Row, AccessType), offsetof(Row, DirectionType),
        offsetof(Row, InterfaceAndOperStatusFlags), offsetof(Row, OperStatus), offsetof(Row, AdminStatus),
        offsetof(Row, MediaConnectState), offsetof(Row, ConnectionType), offsetof(Row, TransmitLinkSpeed), offsetof(Row, InOctets));
    std::printf("unicast-layout|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu|%zu\n",
        offsetof(MIB_UNICASTIPADDRESS_TABLE, Table), sizeof(Ip), offsetof(Ip, InterfaceLuid), offsetof(Ip, InterfaceIndex),
        offsetof(Ip, PrefixOrigin), offsetof(Ip, SuffixOrigin), offsetof(Ip, ValidLifetime), offsetof(Ip, PreferredLifetime),
        offsetof(Ip, OnLinkPrefixLength), offsetof(Ip, SkipAsSource), offsetof(Ip, DadState), offsetof(Ip, ScopeId),
        offsetof(Ip, CreationTimeStamp));
    query("if", [](void* p, PULONG n) { return GetIfTable(static_cast<MIB_IFTABLE*>(p), n, TRUE); });
    Old legacy{};
    auto first = GetIfEntry(&legacy);
    legacy.dwIndex = 1;
    auto second = GetIfEntry(&legacy);
    std::printf("if-entry|%lu|%lu|%d|%d\n", first, second, legacy.dwIndex == 1, legacy.dwType == IF_TYPE_SOFTWARE_LOOPBACK);
    MIB_IF_TABLE2* linkTable = nullptr;
    auto status = GetIfTable2(&linkTable);
    bool valid = linkTable && linkTable->NumEntries > 0;
    if (valid) {
        for (ULONG i = 0; i < linkTable->NumEntries; ++i) {
            Row row{};
            row.InterfaceLuid = linkTable->Table[i].InterfaceLuid;
            valid &= GetIfEntry2(&row) == 0 && row.InterfaceIndex == linkTable->Table[i].InterfaceIndex;
        }
    }
    std::printf("if-list|%lu|%d\n", status, valid);
    if (linkTable) FreeMibTable(linkTable);
    for (unsigned level : {0u, 1u, 2u, 3u}) {
        Row row{};
        auto missing = GetIfEntry2(&row);
        row.InterfaceIndex = 1;
        status = GetIfEntry2Ex(static_cast<MIB_IF_ENTRY_LEVEL>(level), &row);
        linkTable = nullptr;
        auto tablesStatus = GetIfTable2Ex(static_cast<MIB_IF_TABLE_LEVEL>(level), &linkTable);
        std::printf("if-level-%u|%lu|%lu|%d|%lu|%d\n", level, missing, status, row.Type == IF_TYPE_SOFTWARE_LOOPBACK,
            tablesStatus, linkTable && linkTable->NumEntries > 0);
        if (linkTable) FreeMibTable(linkTable);
    }
    Ip ip{};
    InitializeUnicastIpAddressEntry(&ip);
    std::printf("ip-init|%d|%d|%lu|%lu|%u|%d|%d\n", static_cast<int>(ip.PrefixOrigin), static_cast<int>(ip.SuffixOrigin),
        ip.ValidLifetime, ip.PreferredLifetime, static_cast<unsigned>(ip.OnLinkPrefixLength), ip.SkipAsSource != 0, static_cast<int>(ip.DadState));
    std::printf("ip-empty|%lu\n", GetUnicastIpAddressEntry(&ip));
    for (unsigned family : {0u, 2u, 23u, 99u}) {
        MIB_UNICASTIPADDRESS_TABLE* addresses = nullptr;
        status = GetUnicastIpAddressTable(static_cast<ADDRESS_FAMILY>(family), &addresses);
        valid = addresses && addresses->NumEntries > 0;
        if (valid) {
            for (ULONG i = 0; i < addresses->NumEntries; ++i) {
                const auto& item = addresses->Table[i];
                Ip lookup{};
                lookup.InterfaceIndex = item.InterfaceIndex;
                lookup.Address = item.Address;
                valid &= (!family || item.Address.si_family == family) && GetUnicastIpAddressEntry(&lookup) == 0 &&
                    lookup.InterfaceLuid.Value == item.InterfaceLuid.Value;
            }
        }
        std::printf("unicast-%u|%lu|%d\n", family, status, valid);
        if (addresses) FreeMibTable(addresses);
    }
}

int main()
{
    layouts();
    query("network", [](void *p, PULONG n) { return GetNetworkParams(static_cast<FIXED_INFO*>(p), n); });
    query("info", [](void *p, PULONG n) { return GetAdaptersInfo(static_cast<IP_ADAPTER_INFO*>(p), n); });
    query("address", [](void *p, PULONG n) { return GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, static_cast<IP_ADAPTER_ADDRESSES*>(p), n); });
    query("table", [](void *p, PULONG n) { return GetIpAddrTable(static_cast<MIB_IPADDRTABLE*>(p), n, TRUE); });
    for (ULONG family : {0UL, 2UL, 23UL, 99UL}) {
        for (ULONG flags : {0UL, 15UL, 16UL, 32UL, 128UL, 256UL, 0x80000000UL}) adapters(family, flags);
    }
    DWORD count = 0;
    DWORD status = GetNumberOfInterfaces(&count);
    std::printf("interfaces|%lu|%d\n", status, count != 0);
    NET_LUID luid{};
    NET_IFINDEX index = 1234;
    status = ConvertInterfaceLuidToIndex(&luid, &index);
    std::printf("empty-luid|%lu|%lu\n", status, static_cast<ULONG>(index));
    luid.Value = 1;
    status = ConvertInterfaceIndexToLuid(0, &luid);
    std::printf("empty-index|%lu|%llu\n", status, luid.Value);
    NET_LUID loop{};
    if (ConvertInterfaceIndexToLuid(1, &loop) == NO_ERROR) {
        index = 0;
        status = ConvertInterfaceLuidToIndex(&loop, &index);
        std::printf("loop-luid|%lu|%d|%d|%d\n", status, index == 1, loop.Info.Reserved == 0,
            loop.Info.IfType == IF_TYPE_SOFTWARE_LOOPBACK);
        char name[IF_MAX_STRING_SIZE + 1]{};
        NET_LUID copy{};
        status = ConvertInterfaceLuidToNameA(&loop, name, 1);
        std::printf("short-name|%lu\n", status);
        status = ConvertInterfaceLuidToNameA(&loop, name, sizeof(name));
        auto parsed = ConvertInterfaceNameToLuidA(name, &copy);
        std::printf("roundtrip-name|%lu|%lu|%d\n", status, parsed, copy.Value == loop.Value);
        names(loop);
    }
    masks();
    tables();
    return 0;
}
