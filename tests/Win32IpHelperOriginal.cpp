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
    }
    return 0;
}
