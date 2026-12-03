"""Bridge local authenticated BLE business messages to protected V2 air data."""
from pathlib import Path
import re

MARKER = 'MIOHERE_PRIVATE_WIRE_V2'

def once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('Pinned private-transport anchor differs: '+old[:70])
    return text.replace(old,new,1)

def apply_profile(source):
    root=Path(source)
    serial=root/'src/helpers/BaseSerialInterface.h'
    text=serial.read_text(encoding='utf-8')
    if 'MIOHERE_PRIVATE_BLE_FRAME' not in text:
        text=once(text,'#define MAX_FRAME_SIZE  176',
                  '#define MAX_FRAME_SIZE  208 /* MIOHERE_PRIVATE_BLE_FRAME: BLE metadata, radio limit unchanged */')
        serial.write_text(text,encoding='utf-8')
    base=root/'src/helpers/BaseChatMesh.cpp'
    text=base.read_text(encoding='utf-8')
    if 'MIOHERE_UNIQUE_CHANNEL_KEYS' not in text:
        old='''    if (channels[i].channel.hash[0] == hash[0]) {
      dest[n++] = channels[i].channel;
    }'''
        new='''    if (channels[i].channel.hash[0] == hash[0]) {
      // MIOHERE_UNIQUE_CHANNEL_KEYS: logical Tag aliases share one carrier.
      bool duplicate=false;
      for(int j=0;j<n;j++) if(memcmp(dest[j].secret,channels[i].channel.secret,sizeof(dest[j].secret))==0) duplicate=true;
      if(!duplicate) dest[n++] = channels[i].channel;
    }'''
        text=once(text,old,new);base.write_text(text,encoding='utf-8')
    path=root/'examples/companion_radio/MyMesh.cpp'
    text=path.read_text(encoding='utf-8')
    if MARKER in text:
        if '#include "MioHereTagChannel.h"' not in text:
            text='#include "MioHereTagChannel.h"\n'+text
            text=once(text,
                'return strncmp(name,"#miohere-tag-",11)==0 && ihere::security::PrivateTagProtocol::valid_tag(name+11) ? name+11 : nullptr;',
                'return miohere::localTag(name);')
        if '#include <SHA256.h>' not in text:
            text='#include <SHA256.h>\n'+text
        if 'MIOHERE_PRIVATE_DUAL_GENERATION' not in text:
            text=once(text,'uint8_t digest[32]{},wire[MAX_GROUP_DATA_LENGTH]{};size_t wire_size=0;',
                'uint8_t digest[32]{},wire[MAX_GROUP_DATA_LENGTH]{},previous[MAX_GROUP_DATA_LENGTH]{};size_t wire_size=0,previous_size=0; // MIOHERE_PRIVATE_DUAL_GENERATION')
            text=once(text,'miohere_private_encode(payload,payload_len,tag,digest,wire,sizeof(wire),&wire_size)',
                'miohere_private_encode(payload,payload_len,tag,digest,wire,sizeof(wire),&wire_size,previous,&previous_size)')
            text=once(text,'if(sendGroupData(channel.channel,path,path_len,data_type,wire,wire_size)) writeOKFrame();',
                'const bool current_sent=sendGroupData(channel.channel,path,path_len,data_type,wire,wire_size);\n'
                '      const bool previous_sent=!previous_size||sendGroupData(channel.channel,path,path_len,data_type,previous,previous_size);\n'
                '      if(current_sent&&previous_sent) writeOKFrame();')
        path.write_text(text,encoding='utf-8')
        return
    helpers='''#include "MioHerePrivateTag.h"
#include "MioHereTagChannel.h"
#include <SHA256.h>
#include <cstring>
// MIOHERE_PRIVATE_WIRE_V2
static const char* miohere_local_tag(const char* name) {
  return miohere::localTag(name);
}
static bool miohere_private_carrier(const char* name) {
  return strcmp(name,"#miohere-discovery")==0 || miohere_local_tag(name);
}
'''
    text=helpers+text
    old='''    if (len > 0 && cmd_frame[0] == CMD_SEND_CHANNEL_DATA) {
      writeErrFrame(1); return;
    }'''
    new='''    if (len > 0 && (cmd_frame[0] == CMD_SEND_RAW_PACKET || cmd_frame[0] == CMD_RUN_CLI_COMMAND ||
                    cmd_frame[0] == CMD_EXPORT_PRIVATE_KEY || cmd_frame[0] == CMD_IMPORT_PRIVATE_KEY)) {
      writeErrFrame(1); return;
    }
    if (len > 0 && cmd_frame[0] == CMD_SEND_CHANNEL_DATA && !miohere_issuance_ready()) {
      writeErrFrame(4); return;
    }'''
    text=once(text,old,new)
    anchor='''    memcpy(channel.channel.secret, &cmd_frame[2 + 32], 16); // NOTE: only 128-bit supported'''
    text=once(text,anchor,anchor+'''
#if defined(MIOHERE_INTEREST_ONLY)
    if(miohere_private_carrier(channel.name)) miohere_private_transport_key(channel.channel.secret);
#endif''')
    anchor='''    } else if (sendGroupData(channel.channel, path, path_len, data_type, payload, payload_len)) {
      writeOKFrame();
    } else {
      writeErrFrame(ERR_CODE_TABLE_FULL);
    }
  } else if (cmd_frame[0] == CMD_GET_CONTACTS)'''
    replacement='''    } else {
#if defined(MIOHERE_INTEREST_ONLY)
      if(data_type!=0xffff || payload_len<4 || payload[0]!='I' || payload[1]!='H' || payload[2]!=1) {
        writeErrFrame(ERR_CODE_UNSUPPORTED_CMD); return;
      }
      if(payload[3]==3 && strcmp(channel.name,"#miohere-announcements")==0) {
        if(sendGroupData(channel.channel,path,path_len,data_type,payload,payload_len)) writeOKFrame();
        else writeErrFrame(ERR_CODE_TABLE_FULL); return;
      }
      const char* tag=miohere_local_tag(channel.name);
      if(!miohere_private_carrier(channel.name) || (payload[3]==2 && !tag) ||
         ((payload[3]==1 || payload[3]==5) && strcmp(channel.name,"#miohere-discovery")!=0)) {
        writeErrFrame(ERR_CODE_UNSUPPORTED_CMD); return;
      }
      uint8_t digest[32]{},wire[MAX_GROUP_DATA_LENGTH]{},previous[MAX_GROUP_DATA_LENGTH]{};size_t wire_size=0,previous_size=0; // MIOHERE_PRIVATE_DUAL_GENERATION
      SHA256 hash;hash.reset();hash.update(self_id.pub_key,32);hash.finalize(digest,32);
      if(!miohere_private_encode(payload,payload_len,tag,digest,wire,sizeof(wire),&wire_size,previous,&previous_size)) {
        writeErrFrame(ERR_CODE_ILLEGAL_ARG); return;
      }
      uint8_t carrier[16]{};miohere_private_transport_key(carrier);
      if(memcmp(channel.channel.secret,carrier,16)!=0) {
        memset(channel.channel.secret,0,sizeof(channel.channel.secret));memcpy(channel.channel.secret,carrier,16);
        if(!setChannel(channel_idx,channel) || !getChannel(channel_idx,channel)) {writeErrFrame(ERR_CODE_BAD_STATE);return;}
        saveChannels();
      }
      const bool current_sent=sendGroupData(channel.channel,path,path_len,data_type,wire,wire_size);
      const bool previous_sent=!previous_size||sendGroupData(channel.channel,path,path_len,data_type,previous,previous_size);
      if(current_sent&&previous_sent) writeOKFrame();
      else writeErrFrame(ERR_CODE_TABLE_FULL);
#else
      if(sendGroupData(channel.channel,path,path_len,data_type,payload,payload_len)) writeOKFrame();
      else writeErrFrame(ERR_CODE_TABLE_FULL);
#endif
    }
  } else if (cmd_frame[0] == CMD_GET_CONTACTS)'''
    text=once(text,anchor,replacement)
    pattern=r'(?ms)^void MyMesh::onChannelDataRecv\([^\n]+\n[^\n]+\{\n.*?^}\n'
    found=re.search(pattern,text)
    if not found:raise ValueError('Pinned binary receive handler differs')
    old=found.group(0);body_start=old.index('  if (data_len > MAX_CHANNEL_DATA_LENGTH)')
    signature=old[:old.index('{')+1]
    guard='''
  bool private_payload=false;uint8_t private_slot=0xff;
  ihere::security::PrivateTagDecoded decoded;
#if defined(MIOHERE_INTEREST_ONLY)
  if(!miohere_companion_accepting() || data_type!=0xffff || data_len<4 || data[0]!='I' || data[1]!='H') return;
  if(data[2]==2) {
    ihere::security::PrivateTagName tags[MAX_GROUP_CHANNELS]{};size_t count=0;
    uint8_t discovery_slot=0xff;
    for(int slot=0;slot<MAX_GROUP_CHANNELS;slot++) {
      ChannelDetails item;if(!getChannel(slot,item))continue;
      if(strcmp(item.name,"#miohere-discovery")==0)discovery_slot=slot;
      const char* tag=miohere_local_tag(item.name);
      if(tag && count<MAX_GROUP_CHANNELS) {strcpy(tags[count].text,tag);count++;}
    }
    if(!miohere_private_decode(data,data_len,tags,count,&decoded))return;
    private_slot=discovery_slot;
    if(decoded.channel.text[0]) {
      private_slot=0xff;
      for(int slot=0;slot<MAX_GROUP_CHANNELS;slot++) {
        ChannelDetails item;if(!getChannel(slot,item))continue;
        const char* tag=miohere_local_tag(item.name);
        if(tag && strcmp(tag,decoded.channel.text)==0){private_slot=slot;break;}
      }
    }
    if(private_slot==0xff)return;
    data=decoded.local_payload.data();data_len=decoded.size;private_payload=true;
  } else {
    ChannelDetails item;
    if(data[2]!=1 || data[3]!=3 || !getChannel(findChannelIdx(channel),item) ||
       strcmp(item.name,"#miohere-announcements")!=0)return;
  }
#endif
'''
    body=old[body_start:]
    body=once(body,'  out_frame[i++] = 0; // reserved1','  out_frame[i++] = private_payload ? 0x4d : 0; // authenticated V2 metadata')
    body=once(body,'  out_frame[i++] = 0; // reserved2','  out_frame[i++] = private_payload ? 0x32 : 0;')
    body=once(body,'  uint8_t channel_idx = findChannelIdx(channel);','  uint8_t channel_idx = private_payload ? private_slot : findChannelIdx(channel);')
    body=once(body,'  addToOfflineQueue(out_frame, i);','''  if(private_payload) {
    if(i+20>MAX_FRAME_SIZE)return;
    memcpy(out_frame+i,decoded.packet_id.data(),16);i+=16;
    const auto stamp=decoded.sent_at;memcpy(out_frame+i,&stamp,4);i+=4;
  }
  addToOfflineQueue(out_frame, i);''')
    text=text[:found.start()]+signature+guard+body+text[found.end():]
    path.write_text(text,encoding='utf-8')
