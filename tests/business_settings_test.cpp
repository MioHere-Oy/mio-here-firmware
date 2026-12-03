#include "MioHereBusinessSettings.h"
#include <cassert>
#include <cstring>

namespace {
struct NativePrefs {
  unsigned char hops=64, path_hash_mode=0;
  float rx_delay_base=0, tx_delay_factor=.5f, direct_tx_delay_factor=.2f;
  float freq=869.618f, bw=62.5f; int sf=8, cr=5, tx_power_dbm=20;
  unsigned char getFloodMax() const {return hops;}
  void setFloodMax(unsigned char v) {hops=v;}
};
}
void test_business_settings() {
  MioHereBusinessSettings defaults, decoded;
  unsigned char wire[MioHereBusinessSettings::wireSize]{};
  defaults.encode(wire);
  assert(MioHereBusinessSettings::decode(wire,sizeof(wire),decoded) && decoded==defaults);
  MioHereBusinessSettings custom;custom.floodMaxHops=8;custom.pathHashBytes=3;
  custom.rxDelayMilli=20000;custom.floodTxDelayMilli=2000;custom.directTxDelayMilli=0;
  custom.encode(wire);assert(MioHereBusinessSettings::decode(wire,sizeof(wire),decoded));
  NativePrefs prefs;custom.apply(prefs);assert(MioHereBusinessSettings::read(prefs)==custom);
  assert(prefs.freq==869.618f && prefs.bw==62.5f && prefs.sf==8 && prefs.cr==5 && prefs.tx_power_dbm==20);
  const auto retained=decoded;
  for (int field=0;field<3;field++) {
    custom.encode(wire);wire[field]=255;
    assert(!MioHereBusinessSettings::decode(wire,sizeof(wire),decoded) && decoded==retained);
  }
  custom.encode(wire);wire[1]=0;
  assert(!MioHereBusinessSettings::decode(wire,sizeof(wire),decoded));
  custom.encode(wire);wire[3]=0xff;wire[4]=0xff;
  assert(!MioHereBusinessSettings::decode(wire,sizeof(wire),decoded));
  custom.encode(wire);wire[5]=0xd1;wire[6]=7; // 2001
  assert(!MioHereBusinessSettings::decode(wire,sizeof(wire),decoded));
  assert(!MioHereBusinessSettings::decode(wire,sizeof(wire)-1,decoded));
  assert(!MioHereBusinessSettings::decode(nullptr,sizeof(wire),decoded));
}
