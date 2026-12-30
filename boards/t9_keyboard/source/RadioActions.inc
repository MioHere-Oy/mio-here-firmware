// Only included by the keyboard board adapter.
constexpr char discoveryName[] = "#miohere-discovery";
uint32_t sequence;
void digest(const uint8_t *key, uint8_t *id) {
  SHA256 hash;
  hash.reset();
  hash.update(key, 32);
  hash.finalize(id, 8);
}
int findChannel(const char *name, bool create) {
  int empty = -1;
  for (int i = 0; i < MAX_GROUP_CHANNELS; ++i) {
    ChannelDetails item{};
    if (!mesh->getChannel(i, item))
      continue;
    if (!strcmp(item.name, name))
      return i;
    if (!item.name[0] && empty < 0)
      empty = i;
  }
  if (!create || companionConnected || empty < 0)
    return -1;
  ChannelDetails item{};
  snprintf(item.name, sizeof(item.name), "%s", name);
  if (!strcmp(name, feedName)) {
    SHA256 hash;
    hash.reset();
    hash.update(name, strlen(name));
    hash.finalize(item.channel.secret, 16);
  } else
    miohere_private_transport_key(item.channel.secret);
  if (!mesh->setChannel(empty, item))
    return -1;
  store.saveChannels(mesh);
  return empty;
}
unsigned tags(char names[][17]) {
  unsigned count = 0;
  for (int i = 0; i < MAX_GROUP_CHANNELS; ++i) {
    ChannelDetails ch{};
    if (!mesh->getChannel(i, ch))
      continue;
    if (auto tag = miohere::localTag(ch.name))
      strcpy(names[count++], tag);
  }
  return count;
}
void header(uint8_t *data, uint8_t kind) {
  memcpy(data, "IH\1", 3);
  data[3] = kind;
  digest(mesh->self_id.pub_key, data + 4);
  ++sequence;
  memcpy(data + 12, &sequence, 4);
}
bool transmit(const char *name, const uint8_t *data, unsigned size) {
  if (!miohere_issuance_ready())
    return false;
  ChannelDetails ch{};
  int slot = findChannel(name, false);
  if (slot < 0 || !mesh->getChannel(slot, ch))
    return false;
  uint8_t carrier[16], id[8], wire[MAX_GROUP_DATA_LENGTH],
      previous[MAX_GROUP_DATA_LENGTH];
  miohere_private_transport_key(carrier);
  if (memcmp(carrier, ch.channel.secret, 16))
    return false;
  digest(mesh->self_id.pub_key, id);
  size_t n = 0, old = 0;
  if (!miohere_private_encode(data, size, miohere::localTag(ch.name), id, wire,
                              sizeof(wire), &n, previous, &old))
    return false;
  uint8_t path[MAX_PATH_SIZE]{};
  if (!mesh->sendGroupData(ch.channel, path, OUT_PATH_UNKNOWN, 0xffff, wire, n))
    return false;
  if (old)
    mesh->sendGroupData(ch.channel, path, OUT_PATH_UNKNOWN, 0xffff, previous,
                        old);
  return true;
}
bool introduce(const char *tag) {
  if (findChannel(discoveryName, true) < 0)
    return false;
  uint8_t data[68]{};
  header(data, 6);
  memcpy(data + 16, mesh->self_id.pub_key, 32);
  memcpy(data + 48, localRecord.avatar, 2);
  data[50] = 1;
  data[51] = strlen(tag);
  memcpy(data + 52, tag, data[51]);
  return transmit(discoveryName, data, 52 + data[51]);
}
