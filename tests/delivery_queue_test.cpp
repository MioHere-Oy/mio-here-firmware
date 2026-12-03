#include "MioHereForegroundLease.h"
#include <assert.h>
#include <cstring>
#include <stdint.h>
static uint32_t tick;
static bool secured=true;
static MioHereForegroundLease lease;
struct SerialStub { bool isConnected() const {return secured;} } serial;
extern "C" bool miohere_companion_accepting() {return secured && lease.active(tick);}
extern "C" bool miohere_delivery_pending() {return lease.pendingDelivery();}
extern "C" bool miohere_delivery_event_mode() {return lease.eventMode();}
extern "C" bool miohere_delivery_begin() {return miohere_companion_accepting() && lease.beginDelivery(tick);}
extern "C" bool miohere_delivery_readable() {return miohere_companion_accepting() && lease.readable(tick);}
extern "C" void miohere_delivery_drained() {lease.drained();}
#define OFFLINE_QUEUE_SIZE 4
#define MESH_DEBUG_PRINTLN(...) ((void)0)
class MyMesh {
public:
  struct Entry {size_t len=0; uint8_t buf[200]{}; bool isChannelMsg() const {return true;}};
  Entry offline_queue[OFFLINE_QUEUE_SIZE];
  int offline_queue_len=0;
  SerialStub* _serial=&serial;
  void addToOfflineQueue(const uint8_t[], int);
  int getFromOfflineQueue(uint8_t[]);
};
// Generated from the actual overlaid, pinned MyMesh.cpp by the test runner.
#include "delivery_queue_impl.h"
int main() {
  MyMesh mesh; uint8_t out[200]; const uint8_t one[]={27,1},two[]={27,2};
  mesh.addToOfflineQueue(one,2); assert(mesh.offline_queue_len==0);
  lease.select(2,0); secured=false;
  mesh.addToOfflineQueue(one,2); assert(mesh.offline_queue_len==0);
  secured=true; tick=100; mesh.addToOfflineQueue(one,2);
  tick=6099; mesh.addToOfflineQueue(two,2);
  tick=6100; assert(mesh.getFromOfflineQueue(out)==0); assert(mesh.offline_queue_len==0);
  mesh.addToOfflineQueue(one,2); assert(mesh.offline_queue_len==0);
  lease.stop(); lease.select(2,tick);
  mesh.addToOfflineQueue(two,2); assert(mesh.getFromOfflineQueue(out)==2 && out[1]==2);
  assert(!lease.pendingDelivery()); tick+=1000000;
  assert(lease.active(tick)); assert(mesh.getFromOfflineQueue(out)==0);
  // Maintenance stop/restore must never expose a previous queue batch.
  mesh.addToOfflineQueue(one,2); lease.stop(); lease.select(2,tick);
  mesh.addToOfflineQueue(two,2); assert(mesh.offline_queue_len==1);
  assert(mesh.getFromOfflineQueue(out)==2 && out[1]==2);
  lease.select(1,tick); mesh.addToOfflineQueue(one,2);
  tick+=5999; assert(mesh.getFromOfflineQueue(out)==2);
  mesh.addToOfflineQueue(two,2); tick++;
  assert(mesh.getFromOfflineQueue(out)==0 && mesh.offline_queue_len==0);
}
