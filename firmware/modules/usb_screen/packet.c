#include "packet.h"
#include <string.h>

static uint16_t little16(const uint8_t *bytes)
{
    return bytes[0] | ((uint16_t)bytes[1] << 8);
}

static bool parse_header(screen_packet_t *packet)
{
    const uint8_t *header = packet->header;
    if (header[2] != 3 || little16(header + 4) || little16(header + 6) ||
        little16(header + 8) != SCREEN_WIDTH || little16(header + 10) != SCREEN_HEIGHT) return false;
    uint32_t packed = little16(header + 12) | ((uint32_t)little16(header + 14) << 16);
    size_t length = packed >> 10;
    if (length < 4 || length > SCREEN_MAX_JPEG) return false;
    packet->number = packed & 1023;
    packet->length = length;
    return true;
}

size_t screen_packet_read(screen_packet_t *packet, uint8_t *output, const uint8_t *input, size_t size)
{
    size_t taken = 0;
    while (!packet->length && taken < size) {
        packet->header[packet->header_used++] = input[taken++];
        if (packet->header_used != sizeof(packet->header)) continue;
        if (parse_header(packet)) break;
        --packet->header_used;
        memmove(packet->header, packet->header + 1, packet->header_used);
    }
    size_t remaining = packet->length - packet->received;
    size_t copy = size - taken < remaining ? size - taken : remaining;
    if (copy) memcpy(output + packet->received, input + taken, copy);
    packet->received += copy;
    return taken + copy;
}
