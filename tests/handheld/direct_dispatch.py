"""Compile the generated peer lookup and plain-text admission on the host.

Starts at MeshCore's authenticated dispatch boundary. No RF or crypto claims.
"""

from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
source = Path(sys.argv[1])
keyboard = (source / "variants/t9_keyboard/KeyboardBase.cpp").read_text(encoding="utf8")
base = (source / "src/helpers/BaseChatMesh.cpp").read_text(encoding="utf8")
queue = (source / "variants/t9_keyboard/KeyboardMesh.cpp").read_text(encoding="utf8")
assert (
    "if (!miohere_issuance_ready() || !miohere_companion_accepting()) return;" in base
)
assert "handheld::" not in base
assert queue.index("handheld::direct(from.id.pub_key, text)") < queue.index(
    "if (!miohere_companion_accepting()) return;",
    queue.index("void MyMesh::queueMessage("),
)
stub = r"""
#include "DirectKeys.h"
#include <assert.h>
#define MIOHERE_INTEREST_ONLY
#define MESH_DEBUG_PRINTLN(...)
constexpr int MAX_SEARCH_RESULTS=24, PUB_KEY_SIZE=32, ADV_TYPE_CHAT=1,
 OUT_PATH_UNKNOWN=255, PAYLOAD_TYPE_TXT_MSG=2, TXT_TYPE_PLAIN=0, MAX_TEXT_LEN=160;
namespace mesh { struct Packet{}; }
struct ContactInfo{
  struct Id{
    uint8_t pub_key[32]{};
    bool isHashMatch(const uint8_t *h){return *h==pub_key[0];}
  } id;
  uint8_t type,out_path_len;
  bool shared_secret_valid;
  // Sentinel only, to confirm which key was selected.
  const uint8_t *getSharedSecret(int){return id.pub_key;}
  uint32_t lastmod;
};
struct Clock{uint32_t getCurrentTime(){return 900;}};
bool ready=true,phone=false,ignored=false;
bool miohere_issuance_ready(){return ready;}
bool miohere_companion_accepting(){return phone;}
unsigned local=0,native=0,acks=0;
namespace handheld{
  HeardNodes<32> heard;
  Contacts saved;
  uint8_t self[32]={42,9};
  bool listening(){return ready;}
  bool acceptDirect(const uint8_t*){return ready&&!ignored;}
  unsigned directKeys(const uint8_t *hint,uint8_t (*out)[32],unsigned cap){
    return collectKeys(heard,saved,self,*hint,out,cap,[](auto k){return k[1]==1;});
  }
  void direct(const uint8_t *key,const char *text){
    assert(key[0]==42 && key[1]==2 && !strcmp(text,"hello"));
    ++local;
  }
}
struct BaseChatMesh{
  int matching_peer_indexes[24]{},num_contacts=1,self_id=0;
  ContactInfo contacts[1]{};
  Clock clock;
  Clock*getRTCClock(){return &clock;}
  void onMessageRecv(ContactInfo&,mesh::Packet*,uint32_t,const char*){++native;}
  int searchPeersByHash(const uint8_t*);
  void getPeerSharedSecret(uint8_t*,int);
  void onPeerDataRecv(mesh::Packet*,uint8_t,int,const uint8_t*,uint8_t*,size_t);
};
"""
storage = keyboard[
    keyboard.index("uint8_t t9Candidates") : keyboard.index("ContactInfo t9Temporary;")
    + len("ContactInfo t9Temporary;")
]
methods = keyboard[
    keyboard.index("int BaseChatMesh::searchPeersByHash") : keyboard.index(
        "      int text_len = strlen",
        keyboard.index("void BaseChatMesh::onPeerDataRecv"),
    )
]
cases = r"""
      ++acks;
    }
  }
}
int main(){
  using namespace handheld;
  BaseChatMesh mesh;
  uint8_t id[8]={1}, key[32]={42,1}, selected[32]{}, data[192]={};
  memcpy(mesh.contacts[0].id.pub_key,key,32);
  heard.hear(key,id);
  key[1]=2;heard.hear(key,id);
  assert(saved.put(key,"test"));
  heard.hear(self,id);
  key[1]=3;heard.hear(key,id);
  assert(mesh.searchPeersByHash(key)==3);
  mesh.getPeerSharedSecret(selected,0);assert(selected[1]==1);
  mesh.getPeerSharedSecret(selected,1);assert(selected[1]==2);
  memcpy(data+5,"hello",5);
  auto receive=[&](int index){mesh.onPeerDataRecv(nullptr,2,index,selected,data,16);};
  receive(1);
  assert(local==1 && acks==1 && !native);
  receive(0);
  assert(native==1 && acks==2);
  ignored=true;receive(0);receive(1);
  assert(acks==2);
  phone=true;receive(0);receive(1);
  assert(native==2 && acks==3 && local==1);
  ignored=false;ready=false;receive(0);receive(1);
  assert(acks==3 && mesh.searchPeersByHash(key)==1);
  ready=true;phone=false;
  assert(mesh.searchPeersByHash(key)==3);
  data[4]=4;receive(1);
  data[4]=0;data[5]=0;receive(1);
  assert(acks==3);
  mesh.getPeerSharedSecret(selected,2);
  assert(selected[1]==3);
  data[5]='h';receive(1);
  assert(acks==3);
  for(unsigned i=4;i<35;i++){key[1]=i;heard.hear(key,id);}
  assert(mesh.searchPeersByHash(key)==MAX_SEARCH_RESULTS);
  mesh.getPeerSharedSecret(selected,1);receive(1);
  assert(local==2 && acks==4 && mesh.num_contacts==1);
}
"""
with tempfile.TemporaryDirectory() as folder:
    src = Path(folder) / "direct.cpp"
    exe = src.with_suffix(".exe")
    src.write_text(stub + storage + "\n" + methods + cases, encoding="utf8")
    subprocess.run(
        [
            "clang++",
            "-std=c++17",
            "-I",
            str(root / "firmware/handheld"),
            str(src),
            "-o",
            str(exe),
        ],
        check=True,
    )
    subprocess.run([str(exe)], timeout=5, check=True)
print("Generated T9 standalone direct admission and candidate dispatch passed.")
