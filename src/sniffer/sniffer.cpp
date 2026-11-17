#include "sniffer.hpp"

#include <format>
#include <cstdlib>

using namespace std;

string MacAddress::ToString() const
{
    return format("{:02x}:{:02x}:{:02x}:{:02x}:{:02x}:{:02x}", addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);
}

// Разбирает строку вида "aa:bb:cc:dd:ee:ff". Некорректный формат даёт нулевой MAC.
MacAddress MacAddress::FromString(string_view text)
{
    MacAddress mac{};
    if (text.size() < 17) return mac;

    for (int i = 0; i < 6; ++i)
    {
        char byteStr[3] = { text[i * 3], text[i * 3 + 1], '\0' };
        mac.addr[i] = static_cast<uint8_t>(strtoul(byteStr, nullptr, 16));
    }
    return mac;
}