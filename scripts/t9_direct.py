"""Keyboard-only receive path. Keep native transport and ACK generation intact."""


def profile(source):
    def change(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError("Pinned keyboard direct integration changed: " + old)
        source = source.replace(old, new)

    # Mesh::onRecvPacket calls search, key selection and authenticated dispatch
    # synchronously. Negative indices are ephemeral candidates, never persistent
    # MeshCore contacts or app-visible six-byte identities.
    change(
        "#include <helpers/BaseChatMesh.h>",
        """#include <helpers/BaseChatMesh.h>
#include "KeyboardHooks.h"
namespace {
uint8_t t9Candidates[MAX_SEARCH_RESULTS][PUB_KEY_SIZE];
ContactInfo t9Temporary;
}""",
    )
    change(
        "  return n;\n}\n\nvoid BaseChatMesh::getPeerSharedSecret",
        """  if (n < MAX_SEARCH_RESULTS && handheld::listening()) {
    const unsigned added = handheld::directKeys(hash, t9Candidates, MAX_SEARCH_RESULTS-n);
    for (unsigned j=0; j<added && n<MAX_SEARCH_RESULTS; ++j)
      matching_peer_indexes[n++] = -1-int(j);
  }
  return n;
}

void BaseChatMesh::getPeerSharedSecret""",
    )
    change(
        "  int i = matching_peer_indexes[peer_idx];",
        """  int i = matching_peer_indexes[peer_idx];
  if (i < 0 && i >= -MAX_SEARCH_RESULTS) {
    t9Temporary = ContactInfo{};
    memcpy(t9Temporary.id.pub_key, t9Candidates[-1-i], PUB_KEY_SIZE);
    t9Temporary.type = ADV_TYPE_CHAT;
    t9Temporary.out_path_len = OUT_PATH_UNKNOWN;
    t9Temporary.shared_secret_valid = false;
    memcpy(dest_secret, t9Temporary.getSharedSecret(self_id), PUB_KEY_SIZE);
    return;
  }""",
    )
    start = source.index("void BaseChatMesh::onPeerDataRecv(")
    head = source.index("  if (i < 0 || i >= num_contacts)", start)
    end = source.index("  if (type == PAYLOAD_TYPE_TXT_MSG", head)
    change(
        source[head:end],
        """  const bool temporary = i < 0;
  if (temporary) {
    if (i < -MAX_SEARCH_RESULTS || type != PAYLOAD_TYPE_TXT_MSG || len <= 5 ||
        (data[4] >> 2) != TXT_TYPE_PLAIN ||
        memcmp(t9Temporary.id.pub_key,t9Candidates[-1-i],PUB_KEY_SIZE)) return;
  } else if (i >= num_contacts) return;
  ContactInfo& from = temporary ? t9Temporary : contacts[i];

""",
    )
    change(
        "if (!miohere_issuance_ready() || !miohere_companion_accepting()) return;",
        """if (!miohere_issuance_ready()) return;
      const char* plain = reinterpret_cast<const char*>(data+5);
      if (!plain[0] || strlen(plain)>MAX_TEXT_LEN) return;
      if (!handheld::acceptDirect(from.id.pub_key) &&
          (temporary || !miohere_companion_accepting())) return;""",
    )
    change(
        "      onMessageRecv(from, packet, sender_timestamp, (const char *) &data[5]);  // let UI know",
        """      if (temporary) handheld::direct(from.id.pub_key, plain);
      else onMessageRecv(from, packet, sender_timestamp, plain);""",
    )
    change(
        "ack_hash[4] = data[5 + text_len + 1];",
        "ack_hash[4] = size_t(6 + text_len) < len ? data[6 + text_len] : 0;",
    )
    return source
