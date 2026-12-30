#pragma once
#include <stddef.h>
#include <stdint.h>
class MyMesh;
struct ChannelDetails;
namespace handheld {
void tick(MyMesh &, bool companionConnected);
bool listening();
bool keyboardStatus(char *out, size_t capacity);
bool syncClock(uint32_t utc);
uint32_t syncAge();
uint32_t uptimeSeconds();
uint32_t elapsedMs();
bool commitChannel(MyMesh &radio, int slot, const ChannelDetails &next);
uint8_t importGrant(const uint8_t *, size_t);
void receive(uint8_t slot, const uint8_t *data, size_t size, uint8_t hops,
             const uint8_t *packetId, uint32_t sentAt);
unsigned directKeys(const uint8_t *hint, uint8_t (*dest)[32],
                    unsigned capacity);
bool acceptDirect(const uint8_t *key);
void direct(const uint8_t *key, const char *text);
const uint8_t *ack(uint32_t code);
int mapChunk(const uint8_t *data, size_t size);
size_t takeReport(uint8_t *out, size_t capacity);
} // namespace handheld
